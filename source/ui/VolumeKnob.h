#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/parts/LookAndFeel.h"
#include "ui/parts/Mouse.h"

#include <functional>

namespace ar
{
    // 볼륨 노브 하나 (BottomBar 의 입력 / 출력). 이름과 dB 값은 노브 옆 Meter 줄에 늘 표시 (값 칸은 눌러서 고친다)
    class VolumeKnob final : public juce::Component
    {
    public:
        // minIsInf: true 면 최솟값을 "-inf dB" 로 표시 (출력), false 면 실제 dB 로 표시 (입력)
        VolumeKnob (float minDb, float maxDb, bool minIsInf);
        ~VolumeKnob() override;

        // 사용자가 노브를 돌렸을 때만 호출 (dB)
        std::function<void (float)> onValueChanged;

        // 사용자가 드래그를 끝냈을 때. 저장은 여기서
        std::function<void()> onDragEnded;

        // 외부에서 값만 바꾼다 (onValueChanged 는 부르지 않음)
        void setValueDb (float db);

        // 지금 값 글자 ("+1.5 dB", "0.0 dB", 출력 최솟값은 "-inf dB")
        juce::String getValueText() const { return toText (slider.getValue()); }

        // 가장 긴 값 글자들 (값 칸 폭을 잴 때)
        juce::StringArray getLongestValueTexts() const;

        // 손으로 친 값 (상태바 값 칸): 숫자가 읽히면 노브를 돌린 것과 같다 (onValueChanged + onDragEnded). 범위 밖은 끝값으로
        void setValueFromText (const juce::String& typed);

        void resized() override;
        void enablementChanged() override { repaint(); }   // 비활성이면 비활성 색 (KnobLookAndFeel)

    private:
        juce::String toText (double db) const;

        const float minDb, maxDb;
        const bool minIsInf;

        // slider 보다 먼저 선언: 멤버는 역순으로 소멸하므로 slider 가 먼저 사라진다
        KnobLookAndFeel knobLnf;
        LeftClickOnly<juce::Slider> slider;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VolumeKnob)
    };
}
