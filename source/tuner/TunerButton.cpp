#include "TunerButton.h"

#include "ui/LiveStyle.h"

#include <cmath>

namespace ar
{
    namespace
    {
        constexpr float iconUnit = 14.0f;      // drawIcon 의 기준 크기 (여백·반지름 비율)
        constexpr float iconSize = 24.0f, iconThickness = 2.0f;
        constexpr float textGap = 4.0f;        // 아이콘과 "Tuner" 사이

        const juce::Colour onColour { 0xffffa500 };   // 켜짐 테두리·글자
    }

    TunerButton::TunerButton() : LeftClickOnly ("Tuner")
    {
        setWantsKeyboardFocus (false);
        setTooltip ("Tuner");
    }

    void TunerButton::setActive (bool shouldBeActive)
    {
        if (active == shouldBeActive)
            return;

        active = shouldBeActive;
        repaint();
    }

    void TunerButton::paintButton (juce::Graphics& g, bool, bool)
    {
        // 켜짐 = Live 버튼처럼 바탕 + 2 px 테두리 (주황), 꺼짐 = 보통 버튼
        const auto area = getLocalBounds().toFloat();
        const auto colour = active ? onColour : live::textMuted;

        if (active)
            live::drawIndicatorBox (g, area, live::tunerFill, onColour);
        else
            live::drawButtonBox (g, area, live::stepBorder);

        // 아이콘 + 글자를 한 덩어리로 세로 가운데에. 켜져 있으면(모드 중) 굵게
        const juce::Font font (juce::FontOptions (live::buttonFontSize (area.getHeight()), active ? juce::Font::bold : juce::Font::plain));
        const float blockHeight = iconSize + textGap + font.getHeight();
        const auto icon = juce::Rectangle<float> (iconSize, iconSize)
                              .withCentre ({ area.getCentreX(), area.getCentreY() - blockHeight * 0.5f + iconSize * 0.5f });
        drawIcon (g, icon, colour, iconThickness);

        g.setColour (colour);
        g.setFont (font);
        g.drawText (getButtonText(), area.withY (icon.getBottom() + textGap).withHeight (font.getHeight()),
                    juce::Justification::centredTop, false);
    }

    void TunerButton::drawIcon (juce::Graphics& g, juce::Rectangle<float> icon, juce::Colour colour, float thickness)
    {
        // 아래 가운데를 중심으로 한 반원 호 + 오른쪽으로 기운 바늘 (14 x 14 에서 호 아래 여백 2, 반지름 = 절반 - 1)
        const float scale = icon.getWidth() / iconUnit;
        const auto centre = juce::Point<float> (icon.getCentreX(), icon.getBottom() - 2.0f * scale);
        const float radius = icon.getWidth() * 0.5f - scale;

        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, -juce::MathConstants<float>::halfPi,
                           juce::MathConstants<float>::halfPi, true);
        g.setColour (colour);
        g.strokePath (arc, juce::PathStrokeType (thickness));

        const float needleAngle = juce::degreesToRadians (25.0f);
        g.drawLine (juce::Line<float> (centre, centre.translated (radius * std::sin (needleAngle), -radius * std::cos (needleAngle))), thickness);
    }
}
