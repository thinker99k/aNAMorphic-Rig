#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "processor/DeviceManager.h"

#include "ui/parts/Mouse.h"

#include <functional>

namespace ar
{
    // 설정 모달 다이얼로그 내용물.
    //  - 입력 소스(드라이버 종류 + 입력 장치), 출력 장치, 입출력 채널, 샘플레이트와 버퍼 크기 선택.
    //    장치 관련 설정은 프로그램 전체에서 여기 하나뿐이다
    //  - 채널: 입력은 하나, 출력은 스테레오 쌍 먼저·단일도 가능 (엔진이 모노 결과를 열린 출력 전부에 복사).
    //    장치는 고른 채널만 열고, JUCE 가 audio-device.xml 에 같이 저장한다. 고른 입력 채널은 DeviceManager 가 따로 기억
    //    (최소 채널 수가 있는 장치는 다른 채널도 같이 열리므로)
    //  - [Save] 를 누르면 장치에 적용하고 ~/Documents/aNAMorphic-Rig/audio-device.xml 에 저장
    //  - [Cancel] 을 누르면 오디오 설정을 적용하지 않고 닫힘
    //  - 창 닫기(X)와 ESC 는 없앰: 저장/취소 중 하나로만 나갈 수 있음
    class SettingsModal final : public juce::Component
    {
    public:
        explicit SettingsModal (DeviceManager& deviceManager);

        // 모달 창으로 띄운다. 닫힐 때 saved=true/false 로 onClosed 호출
        static void show (DeviceManager& deviceManager,
                          juce::Component* parent,
                          std::function<void (bool saved)> onClosed);

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void refreshDeviceTypes();
        void refreshInputDevices();
        void refreshOutputDevices();
        void refreshFormatOptions();
        juce::String selectedInputName() const;
        juce::AudioIODeviceType* selectedType() const;
        void save();
        void close (bool saved);

        DeviceManager& deviceManager;
        std::function<void (bool)> onClosed;

        juce::Label typeLabel    { {}, "Audio driver" };
        juce::Label deviceLabel  { {}, "Input source" };
        LeftClickOnly<juce::ComboBox> typeBox, deviceBox;
        juce::Label outputDeviceLabel  { {}, "Output device" };
        LeftClickOnly<juce::ComboBox> outputDeviceBox;

        juce::Label inputChannelLabel { {}, "Input channel" };
        juce::Label outputChannelLabel { {}, "Output channel" };
        LeftClickOnly<juce::ComboBox> inputChannelBox, outputChannelBox;

        juce::Label rateLabel { {}, "Sample rate" };
        juce::Label bufferLabel { {}, "Buffer size" };
        LeftClickOnly<juce::ComboBox> rateBox, bufferBox;
        juce::Array<double> sampleRates;
        juce::Array<int> bufferSizes;

        LeftClickOnly<juce::TextButton> saveSettingsButton   { "Save" };
        LeftClickOnly<juce::TextButton> cancelButton { "Cancel" };
        LeftClickOnly<juce::TextButton> openSourceButton { "Open Source" };   // 라이선스 고지 (LicenseModal)

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsModal)
    };
}
