#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <atomic>

namespace ar
{
    // Standalone 의 오디오 장치 관리자: JUCE 것 + 우리가 따로 기억하는 값 (audio-device.xml 에 우리 칸으로 같이 저장).
    //  - 고른 입력 채널(inputChannel): 최소 채널 수가 있는 장치(예: AudioBox Go 는 2)는 채널 2 하나만 골라도 JUCE 가 1 을
    //    같이 열어서 (juce_ALSA_linux.cpp ensureMinimumNumBitsSet) 열린 채널만으로는 무엇을 골랐는지 알 수 없다.
    class DeviceManager final : public juce::AudioDeviceManager
    {
    public:
        static constexpr const char* inputChannelAttribute = "inputChannel";

        //==============================================================================
        // 고른 입력 채널 (0부터). 없으면 -1 = 열린 채널 중 첫 번째
        void setChosenInputChannel (int channel) { chosenInput.store (channel); }

        // 실제로 듣는 입력 채널 (0부터): 고른 채널이 열려 있으면 그것, 아니면 열린 채널 중 첫 번째. 장치가 없으면 -1
        int getInputChannel() const
        {
            const auto* device = getCurrentAudioDevice();
            return device != nullptr ? inputChannelOf (*device) : -1;
        }

        int inputChannelOf (const juce::AudioIODevice& device) const
        {
            const auto active = device.getActiveInputChannels();
            const int chosen = chosenInput.load();
            return chosen >= 0 && active[chosen] ? chosen : active.findNextSetBit (0);
        }

        // 장치 콜백의 입력 배열(열린 채널만, 번호순)에서 듣는 채널의 위치
        int inputIndexOf (const juce::AudioIODevice& device) const
        {
            const int channel = inputChannelOf (device);
            return channel > 0 ? device.getActiveInputChannels().getBitRange (0, channel).countNumberOfSetBits() : 0;
        }

        //==============================================================================
        // 저장된 설정(audio-device.xml)에서 우리 칸을 읽는다
        void readOwnSettings (const juce::XmlElement* xml)
        {
            setChosenInputChannel (xml != nullptr ? xml->getIntAttribute (inputChannelAttribute, -1) : -1);
        }

        // 지금 설정을 파일로 (JUCE 상태 + 우리 칸). 쓰기 실패면 false
        bool saveState (const juce::File& file) const
        {
            auto xml = createStateXml();
            if (xml == nullptr)
                return true;

            xml->setAttribute (inputChannelAttribute, chosenInput.load());
            return xml->writeTo (file);
        }

    private:
        std::atomic<int> chosenInput { -1 };
    };
}
