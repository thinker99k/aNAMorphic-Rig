#pragma once

#include "model/Model.h"
#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // TopBar 기반 (EditTopBar, LiveTopBar 가 상속): ◀ / 프리셋 이름 / ▶
    //  - ◀ ▶ = 이름순 이웃 프리셋 (onPresetStep). 끝에서 돌지 않고, 갈 곳이 없는 쪽은 비활성
    //  - 프리셋 이름 칸 = 어두운 칸 가운데에 이름 굵게 (drawPresetTitle), 표시만
    //  - ◀ ▶·이름 칸의 자리와 모양(버튼인지 그림인지)은 모드별 클래스가 정한다
    //  - 모델이 바뀌면 modelChanged (기본 = repaint)
    class TopBar : public juce::Component,
                   private juce::ChangeListener
    {
    public:
        explicit TopBar (Model& model);
        ~TopBar() override;

        std::function<void (int)> onPresetStep;    // 이전 = -1, 다음 = +1

    protected:
        virtual void modelChanged() { repaint(); }

        bool hasPreviousPreset() const { return model.neighbourPreset (-1).has_value(); }
        bool hasNextPreset() const     { return model.neighbourPreset (1).has_value(); }

        // 프리셋 이름 칸: 어두운 칸 가운데에 이름, 굵게. 저장 안 한 편집이 있으면 이름 뒤에 *. 넘치면 "..."
        static void drawPresetTitle (juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& name, bool modified, float fontSize);

        Model& model;

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override { modelChanged(); }

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TopBar)
    };
}
