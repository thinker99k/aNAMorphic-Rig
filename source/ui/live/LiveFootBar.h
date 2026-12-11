#pragma once

#include "engine/AudioEngine.h"
#include "model/RigModel.h"
#include "tuner/TunerAnalyzer.h"
#include "tuner/TunerButton.h"
#include "tuner/TunerStrip.h"
#include "ui/SceneStompSwitch.h"
#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace rig
{
    // LiveFootBar (EditFootBar 자리). EditFootBar 와 같은 14칸 격자 (bottomBarCell): 빈칸 8 : 3 : 1 : 1 : 1
    //   [ 빈칸 ] [간이 튜너] [튜너 스위치] [Scene / Stomp] [Live]
    //  - 채널은 여기에 없다 (장치 관련 설정은 Edit 의 Settings 에서만)
    //  - 튜너 스위치: 버튼 자체가 켜짐 표시 (켜짐 = 주황 테두리, 글자 굵게). 켜져 있는 동안 출력 무음 (AudioEngine::setTunerActive,
    //                 MUTE 와 별개), 간이 튜너(TunerStrip)를 20 Hz 로 갱신. 기준음은 설정의 값 (튜너 모달에서 마지막으로 쓴 값).
    //                 꺼져 있으면 간이 튜너 칸 전체를 흐리게 (비활성)
    //  - 튜너 스위치·Scene / Stomp: EditFootBar 와 같은 칸 (11, 12)
    //  - Live: 편집 화면으로 (켜짐 표시, 오른쪽 끝)
    //  - 왼쪽 클릭만 받는다
    class LiveFootBar final : public juce::Component,
                                private juce::Timer
    {
    public:
        LiveFootBar (RigModel& model, AudioEngine& engine);
        ~LiveFootBar() override;

        std::function<void()> onLiveOff;   // Live 버튼

        void setTunerOn (bool shouldBeOn);   // Live 에 들어갈 때·나갈 때 끈다

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        void timerCallback() override;

        RigModel& model;
        AudioEngine& engine;

        bool tunerOn = false;
        TunerButton tunerButton;
        TunerAnalyzer analyzer;
        TunerStrip tunerStrip;
        SceneStompSwitch modeSwitch;

        juce::Rectangle<int> liveBounds;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveFootBar)
    };
}
