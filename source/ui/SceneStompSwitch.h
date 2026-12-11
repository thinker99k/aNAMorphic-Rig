#pragma once

#include "model/Model.h"
#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // Scene / Stomp 스위치 (EditFootBar 와 LiveFootBar 가 같이 쓴다, 둘 다 14칸 격자의 12번 칸)
    //  - 위 절반 가운데 "Scene", 아래 절반 가운데 "Stomp", 사이에 가로 구분선. 지금 모드(Model::isStompMode)는 굵게 + 색 (Scene 빨강, Stomp 파랑),
    //    다른 쪽은 흐린 보통 글자
    //  - 늘 둘 중 한 모드가 켜져 있으므로 바탕은 늘 켜짐 표시 (indicator::, 지금 모드의 색)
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
}
