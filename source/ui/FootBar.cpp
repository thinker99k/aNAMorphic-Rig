#include "FootBar.h"

#include "ui/Style.h"

#include <cmath>

namespace ar
{
    namespace
    {
        constexpr float iconUnit = 14.0f;      // drawIcon 의 기준 크기 (여백·반지름 비율)
        constexpr float iconSize = 24.0f, iconThickness = 2.0f;
        constexpr float textGap = 4.0f;        // 아이콘과 "Tuner" 사이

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
        const auto colour = active ? style::tunerButtonOn : style::tunerButtonOffText;

        if (active)
            style::drawIndicatorBox (g, area, style::tunerButtonOnFill, style::tunerButtonOn);
        else
            style::drawButtonBox (g, area, style::buttonBoxBorder);

        // 아이콘 + 글자를 한 덩어리로 세로 가운데에. 켜져 있으면(모드 중) 굵게
        const juce::Font font (juce::FontOptions (style::buttonFontSize (area.getHeight()), active ? juce::Font::bold : juce::Font::plain));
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

    namespace
    {
        constexpr float dividerInset = 8.0f;   // 가운데 구분선 양 끝과 버튼 가장자리 사이
        constexpr float dividerAlpha = 0.5f;
        constexpr float textNudge = 1.0f;      // 두 글자를 구분선 쪽으로 (Scene 아래로, Stomp 위로)
    }

    SceneStompSwitch::SceneStompSwitch (Model& m)
        : LeftClickOnly ("Scene / Stomp"), model (m)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        onClick = [this]
        {
            model.setPlayMode (model.isStompMode() ? Model::PlayMode::scene : Model::PlayMode::stomp);
        };
        model.addChangeListener (this);
    }

    SceneStompSwitch::~SceneStompSwitch()
    {
        model.removeChangeListener (this);
    }

    void SceneStompSwitch::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        repaint();   // 모드가 바뀌면 (EditFootBar·LiveFootBar 어느 쪽에서 바꿔도)
    }

    // 마우스를 올려도 강조하지 않는다 (Live 에서 쓰는 버튼)
    void SceneStompSwitch::paintButton (juce::Graphics& g, bool, bool)
    {
        const auto area = getLocalBounds().toFloat();
        const bool scene = ! model.isStompMode();

        style::drawIndicatorBox (g, area, scene ? style::sceneModeOnFill : style::stompModeOnFill, scene ? style::sceneModeOn : style::stompModeOn);

        const auto offColour = style::modeSwitchOffText;
        const float fontSize = style::buttonFontSize (area.getHeight());   // 같은 줄 버튼 글자와 같은 크기 (16)

        const auto drawMode = [&] (const char* name, juce::Rectangle<float> half, bool current, juce::Colour colour)
        {
            g.setColour (current ? colour : offColour);
            g.setFont (juce::FontOptions (fontSize, current ? juce::Font::bold : juce::Font::plain));
            g.drawText (name, half, juce::Justification::centred, false);
        };

        auto top = area;
        const auto bottom = top.removeFromBottom (area.getHeight() * 0.5f);
        drawMode ("Scene", top.translated (0.0f, textNudge), scene, style::sceneModeOn);
        drawMode ("Stomp", bottom.translated (0.0f, -textNudge), ! scene, style::stompModeOn);

        // 가운데 구분선: 지금 모드 색을 흐리게, 양옆은 테두리에서 띄운다
        g.setColour ((scene ? style::sceneModeOn : style::stompModeOn).withAlpha (dividerAlpha));
        g.drawHorizontalLine (juce::roundToInt (area.getCentreY()), area.getX() + dividerInset, area.getRight() - dividerInset);
    }

    FootBar::FootBar (Model& m) : model (m), modeSwitch (m)
    {
        addAndMakeVisible (tunerButton);
        addAndMakeVisible (modeSwitch);
    }

    void FootBar::layoutCommon (juce::Rectangle<int> area)
    {
        tunerButton.setBounds (bottomBarCell (area, tunerCell));
        modeSwitch.setBounds (bottomBarCell (area, modeCell));
        liveBounds = bottomBarCell (area, liveCell);
    }
}
