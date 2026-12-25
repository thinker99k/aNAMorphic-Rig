#include "DeviceBridge.h"

#include "AppPaths.h"

namespace ar
{
    DeviceBridge::DeviceBridge()
    {
        // 저장된 장치 설정이 있으면 사용, 없으면 기본 장치. 채널은 Settings 에서 고른 것만 연다 (audio-device.xml 에 JUCE 가 저장, 고른 입력 채널은 우리 칸 inputChannel).
        // 저장된 채널이 없으면 입력 1, 출력 1+2. 마지막 인자 true: 저장된 장치를 못 열면 기본 장치로 대신 연다
        std::unique_ptr<juce::XmlElement> saved;
        if (paths::deviceSettingsFile().existsAsFile())
            saved = juce::parseXML (paths::deviceSettingsFile());

        deviceManager.readOwnSettings (saved.get());
        deviceManager.applyJackBuffer (saved != nullptr ? saved->getStringAttribute ("deviceType") : juce::String());
        const auto error = deviceManager.initialise (1, 2, saved.get(), true);
        if (error.isNotEmpty())
            DBG ("Audio device error: " << error);

        // 처음 실행: 지금 열린 장치를 "고른 장치"로 확정하고 audio-device.xml 을 만든다.
        // 같은 설정을 그대로 넘기면 JUCE 가 아무것도 안 하고 돌아가므로(상태 XML 도 안 만들어짐)
        // 한 번 닫았다가 같은 설정으로 다시 연다
        if (! paths::deviceSettingsFile().existsAsFile())
        {
            const auto setup = deviceManager.getAudioDeviceSetup();
            deviceManager.closeAudioDevice();
            deviceManager.setAudioDeviceSetup (setup, true);
            saveDeviceState();
        }

        deviceManager.addAudioCallback (this);
        processor.getModel().loadStartPreset();
    }

    DeviceBridge::~DeviceBridge()
    {
        // 순서 중요: 오디오 콜백 해제 -> 저장 (장치를 닫기 전에) -> 장치 닫기
        deviceManager.removeAudioCallback (this);
        saveDeviceState();
        deviceManager.closeAudioDevice();
    }

    void DeviceBridge::audioDeviceAboutToStart (juce::AudioIODevice* device)
    {
        inputIndex.store (deviceManager.inputIndexOf (*device));
        processor.prepare (device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
    }

    void DeviceBridge::audioDeviceStopped()
    {
        processor.release();
    }

    void DeviceBridge::audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                                         float* const* outputChannelData, int numOutputChannels, int numSamples,
                                                         const juce::AudioIODeviceCallbackContext&)
    {
        // 프로세서는 받은 첫 입력 채널을 쓰므로 고른 채널부터 넘긴다
        const int index = juce::jmin (inputIndex.load (std::memory_order_relaxed), numInputChannels);
        processor.process (inputChannelData + index, numInputChannels - index, outputChannelData, numOutputChannels, numSamples);
    }

    void DeviceBridge::saveDeviceState()
    {
        deviceManager.saveState (paths::deviceSettingsFile());
    }
}
