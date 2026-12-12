#pragma once

#include "engine/AudioEngine.h"
#include "model/Model.h"
#include "ui/live/LiveFootBar.h"
#include "ui/live/LiveTopBar.h"
#include "ui/live/PadGrid.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // Live 화면 (창 맨 위부터 BottomBar 위까지, EditTopBar + EditView 자리). 편집 기능 없이 Pad 를 크게 눌러 전환한다
    //  ┌──────────────────────────────────────────────┐
    //  │ LiveTopBar    : [◀] 번호 | 프리셋 이름 [▶]    │  barHeight
    //  ├──────────────────────────────────────────────┤
    //  │ PadGrid     : Pad 4 x 2 (나머지)        │
    //  ├──────────────────────────────────────────────┤
    //  │ LiveFootBar   : 튜너 / 모드 / Live            │  barHeight (EditFootBar 와 같은 높이·자리)
    //  └──────────────────────────────────────────────┘
    class LiveView final : public juce::Component
    {
    public:
        LiveView (Model& model, AudioEngine& engine);

        std::function<void()> onLiveOff;          // Live 버튼
        std::function<void (int)> onPresetStep;    // 이전 = -1, 다음 = +1

        // 위·아래 줄 높이. EditFootBar 와 같게 MainView 가 넣는다 (모드를 바꿔도 Live 버튼이 같은 자리)
        void setBarHeight (int height);

        // Live 에 들어갈 때·나갈 때 튜너를 끈다. 들어갈 때는 표시할 값(튜너 뮤트)도 Model 에서 다시 읽는다
        void enter();
        void leave();

        void resized() override;

    private:
        LiveTopBar topBar;
        PadGrid padGrid;
        LiveFootBar footBar;
        int barHeight = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveView)
    };
}
