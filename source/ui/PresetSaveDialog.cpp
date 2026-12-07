#include "PresetSaveDialog.h"

#include "AppPaths.h"

namespace rig
{
    namespace
    {
        constexpr int labelWidth = 110, labelGap = 8, rowHeight = 28, rowGap = 8;
        constexpr int errorHeight = 18;   // 이름 칸 아래 빨간 글씨 자리 (늘 비워 둔다: 글씨가 떠도 배치가 움직이지 않게)

        // 파일명에 못 쓰는 글자는 입력되지 않는다 (붙여 넣어도 빠진다)
        struct NameFilter final : juce::TextEditor::InputFilter
        {
            juce::String filterNewText (juce::TextEditor&, const juce::String& text) override
            {
                return text.removeCharacters (PresetLibrary::forbiddenNameCharacters).removeCharacters ("\r\n\t");
            }
        };
    }

    PresetSaveDialog::PresetSaveDialog (RigModel& m) : model (m)
    {
        for (auto* l : { &nameLabel, &characterLabel, &instrumentLabel })
        {
            l->setJustificationType (juce::Justification::centredRight);
            addAndMakeVisible (l);
        }

        nameError.setColour (juce::Label::textColourId, juce::Colours::red.brighter (0.2f));
        nameError.setFont (juce::FontOptions (13.0f));
        nameError.setBorderSize ({});
        addAndMakeVisible (nameError);

        nameBox.setMultiLine (false);
        nameBox.setPopupMenuEnabled (false);   // 입력칸 오른쪽 클릭 메뉴는 쓰지 않는다 (마우스 규칙)
        nameBox.setInputFilter (new NameFilter(), true);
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

        saveButton.onClick = [this] { save(); };
        cancelButton.onClick = [this] { close (false); };
        addAndMakeVisible (saveButton);
        addAndMakeVisible (cancelButton);

        validate();

        // 16 + 이름 줄 (28 + 빨간 글씨 18 + 8) + (Character·Instrument 줄 28 + 8) x 2 + 여백 12 + 버튼 28 + 16
        setSize (440, 198);
    }

    void PresetSaveDialog::show (RigModel& model, juce::Component* parent, std::function<void (bool)> onClosed)
    {
        auto content = std::make_unique<PresetSaveDialog> (model);
        content->onClosed = std::move (onClosed);
        auto* nameBox = &content->nameBox;
        ModalWindow::show ("Save Preset", std::move (content), parent);
        nameBox->grabKeyboardFocus();
    }

    void PresetSaveDialog::validate()
    {
        const auto name = nameBox.getText().trim();
        const auto error = name.isEmpty()                                ? juce::String ("Enter a name")
                         : name.length() > PresetLibrary::maxNameLength  ? "Up to " + juce::String (PresetLibrary::maxNameLength) + " characters"
                         : model.isNameOfOtherPreset (name)              ? juce::String ("Name is used by another preset")
                                                                         : juce::String();

        nameError.setText (error, juce::dontSendNotification);

        if (error.isEmpty())
        {
            nameBox.removeColour (juce::TextEditor::outlineColourId);
            nameBox.removeColour (juce::TextEditor::focusedOutlineColourId);
        }
        else
        {
            nameBox.setColour (juce::TextEditor::outlineColourId, juce::Colours::red);
            nameBox.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::red);
        }

        nameBox.repaint();
        saveButton.setEnabled (error.isEmpty());
    }

    void PresetSaveDialog::save()
    {
        if (! saveButton.isEnabled())   // Enter 로 들어온 경우
            return;

        const auto name = nameBox.getText().trim();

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

    void PresetSaveDialog::close (bool saved)
    {
        auto callback = onClosed;
        ModalWindow::close (*this, saved ? 1 : 0);   // 창은 이후 스스로 삭제됨

        if (callback)
            callback (saved);
    }

    void PresetSaveDialog::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    }

    void PresetSaveDialog::resized()
    {
        auto area = getLocalBounds().reduced (16);

        const auto row = [&area] (juce::Label& label, juce::Component& box, juce::Label* error)
        {
            auto r = area.removeFromTop (rowHeight);
            label.setBounds (r.removeFromLeft (labelWidth));
            r.removeFromLeft (labelGap);
            box.setBounds (r);

            if (error != nullptr)
                error->setBounds (area.removeFromTop (errorHeight).withTrimmedLeft (labelWidth + labelGap));

            area.removeFromTop (rowGap);
        };

        row (nameLabel, nameBox, &nameError);
        row (characterLabel, characterBox, nullptr);
        row (instrumentLabel, instrumentBox, nullptr);

        auto buttons = area.removeFromBottom (rowHeight);
        cancelButton.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        saveButton.setBounds (buttons.removeFromRight (90));
    }
}
