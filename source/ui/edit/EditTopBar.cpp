#include "EditTopBar.h"

#include "ui/LiveStyle.h"

namespace ar
{
    namespace
    {
        constexpr float fontSize = 16.0f;       // 이름 글자. 버튼도 JUCE 기본 계산으로 16 (높이 28)
        constexpr int browserWidth = 120;       // Preset Browser 버튼
        constexpr int stepWidth = 28, gap = 4;  // ◀ ▶ / Undo Redo 버튼과 그 사이
        constexpr int settingsWidth = 90;       // Settings... 버튼 폭 (Map [SPECTRUM] 버튼도 같은 크기)
        constexpr int saveWidth = 70, resetWidth = 70;   // 이름 칸 바로 오른쪽 Save, Reset...
        constexpr int titleWidth = 420;         // 이름 칸
    }

    EditTopBar::EditTopBar (Model& m) : model (m)
    {
        const auto arrowColour = previousPresetButton.findColour (juce::TextButton::textColourOffId);

        juce::DrawablePath previousPresetIcon;
        juce::Path previousPresetPath;
        previousPresetPath.addTriangle (10.0f, 0.0f, 10.0f, 10.0f, 0.0f, 5.0f);
        previousPresetIcon.setPath (previousPresetPath);
        previousPresetIcon.setFill (arrowColour);
        previousPresetButton.setImages (&previousPresetIcon);

        juce::DrawablePath nextPresetIcon;
        juce::Path nextPresetPath;
        nextPresetPath.addTriangle (0.0f, 0.0f, 0.0f, 10.0f, 10.0f, 5.0f);
        nextPresetIcon.setPath (nextPresetPath);
        nextPresetIcon.setFill (arrowColour);
        nextPresetButton.setImages (&nextPresetIcon);

        // Undo / Redo: 위로 굽은 화살표 (Redo 는 좌우 반전). 이전/다음 버튼과 같은 색, 같은 크기 틀(10 x 10)
        juce::Path undoPath;
        undoPath.startNewSubPath (2.5f, 4.0f);
        undoPath.cubicTo (7.0f, 1.5f, 11.0f, 4.5f, 9.5f, 9.5f);   // 왼쪽 위에서 오른쪽 아래로 굽은 몸통
        juce::Path undoStroke;
        juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (undoStroke, undoPath);
        undoStroke.addTriangle (0.0f, 4.0f, 4.5f, 0.5f, 4.5f, 7.5f);   // 화살촉 (왼쪽)

        juce::DrawablePath undoIcon;
        undoIcon.setPath (undoStroke);
        undoIcon.setFill (arrowColour);
        undoButton.setImages (&undoIcon);

        auto redoStroke = undoStroke;
        redoStroke.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, 5.0f, 5.0f));   // 좌우 반전
        juce::DrawablePath redoIcon;
        redoIcon.setPath (redoStroke);
        redoIcon.setFill (arrowColour);
        redoButton.setImages (&redoIcon);

        undoButton.setTooltip ("Undo");
        redoButton.setTooltip ("Redo");
        undoButton.onClick = [this] { if (onUndo) onUndo(); };
        redoButton.onClick = [this] { if (onRedo) onRedo(); };

        previousPresetButton.onClick = [this] { if (onPresetStep) onPresetStep (-1); };
        nextPresetButton.onClick = [this] { if (onPresetStep) onPresetStep (1); };
        previousPresetButton.setTooltip ("Previous preset");
        nextPresetButton.setTooltip ("Next preset");

        browserButton.onClick = [this] { if (onBrowser) onBrowser(); };
        savePresetButton.onClick = [this] { if (onSave) onSave(); };
        settingsButton.onClick = [this] { if (onSettingsClicked) onSettingsClicked(); };

        resetPresetButton.setTooltip ("Reset this preset: remove all blocks, default scenes");
        resetPresetButton.onClick = [this] { resetPresetWithWarning(); };

        for (auto* b : std::initializer_list<juce::Button*> { &browserButton, &previousPresetButton, &nextPresetButton, &undoButton,
                                                              &redoButton, &savePresetButton, &resetPresetButton, &settingsButton })
        {
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        }

        settingsButton.setVisible (! model.isPlugin());   // 플러그인에는 Settings 가 없다 (장치는 호스트 몫)

        model.addChangeListener (this);
        updateFromModel();
    }

    EditTopBar::~EditTopBar()
    {
        model.removeChangeListener (this);
    }

    void EditTopBar::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        updateFromModel();
    }

    void EditTopBar::updateFromModel()
    {
        previousPresetButton.setEnabled (model.neighbourPreset (-1).has_value());
        nextPresetButton.setEnabled (model.neighbourPreset (1).has_value());
        undoButton.setEnabled (model.canUndo());
        redoButton.setEnabled (model.canRedo());
        repaint (titleBounds);   // 이름, *
    }

    void EditTopBar::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId).darker (0.3f));
        live::drawPresetTitle (g, titleBounds, model.getPresetName(), model.isModified(), fontSize);
    }

    void EditTopBar::resized()
    {
        auto area = getLocalBounds().reduced (8, 6);
        browserButton.setBounds (area.removeFromLeft (browserWidth));
        area.removeFromLeft (gap);
        previousPresetButton.setBounds (area.removeFromLeft (stepWidth));
        area.removeFromLeft (gap);
        nextPresetButton.setBounds (area.removeFromLeft (stepWidth));
        settingsButton.setBounds (area.removeFromRight (settingsWidth));

        // 가운데 묶음: [Undo] [Redo] [이름] [Save] [Reset...]. 이름 칸이 창 가운데
        titleBounds = { (getWidth() - titleWidth) / 2, area.getY(), titleWidth, area.getHeight() };

        auto left = titleBounds.withX (titleBounds.getX() - gap - stepWidth).withWidth (stepWidth);
        redoButton.setBounds (left);
        undoButton.setBounds (left.translated (-(stepWidth + gap), 0));

        savePresetButton.setBounds (titleBounds.getRight() + gap, area.getY(), saveWidth, area.getHeight());
        resetPresetButton.setBounds (savePresetButton.getRight() + gap, area.getY(), resetWidth, area.getHeight());
    }

    // 씬 8개가 함께 바뀌는 큰 리셋이므로 경고를 띄운다 (리셋 단계는 Widgets.h showResetWarning)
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
