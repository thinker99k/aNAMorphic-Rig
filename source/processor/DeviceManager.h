#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <array>
#include <atomic>
#include <cstdlib>

namespace ar
{
    // Standalone 의 오디오 장치 관리자: JUCE 것 + 우리가 따로 기억하는 값 둘 (audio-device.xml 에 우리 칸으로 같이 저장).
    //  - 고른 입력 채널(inputChannel): 최소 채널 수가 있는 장치(예: AudioBox Go 는 2)는 채널 2 하나만 골라도 JUCE 가 1 을
    //    같이 열어서 (juce_ALSA_linux.cpp ensureMinimumNumBitsSet) 열린 채널만으로는 무엇을 골랐는지 알 수 없다.
    //  - JACK 버퍼(jackBufferSize, Linux): JACK 은 버퍼를 앱이 아니라 서버(PipeWire 그래프)가 정한다. 그래서 JACK 클라이언트를
    //    열기 전에 PIPEWIRE_LATENCY 로 원하는 크기를 요청한다 (그래프는 요청 중 가장 작은 값을 따른다).
    //    JUCE 는 버퍼 칸에 실제 크기를 저장하므로 요청값은 따로 둔다.
    class DeviceManager final : public juce::AudioDeviceManager
    {
    public:
        static constexpr const char* inputChannelAttribute = "inputChannel";
        static constexpr const char* jackBufferAttribute   = "jackBufferSize";
        static constexpr const char* jackTypeName          = "JACK";
        static constexpr std::array<int, 5> jackBufferSizes { 64, 128, 256, 512, 1024 };   // Settings 에서 고르는 요청값
        static constexpr int jackLatencyRate = 48000;   // PIPEWIRE_LATENCY 의 분모 (요청 = 버퍼 / 이 레이트 초)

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
        // JACK 버퍼 요청값 (0 = 요청 안 함 = 서버 기본)
        int getJackBuffer() const          { return jackBuffer; }
        void setJackBuffer (int samples)   { jackBuffer = samples; }

        // JACK 클라이언트를 열기 전에 부른다: 드라이버가 JACK 이면 요청값을 환경 변수로, 아니면 지운다
        // (PipeWire 의 ALSA 호환 층도 이 변수를 읽으므로 다른 드라이버에는 남기지 않는다)
        void applyJackBuffer (const juce::String& typeName) const
        {
           #if JUCE_LINUX
            if (typeName == jackTypeName && jackBuffer > 0)
                setenv ("PIPEWIRE_LATENCY", (juce::String (jackBuffer) + "/" + juce::String (jackLatencyRate)).toRawUTF8(), 1);
            else
                unsetenv ("PIPEWIRE_LATENCY");
           #else
            juce::ignoreUnused (typeName);
           #endif
        }

        //==============================================================================
        // 저장된 설정(audio-device.xml)에서 우리 칸을 읽는다
        void readOwnSettings (const juce::XmlElement* xml)
        {
            setChosenInputChannel (xml != nullptr ? xml->getIntAttribute (inputChannelAttribute, -1) : -1);
            setJackBuffer (xml != nullptr ? xml->getIntAttribute (jackBufferAttribute, 0) : 0);
        }

        // 지금 설정을 파일로 (JUCE 상태 + 우리 칸). 쓰기 실패면 false
        bool saveState (const juce::File& file) const
        {
            auto xml = createStateXml();
            if (xml == nullptr)
                return true;

            xml->setAttribute (inputChannelAttribute, chosenInput.load());
            xml->setAttribute (jackBufferAttribute, jackBuffer);
            return xml->writeTo (file);
        }

    private:
        std::atomic<int> chosenInput { -1 };
        int jackBuffer = 0;   // 메시지 스레드에서만
    };
}
