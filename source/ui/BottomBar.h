#pragma once

#include "engine/AudioEngine.h"
#include "ui/VolumeKnob.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/parts/Controls.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"

namespace ar
{
    // 가로 막대 게이지 하나 (레벨 미터 / CPU 게이지 공용)
    class Meter final : public juce::Component
    {
    public:
        Meter (juce::String caption, juce::Colour colour);

        // fraction: 0..1 (막대 길이), text: 이름 줄 오른쪽 끝에 보일 수치 (비우면 표시 안 함)
        void setValue (float fraction, const juce::String& text = {});

        void paint (juce::Graphics&) override;
        void enablementChanged() override { repaint(); }

    private:
        juce::String caption, valueText;
        juce::Colour colour;
        float fraction = 0.0f;
    };

    class BottomBar final : public juce::Component
    {
    public:
        BottomBar();

        // 콜백 연결은 MainView 가 한다
        VolumeKnob inputKnob  { AudioEngine::inputMinDb,  AudioEngine::inputMaxDb,  false };
        VolumeKnob outputKnob { AudioEngine::outputMinDb, AudioEngine::outputMaxDb, true  };
        LeftClickOnly<juce::TextButton> muteButton { "MUTE" };

        // OUT 노브·dB 값 칸·미터 막대 (이름 "OUT" 글자는 그대로). MUTE 가 소리를 막고 있으면 비활성
        void setOutputEnabled (bool enabled);

        // 피크 값(선형 0..1+), CPU(0..1) 를 받아 갱신하고 게이지 이름 오른쪽 값 칸에 노브 dB 값을 쓴다. UI 타이머에서 호출.
        void update (float inputPeak, double cpuUsage, float outputPeak);

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        static float toMeterFraction (float dB);

        Meter input  { "IN",  style::meterLevel };
        Meter cpu    { "CPU", style::meterCpu };
        Meter output { "OUT", style::meterLevel };

        // IN / OUT 게이지 이름 줄 오른쪽 끝의 볼륨 dB (값 칸: 눌러서 고친다). CPU 수치는 고칠 수 없어 그냥 글자
        ValueField inputValue, outputValue;

        float inputDb = -100.0f, outputDb = -100.0f;   // 감쇠(decay) 를 위한 표시값

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BottomBar)
    };
}
