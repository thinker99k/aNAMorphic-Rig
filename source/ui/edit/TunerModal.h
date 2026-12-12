#pragma once

#include "model/Model.h"
#include "tuner/TunerAnalyzer.h"
#include "ui/edit/TunerGauge.h"
#include "ui/parts/Modal.h"
#include "ui/parts/Mouse.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // 튜너 창 내용물 (420 x 270, 제목 표시줄 22 를 더해 창 420 x 292). 창은 아래 TunerWindow (모달)
    //  - 게이지 패널 404 x 254 하나. 아래 줄 [440 Hz] [음 이름] [오차 cents] (Logic 튜너 배치)
    //  - 440 Hz = 기준음 값 상자 (게이지 위에 겹침. 클릭 = 직접 입력, 위아래로 끌기 = 조절, 1 Hz 단위)
    //  - 열려 있는 동안 엔진을 튜너 모드로 (출력 무음), 엔진이 기록한 입력(Settings 에서 고른 입력 채널)을 20 Hz 로 분석한다
    //  - 닫기: 창의 X, ESC. 기준음은 Model 에 바로 넣고, 저장은 끌기 끝·입력 적용·앱 종료 때
    class TunerModal final : public juce::Component,
                              private juce::Timer
    {
    public:
        TunerModal (AudioEngine& engine, Model& model);
        ~TunerModal() override;

        void close();   // 튜너를 끄고 (출력 무음은 다시 MUTE 가 정한다) onClosed 호출. 두 번 불러도 한 번만
        std::function<void()> onClosed;

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;   // 값 상자 끌기 (pitchLabel 의 마우스 이벤트)
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;     // 끌기가 끝나면 settings.json 저장 (볼륨 노브와 같이)

    private:
        void timerCallback() override;
        void pitchTyped();   // 값 상자에 직접 입력한 Hz 적용
        void setPitchHz (int hz);   // Model 에 넣고 값 상자 표시
        void updatePitchLabel();

        AudioEngine& engine;
        Model& model;
        bool closed = false;

        TunerAnalyzer analyzer;

        int dragStartHz = 0;   // 값 상자를 끌기 시작할 때의 기준음

        TunerGauge gauge;
        LeftClickOnly<juce::Label> pitchLabel;   // 클릭하면 직접 입력
        LeftClickOnly<juce::TextButton> muteButton { "M" };   // Edit 튜너 뮤트 (켜짐 = 출력 무음. 꺼짐 = 튜너를 켠 채 소리가 난다)

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunerModal)
    };

    // 튜너 창 (모달): 열려 있는 동안 메인 창은 조작할 수 없다. 만들 때 메인 창 가운데에 띄우고 포커스를 가져온다
    //  - 다른 모달과 달리 X 와 ESC 로 닫는다: 튜너를 끄고 숨는다 (창 객체는 주인이 다음에 열 때 새로 만들거나 함께 지운다)
    //  - 모바일로 옮길 때는 모달 대신 전체 화면 모드로 (Live 처럼)
    //  - 제목 표시줄 끌기도 왼쪽 클릭만 (SettingsModal 와 같은 방식)
    class TunerWindow final : public LeftClickOnly<juce::DialogWindow>,
                              public OwnedModal
    {
    public:
        TunerWindow (AudioEngine& engine, Model& model, juce::Component* parent, std::function<void()> onClosed);

        void close();   // 튜너를 끄고 숨는다

        void pressClose() override { close(); }   // 닫는 버튼이 따로 없다: X 와 같음
        void closeButtonPressed() override;       // ② (OS 창 닫기 요청 ④ 도 JUCE 가 여기로 보낸다)
        bool escapeKeyPressed() override;         // ③

    private:
        TunerModal& dialog;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunerWindow)
    };
}
