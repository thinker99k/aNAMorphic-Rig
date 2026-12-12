#include "LicenseModal.h"

#include "LicenseData.h"
#include "ui/parts/Modal.h"
#include "ui/parts/Style.h"

namespace ar
{
    namespace
    {
        constexpr int modalWidth = 640, modalHeight = 520;
        constexpr int margin = 16, buttonWidth = 90, buttonHeight = 28;
        constexpr int tabHeight = 32, tabPadding = 14;   // 탭 높이, 탭 글자 양옆 여백 (탭 폭 = 굵은 글자 폭 + 여백)
        constexpr float otherTabTextAlpha = 0.6f, hoverTabBrighter = 0.1f;   // 다른 탭: 흐린 글자, 마우스를 올리면 바탕을 조금 밝게
        constexpr float tabSeparatorInset = 8.0f;                            // 다른 탭 사이 세로 구분선의 위아래 여백

        juce::Font tabFont (bool current)
        {
            return juce::Font (juce::FontOptions (style::buttonTextSize, current ? juce::Font::bold : juce::Font::plain));
        }

        juce::String resource (const char* data, int size)
        {
            return juce::String::fromUTF8 (data, size).trimEnd();
        }

        juce::String rule()
        {
            return "\n\n" + juce::String::repeatedString ("=", 72) + "\n\n";
        }

        // 이 프로그램 탭: 고지 / 오픈 소스 목록 / GNU AGPL v3 원문
        juce::String programText()
        {
            juce::String s;

            s << "aNAMorphic-Rig\n"
              << "Copyright (C) 2026 thinker99k\n\n"
              << "This program is free software: you can redistribute it and/or modify it under the terms of the "
                 "GNU Affero General Public License version 3 as published by the Free Software Foundation.\n\n"
              << "This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without "
                 "even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero "
                 "General Public License below for more details.\n\n"
              << "Source code: https://github.com/thinker99k/aNAMorphic-Rig";

            s << rule() << "Open source software in this program (see each tab)\n\n"
              << "- JUCE 9.0.4 (AGPLv3)\n"
              << "- NeuralAmpModelerCore 0.6.0 (MIT)\n"
              << "- Eigen (MPL 2.0)\n"
              << "- JSON for Modern C++ 3.12.0 (MIT)\n"
              << "- Noto Sans 2.015 (SIL Open Font License 1.1)";

            s << rule() << "GNU Affero General Public License version 3\n\n" << resource (LicenseData::LICENSE_txt, LicenseData::LICENSE_txtSize);
            return s;
        }

        // 오픈 소스 탭: 이름·버전·라이선스·주소 한 줄 뒤에 원문
        juce::String componentText (const juce::String& title, const juce::String& url, const juce::String& license)
        {
            return title + "\n" + url + rule() + license;
        }
    }

    LicenseModal::LicenseModal()
    {
        tabs = {
            { "aNAMorphic-Rig", programText() },
            { "JUCE",           componentText ("JUCE 9.0.4 (AGPLv3)", "https://juce.com",
                                               resource (LicenseData::LICENSE_md, LicenseData::LICENSE_mdSize)
                                                   + "\n\n(The GNU Affero General Public License version 3 text is in the aNAMorphic-Rig tab.)") },
            { "NAM Core",       componentText ("NeuralAmpModelerCore 0.6.0 (MIT)", "https://github.com/sdatkinson/NeuralAmpModelerCore",
                                               resource (LicenseData::LICENSE, LicenseData::LICENSESize)) },
            { "Eigen",          componentText ("Eigen (MPL 2.0)", "https://gitlab.com/libeigen/eigen",
                                               resource (LicenseData::COPYING_MPL2, LicenseData::COPYING_MPL2Size)) },
            { "nlohmann/json",  componentText ("JSON for Modern C++ 3.12.0 (MIT)", "https://github.com/nlohmann/json",
                                               resource (LicenseData::nlohmann_json_txt, LicenseData::nlohmann_json_txtSize)) },
            { "Noto Sans",      componentText ("Noto Sans 2.015 (SIL Open Font License 1.1)", "https://github.com/notofonts/latin-greek-cyrillic",
                                               resource (LicenseData::OFL_txt, LicenseData::OFL_txtSize)) },
        };

        text.setMultiLine (true, true);
        text.setReadOnly (true);
        text.setCaretVisible (false);
        text.setScrollbarsShown (true);
        text.setPopupMenuEnabled (false);   // 입력칸 오른쪽 클릭 메뉴는 쓰지 않는다 (마우스 규칙)
        text.setFont (juce::FontOptions (style::licenseTextSize));
        addAndMakeVisible (text);

        closeButton.onClick = [this] { ModalWindow::close (*this); };
        addAndMakeVisible (closeButton);

        showTab (0);

        setSize (modalWidth, modalHeight);
    }

    void LicenseModal::showTab (int index)
    {
        currentTab = index;
        text.setText (tabs[(size_t) index].text, false);
        text.moveCaretToTop (false);
        repaint();
    }

    int LicenseModal::tabAt (juce::Point<int> position) const
    {
        for (size_t i = 0; i < tabs.size(); ++i)
            if (tabBounds[i].contains (position))
                return (int) i;

        return -1;
    }

    void LicenseModal::mouseDown (const juce::MouseEvent& e)
    {
        if (! isLeftClick (e))
            return;

        if (const int index = tabAt (e.getPosition()); index >= 0 && index != currentTab)
            showTab (index);
    }

    void LicenseModal::mouseMove (const juce::MouseEvent& e)
    {
        if (const int index = tabAt (e.getPosition()); index != hoverTab)
        {
            hoverTab = index;
            repaint();
        }
    }

    void LicenseModal::mouseExit (const juce::MouseEvent&)
    {
        hoverTab = -1;
        repaint();
    }

    void LicenseModal::paint (juce::Graphics& g)
    {
        const auto windowFill = getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId);
        const auto pageFill = text.findColour (juce::TextEditor::backgroundColourId);
        const auto border = text.findColour (juce::TextEditor::outlineColourId);
        const auto textColour = text.findColour (juce::TextEditor::textColourId);

        g.fillAll (windowFill);

        for (size_t i = 0; i < tabs.size(); ++i)
        {
            const auto& tab = tabs[i];
            const bool current = (int) i == currentTab;
            const auto r = tabBounds[i].toFloat();

            if (current)
            {
                // 지금 탭: 글 상자와 같은 바탕, 위·양옆 테두리 (아래는 글 상자와 이어진다: paintOverChildren)
                g.setColour (pageFill);
                g.fillRect (r);
                g.setColour (border);
                g.fillRect (r.withHeight (1.0f));
                g.fillRect (r.withWidth (1.0f));
                g.fillRect (r.withLeft (r.getRight() - 1.0f));
            }
            else
            {
                if ((int) i == hoverTab)
                {
                    g.setColour (windowFill.brighter (hoverTabBrighter));
                    g.fillRect (r);
                }

                // 다른 탭 사이 구분선 (지금 탭 바로 옆은 지금 탭 테두리가 있어 그리지 않는다)
                const bool nextIsOther = i + 1 < tabs.size() && (int) (i + 1) != currentTab;
                if (nextIsOther)
                {
                    g.setColour (border);
                    g.drawVerticalLine ((int) r.getRight(), r.getY() + tabSeparatorInset, r.getBottom() - tabSeparatorInset);
                }
            }

            g.setColour (current ? textColour : textColour.withMultipliedAlpha (otherTabTextAlpha));
            g.setFont (tabFont (current));
            g.drawText (tab.name, tabBounds[i], juce::Justification::centred, false);
        }
    }

    void LicenseModal::paintOverChildren (juce::Graphics& g)
    {
        // 지금 탭 아래의 글 상자 윗선을 지워 탭과 글 상자가 이어져 보이게 (양옆 테두리 안쪽만)
        if (tabBounds.empty())
            return;

        const auto r = tabBounds[(size_t) currentTab];
        g.setColour (text.findColour (juce::TextEditor::backgroundColourId));
        g.fillRect (juce::Rectangle<int> (r.getX() + 1, text.getY(), r.getWidth() - 2, 1));
    }

    void LicenseModal::show (juce::Component* parent)
    {
        auto content = std::make_unique<LicenseModal>();
        auto& closeButton = content->closeButton;
        ModalWindow::show ("Open Source", std::move (content), parent, closeButton, true);   // X / Esc 로도 닫힌다
    }

    void LicenseModal::resized()
    {
        auto area = getLocalBounds().reduced (margin);

        // 위: 탭 줄 (왼쪽부터 붙여서, 폭은 굵은 글자에 맞춘다: 지금 탭이 굵게 바뀌어도 폭이 그대로). 바로 아래에 글 상자
        auto row = area.removeFromTop (tabHeight);
        const auto font = tabFont (true);

        tabBounds.clear();

        for (const auto& tab : tabs)
        {
            const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, tab.name)) + 2 * tabPadding;
            tabBounds.push_back (row.removeFromLeft (width));
        }

        // 아래: Close
        auto buttons = area.removeFromBottom (buttonHeight);
        area.removeFromBottom (margin);
        closeButton.setBounds (buttons.removeFromRight (buttonWidth));

        text.setBounds (area);
    }
}
