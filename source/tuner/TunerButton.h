#pragma once

#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace rig
{
    // 튜너 스위치 (EditFootBar, LiveFootBar. 둘 다 14칸 격자의 11번 칸): 아이콘(반원 호와 바늘) 아래 "Tuner".
    // 켜져 있는 동안(setActive (true)) = 주황 바탕 + 2 px 테두리, 글자 굵게. 꺼짐 = 보통 버튼. 호버·눌림 강조 없음
    class TunerButton final : public LeftClickOnly<juce::Button>
    {
    public:
        TunerButton();                         // 이름 "Tuner"
        void setActive (bool shouldBeActive);  // 튜너가 켜져 있는 동안 true
        void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

        // 아이콘: 정사각형 icon 안에 반원 호 + 오른쪽으로 기운 바늘
        static void drawIcon (juce::Graphics&, juce::Rectangle<float> icon, juce::Colour, float thickness);

    private:
        bool active = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunerButton)
    };
}
