#pragma once

#include "processor/DeviceManager.h"
#include "processor/Processor.h"

#include <atomic>

namespace ar
{
    // Standalone 의 오디오 담당: 오디오 장치와 프로세서를 가지고, 장치 콜백을 프로세서의 처리 핵심으로 넘긴다 (장치 채널 그대로).
    // 플러그인에서는 호스트가 프로세서를 가지고 processBlock 을 부르므로 이 클래스가 없다.
    //  - 만들 때: audio-device.xml 로 장치를 열고 (없으면 기본 장치, 처음 실행이면 파일을 만든다) 콜백을 걸고, 시작 프리셋을 읽는다
    //  - 없앨 때: 콜백 해제 → 장치 설정 저장 → 장치 닫기 (화면은 그 전에 없어져 있어야 한다)
    class DeviceBridge final : private juce::AudioIODeviceCallback
    {
    public:
        DeviceBridge();
        ~DeviceBridge() override;

        DeviceManager& getDeviceManager() { return deviceManager; }
        Processor& getProcessor()                    { return processor; }

    private:
        void audioDeviceAboutToStart (juce::AudioIODevice*) override;
        void audioDeviceStopped() override;
        void audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                               float* const* outputChannelData, int numOutputChannels, int numSamples,
                                               const juce::AudioIODeviceCallbackContext&) override;

        void saveDeviceState();

        DeviceManager deviceManager;
        std::atomic<int> inputIndex { 0 };   // 콜백 입력 배열에서 고른 입력 채널의 위치 (장치가 시작될 때 정함)
        Processor processor { Host::standalone };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeviceBridge)
    };
}
