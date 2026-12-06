// engine-bench: 앱의 오디오 엔진(rig::AudioEngine)을 가짜 장치로 돌려 콜백 하나의 처리 시간을 잰다.
//
//   engine-bench --list
//   engine-bench --scenario <이름> --buffer <샘플> --models <폴더> --ir <wav>
//                [--warmup <초>] [--seconds <초>] [--times <파일>]
//   engine-bench --make-ir <wav>
//
// 출력(표준 출력, 한 줄): scenario,buffer,callbacks,budget_us,mean_us,median_us,p99_us,max_us
// --times: 측정 구간 콜백 시간 원본 (float32 μs, 리틀 엔디언)
//
// 시나리오 22개 (docs/3_진행상황보고3/bench scenearios.txt):
//   A = 파워드 캐비닛 (IR 없음), B = PA (체인 끝, 병렬은 갈래마다 끝에 IR)
//   s = 직렬 1~5, p = 병렬 1~6 (두 갈래 → Merge, 갈래마다 −3 dB)
// 이름: {A/B}-{s/p}-{번호}, 번호는 시나리오 파일의 a, b, c… 순서 (예: B-p-3 = B 병렬 c)
// 모델은 A1 = wavenet_a1_standard.nam, A2 = A2.nam 두 개만 쓴다.

#include "engine/AudioEngine.h"
#include "engine/BlockFactory.h"
#include "engine/param/common/BlockParams.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace
{
    constexpr double sampleRate = 48000.0;
    constexpr float inputPeak = 0.25f;           // 입력 노이즈 최대 진폭 = −12 dBFS
    constexpr float mergeGainDb = -3.0f;         // 앱 합류 기본값
    constexpr int irLength = 24000;              // 합성 IR 500 ms @ 48 kHz
    constexpr double irEndDb = -60.0;            // 끝에서 −60 dB (JUCE 무음 자르기 −80 dBFS 에 안 걸림)

    // ---------------------------------------------------------------- 시나리오
    using Chain = std::vector<std::string>;      // "A1" / "A2" / "IR"

    struct Scenario
    {
        Chain upper;                             // 직렬이면 이것만
        Chain lower;                             // 병렬이면 아래 갈래 (비면 직렬)
    };

    std::vector<std::pair<std::string, Scenario>> scenarios()
    {
        const std::vector<std::pair<std::string, Chain>> serial {
            { "1", { "A1" } }, { "2", { "A2" } }, { "3", { "A1", "A1" } }, { "4", { "A1", "A2" } }, { "5", { "A2", "A2" } } };
        const std::vector<std::tuple<std::string, Chain, Chain>> parallel {
            { "1", { "A1", "A1" }, { "A1", "A1" } }, { "2", { "A1", "A1" }, { "A1", "A2" } }, { "3", { "A1", "A1" }, { "A2", "A2" } },
            { "4", { "A1", "A2" }, { "A1", "A2" } }, { "5", { "A1", "A2" }, { "A2", "A2" } }, { "6", { "A2", "A2" }, { "A2", "A2" } } };

        std::vector<std::pair<std::string, Scenario>> out;

        for (const std::string group : { "A", "B" })
        {
            const auto withIr = [&] (Chain c) { if (group == "B") c.push_back ("IR"); return c; };

            for (const auto& [id, chain] : serial)
                out.push_back ({ group + "-s-" + id, { withIr (chain), {} } });

            for (const auto& [id, up, down] : parallel)
                out.push_back ({ group + "-p-" + id, { withIr (up), withIr (down) } });
        }

        return out;
    }

    // ---------------------------------------------------------------- 가짜 장치 (48 kHz, 버퍼 N, 입력 1, 출력 2)
    class FakeDevice final : public juce::AudioIODevice
    {
    public:
        explicit FakeDevice (int bufferSize) : juce::AudioIODevice ("bench", "bench"), buffer (bufferSize) {}

        juce::StringArray getOutputChannelNames() override        { return { "L", "R" }; }
        juce::StringArray getInputChannelNames() override         { return { "In" }; }
        juce::Array<double> getAvailableSampleRates() override    { return { sampleRate }; }
        juce::Array<int> getAvailableBufferSizes() override       { return { buffer }; }
        int getDefaultBufferSize() override                       { return buffer; }
        juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
        void close() override {}
        bool isOpen() override                                    { return true; }
        void start (juce::AudioIODeviceCallback*) override {}
        void stop() override {}
        bool isPlaying() override                                 { return true; }
        juce::String getLastError() override                      { return {}; }
        int getCurrentBufferSizeSamples() override                { return buffer; }
        double getCurrentSampleRate() override                    { return sampleRate; }
        int getCurrentBitDepth() override                         { return 32; }
        juce::BigInteger getActiveOutputChannels() const override { return 3; }
        juce::BigInteger getActiveInputChannels() const override  { return 1; }
        int getOutputLatencyInSamples() override                  { return 0; }
        int getInputLatencyInSamples() override                   { return 0; }

    private:
        int buffer;
    };

    // ---------------------------------------------------------------- 고정 시드 난수 (정수 연산만: 세 빌드에 같은 값)
    struct XorShift
    {
        std::uint64_t s;
        explicit XorShift (std::uint64_t seed) : s (seed) {}

        float next() noexcept   // [-1, 1)
        {
            s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
            const std::uint64_t r = s * 2685821657736338717ULL;
            return (float) ((double) (r >> 40) / (double) (1ULL << 24) * 2.0 - 1.0);
        }
    };

    // ---------------------------------------------------------------- 합성 IR (24비트 모노 wav)
    bool makeIr (const std::string& path)
    {
        XorShift rng (0x1234567ULL);
        std::vector<double> x ((size_t) irLength);
        const double k = std::log (std::pow (10.0, irEndDb / 20.0)) / (double) (irLength - 1);

        for (int i = 0; i < irLength; ++i)
            x[(size_t) i] = rng.next() * std::exp (k * i);

        double peak = 0;
        for (auto v : x) peak = std::max (peak, std::abs (v));

        std::ofstream f (path, std::ios::binary);
        if (! f) return false;

        const auto u32 = [&] (std::uint32_t v) { f.write ((const char*) &v, 4); };
        const auto u16 = [&] (std::uint16_t v) { f.write ((const char*) &v, 2); };
        const std::uint32_t dataBytes = (std::uint32_t) irLength * 3;

        f.write ("RIFF", 4); u32 (36 + dataBytes); f.write ("WAVE", 4);
        f.write ("fmt ", 4); u32 (16); u16 (1); u16 (1); u32 ((std::uint32_t) sampleRate); u32 ((std::uint32_t) sampleRate * 3); u16 (3); u16 (24);
        f.write ("data", 4); u32 (dataBytes);

        for (auto v : x)
        {
            const auto s = (std::int32_t) std::lround (v / peak * 0.5 * 8388607.0);
            const char b[3] = { (char) (s & 0xff), (char) ((s >> 8) & 0xff), (char) ((s >> 16) & 0xff) };
            f.write (b, 3);
        }

        return (bool) f;
    }

    // ---------------------------------------------------------------- 블록·프로그램
    struct Loader
    {
        juce::File models, ir;
        std::vector<std::shared_ptr<rig::Block>> keep;

        std::shared_ptr<rig::Block> load (const std::string& name)
        {
            const auto type = name == "IR" ? rig::BlockType::Ir : rig::BlockType::Nam;
            const auto file = name == "A1" ? models.getChildFile ("wavenet_a1_standard.nam")
                            : name == "A2" ? models.getChildFile ("A2.nam")
                                           : ir;
            juce::String error;
            auto block = rig::loadBlock (type, file, error, rig::BlockParams::create (type));

            if (block == nullptr)
                throw std::runtime_error ((name + ": " + error.toStdString()).c_str());

            block->setOn (true, true);
            keep.push_back (block);
            return block;
        }

        std::vector<rig::AudioEngine::Node> chain (const Chain& c)
        {
            std::vector<rig::AudioEngine::Node> nodes;
            for (const auto& name : c)
            {
                rig::AudioEngine::Node node;
                node.block = load (name);
                nodes.push_back (std::move (node));
            }
            return nodes;
        }
    };

    rig::AudioEngine::Program build (const Scenario& s, Loader& loader)
    {
        if (s.lower.empty())
            return loader.chain (s.upper);

        rig::AudioEngine::Node par;
        par.merge = std::make_shared<rig::Merge>();
        const float g = juce::Decibels::decibelsToGain (mergeGainDb);
        par.merge->setGains (g, g, true);
        par.branches[0] = loader.chain (s.upper);
        par.branches[1] = loader.chain (s.lower);
        return { std::move (par) };
    }

    // ---------------------------------------------------------------- 실행
    std::map<std::string, std::string> parseArgs (int argc, char* argv[])
    {
        std::map<std::string, std::string> a;
        for (int i = 1; i < argc; ++i)
        {
            std::string key = argv[i];
            if (key.rfind ("--", 0) != 0) continue;
            a[key] = (i + 1 < argc && std::string (argv[i + 1]).rfind ("--", 0) != 0) ? argv[++i] : "1";
        }
        return a;
    }

    int run (std::map<std::string, std::string>& a)
    {
        const auto all = scenarios();

        if (a.count ("--list"))
        {
            for (const auto& [name, s] : all) std::cout << name << "\n";
            return 0;
        }

        if (a.count ("--make-ir"))
            return makeIr (a["--make-ir"]) ? 0 : 1;

        const auto it = std::find_if (all.begin(), all.end(), [&] (const auto& p) { return p.first == a["--scenario"]; });
        if (it == all.end() || ! a.count ("--buffer") || ! a.count ("--models") || ! a.count ("--ir"))
        {
            std::cerr << "usage: engine-bench --scenario <name> --buffer <n> --models <dir> --ir <wav> [--warmup s] [--seconds s] [--times file]\n"
                         "       engine-bench --list | --make-ir <wav>\n";
            return 2;
        }

        const int bufferSize = std::stoi (a["--buffer"]);
        const double warmupSeconds = a.count ("--warmup") ? std::stod (a["--warmup"]) : 2.0;
        const double measureSeconds = a.count ("--seconds") ? std::stod (a["--seconds"]) : 10.0;

        Loader loader { juce::File (a["--models"]), juce::File (a["--ir"]), {} };

        rig::AudioEngine engine;
        FakeDevice device (bufferSize);

        engine.setProgram (build (it->second, loader), {});   // 장치가 멈춘 상태라 크로스페이드 없이 바로 적용
        engine.audioDeviceAboutToStart (&device);              // 여기서 블록을 48 kHz / 버퍼 N 으로 준비 (NAM prewarm 포함)

        const int warmupCallbacks = (int) std::ceil (warmupSeconds * sampleRate / bufferSize);
        const int measureCallbacks = (int) std::ceil (measureSeconds * sampleRate / bufferSize);

        juce::AudioBuffer<float> in (1, bufferSize), out (2, bufferSize);
        XorShift rng (0x9E3779B97F4A7C15ULL);
        std::vector<float> times;
        times.reserve ((size_t) measureCallbacks);
        const juce::AudioIODeviceCallbackContext context {};

        for (int c = 0; c < warmupCallbacks + measureCallbacks; ++c)
        {
            auto* x = in.getWritePointer (0);
            for (int i = 0; i < bufferSize; ++i)
                x[i] = rng.next() * inputPeak;

            const auto t0 = std::chrono::steady_clock::now();
            engine.audioDeviceIOCallbackWithContext (in.getArrayOfReadPointers(), 1, out.getArrayOfWritePointers(), 2, bufferSize, context);
            const auto t1 = std::chrono::steady_clock::now();

            engine.collectGarbage();

            if (c >= warmupCallbacks)
                times.push_back ((float) std::chrono::duration<double, std::micro> (t1 - t0).count());
        }

        engine.audioDeviceStopped();

        if (a.count ("--times"))
        {
            std::ofstream f (a["--times"], std::ios::binary);
            f.write ((const char*) times.data(), (std::streamsize) (times.size() * sizeof (float)));
        }

        std::vector<float> sorted (times);
        std::sort (sorted.begin(), sorted.end());
        double sum = 0;
        for (auto t : times) sum += t;

        const auto pct = [&] (double p) { return sorted[(size_t) std::min ((double) sorted.size() - 1, std::floor (p * (double) sorted.size()))]; };
        const double budget = bufferSize / sampleRate * 1e6;

        std::printf ("%s,%d,%zu,%.3f,%.3f,%.3f,%.3f,%.3f\n", it->first.c_str(), bufferSize, times.size(), budget,
                     sum / (double) times.size(), (double) pct (0.5), (double) pct (0.99), (double) sorted.back());
        return 0;
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juce;   // AudioEngine 의 메시지 스레드 확인용
    auto a = parseArgs (argc, argv);

    try
    {
        return run (a);
    }
    catch (const std::exception& e)
    {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
