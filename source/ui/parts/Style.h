#pragma once

#include "ui/parts/Colors.h"
#include "ui/parts/FontSizes.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>

namespace ar::style
{
    // 스타일 (색·글꼴·그리기) 은 모두 style:: 안에 둔다. 색은 쓰임새 이름으로 (값이 같아도 쓰임새가 다르면 이름을 따로. CLAUDE.md 6절)

    // 사각 테두리 (모서리 둥글림 없음, 앱 전체 원칙): 선 가운데가 area 가장자리에 온다 (Graphics::drawRect 는 선이 안쪽에 그려진다)
    inline void strokeRect (juce::Graphics& g, juce::Rectangle<float> area, float thickness)
    {
        juce::Path outline;
        outline.addRectangle (area);
        g.strokePath (outline, juce::PathStrokeType (thickness));   // 기본 이음 = 각진 모서리
    }

    // 고정 글꼴로 area 가운데에 여러 줄 (씬·Stomp 칸 이름): 한 줄에 들어가는 만큼 단어를 채우고 다음 줄로 (한 단어가 한 줄보다 길면
    // 글자 단위로 끊는다). 줄이 area 높이를 넘치면 마지막 줄 끝을 말줄임. 글꼴 크기는 줄이지 않는다. 색은 미리 g 에
    inline void drawWrappedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, const juce::Font& font)
    {
        const auto widthOf = [&font] (const juce::String& s) { return juce::GlyphArrangement::getStringWidth (font, s); };
        const float maxWidth = area.getWidth();
        juce::StringArray lines;
        juce::String line;

        for (auto word : juce::StringArray::fromTokens (text.trim(), " ", {}))
        {
            if (word.isEmpty())
                continue;

            if (line.isNotEmpty() && widthOf (line + " " + word) <= maxWidth)
            {
                line << " " << word;
                continue;
            }

            if (line.isNotEmpty())
                lines.add (std::exchange (line, {}));

            // 한 줄보다 긴 단어: 들어가는 만큼씩 끊는다 (적어도 한 글자)
            while (widthOf (word) > maxWidth && word.length() > 1)
            {
                int n = 1;
                while (n < word.length() && widthOf (word.substring (0, n + 1)) <= maxWidth)
                    ++n;

                lines.add (word.substring (0, n));
                word = word.substring (n);
            }

            line = word;
        }

        if (line.isNotEmpty())
            lines.add (line);

        const float lineHeight = font.getHeight();
        const int maxLines = juce::jmax (1, (int) (area.getHeight() / lineHeight));

        if (lines.size() > maxLines)
        {
            lines.removeRange (maxLines, lines.size());
            auto last = lines[maxLines - 1].trimEnd();
            const juce::String ellipsis (juce::CharPointer_UTF8 ("\xe2\x80\xa6"));

            while (last.isNotEmpty() && widthOf (last + ellipsis) > maxWidth)
                last = last.dropLastCharacters (1).trimEnd();

            lines.set (maxLines - 1, last + ellipsis);
        }

        g.setFont (font);
        auto y = area.getCentreY() - lineHeight * (float) lines.size() / 2.0f;

        for (const auto& l : lines)
        {
            g.drawText (l, juce::Rectangle<float> (area.getX(), y, area.getWidth(), lineHeight), juce::Justification::centred, false);
            y += lineHeight;
        }
    }

    // Undo / Redo 로 되돌아간 것 강조 (Model::getHighlight): 노란 테두리가 켜졌다가 highlightMs 동안 사라진다
    constexpr int highlightMs = 800;

    inline float highlightAlpha (juce::uint32 start)
    {
        if (start == 0)
            return 0.0f;

        const auto elapsed = juce::Time::getMillisecondCounter() - start;
        return elapsed >= (juce::uint32) highlightMs ? 0.0f : 1.0f - (float) elapsed / (float) highlightMs;
    }

    inline void drawHighlight (juce::Graphics& g, juce::Rectangle<float> area, float alpha)
    {
        if (alpha <= 0.0f)
            return;

        g.setColour (undoHighlight.withAlpha (alpha));
        strokeRect (g, area.expanded (2.0f), 3.0f);
    }


    // LiveTopBar / LiveFootBar 바깥 여백, 칸 사이 (EditFootBar 와 같은 값)
    constexpr int liveBarInset = 6;

    inline juce::Font boldFont (float size) { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }


    // 상태 세 단계 (CLAUDE.md 6절): 켜짐 = 그대로 / 꺼짐 = 다시 켤 수 있음 / 비활성 = 지금 쓸 수 없음.
    //  꺼짐: 켜졌을 때 고유 색이 있는 것(Map 블록, Stomp 칸·패드)만 채도를 조금 남기고 어둡게 (다시 켤 수 있다는 것이 보이게)
    //  비활성: 채도 0 + 꺼짐보다 더 어둡게. 반투명으로 흐리게 하지 않는다 (원래 색이 비치고 바탕에 따라 달라 보여서).
    //          바탕·테두리·글자·아이콘·눈금 모두 이 색으로, 켜짐 표시(주황·굵게)는 감춘다 (상태는 그대로, 다시 활성이면 돌아온다)
    constexpr float offSaturation = 0.2f, offDarken = 0.5f;
    constexpr float disabledDarken = 0.8f;

    inline juce::Colour offColour (juce::Colour c)      { return c.withSaturation (offSaturation).darker (offDarken); }
    inline juce::Colour disabledColour (juce::Colour c) { return c.withSaturation (0.0f).darker (disabledDarken); }
    inline juce::Colour enabledOr (bool enabled, juce::Colour c) { return enabled ? c : disabledColour (c); }

    // 칸 모양 버튼 바탕 (사각 + 1 px 테두리). 비활성이면 비활성 색
    inline void drawButtonBox (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour outline, bool enabled = true)
    {
        g.setColour (enabledOr (enabled, buttonBoxFill));
        g.fillRect (area);
        g.setColour (enabledOr (enabled, outline));
        strokeRect (g, area.reduced (0.5f), 1.0f);
    }

    // 표시 칸 (프리셋 이름, MiniTuner): 어두운 바탕 + 1 px 테두리. 비활성이면 비활성 색
    inline void drawDisplayBox (juce::Graphics& g, juce::Rectangle<float> area, bool enabled = true)
    {
        g.setColour (enabledOr (enabled, displayBoxFill));
        g.fillRect (area);
        g.setColour (enabledOr (enabled, displayBoxBorder));
        strokeRect (g, area.reduced (0.5f), 1.0f);
    }

    // 켜짐 표시 (모드·상태가 켜진 버튼): 어두운 색 바탕 + 2 px 색 테두리
    inline void drawIndicatorBox (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour fill, juce::Colour outline)
    {
        g.setColour (fill);
        g.fillRect (area);
        g.setColour (outline);
        strokeRect (g, area.reduced (1.0f), 2.0f);
    }

    // TextButton 을 켜짐 표시로: 토글 상태가 켜지면 AppLookAndFeel 이 이 색으로 그린다
    inline void setIndicatorColours (juce::TextButton& b, juce::Colour fill, juce::Colour accent)
    {
        b.setColour (juce::TextButton::buttonOnColourId, fill);
        b.setColour (juce::TextButton::textColourOnId, accent);
    }

    // 프리셋 이름 칸 (EditTopBar, LiveTopBar): 표시 칸 가운데에 이름, 굵게. 저장 안 한 편집이 있으면 이름 뒤에 *. 넘치면 "..."
    inline void drawPresetTitle (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& name, bool modified, float fontSize)
    {
        drawDisplayBox (g, bounds.toFloat());

        const int inset = juce::roundToInt (fontSize * 0.375f);   // 글자 좌우 여백 (40 pt 에서 15 px)

        g.setColour (presetTitleText);
        g.setFont (boldFont (fontSize));
        g.drawText (modified ? name + " *" : name, bounds.reduced (inset, 0), juce::Justification::centred, true);
    }

    // Tuner 아이콘: 정사각형 icon 안에 반원 호 + 오른쪽으로 기운 바늘
    inline void drawTunerIcon (juce::Graphics& g, juce::Rectangle<float> icon, juce::Colour colour, float thickness)
    {
        // 아래 가운데를 중심으로 한 반원 호 + 오른쪽으로 기운 바늘 (14 x 14 에서 호 아래 여백 2, 반지름 = 절반 - 1)
        constexpr float iconUnit = 14.0f;   // 기준 크기 (여백·반지름 비율)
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
