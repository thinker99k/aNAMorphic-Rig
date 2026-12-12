#include "Processor.h"

#include "ui/PluginWindow.h"

namespace ar
{
    // 버스: 입력 모노 / 출력 스테레오가 기본. 허용하는 모양은 isBusesLayoutSupported
    Processor::Processor (Host host)
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::mono(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          model (engine, host)
    {
        startTimerHz (housekeepingHz);
    }

    Processor::~Processor()
    {
        stopTimer();
    }

    void Processor::timerCallback()
    {
        engine.collectGarbage();
    }

    //==============================================================================
    void Processor::prepare (double sampleRate, int maxBlockSize)
    {
        engine.prepare (sampleRate, maxBlockSize);
        loadMeasurer.reset (sampleRate, juce::jmax (1, maxBlockSize));
    }

    void Processor::release()
    {
        engine.release();
        loadMeasurer.reset();
    }

    void Processor::process (const float* const* inputChannelData,
                                int numInputChannels,
                                float* const* outputChannelData,
                                int numOutputChannels,
                                int numSamples) noexcept
    {
        const juce::AudioProcessLoadMeasurer::ScopedTimer timer (loadMeasurer, numSamples);
        engine.process (inputChannelData, numInputChannels, outputChannelData, numOutputChannels, numSamples);
    }

    //==============================================================================
    const juce::String Processor::getName() const
    {
        return JUCE_APPLICATION_NAME_STRING;
    }

    void Processor::prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock)
    {
        prepare (sampleRate, maximumExpectedSamplesPerBlock);
    }

    void Processor::releaseResources()
    {
        release();
    }

    // 엔진은 모노: 모노 -> 모노, 모노 -> 스테레오 (같은 소리 양쪽), 스테레오 -> 스테레오 (좌우를 합쳐 넣고 같은 소리 양쪽)
    bool Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
    {
        const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
        const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();

        return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
    }

    juce::AudioProcessorEditor* Processor::createEditor()
    {
        return new PluginWindow (*this);
    }

    //==============================================================================
    // 상태. Model 은 메시지 스레드 전용이라, 호스트가 다른 스레드에서 부르면 메시지 스레드에 넘기고 끝날 때까지 기다린다
    namespace
    {
        template <typename Fn>
        void onMessageThread (Fn&& fn)
        {
            if (juce::MessageManager::getInstance()->isThisTheMessageThread())
            {
                fn();
                return;
            }

            juce::MessageManager::getInstance()->callFunctionOnMessageThread ([] (void* f) -> void*
            {
                (*static_cast<Fn*> (f))();
                return nullptr;
            }, &fn);
        }
    }

    void Processor::getStateInformation (juce::MemoryBlock& destData)
    {
        onMessageThread ([&]
        {
            // 소수 자릿수 0 = 필요한 만큼 (프리셋 파일과 같다)
            auto root = std::make_unique<juce::DynamicObject>();
            root->setProperty ("version", 1);
            root->setProperty ("model", model.getState());
            root->setProperty ("view", captureView != nullptr ? captureView() : viewState);

            const auto text = juce::JSON::toString (juce::var (root.release()), true, 0);
            destData.replaceAll (text.toRawUTF8(), text.getNumBytesAsUTF8());
        });
    }

    void Processor::setStateInformation (const void* data, int sizeInBytes)
    {
        const auto text = juce::String::fromUTF8 (static_cast<const char*> (data), sizeInBytes);
        onMessageThread ([&]
        {
            const auto root = juce::JSON::parse (text);
            model.setState (root.getProperty ("model", {}));
            viewState = root.getProperty ("view", {});

            if (applyView != nullptr)
                applyView (viewState);   // 화면이 열려 있으면 바로 맞춘다
        });
    }

    // 오프라인 바운스 (실시간이 아닌 처리): 블록 로딩은 비동기라 그동안은 옛 소리가 난다. 실시간에서는 그게 맞지만
    // 바운스는 기다릴 수 있으므로, 로딩이 끝나 엔진에 넘어갈 때까지 처리를 멈춘다 (프로젝트를 열자마자 바운스해도 처음부터 새 소리).
    // 로딩 결과는 메시지 스레드가 넘기므로 메시지 스레드에서 처리하는 호스트라면 기다리지 않는다 (기다리면 영영 안 온다)
    void Processor::waitForLoadsOffline() const
    {
        if (! isNonRealtime() || juce::MessageManager::getInstance()->isThisTheMessageThread())
            return;

        constexpr int stepMs = 5;

        for (int waited = 0; model.isLoadPending() && waited < offlineLoadWaitMs; waited += stepMs)
            juce::Thread::sleep (stepMs);
    }

    void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
    {
        waitForLoadsOffline();

        const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels(), n = buffer.getNumSamples();

        // 스테레오 입력은 좌우 평균을 첫 채널에 (엔진은 첫 채널만 읽는다)
        if (numIn == 2)
        {
            buffer.addFrom (0, 0, buffer, 1, 0, n);
            buffer.applyGain (0, 0, n, 0.5f);
        }

        process (buffer.getArrayOfReadPointers(), numIn, buffer.getArrayOfWritePointers(), numOut, n);
    }
}

// 플러그인 포맷 래퍼(AU 등)가 프로세서를 만들 때 부르는 진입점. Standalone 은 DeviceBridge 가 Processor 를 직접 만든다
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ar::Processor (ar::Host::plugin);
}
