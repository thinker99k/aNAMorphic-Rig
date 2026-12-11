#pragma once

#include "model/Model.h"
#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // 튜너 스위치 (FootBar 공통 칸 [12]): 아이콘(반원 호와 바늘) 아래 "Tuner".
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

    // Scene / Stomp 스위치 (FootBar 공통 칸 [13])
    //  - 위 절반 가운데 "Scene", 아래 절반 가운데 "Stomp", 사이에 가로 구분선. 지금 모드(Model::isStompMode)는 굵게 + 색 (Scene 빨강, Stomp 파랑),
    //    다른 쪽은 흐린 보통 글자
    //  - 늘 둘 중 한 모드가 켜져 있으므로 바탕은 늘 켜짐 표시 (style::drawIndicatorBox, 지금 모드의 색)
    //  - 왼쪽 클릭 = Scene ↔ Stomp (Model::setPlayMode). 마우스를 올려도 강조 없음
    class SceneStompSwitch final : public LeftClickOnly<juce::Button>,
                                   private juce::ChangeListener
    {
    public:
        explicit SceneStompSwitch (Model& model);
        ~SceneStompSwitch() override;

        void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override;

        Model& model;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SceneStompSwitch)
    };

    // FootBar 기반 (EditFootBar, LiveFootBar 가 상속): 14칸 격자 (bottomBarCell) 의 오른쪽 끝 공통 세 칸
    //   [Tuner] [Scene / Stomp] [Live]   (칸 [12] [13] [14], 코드 인덱스 11 12 13)
    //  - Tuner, Scene / Stomp 스위치는 여기 있다. 누르면 할 일·반응 시점은 모드별 클래스가 정한다 (tunerButton.onClick 등)
    //  - Live 버튼은 모양·동작이 모드마다 달라 모드별 클래스가 liveBounds 자리에 둔다 (Edit = 버튼, Live = 켜짐 표시 그림)
    class FootBar : public juce::Component
    {
    public:
        explicit FootBar (Model& model);

    protected:
        static constexpr int tunerCell = bottomBarCells - 3, modeCell = bottomBarCells - 2, liveCell = bottomBarCells - 1;

        // 공통 세 칸을 놓는다. area = 바깥 여백을 뺀 영역 (bottomBarCell 의 기준)
        void layoutCommon (juce::Rectangle<int> area);

        Model& model;
        TunerButton tunerButton;
        SceneStompSwitch modeSwitch;
        juce::Rectangle<int> liveBounds;   // Live 칸

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FootBar)
    };
}
