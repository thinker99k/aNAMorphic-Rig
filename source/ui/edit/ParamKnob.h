#pragma once

#include "ui/parts/Controls.h"
#include "ui/parts/LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // 파라미터 노브: [노브] 아래 [이름], 둘 다 가로 가운데, 묶음은 세로 가운데. 폭은 받은 영역 전체 (getIdealWidth = 노브와 이름 중 넓은 쪽).
    // 값은 노브 바로 위 팝업(값 칸, ValueField)으로 보인다 (비활성이면 안 뜬다): 노브에 마우스를 올려 두거나 끄는 동안,
    // 노브에서 마우스를 뗀 뒤 popupHoldMs 동안, 팝업에 마우스가 있거나 팝업에서 값을 고치는 동안.
    // 팝업을 누르면 값을 손으로 고친다 (Enter = 조작 한 번: onValueChanged + onDragEnded, 범위 밖은 끝값으로. Esc·바깥 클릭 = 취소).
    // 팝업은 ParamBar 밖(Map 아래쪽)까지 걸치므로 창 맨 위 컴포넌트의 자식으로 띄운다 (자식은 부모 영역 밖으로 그려지지 않음).
    // 비활성(setEnabled false)이면 비활성 색이고 조작 안 됨. 잠금(setLocked, IR 컷 전원이 꺼졌을 때)은 투명도로만 흐리고 조작 안 됨
    // (Selector 와 같은 모양, 2026-12-13 Jeff).
    // 왼쪽 클릭 드래그만, 더블클릭 = 기본값, 휠 없음 (볼륨 노브와 같은 규칙)
    class ParamKnob final : public juce::Component,
                            private juce::Timer
    {
    public:
        enum class ValueType
        {
            Db,      // 세기: 선형 매핑, "+3.0 dB"
            HzLog,   // 주파수: 로그 매핑(노브 가운데 = 기하 평균), "250 Hz" / "1.234 kHz"
            QLog     // 폭 Q: 로그 매핑, "0.80"
        };

        // 크기: 노브 지름 50 (상태바 볼륨 노브 56 보다 작게) + 간격 2 + 이름 한 줄 16
        static constexpr int knobDiameter = 50, nameGap = 2;

        int getIdealWidth() const { return juce::jmax (knobDiameter, nameWidth); }

        ParamKnob (const juce::String& name, double minValue, double maxValue, double defaultValue, ValueType type);
        ~ParamKnob() override;

        std::function<void (double)> onValueChanged;   // 사용자가 돌릴 때만
        std::function<void()> onDragEnded;             // 끌기·더블클릭이 끝났을 때 (저장은 여기서). 누르고 떼기만 하면 오지 않는다

        void setValue (double value);                  // 콜백을 부르지 않는다
        double getValue() const { return slider.getValue(); }

        void setLocked (bool shouldBeLocked);          // 투명도로 흐리고 누름을 막는다 (팝업도 안 뜬다)

        void resized() override;
        void enablementChanged() override;

        // 노브(slider)와 팝업의 마우스 이벤트: 팝업 보이기 / 숨기기
        void mouseEnter (const juce::MouseEvent&) override  { updatePopup(); }
        void mouseExit (const juce::MouseEvent&) override   { updatePopup(); }
        void mouseDown (const juce::MouseEvent&) override   { updatePopup(); }
        void mouseUp (const juce::MouseEvent&) override;

    private:
        static constexpr int popupHoldMs = 2000;   // 노브에서 마우스를 뗀 뒤 팝업이 남아 있는 시간 (그동안 팝업을 눌러 고친다)

        juce::String toText (double value) const;
        void updatePopup();
        void commitTyped (const juce::String& typed);
        void timerCallback() override;

        const ValueType type;
        bool locked = false;
        int nameWidth = 0, popupWidth = 0;   // 생성자에서 한 번 잰다 (팝업 폭 = 가장 긴 값, 값이 바뀌어도 흔들리지 않게)

        // slider 보다 먼저 선언: 멤버는 역순으로 소멸하므로 slider 가 먼저 사라진다
        KnobLookAndFeel knobLnf;
        EditSlider slider;
        juce::Label nameLabel;
        ValueField popup;   // 소멸 때 창 맨 위 컴포넌트에서 스스로 빠진다

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamKnob)
    };
}
