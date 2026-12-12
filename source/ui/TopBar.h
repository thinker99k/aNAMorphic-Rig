#pragma once

#include "model/Model.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // TopBar 기반 (EditTopBar, LiveTopBar 가 상속): ◀ / 프리셋 이름 / ▶
    //  - ◀ ▶ = 이름순 이웃 프리셋 (onPresetStep). 끝에서 돌지 않고, 갈 곳이 없는 쪽은 비활성
    //  - 프리셋 이름 칸 = 어두운 칸 가운데에 이름 굵게 (style::drawPresetTitle), 표시만
    //  - ◀ ▶·이름 칸의 자리와 모양(버튼인지 그림인지)은 모드별 클래스가 정한다
    //  - 모델이 바뀌면 modelChanged (기본 = repaint)
    class TopBar : public juce::Component,
                   private juce::ChangeListener
    {
    public:
        explicit TopBar (Model& m) : model (m) { model.addChangeListener (this); }
        ~TopBar() override                    { model.removeChangeListener (this); }

        std::function<void (int)> onPresetStep;    // 이전 = -1, 다음 = +1

    protected:
        virtual void modelChanged() { repaint(); }

        bool hasPreviousPreset() const { return model.neighbourPreset (-1).has_value(); }
        bool hasNextPreset() const     { return model.neighbourPreset (1).has_value(); }

        Model& model;

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override { modelChanged(); }

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TopBar)
    };
}
