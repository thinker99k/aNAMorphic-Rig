#pragma once

#include "model/Model.h"
#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // LiveTopBar (EditTopBar 자리). 14칸 격자 (bottomBarCell) 2 : 10 : 2 = [◀] [지금 번호 | 프리셋 이름] [▶]
    //  - 이전 / 다음은 화살표만 (번호가 이어지지 않으므로 이웃 번호는 보이지 않는다). 번호순 이웃이 없으면 비활성 (눌러도 무시).
    //    순환하지 않는다
    //  - 지금 프리셋 번호와 이름은 어두운 표시 칸 하나에 세로 구분선(위아래 끝까지 잇지 않음)으로 나눠 굵게, 표시만. 넘치면 "..."
    //    (번호 | 이름 칸 그림은 live::drawPresetTitle, EditTopBar 와 같이 쓴다)
    //  - 왼쪽 클릭만 받는다. 호버·눌림 효과 없음
    class LiveTopBar final : public juce::Component,
                           private juce::ChangeListener
    {
    public:
        explicit LiveTopBar (Model& model);
        ~LiveTopBar() override;

        std::function<void (int)> onPresetStep;    // 이전 = -1, 다음 = +1

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        bool hasPrev() const { return model.neighbourPreset (-1).has_value(); }
        bool hasNext() const { return model.neighbourPreset (1).has_value(); }

        Model& model;
        juce::Rectangle<int> previousPresetBounds, nameBounds, nextPresetBounds;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveTopBar)
    };
}
