#pragma once

#include "engine/AudioEngine.h"
#include "model/Model.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace ar
{
    // 엔진(처리 핵심)과 모델(앱 상태)의 주인. Standalone 과 플러그인이 같은 것을 쓴다.
    //
    // 처리 핵심은 prepare / process / release 하나이고, 입출력 어댑터가 둘이다
    //  - Standalone: 오디오 장치 콜백 (Main.cpp DeviceBridge) 이 장치 채널을 그대로 넘긴다
    //  - 플러그인: 호스트가 부르는 prepareToPlay / processBlock / releaseResources 가 버스 채널을 넘긴다
    //
    // 메시지 스레드 타이머가 엔진의 옛 Transition 을 치운다 (AudioEngine::collectGarbage). 화면이 없어도 돈다
    class Processor final : public juce::AudioProcessor,
                               private juce::Timer
    {
    public:
        explicit Processor (Host);   // Standalone = DeviceBridge, 플러그인 = createPluginFilter (Processor.cpp 맨 아래)
        ~Processor() override;

        AudioEngine& getEngine() noexcept { return engine; }
        Model& getModel() noexcept     { return model; }

        // 오디오 처리에 쓴 시간 / 블록 길이 (0 ~ 1, 넘을 수도 있다). UI 의 CPU 표시용
        double getCpuLoad() const { return loadMeasurer.getLoadAsProportion(); }

        // --- 처리 핵심 (두 어댑터가 부른다) ---
        void prepare (double sampleRate, int maxBlockSize);   // 오디오가 멈춘 상태에서. 다시 불러도 된다
        void release();
        void process (const float* const* inputChannelData,   // 오디오 스레드. 입력과 출력이 같은 버퍼여도 된다
                      int numInputChannels,
                      float* const* outputChannelData,
                      int numOutputChannels,
                      int numSamples) noexcept;

        // --- juce::AudioProcessor (플러그인 어댑터) ---
        const juce::String getName() const override;
        void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
        void releaseResources() override;
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        using juce::AudioProcessor::processBlock;
        bool isBusesLayoutSupported (const BusesLayout&) const override;

        double getTailLengthSeconds() const override { return 0.0; }
        bool acceptsMidi() const override            { return false; }
        bool producesMidi() const override           { return false; }

        juce::AudioProcessorEditor* createEditor() override;   // 플러그인 화면 (ui/PluginWindow). Standalone 은 StandaloneWindow
        bool hasEditor() const override                     { return true; }

        // 호스트의 프로그램 목록은 쓰지 않는다 (프리셋은 앱이 직접 다룬다). 호스트에 따라 0 을 못 받아 1
        int getNumPrograms() override                             { return 1; }
        int getCurrentProgram() override                          { return 0; }
        void setCurrentProgram (int) override                     {}
        const juce::String getProgramName (int) override          { return {}; }
        void changeProgramName (int, const juce::String&) override {}

        // 호스트 프로젝트에 넣는 상태 (덩어리) = JSON 글 (UTF-8). 호스트가 어느 스레드에서 부르든 메시지 스레드에서 처리한다
        //   { "version": 1, "model": Model 이 가진 것 전부 (Model::getState), "view": 화면이 직접 가진 값 전부 }
        // 플러그인은 꺼지지 않는 Standalone 이다: 창을 닫았다 열어도, 프로젝트를 다시 열어도 닫기 전 그대로.
        // 돌아오지 않는 것 = 모달 (닫힌 상태로), 튜너 (꺼진 상태로), 조작 도중의 순간 상태
        void getStateInformation (juce::MemoryBlock&) override;
        void setStateInformation (const void*, int) override;

        // 화면 상태 (Selector 의 탭·검색어·정렬·열 폭·스크롤·강조, Map 스크롤): 화면 객체는 창을 닫으면 지워지므로
        // 닫힐 때 여기에 맡기고 (viewState), 새 화면이 읽어 맞춘다. 화면이 열려 있는 동안은 화면에 직접 묻고 (captureView) 넘긴다 (applyView)
        juce::var viewState;
        std::function<juce::var()> captureView;
        std::function<void (const juce::var&)> applyView;

    private:
        void timerCallback() override;

        static constexpr int housekeepingHz = 30;   // 옛 Transition 해제 + 기다리던 프로그램 적용 주기
        static constexpr int offlineLoadWaitMs = 30000;   // 오프라인 바운스가 블록 로딩을 기다리는 한도 (넘으면 옛 소리로 계속)

        void waitForLoadsOffline() const;

        AudioEngine engine;
        Model model;              // 엔진보다 먼저 소멸한다

        juce::AudioProcessLoadMeasurer loadMeasurer;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
    };
}
