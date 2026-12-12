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

        juce::String resource (const char* data, int size)
        {
            return juce::String::fromUTF8 (data, size).trimEnd();
        }

        juce::String rule()
        {
            return "\n\n" + juce::String::repeatedString ("=", 72) + "\n";
        }

        // 위에서부터: 이 프로그램 고지 / 오픈 소스 목록 / 각 라이선스 원문
        juce::String noticeText()
        {
            juce::String s;

            s << "aNAMorphic-Rig\n"
              << "Copyright (C) 2026 aNAMorphic-Rig contributors\n\n"
              << "This program is free software: you can redistribute it and/or modify it under the terms of the "
                 "GNU Affero General Public License version 3 as published by the Free Software Foundation.\n\n"
              << "This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without "
                 "even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero "
                 "General Public License below for more details.\n\n"
              << "Source code: https://github.com/thinker99k/aNAMorphic-Rig";

            s << rule() << "Open source software in this program\n\n"
              << "- JUCE 9.0.4 (AGPLv3)  https://juce.com\n"
              << "- NeuralAmpModelerCore 0.6.0 (MIT)  https://github.com/sdatkinson/NeuralAmpModelerCore\n"
              << "- Eigen (MPL 2.0)  https://gitlab.com/libeigen/eigen\n"
              << "- JSON for Modern C++ 3.12.0 (MIT)  https://github.com/nlohmann/json\n"
              << "- Noto Sans 2.015 (SIL Open Font License 1.1)  https://github.com/notofonts/latin-greek-cyrillic";

            s << rule() << "JUCE\n\n" << resource (LicenseData::LICENSE_md, LicenseData::LICENSE_mdSize)
              << "\n\n(The GNU Affero General Public License version 3 text is below.)";
            s << rule() << "NeuralAmpModelerCore\n\n" << resource (LicenseData::LICENSE, LicenseData::LICENSESize);
            s << rule() << "Eigen\n\n" << resource (LicenseData::COPYING_MPL2, LicenseData::COPYING_MPL2Size);
            s << rule() << "JSON for Modern C++\n\n" << resource (LicenseData::nlohmann_json_txt, LicenseData::nlohmann_json_txtSize);
            s << rule() << "Noto Sans\n\n" << resource (LicenseData::OFL_txt, LicenseData::OFL_txtSize);
            s << rule() << "GNU Affero General Public License version 3\n\n" << resource (LicenseData::LICENSE_txt, LicenseData::LICENSE_txtSize);

            return s;
        }
    }

    LicenseModal::LicenseModal()
    {
        text.setMultiLine (true, true);
        text.setReadOnly (true);
        text.setCaretVisible (false);
        text.setScrollbarsShown (true);
        text.setPopupMenuEnabled (false);   // 입력칸 오른쪽 클릭 메뉴는 쓰지 않는다 (마우스 규칙)
        text.setFont (juce::FontOptions (style::licenseTextSize));
        text.setText (noticeText(), false);
        text.moveCaretToTop (false);
        addAndMakeVisible (text);

        closeButton.onClick = [this] { ModalWindow::close (*this); };
        addAndMakeVisible (closeButton);

        setSize (modalWidth, modalHeight);
    }

    void LicenseModal::show (juce::Component* parent)
    {
        ModalWindow::show ("Open Source", std::make_unique<LicenseModal>(), parent, true);
    }

    void LicenseModal::resized()
    {
        auto area = getLocalBounds().reduced (margin);
        auto buttons = area.removeFromBottom (buttonHeight);
        area.removeFromBottom (margin);
        closeButton.setBounds (buttons.removeFromRight (buttonWidth));
        text.setBounds (area);
    }
}
