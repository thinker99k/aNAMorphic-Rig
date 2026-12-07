#include "RigProcessor.h"

namespace rig
{
    // 버스: 입력 모노 / 출력 스테레오가 기본. 허용하는 모양은 isBusesLayoutSupported
    RigProcessor::RigProcessor()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::mono(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    {
        startTimerHz (housekeepingHz);
    }

    RigProcessor::~RigProcessor()
    {
        stopTimer();
    }

    void RigProcessor::timerCallback()
    {
        engine.collectGarbage();
    }

    //==============================================================================
    void RigProcessor::prepare (double sampleRate, int maxBlockSize)
    {
        engine.prepare (sampleRate, maxBlockSize);
        loadMeasurer.reset (sampleRate, juce::jmax (1, maxBlockSize));
    }

    void RigProcessor::release()
    {
        engine.release();
        loadMeasurer.reset();
    }

    void RigProcessor::process (const float* const* inputChannelData,
                                int numInputChannels,
                                float* const* outputChannelData,
                                int numOutputChannels,
                                int numSamples) noexcept
    {
        const juce::AudioProcessLoadMeasurer::ScopedTimer timer (loadMeasurer, numSamples);
        engine.process (inputChannelData, numInputChannels, outputChannelData, numOutputChannels, numSamples);
    }

    //==============================================================================
    const juce::String RigProcessor::getName() const
    {
        return JUCE_APPLICATION_NAME_STRING;
    }

    void RigProcessor::prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock)
    {
        prepare (sampleRate, maximumExpectedSamplesPerBlock);
    }

    void RigProcessor::releaseResources()
    {
        release();
    }

    // 엔진은 모노: 모노 -> 모노, 모노 -> 스테레오 (같은 소리 양쪽), 스테레오 -> 스테레오 (좌우를 합쳐 넣고 같은 소리 양쪽)
    bool RigProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
    {
        const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
        const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();

        return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
    }

    void RigProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
    {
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
