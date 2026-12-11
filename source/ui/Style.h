#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // 사각 테두리 (모서리 둥글림 없음, 앱 전체 원칙): 선 가운데가 area 가장자리에 온다 (Graphics::drawRect 는 선이 안쪽에 그려진다)
    inline void strokeRect (juce::Graphics& g, juce::Rectangle<float> area, float thickness)
    {
        juce::Path outline;
        outline.addRectangle (area);
        g.strokePath (outline, juce::PathStrokeType (thickness));   // 기본 이음 = 각진 모서리
    }

    // 글자를 자르지도 찌그러뜨리지도 않고 글꼴 크기만 줄여 area 가운데에 그린다 (버튼 글자).
    // 한 줄과 "단어마다 한 줄" 중 글꼴을 더 크게 쓸 수 있는 쪽. 글자에 \n 이 있으면 그 줄바꿈 그대로.
    // font = 가장 큰 크기와 굵기 (줄 수만큼 area 높이에 들어가도록 먼저 줄인다). 색은 미리 g 에
    inline void drawShrunkText (juce::Graphics& g, const juce::String& rawText, juce::Rectangle<float> area, const juce::Font& font)
    {
        constexpr float minHeight = 6.0f;
        const auto text = rawText.trim();

        const auto bestFont = [&] (const juce::StringArray& lines)
        {
            auto f = font.withHeight (juce::jmin (font.getHeight(), area.getHeight() / (float) lines.size()));

            const auto fits = [&]
            {
                for (const auto& line : lines)
                    if (juce::GlyphArrangement::getStringWidth (f, line) > area.getWidth())
                        return false;
                return true;
            };

            while (f.getHeight() > minHeight && ! fits())
                f = f.withHeight (f.getHeight() - 0.5f);

            return f;
        };

        auto lines = juce::StringArray::fromLines (text);
        auto best = bestFont (lines);

        const auto words = juce::StringArray::fromTokens (text, " ", {});
        if (lines.size() == 1 && words.size() > 1)
        {
            if (const auto wordFont = bestFont (words); wordFont.getHeight() > best.getHeight())
            {
                lines = words;
                best = wordFont;
            }
        }

        g.setFont (best);
        const auto lineHeight = best.getHeight();
        auto y = area.getCentreY() - lineHeight * (float) lines.size() / 2.0f;

        for (const auto& line : lines)
        {
            g.drawText (line, juce::Rectangle<float> (area.getX(), y, area.getWidth(), lineHeight), juce::Justification::centred, false);
            y += lineHeight;
        }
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
    constexpr int highlightMs = 1000;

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

        g.setColour (juce::Colours::yellow.withAlpha (alpha));
        strokeRect (g, area.expanded (2.0f), 3.0f);
    }


    // 색·글꼴·칸 그리기. 색은 쓰임새 이름으로 (값이 같아도 쓰임새가 다르면 이름을 따로. CLAUDE.md 6절)
    namespace style
    {
        // LiveTopBar / LiveFootBar
        constexpr int liveBarInset = 6;                                    // 바깥 여백, 칸 사이 (EditFootBar 와 같은 값)
        inline const juce::Colour liveBarFill            { 0xff323c44 };
        inline const juce::Colour liveBarBorder          { 0xff4c5860 };

        // 칸 모양 버튼 (Live ◀ ▶, 꺼진 Tuner 버튼)
        inline const juce::Colour buttonBoxFill          { 0xff2a343b };
        inline const juce::Colour buttonBoxBorder        { 0xff8a949b };
        inline const juce::Colour stepButtonBorderOff    { 0xff4c5860 };   // 갈 곳이 없는 Live ◀ ▶
        inline const juce::Colour stepArrow              { 0xfff2f4f5 };
        inline const juce::Colour stepArrowOff           { 0xffaeb7bd };

        // 표시 칸 (프리셋 이름, MiniTuner)
        inline const juce::Colour displayBoxFill         { 0xff1c2328 };
        inline const juce::Colour displayBoxBorder       { 0xff4c5860 };
        inline const juce::Colour presetTitleText        { 0xfff2f4f5 };

        // Live 버튼 (LiveFootBar, 켜짐)
        inline const juce::Colour liveButtonOn           { 0xff35c435 };
        inline const juce::Colour liveButtonOnFill       { 0xff1c3b22 };

        // Tuner 버튼 (FootBar)
        inline const juce::Colour tunerButtonOn          { 0xffffa500 };
        inline const juce::Colour tunerButtonOnFill      { 0xff3b2c12 };
        inline const juce::Colour tunerButtonOffText     { 0xffaeb7bd };

        // Scene / Stomp 스위치 (FootBar)
        inline const juce::Colour sceneModeOn            { 0xffd9534f };
        inline const juce::Colour sceneModeOnFill        { 0xff3b1c1c };
        inline const juce::Colour stompModeOn            { 0xff4a90d9 };
        inline const juce::Colour stompModeOnFill        { 0xff1c2a3b };
        inline const juce::Colour modeSwitchOffText      { 0x80aeb7bd };   // 지금 모드가 아닌 쪽 글자 (반투명)

        // MUTE (BottomBar, 켜짐)
        inline const juce::Colour muteOn                 { 0xffffa500 };
        inline const juce::Colour muteOnFill             { 0xff3b2c12 };

        // Map: Stomp 에 묶인 블록 테두리 (Edit Stomp 모드)
        inline const juce::Colour stompBoundBorder       { 0xff4a90d9 };

        // 튜너 상태 (튜너 모달 게이지, MiniTuner)
        inline const juce::Colour tunerNoSignal          { 0xff808080 };
        inline const juce::Colour tunerInTune            { 0xff32cd32 };
        inline const juce::Colour tunerOffPitch          { 0xffffa500 };

        inline juce::Font boldFont (float size) { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }

        // 바 버튼 글자 크기 (JUCE 버튼 글꼴 = min (16, 높이 x 0.6))
        inline float buttonFontSize (float height) { return juce::jmin (16.0f, height * 0.6f); }

        // 칸 모양 버튼 바탕 (사각 + 1 px 테두리)
        inline void drawButtonBox (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour outline)
        {
            g.setColour (buttonBoxFill);
            g.fillRect (area);
            g.setColour (outline);
            strokeRect (g, area.reduced (0.5f), 1.0f);
        }

        // 표시 칸 (프리셋 이름, MiniTuner): 어두운 바탕 + 1 px 테두리
        inline void drawDisplayBox (juce::Graphics& g, juce::Rectangle<float> area)
        {
            g.setColour (displayBoxFill);
            g.fillRect (area);
            g.setColour (displayBoxBorder);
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
    }
}
