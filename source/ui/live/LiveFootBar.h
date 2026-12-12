#pragma once

#include "engine/AudioEngine.h"
#include "model/Model.h"
#include "tuner/TunerAnalyzer.h"
#include "ui/live/MiniTuner.h"
#include "ui/FootBar.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // LiveFootBar (EditFootBar 자리). EditFootBar 와 같은 14칸 격자 (bottomBarCell): 빈칸 7 : 1 : 3 : 1 : 1 : 1
    //   [ 빈칸 ] [튜너 뮤트] [간이 튜너] [튜너 스위치] [Scene / Stomp] [Live]
    //  - 채널은 여기에 없다 (장치 관련 설정은 Edit 의 Settings 에서만)
    //  - 튜너 스위치: 버튼 자체가 켜짐 표시 (켜짐 = 주황 테두리, 글자 굵게). 켜져 있는 동안 출력 무음은 MUTE 대신 튜너 뮤트
    //                 (Model::setTunerOn), 간이 튜너(MiniTuner)를 20 Hz 로 갱신. 기준음은 설정의 값 (튜너 모달에서 마지막으로 쓴 값).
    //                 꺼져 있으면 간이 튜너 칸 전체와 튜너 뮤트를 흐리게 (비활성)
    //  - 튜너 뮤트 "Tuner\nMute": Live 튜너 뮤트 (Model, settings.json liveTunerMute). 튜너가 켜져 있을 때만 누를 수 있다
    //  - 튜너 스위치·Scene / Stomp: EditFootBar 와 같은 칸 (11, 12)
    //  - Live: 편집 화면으로 (켜짐 표시, 오른쪽 끝)
    //  - 왼쪽 클릭만 받는다
    class LiveFootBar final : public FootBar,
                                private juce::Timer
    {
    public:
        LiveFootBar (Model& model, AudioEngine& engine);
        ~LiveFootBar() override;

        std::function<void()> onLiveOff;   // Live 버튼

        void setTunerOn (bool shouldBeOn);   // Live 에 들어갈 때·나갈 때 끈다
        void enter();   // Live 에 들어갈 때: 튜너를 끄고 표시할 값(튜너 뮤트)을 Model 에서 다시 읽는다

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        void timerCallback() override;

        AudioEngine& engine;

        bool tunerOn = false;
        TunerAnalyzer analyzer;
        MiniTuner miniTuner;
        LeftClickOnly<juce::TextButton> tunerMuteButton { "Tuner\nMute" };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveFootBar)
    };
}
