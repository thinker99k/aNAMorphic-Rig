#include "PresetSaveModal.h"

#include "AppPaths.h"
#include "ui/parts/Modal.h"
#include "ui/parts/Style.h"

namespace ar
{
    namespace
    {
        constexpr int labelWidth = 90, labelGap = 8, rowHeight = 28, rowGap = 8;   // 이름표: "Instrument" 18 r 이 70 + Label 안 여백 10
        constexpr int columnGap = 16;     // Character 상자와 Instrument 글자 사이
        // 32자를 넘겨 쳤을 때 빨간 테두리 한 번: 가장 밝게 켜졌다가 limitFlashMs 동안 부드럽게 어두워진다 (cos² 곡선,
        // EditFootBar 놓은 뒤 깜빡임 한 번 400 ms 의 두 배 빠르기)
        constexpr juce::uint32 limitFlashMs = 200;
        constexpr int limitFlashHz = 60;
        constexpr int errorHeight = 18;   // 이름 칸 아래 빨간 글씨 자리 (늘 비워 둔다: 글씨가 떠도 배치가 움직이지 않게)

        // 파일명에 못 쓰는 글자는 입력되지 않는다 (붙여 넣어도 빠진다). 32자를 넘는 글자도 버리고 onOverflow
        struct NameFilter final : juce::TextEditor::InputFilter
        {
            std::function<void()> onOverflow;

            juce::String filterNewText (juce::TextEditor& editor, const juce::String& text) override
            {
                const auto cleaned = text.removeCharacters (PresetLibrary::forbiddenNameCharacters).removeCharacters ("\r\n\t");
                const int room = juce::jmax (0, PresetLibrary::maxNameLength
                                                    - (editor.getTotalNumChars() - editor.getHighlightedRegion().getLength()));

                if (cleaned.length() <= room)
                    return cleaned;

                if (onOverflow)
                    onOverflow();

                return cleaned.substring (0, room);
            }
        };
    }

    PresetSaveModal::PresetSaveModal (Model& m) : model (m)
    {
        for (auto* l : { &nameLabel, &characterLabel, &instrumentLabel })
        {
            l->setJustificationType (juce::Justification::centredRight);
            l->setFont (juce::FontOptions (style::modalLabelSize));
            addAndMakeVisible (l);
        }

        nameError.setColour (juce::Label::textColourId, style::saveNameErrorText);
        nameError.setFont (juce::FontOptions (style::saveNameErrorSize));
        nameError.setBorderSize ({});
        addAndMakeVisible (nameError);

        nameBox.setMultiLine (false);
        nameBox.setPopupMenuEnabled (false);   // 입력칸 오른쪽 클릭 메뉴는 쓰지 않는다 (마우스 규칙)
        auto filter = std::make_unique<NameFilter>();
        filter->onOverflow = [this] { flashNameBox(); };
        nameBox.setInputFilter (filter.release(), true);
        nameBox.setText (model.getPresetName(), false);
        nameBox.onTextChange = [this] { validate(); };
        nameBox.onReturnKey = [this] { save(); };
        addAndMakeVisible (nameBox);

        characterBox.addItemList (PresetLibrary::characters(), 1);
        characterBox.setText (model.getPresetCharacter(), juce::dontSendNotification);
        instrumentBox.addItemList (PresetLibrary::instruments(), 1);
        instrumentBox.setText (model.getPresetInstrument(), juce::dontSendNotification);
        addAndMakeVisible (characterBox);
        addAndMakeVisible (instrumentBox);

        savePresetButton.onClick = [this] { save(); };
        cancelButton.onClick = [this] { close (false); };
        addAndMakeVisible (savePresetButton);
        addAndMakeVisible (cancelButton);

        validate();

        // 16 + 이름 줄 (28 + 빨간 글씨 18 + 8) + Character · Instrument 한 줄 (28 + 8) + 여백 12 + 버튼 28 + 16
        setSize (534, 162);
    }

    void PresetSaveModal::show (Model& model, juce::Component* parent, std::function<void (bool)> onClosed)
    {
        auto content = std::make_unique<PresetSaveModal> (model);
        content->onClosed = std::move (onClosed);
        auto* nameBox = &content->nameBox;
        auto& cancelButton = content->cancelButton;
        ModalWindow::show ("Save Preset", std::move (content), parent, cancelButton);
        nameBox->grabKeyboardFocus();
    }

    void PresetSaveModal::validate()
    {
        const auto name = nameBox.getText().trim();
        const auto error = name.isEmpty() ? juce::String ("Enter a name") : juce::String();

        nameError.setText (error, juce::dontSendNotification);

        if (error.isEmpty())
        {
            nameBox.removeColour (juce::TextEditor::outlineColourId);
        }
        else
        {
            nameBox.setColour (juce::TextEditor::outlineColourId, style::saveNameErrorOutline);
        }

        nameBox.repaint();
        savePresetButton.setEnabled (error.isEmpty());
    }

    void PresetSaveModal::save()
    {
        if (! savePresetButton.isEnabled())   // Enter 로 들어온 경우
            return;

        const auto name = nameBox.getText().trim();

        if (! model.isPresetName (name))
        {
            write (name);
            return;
        }

        juce::Component::SafePointer<PresetSaveModal> safeThis (this);

        showAlert (*this, "Overwrite Preset", "Preset \"" + name + "\" already exists.\n\nIt will be overwritten.",
                   { { "Overwrite", 1 }, { "Cancel", 0 } },
                   [safeThis, name] (int result)
                   {
                       if (safeThis != nullptr && result == 1)
                           safeThis->write (name);
                   });
    }

    void PresetSaveModal::write (const juce::String& name)
    {
        if (! model.savePreset (name, characterBox.getText(), instrumentBox.getText()))
        {
            // 아무것도 바뀌지 않았다. 모달은 열린 채
            showAlert (*this, "Could not save file",
                       paths::presetDir().getChildFile (name + ".json").getFullPathName()
                           + "\n\nCheck disk space and folder permissions.",
                       { { "OK", 0 } });
            return;
        }

        close (true);
    }

    void PresetSaveModal::close (bool saved)
    {
        auto callback = onClosed;
        ModalWindow::close (*this, saved ? 1 : 0);   // 창은 이후 스스로 삭제됨

        if (callback)
            callback (saved);
    }

    void PresetSaveModal::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    }

    void PresetSaveModal::flashNameBox()
    {
        flashStart = juce::jmax<juce::uint32> (1, juce::Time::getMillisecondCounter());   // 깜빡이는 중에 또 넘기면 처음부터
        startTimerHz (limitFlashHz);
        repaint();
    }

    void PresetSaveModal::timerCallback()
    {
        if (juce::Time::getMillisecondCounter() - flashStart >= limitFlashMs)
        {
            flashStart = 0;
            stopTimer();
        }

        repaint();
    }

    void PresetSaveModal::paintOverChildren (juce::Graphics& g)
    {
        if (flashStart == 0)
            return;

        const auto elapsed = juce::Time::getMillisecondCounter() - flashStart;

        if (elapsed >= limitFlashMs)
            return;

        const float cosine = std::cos (juce::MathConstants<float>::halfPi * (float) elapsed / (float) limitFlashMs);
        const float alpha = cosine * cosine;
        g.setColour (style::saveNameLimitFlash.brighter (0.5f * alpha).withAlpha (alpha));
        style::strokeRect (g, nameBox.getBounds().toFloat().reduced (1.5f), 3.0f);
    }

    void PresetSaveModal::resized()
    {
        auto area = getLocalBounds().reduced (16);

        // [글자 90] 8 [상자]. 둘째 줄은 같은 묶음 두 개를 나란히: Character | Instrument (상자 폭은 같다)
        const auto field = [] (juce::Rectangle<int> r, juce::Label& label, juce::Component& box)
        {
            label.setBounds (r.removeFromLeft (labelWidth));
            r.removeFromLeft (labelGap);
            box.setBounds (r);
        };

        field (area.removeFromTop (rowHeight), nameLabel, nameBox);
        nameError.setBounds (area.removeFromTop (errorHeight).withTrimmedLeft (labelWidth + labelGap));
        area.removeFromTop (rowGap);

        auto second = area.removeFromTop (rowHeight);
        field (second.removeFromLeft ((second.getWidth() - columnGap) / 2), characterLabel, characterBox);
        second.removeFromLeft (columnGap);
        field (second, instrumentLabel, instrumentBox);
        area.removeFromTop (rowGap);

        // 이름 칸에 치는 글자는 아래 두 상자의 글자와 같은 글꼴 (상자 높이로 정해진다)
        nameBox.applyFontToAllText (getLookAndFeel().getComboBoxFont (characterBox));

        auto buttons = area.removeFromBottom (rowHeight);
        cancelButton.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        savePresetButton.setBounds (buttons.removeFromRight (90));
    }
}
