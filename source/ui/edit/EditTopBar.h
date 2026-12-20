#pragma once

#include "ui/TopBar.h"
#include "ui/parts/Mouse.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // 상단 바 (Edit 화면): [Preset Browser] [New]     [Undo] [Redo] [◀] [프리셋 이름 *] [▶] [Save] [Reset...]     [Setting]
    //  - Preset Browser: 프리셋 목록 모달 (onBrowser)
    //  - New: 내장 Default 상태로 (onNewPreset. 저장 안 한 편집이 있으면 Save / Ignore / Cancel 경고 뒤)
    //  - ◀ ▶: 이름순 이웃 프리셋 (onPresetStep). Live 처럼 이름 칸 양옆. 끝에서 돌지 않고, 갈 곳이 없는 쪽은 비활성
    //  - 버튼 이름의 ... 는 씬 여러 개에 영향이 있는 버튼에만 (Reset...)
    //  - Undo / Redo: 되돌릴 것이 없으면 비활성
    //  - 번호 | 이름: 표시만 (style::drawPresetTitle). 저장 안 한 편집이 있으면 이름 뒤에 *.
    //                 이름은 Save 모달에서만 바꾼다
    //  - Save: Save 모달 (onSave. 번호·이름·Character·Instrument 를 정해 저장). 언제든 누를 수 있다
    //  - Reset...: 경고창에서 Reset 을 누르면 onPresetReset (블록 전체 + 씬 8개 = 큰 리셋. 이름·Character·Instrument 는 그대로)
    //  - 컨텍스트 메뉴 없음 (모바일 대비)
    // 번호·이름·* ·버튼 상태는 모델에서 직접 읽는다 (변경 알림마다)
    class EditTopBar final : public TopBar
    {
    public:
        explicit EditTopBar (Model& model);

        std::function<void()> onBrowser;
        std::function<void()> onNewPreset;
        std::function<void()> onSave;
        std::function<void()> onPresetReset;
        std::function<void()> onSettingsClicked;
        std::function<void()> onUndo, onRedo;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void modelChanged() override { updateFromModel(); }
        void updateFromModel();
        void resetPresetWithWarning();

        LeftClickOnly<juce::TextButton> browserButton { "Preset Browser" };
        LeftClickOnly<juce::TextButton> newPresetButton { "New" };
        LeftClickOnly<juce::DrawableButton> previousPresetButton { "Previous preset", juce::DrawableButton::ImageOnButtonBackground };
        LeftClickOnly<juce::DrawableButton> nextPresetButton { "Next preset", juce::DrawableButton::ImageOnButtonBackground };
        LeftClickOnly<juce::DrawableButton> undoButton { "Undo", juce::DrawableButton::ImageOnButtonBackground };
        LeftClickOnly<juce::DrawableButton> redoButton { "Redo", juce::DrawableButton::ImageOnButtonBackground };
        LeftClickOnly<juce::TextButton> savePresetButton { "Save" };
        LeftClickOnly<juce::TextButton> resetPresetButton { "Reset..." };      // 큰 리셋: 말줄임표 (경고창이 뜬다)
        LeftClickOnly<juce::TextButton> settingsButton { "Setting" };
        juce::Rectangle<int> titleBounds;   // 이름 표시 칸

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditTopBar)
    };
}
