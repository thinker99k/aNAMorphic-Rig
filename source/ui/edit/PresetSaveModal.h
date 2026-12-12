#pragma once

#include "model/Model.h"
#include "ui/parts/Mouse.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // Save 모달: 작업본을 저장할 이름·Character·Instrument 를 정한다 (기본값 = 지금 값).
    //  - 프리셋은 이름으로만 구분한다. preset/ 에 없는 이름 = 바로 새 프리셋 (옛 것은 남는다),
    //    있는 이름 (지금 열린 프리셋 포함, 대소문자 무시) = 덮어쓰기 확인 [Overwrite] [Cancel] 뒤 덮어쓰기
    //  - 이름 칸은 파일명에 못 쓰는 글자(PresetLibrary::forbiddenNameCharacters)가 입력되지 않는다
    //  - 이름 칸은 32자까지만 입력된다. 넘게 치거나 붙여 넣으면 넘는 글자는 버리고 칸 테두리가 빨갛게 한 번 깜빡인다 (넘길 때마다)
    //  - 이름이 비면 (앞뒤 공백은 잘라 낸다) 칸 아래 빨간 글씨 + 빨간 테두리, [Save] 는 꺼진다
    //  - 저장 뒤 알림은 없다. 못 쓰면 "Could not save file" 경고, 모달은 열린 채 (아무것도 바뀌지 않음)
    //  - [Cancel] 은 아무것도 하지 않고 닫는다. 창 닫기(X)와 ESC 는 없다
    class PresetSaveModal final : public juce::Component, private juce::Timer
    {
    public:
        explicit PresetSaveModal (Model& model);

        // 모달 창으로 띄운다. 닫힐 때 onClosed (saved)
        static void show (Model& model, juce::Component* parent, std::function<void (bool saved)> onClosed);

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;   // 이름 칸 32자 넘김 깜빡임
        void resized() override;

    private:
        void save();                              // 있는 이름이면 덮어쓰기 확인 뒤 write
        void write (const juce::String& name);    // 그 이름에 쓰고 닫는다
        void close (bool saved);
        void validate();   // 이름을 보고 빨간 글씨와 [Save] 를 맞춘다
        void flashNameBox();   // 32자를 넘겨 친 글자가 버려졌을 때
        void timerCallback() override;   // 깜빡임 다시 그리기

        Model& model;
        std::function<void (bool)> onClosed;

        juce::Label nameLabel { {}, "Name" };
        juce::Label characterLabel { {}, "Character" }, instrumentLabel { {}, "Instrument" };
        LeftClickOnly<juce::TextEditor> nameBox;
        juce::Label nameError;
        juce::uint32 flashStart = 0;   // 이름 칸 빨간 테두리 깜빡임 시작 시각 (32자 넘김, 0 = 없음)
        LeftClickOnly<juce::ComboBox> characterBox, instrumentBox;
        LeftClickOnly<juce::TextButton> savePresetButton { "Save" }, cancelButton { "Cancel" };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetSaveModal)
    };
}
