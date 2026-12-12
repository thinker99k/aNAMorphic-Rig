#pragma once

#include "NotoFontData.h"
#include "ui/parts/Modal.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>

namespace ar
{
    // 노브 공용 외형 (상태바 볼륨 노브, 파라미터 노브): 노브 몸통 + 호(맨 왼쪽 ~ 현재 값) + 지시선
    struct KnobLookAndFeel final : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                               float sliderPos, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider& slider) override
        {
            const bool enabled = slider.isEnabled();   // 비활성이면 모든 색을 비활성 색으로 (Style.h 상태 세 단계)

            // 굵기·여백은 지름에 비례 (지름 44 px 정도의 작은 노브에서도 잘리지 않게)
            const auto radius = (float) juce::jmin (width, height) * 0.5f;
            const auto arcThickness = juce::jlimit (2.5f, 4.0f, radius * 0.15f);
            const auto arcGap = juce::jlimit (1.5f, 3.0f, radius * 0.08f);   // 호와 몸통 사이 여백

            const auto cx = (float) x + (float) width * 0.5f;
            const auto cy = (float) y + (float) height * 0.5f;
            const auto arcRadius = radius - arcThickness;
            const auto bodyRadius = arcRadius - arcThickness * 0.5f - arcGap;

            if (bodyRadius <= 0.0f)
                return;

            // sliderPos 는 skew 가 적용된 위치 (0 dB = 0.5 = 12시)
            const auto toAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
            const juce::PathStrokeType stroke (arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

            // 1. 몸통
            g.setColour (style::enabledOr (enabled, style::knobBody));
            g.fillEllipse (cx - bodyRadius, cy - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);

            // 2. 호 트랙 (전체 범위)
            juce::Path track;
            track.addCentredArc (cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
            g.setColour (style::enabledOr (enabled, style::knobTrack));
            g.strokePath (track, stroke);

            // 3. 값 호 (맨 왼쪽 ~ 현재 값, 단색)
            if (sliderPos > 0.0f)
            {
                juce::Path value;
                value.addCentredArc (cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, toAngle, true);
                g.setColour (style::enabledOr (enabled, style::knobValue));
                g.strokePath (value, stroke);
            }

            // 4. 지시선 (각도는 12시 기준 시계 방향). 길이는 몸통 반지름의 약 0.65 배
            auto pointAt = [&] (float r) { return juce::Point<float> (cx + r * std::sin (toAngle), cy - r * std::cos (toAngle)); };

            juce::Path pointer;
            pointer.startNewSubPath (pointAt (bodyRadius * 0.3f));
            pointer.lineTo (pointAt (bodyRadius * 0.95f));
            g.setColour (style::enabledOr (enabled, style::knobPointer));
            g.strokePath (pointer, juce::PathStrokeType (juce::jlimit (1.5f, 2.5f, radius * 0.1f),
                                                         juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    };

    // 앱 기본 LookAndFeel (V4 그대로). 글자 크기는 고정 (자리에 맞춰 줄이지 않는다)
    struct AppLookAndFeel : public juce::LookAndFeel_V4
    {
        // 모서리는 모두 각지게 (앱 전체 원칙): JUCE V4 가 둥글게 그리는 것(버튼, 콤보박스, 스크롤바, 경고창, 툴팁)은 여기서 사각으로.
        // 경고창 테두리는 V4 가 둥글게 그리므로 색을 투명으로 두고 drawAlertBox 에서 사각으로 직접 그린다
        AppLookAndFeel()
        {
            setColour (juce::AlertWindow::outlineColourId, style::alertOutlineNone);
        }

        // 글 입력칸(검색칸, Save 이름 칸 등)은 눌러서 입력 중이어도 테두리를 강조하지 않는다: V4 는 포커스가 있으면
        // focusedOutline 색 + 두께 2 로 그리는데, 늘 outline 색 + 두께 1 로 그린다 (오류 표시는 outline 색을 바꿔서)
        void drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& textEditor) override
        {
            if (dynamic_cast<juce::AlertWindow*> (textEditor.getParentComponent()) != nullptr || ! textEditor.isEnabled())
                return;

            g.setColour (textEditor.findColour (juce::TextEditor::outlineColourId));
            g.drawRect (0, 0, width, height);
        }

        // 글자 칸: 비활성이면 V4 의 반투명(0.5) 대신 비활성 색. 활성은 V4 그대로
        void drawLabel (juce::Graphics& g, juce::Label& label) override
        {
            if (label.isEnabled() || label.isBeingEdited())
            {
                juce::LookAndFeel_V4::drawLabel (g, label);
                return;
            }

            g.fillAll (label.findColour (juce::Label::backgroundColourId));

            const juce::Font font (getLabelFont (label));
            g.setColour (style::disabledColour (label.findColour (juce::Label::textColourId)));
            g.setFont (font);

            const auto textArea = getLabelBorderSize (label).subtractedFrom (label.getLocalBounds());
            g.drawFittedText (label.getText(), textArea, label.getJustificationType(),
                              juce::jmax (1, (int) ((float) textArea.getHeight() / font.getHeight())),
                              label.getMinimumHorizontalScale());

            g.setColour (style::disabledColour (label.findColour (juce::Label::outlineColourId)));
            g.drawRect (label.getLocalBounds());
        }

        void initialiseFonts()
        {
            if (fontsInitialised)
                return;

            fontsInitialised = true;

            // 글꼴 해석은 화면을 만들기 전에 한 번만 한다. 그리기와 검색에서는 준비된 글꼴을 재사용한다.
            regularTypeface = juce::Typeface::createSystemTypefaceFor (NotoFontData::NotoSansRegular_ttf,
                                                                      NotoFontData::NotoSansRegular_ttfSize);
            boldTypeface = juce::Typeface::createSystemTypefaceFor (NotoFontData::NotoSansBold_ttf,
                                                                   NotoFontData::NotoSansBold_ttfSize);
            jassert (regularTypeface != nullptr && boldTypeface != nullptr);
        }

        juce::Typeface::Ptr getTypefaceForFont (const juce::Font& font) override
        {
            if (font.getTypefaceName() == juce::Font::getDefaultSansSerifFontName() && ! font.isItalic())
                if (auto typeface = font.isBold() ? boldTypeface : regularTypeface)
                    return typeface;

            return juce::LookAndFeel_V4::getTypefaceForFont (font);
        }

        // 창 제목 표시줄의 X 도 왼쪽 클릭만 (마우스 규칙). 모양은 LookAndFeel_V4 의 X 그대로 (V4 버튼 클래스는 JUCE 안에 숨어 있어 상속할 수 없다)
        struct WindowCloseButton final : public LeftClickOnly<juce::Button>
        {
            WindowCloseButton() : LeftClickOnly ("close") {}

            void paintButton (juce::Graphics& g, bool highlighted, bool down) override
            {
                const auto colour = style::windowCloseButton;
                auto background = style::windowCloseBackground;

                if (auto* lf = dynamic_cast<juce::LookAndFeel_V4*> (&getLookAndFeel()))
                    background = lf->getCurrentColourScheme().getUIColour (juce::LookAndFeel_V4::ColourScheme::widgetBackground);

                g.fillAll (background);
                g.setColour (! isEnabled() || down ? colour.withAlpha (style::dimAlpha) : colour);

                if (highlighted)
                {
                    g.fillAll();
                    g.setColour (background);
                }

                juce::Path cross;
                cross.addLineSegment ({ 0.0f, 0.0f, 1.0f, 1.0f }, 0.15f);
                cross.addLineSegment ({ 1.0f, 0.0f, 0.0f, 1.0f }, 0.15f);

                const auto area = juce::Justification (juce::Justification::centred)
                                      .appliedToRectangle (juce::Rectangle<int> (getHeight(), getHeight()), getLocalBounds())
                                      .toFloat().reduced ((float) getHeight() * 0.3f);
                g.fillPath (cross, cross.getTransformToScaleToFit (area, true));
            }
        };

        juce::Button* createDocumentWindowButton (int buttonType) override
        {
            if (buttonType == juce::DocumentWindow::closeButton)
                return new WindowCloseButton();

            return juce::LookAndFeel_V4::createDocumentWindowButton (buttonType);
        }

        // 토글이 켜진 TextButton (Copy / Swap, MUTE) = 켜짐 표시: buttonOnColourId 바탕 + textColourOnId 2 px 테두리.
        // 비활성 = 켜짐과 상관없이 꺼진 모양을 비활성 색으로 (켜짐 표시는 감춘다, Style.h 상태 세 단계)
        void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& background,
                                   bool highlighted, bool down) override
        {
            if (hoverHighlightDisabled (button))
                highlighted = down = false;

            if (! button.isEnabled())
            {
                const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f, 0.5f);
                g.setColour (style::disabledColour (button.findColour (juce::TextButton::buttonColourId)));
                g.fillRect (bounds);
                g.setColour (style::disabledColour (button.findColour (juce::ComboBox::outlineColourId)));
                style::strokeRect (g, bounds, 1.0f);
                return;
            }

            if (! button.getToggleState())
            {
                // V4 와 같은 색·테두리, 모서리만 각지게
                const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f, 0.5f);
                auto base = background.withMultipliedSaturation (button.hasKeyboardFocus (true) ? 1.3f : 0.9f);

                if (down || highlighted)
                    base = base.contrasting (down ? 0.2f : 0.05f);

                g.setColour (base);
                g.fillRect (bounds);
                g.setColour (button.findColour (juce::ComboBox::outlineColourId));
                style::strokeRect (g, bounds, 1.0f);
                return;
            }

            auto fill = background;
            if (down)
                fill = fill.brighter (0.2f);
            else if (highlighted)
                fill = fill.brighter (0.1f);

            style::drawIndicatorBox (g, button.getLocalBounds().toFloat(), fill, button.findColour (juce::TextButton::textColourOnId));
        }

        // V4 와 같은 모양, 모서리만 각지게. 비활성이면 비활성 색 (글자는 drawLabel)
        void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
        {
            const bool enabled = box.isEnabled();
            const juce::Rectangle<float> bounds (0.0f, 0.0f, (float) width, (float) height);
            g.setColour (style::enabledOr (enabled, box.findColour (juce::ComboBox::backgroundColourId)));
            g.fillRect (bounds);
            g.setColour (style::enabledOr (enabled, box.findColour (juce::ComboBox::outlineColourId)));
            style::strokeRect (g, bounds.reduced (0.5f), 1.0f);

            const juce::Rectangle<int> arrowZone (width - 30, 0, 20, height);
            juce::Path arrow;
            arrow.startNewSubPath ((float) arrowZone.getX() + 3.0f, (float) arrowZone.getCentreY() - 2.0f);
            arrow.lineTo ((float) arrowZone.getCentreX(), (float) arrowZone.getCentreY() + 3.0f);
            arrow.lineTo ((float) arrowZone.getRight() - 3.0f, (float) arrowZone.getCentreY() - 2.0f);
            g.setColour (style::enabledOr (enabled, box.findColour (juce::ComboBox::arrowColourId).withAlpha (0.9f)));
            g.strokePath (arrow, juce::PathStrokeType (2.0f));
        }

        void drawScrollbar (juce::Graphics& g, juce::ScrollBar& scrollbar, int x, int y, int width, int height,
                            bool isScrollbarVertical, int thumbStartPosition, int thumbSize, bool isMouseOver, bool) override
        {
            const auto thumb = isScrollbarVertical ? juce::Rectangle<int> (x, thumbStartPosition, width, thumbSize)
                                                   : juce::Rectangle<int> (thumbStartPosition, y, thumbSize, height);
            const auto colour = scrollbar.findColour (juce::ScrollBar::thumbColourId);
            g.setColour (isMouseOver ? colour.brighter (0.25f) : colour);
            g.fillRect (thumb.reduced (1));
        }

        // V4 는 둥글게 그리므로: 사각 바탕과 사각 테두리를 먼저 그리고 V4 를 그 위에 (V4 테두리는 투명, 바탕은 둥근 안쪽만 덮는다)
        void drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& textLayout) override
        {
            const auto bounds = alert.getLocalBounds().toFloat();
            g.setColour (alert.findColour (juce::AlertWindow::backgroundColourId));
            g.fillRect (bounds);
            g.setColour (getCurrentColourScheme().getUIColour (juce::LookAndFeel_V4::ColourScheme::UIColour::outline));
            style::strokeRect (g, bounds, 2.0f);
            juce::LookAndFeel_V4::drawAlertBox (g, alert, textArea, textLayout);
        }

        // 툴팁: 사각 바탕을 먼저 깔아 V4 의 둥근 바탕 모서리를 채운다 (V4 툴팁 테두리는 원래 투명)
        void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
        {
            g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
            g.fillRect (0, 0, width, height);
            juce::LookAndFeel_V4::drawTooltip (g, text, width, height);
        }

        // 팝업 메뉴 (콤보박스 목록)는 별도 창이 아니라 프로그램 화면 맨 위 컴포넌트의 자식으로 (AUv3 때 별도 창이 호스트 창 뒤로 숨어서 정함.
        // 모달은 2026-12-12 별도 창으로 되돌림)
        juce::Component* getParentComponentForMenuOptions (const juce::PopupMenu::Options& options) override
        {
            if (auto* parent = options.getParentComponent())
                return parent;

            if (auto* target = options.getTargetComponent())
                return screenRoot (*target);

            return nullptr;
        }

        // 글자 크기는 고정 (style::buttonTextSize, style::comboBoxTextSize). 버튼 높이로 계산하지 않는다
        juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (style::buttonTextSize)); }
        juce::Font getComboBoxFont (juce::ComboBox&) override       { return juce::Font (juce::FontOptions (style::comboBoxTextSize)); }
        juce::Font getPopupMenuFont() override                      { return juce::Font (juce::FontOptions (style::popupMenuTextSize)); }
        juce::Font getAlertWindowTitleFont() override               { return juce::Font (juce::FontOptions (style::alertTitleSize, juce::Font::bold)); }
        juce::Font getAlertWindowMessageFont() override             { return juce::Font (juce::FontOptions (style::alertMessageSize)); }

        // 창·모달 제목 표시줄: LookAndFeel_V4 와 같고, 제목 글자 크기만 고정 (제목 표시줄 높이로 계산하지 않는다)
        void drawDocumentWindowTitleBar (juce::DocumentWindow& window, juce::Graphics& g, int w, int h, int titleSpaceX, int titleSpaceW,
                                         const juce::Image* icon, bool drawTitleTextOnLeft) override
        {
            if (w * h == 0)
                return;

            g.setColour (getCurrentColourScheme().getUIColour (ColourScheme::widgetBackground));
            g.fillAll();

            const juce::Font font { juce::FontOptions (style::windowTitleSize) };
            g.setFont (font);

            auto textW = juce::GlyphArrangement::getStringWidthInt (font, window.getName());
            auto iconW = 0, iconH = 0;

            if (icon != nullptr)
            {
                iconH = (int) font.getHeight();
                iconW = icon->getWidth() * iconH / icon->getHeight() + 4;
            }

            textW = juce::jmin (titleSpaceW, textW + iconW);
            auto textX = drawTitleTextOnLeft ? titleSpaceX : juce::jmax (titleSpaceX, (w - textW) / 2);

            if (textX + textW > titleSpaceX + titleSpaceW)
                textX = titleSpaceX + titleSpaceW - textW;

            if (icon != nullptr)
            {
                g.setOpacity (window.isActiveWindow() ? 1.0f : 0.6f);
                g.drawImageWithin (*icon, textX, (h - iconH) / 2, iconW, iconH, juce::RectanglePlacement::centred, false);
                textX += iconW;
                textW -= iconW;
            }

            if (window.isColourSpecified (juce::DocumentWindow::textColourId) || isColourSpecified (juce::DocumentWindow::textColourId))
                g.setColour (window.findColour (juce::DocumentWindow::textColourId));
            else
                g.setColour (getCurrentColourScheme().getUIColour (ColourScheme::defaultText));

            g.drawText (window.getName(), textX, 0, textW, h, juce::Justification::centredLeft, true);
        }

        // TextButton 글자: 고정 크기로 가운데. \n 이 있으면 그 줄바꿈 그대로, 줄이 넘치면 말줄임 (글꼴을 줄이지 않는다)
        void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool) override
        {
            // 모드 스위치 원칙: 토글이 켜져 있으면 (그 모드에 들어가 있으면) 글자를 굵게. 비활성이면 켜짐 표시를 감춘다 (보통 글자, 비활성 색)
            const bool on = button.getToggleState() && button.isEnabled();
            const juce::Font font (juce::FontOptions (style::buttonTextSize, on ? juce::Font::bold : juce::Font::plain));

            g.setColour (style::enabledOr (button.isEnabled(),
                                           button.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)));
            g.setFont (font);

            const auto area = button.getLocalBounds().reduced (3, 2).toFloat();
            const auto lines = juce::StringArray::fromLines (button.getButtonText().trim());
            const float lineHeight = font.getHeight();
            auto y = area.getCentreY() - lineHeight * (float) lines.size() / 2.0f;

            for (const auto& line : lines)
            {
                g.drawText (line, juce::Rectangle<float> (area.getX(), y, area.getWidth(), lineHeight), juce::Justification::centred, true);
                y += lineHeight;
            }
        }

    private:
        juce::Typeface::Ptr regularTypeface, boldTypeface;
        bool fontsInitialised = false;
    };

    // 앱 모양 켜기 / 끄기 (Standalone = Main.cpp, 플러그인 = PluginWindow 가 같이 쓴다).
    // 글자를 가로로 찌그러뜨리지 않고 (자리가 모자라면 말줄임), 내장 Noto Sans 를 준비해 lookAndFeel 을 앱 기본 모양으로
    inline void applyAppLook (AppLookAndFeel& lookAndFeel)
    {
        juce::Font::setDefaultMinimumHorizontalScaleFactor (1.0f);
        lookAndFeel.initialiseFonts();
        juce::Typeface::clearTypefaceCache();
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    }

    inline void removeAppLook()
    {
        juce::Typeface::clearTypefaceCache();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }
}
