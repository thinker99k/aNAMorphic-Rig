#pragma once

#include "ui/TopBar.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // LiveTopBar (EditTopBar 자리). 14칸 격자 (bottomBarCell) 2 : 10 : 2 = [◀] [지금 번호 | 프리셋 이름] [▶]
    //  - 이전 / 다음은 화살표만 (번호가 이어지지 않으므로 이웃 번호는 보이지 않는다). 번호순 이웃이 없으면 비활성 (눌러도 무시).
    //    순환하지 않는다
    //  - 지금 프리셋 번호와 이름은 어두운 표시 칸 하나에 세로 구분선(위아래 끝까지 잇지 않음)으로 나눠 굵게, 표시만. 넘치면 "..."
    //    (이름 칸 그림은 TopBar::drawPresetTitle)
    //  - 왼쪽 클릭만 받는다. 호버·눌림 효과 없음
    class LiveTopBar final : public TopBar
    {
    public:
        explicit LiveTopBar (Model& model);

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        juce::Rectangle<int> previousPresetBounds, nameBounds, nextPresetBounds;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveTopBar)
    };
}
