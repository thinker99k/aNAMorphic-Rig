#include "EditTopBar.h"
#include "ui/parts/Modal.h"
#include "ui/parts/Style.h"

namespace ar
{
    namespace
    {
        constexpr int browserWidth = 120;       // Preset Browser 버튼
        constexpr int newWidth = 60;            // New 버튼 (Preset Browser 오른쪽)
        constexpr int stepWidth = 28, gap = 4;  // ◀ ▶ / Undo Redo 버튼과 그 사이
        constexpr int settingsWidth = 90;       // Setting 버튼 폭 (Map [SPECTRUM] 버튼도 같은 크기)
        constexpr int saveWidth = 70, resetWidth = 70;   // 이름 칸 바로 오른쪽 Save, Reset...
        constexpr int titleWidth = 356;         // 이름 칸 (양옆 ◀ ▶ 가 덮지 않게: 420 − 2 × (28 + 4))
    }

    EditTopBar::EditTopBar (Model& m) : TopBar (m)
    {
        const auto arrowColour = previousPresetButton.findColour (juce::TextButton::textColourOffId);

        // 아이콘 그림: 보통 + 비활성 (비활성 그림을 주지 않으면 JUCE 가 보통 그림을 반투명 0.4 로 그린다. Style.h 상태 세 단계).
        // Undo / Redo 는 비활성 대신 잠금(투명도)이라 보통 그림만
        const auto setIcon = [arrowColour] (juce::DrawableButton& button, const juce::Path& path, bool withDisabledIcon)
        {
            juce::DrawablePath icon, disabledIcon;
            icon.setPath (path);
            icon.setFill (arrowColour);
            disabledIcon.setPath (path);
            disabledIcon.setFill (style::disabledColour (arrowColour));
            button.setImages (&icon, nullptr, nullptr, withDisabledIcon ? &disabledIcon : nullptr);
        };

        juce::Path previousPresetPath;
        previousPresetPath.addTriangle (10.0f, 0.0f, 10.0f, 10.0f, 0.0f, 5.0f);
        setIcon (previousPresetButton, previousPresetPath, true);

        juce::Path nextPresetPath;
        nextPresetPath.addTriangle (0.0f, 0.0f, 0.0f, 10.0f, 10.0f, 5.0f);
        setIcon (nextPresetButton, nextPresetPath, true);

        // Undo / Redo: 위로 굽은 화살표 (Redo 는 좌우 반전). 이전/다음 버튼과 같은 색, 같은 크기 틀(10 x 10)
        juce::Path undoPath;
        undoPath.startNewSubPath (2.5f, 4.0f);
        undoPath.cubicTo (7.0f, 1.5f, 11.0f, 4.5f, 9.5f, 9.5f);   // 왼쪽 위에서 오른쪽 아래로 굽은 몸통
        juce::Path undoStroke;
        juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (undoStroke, undoPath);
        undoStroke.addTriangle (0.0f, 4.0f, 4.5f, 0.5f, 4.5f, 7.5f);   // 화살촉 (왼쪽)

        setIcon (undoButton, undoStroke, false);

        auto redoStroke = undoStroke;
        redoStroke.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, 5.0f, 5.0f));   // 좌우 반전
        setIcon (redoButton, redoStroke, false);

        undoButton.setTooltip ("Undo");
        redoButton.setTooltip ("Redo");
        undoButton.onClick = [this] { if (onUndo) onUndo(); };
        redoButton.onClick = [this] { if (onRedo) onRedo(); };

        previousPresetButton.onClick = [this] { if (onPresetStep) onPresetStep (-1); };
        nextPresetButton.onClick = [this] { if (onPresetStep) onPresetStep (1); };
        previousPresetButton.setTooltip ("Previous preset");
        nextPresetButton.setTooltip ("Next preset");

        browserButton.onClick = [this] { if (onBrowser) onBrowser(); };
        newPresetButton.setTooltip ("New preset");
        newPresetButton.onClick = [this] { if (onNewPreset) onNewPreset(); };
        savePresetButton.onClick = [this] { if (onSave) onSave(); };
        settingsButton.onClick = [this] { if (onSettingsClicked) onSettingsClicked(); };

        resetPresetButton.setTooltip ("Reset this preset: remove all blocks, default scenes");
        resetPresetButton.onClick = [this] { resetPresetWithWarning(); };

        for (auto* b : std::initializer_list<juce::Button*> { &browserButton, &newPresetButton, &previousPresetButton, &nextPresetButton, &undoButton,
                                                              &redoButton, &savePresetButton, &resetPresetButton, &settingsButton })
        {
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        }

        settingsButton.setVisible (! model.isPlugin());   // 플러그인에는 Settings 가 없다 (장치는 호스트 몫)

        updateFromModel();
    }

    void EditTopBar::updateFromModel()
    {
        previousPresetButton.setEnabled (hasPreviousPreset());
        nextPresetButton.setEnabled (hasNextPreset());
        // Undo / Redo 는 되돌릴 것이 없으면 비활성 색 대신 투명도로만 흐리고 누름을 막는다 (비활성 모양 이전과 같게, 2026-12-13 Jeff)
        const auto lock = [] (juce::Component& button, bool usable)
        {
            button.setAlpha (usable ? 1.0f : style::dimAlpha);
            button.setInterceptsMouseClicks (usable, usable);   // 키보드 포커스는 받지 않는다
        };
        lock (undoButton, model.canUndo());
        lock (redoButton, model.canRedo());
        repaint (titleBounds);   // 이름, *
    }

    void EditTopBar::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId).darker (0.3f));
        style::drawPresetTitle (g, titleBounds, model.getPresetName(), model.isModified(), style::editPresetTitleSize);
    }

    void EditTopBar::resized()
    {
        auto area = getLocalBounds().reduced (8, 6);
        browserButton.setBounds (area.removeFromLeft (browserWidth));
        area.removeFromLeft (gap);
        newPresetButton.setBounds (area.removeFromLeft (newWidth));
        settingsButton.setBounds (area.removeFromRight (settingsWidth));

        // 가운데 묶음: [Undo] [Redo] [◀] [이름] [▶] [Save] [Reset...]. 이름 칸이 창 가운데
        titleBounds = { (getWidth() - titleWidth) / 2, area.getY(), titleWidth, area.getHeight() };

        const auto leftOfTitle = [this] (int n) { return titleBounds.withX (titleBounds.getX() - n * (gap + stepWidth)).withWidth (stepWidth); };
        previousPresetButton.setBounds (leftOfTitle (1));
        redoButton.setBounds (leftOfTitle (2));
        undoButton.setBounds (leftOfTitle (3));

        nextPresetButton.setBounds (titleBounds.getRight() + gap, area.getY(), stepWidth, area.getHeight());
        savePresetButton.setBounds (nextPresetButton.getRight() + gap, area.getY(), saveWidth, area.getHeight());
        resetPresetButton.setBounds (savePresetButton.getRight() + gap, area.getY(), resetWidth, area.getHeight());
    }

    // 씬 8개가 함께 바뀌는 큰 리셋이므로 경고를 띄운다 (리셋 단계는 Modal.h showResetWarning)
    void EditTopBar::resetPresetWithWarning()
    {
        juce::Component::SafePointer<EditTopBar> safeThis (this);
        showResetWarning (*this, "Preset Reset",
                          "Reset preset \"" + model.getPresetName() + "\"?\n\nAll blocks are removed and the 8 scenes go back to "
                              "their defaults.",
                          [safeThis]
                          {
                              if (safeThis != nullptr && safeThis->onPresetReset)
                                  safeThis->onPresetReset();
                          });
    }
}
