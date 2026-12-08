#pragma once

#include "engine/AudioEngine.h"
#include "model/RigModel.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace rig
{
    // 엔진(처리 핵심)과 모델(앱 상태)의 주인. Standalone 과 플러그인이 같은 것을 쓴다.
    //
    // 처리 핵심은 prepare / process / release 하나이고, 입출력 어댑터가 둘이다
    //  - Standalone: 오디오 장치 콜백 (Main.cpp DeviceBridge) 이 장치 채널을 그대로 넘긴다
    //  - 플러그인: 호스트가 부르는 prepareToPlay / processBlock / releaseResources 가 버스 채널을 넘긴다
    //
    // 메시지 스레드 타이머가 엔진의 옛 Transition 을 치운다 (AudioEngine::collectGarbage). 화면이 없어도 돈다
    class RigProcessor final : public juce::AudioProcessor,
                               private juce::Timer
    {
    public:
        explicit RigProcessor (Host);   // Standalone = Main.cpp, 플러그인 = PluginEntry.cpp
        ~RigProcessor() override;

        AudioEngine& getEngine() noexcept { return engine; }
        RigModel& getModel() noexcept     { return model; }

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

        juce::AudioProcessorEditor* createEditor() override;   // 플러그인 화면 (ui/PluginEditor). Standalone 은 Main.cpp 가 창을 직접 만든다
        bool hasEditor() const override                     { return true; }

        // 호스트의 프로그램 목록은 쓰지 않는다 (프리셋은 앱이 직접 다룬다). 호스트에 따라 0 을 못 받아 1
        int getNumPrograms() override                             { return 1; }
        int getCurrentProgram() override                          { return 0; }
        void setCurrentProgram (int) override                     {}
        const juce::String getProgramName (int) override          { return {}; }
        void changeProgramName (int, const juce::String&) override {}

        // 호스트 프로젝트에 넣는 상태 = RigModel 의 덩어리를 JSON 글로 (UTF-8). 호스트가 어느 스레드에서 부르든 메시지 스레드에서 처리한다
        void getStateInformation (juce::MemoryBlock&) override;
        void setStateInformation (const void*, int) override;

    private:
        void timerCallback() override;

        static constexpr int housekeepingHz = 30;   // 옛 Transition 해제 + 기다리던 프로그램 적용 주기

        AudioEngine engine;
        RigModel model;              // 엔진보다 먼저 소멸한다

        juce::AudioProcessLoadMeasurer loadMeasurer;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RigProcessor)
    };
}
