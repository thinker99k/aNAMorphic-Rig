#pragma once

#include "model/RigModel.h"
#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace rig
{
    // 상단 바 (Edit 화면): [Preset Browser] [◀] [▶]     [Undo] [Redo] [번호 | 프리셋 이름 *] [Save] [Reset...]     [Settings...]
    //  - Preset Browser: 프리셋 목록 모달 (onBrowser)
    //  - ◀ ▶: 번호순 이웃 프리셋 (onPresetStep). 끝에서 돌지 않고, 갈 곳이 없는 쪽은 비활성
    //  - Undo / Redo: 되돌릴 것이 없으면 비활성
    //  - 번호 | 이름: 표시만 (LiveTopBar 와 같은 그림, live::drawPresetTitle). 저장 안 한 편집이 있으면 이름 뒤에 *.
    //                 이름은 Save 모달에서만 바꾼다
    //  - Save: Save 모달 (onSave. 번호·이름·Character·Instrument 를 정해 저장). 언제든 누를 수 있다
    //  - Reset...: 경고창에서 Reset 을 누르면 onPresetReset (블록 전체 + 씬 8개 = 큰 리셋. 이름·Character·Instrument 는 그대로)
    //  - 컨텍스트 메뉴 없음 (모바일 대비)
    // 번호·이름·* ·버튼 상태는 모델에서 직접 읽는다 (변경 알림마다)
    class EditTopBar final : public juce::Component,
                         private juce::ChangeListener
    {
    public:
        explicit EditTopBar (RigModel& model);
        ~EditTopBar() override;

        std::function<void()> onBrowser;
        std::function<void (int)> onPresetStep;    // 이전 = -1, 다음 = +1
        std::function<void()> onSave;
        std::function<void()> onPresetReset;
        std::function<void()> onSettingsClicked;
        std::function<void()> onUndo, onRedo;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void updateFromModel();
        void resetPresetWithWarning();

        RigModel& model;

        LeftClickOnly<juce::TextButton> browserButton { "Preset Browser" };
        LeftClickOnly<juce::DrawableButton> previousPresetButton { "Previous preset", juce::DrawableButton::ImageOnButtonBackground };
        LeftClickOnly<juce::DrawableButton> nextPresetButton { "Next preset", juce::DrawableButton::ImageOnButtonBackground };
        LeftClickOnly<juce::DrawableButton> undoButton { "Undo", juce::DrawableButton::ImageOnButtonBackground };
        LeftClickOnly<juce::DrawableButton> redoButton { "Redo", juce::DrawableButton::ImageOnButtonBackground };
        LeftClickOnly<juce::TextButton> saveButton { "Save" };
        LeftClickOnly<juce::TextButton> resetPresetButton { "Reset..." };      // 큰 리셋: 말줄임표 (경고창이 뜬다)
        LeftClickOnly<juce::TextButton> settingsButton { "Settings..." };
        juce::Rectangle<int> titleBounds;   // 이름 표시 칸

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditTopBar)
    };
}
