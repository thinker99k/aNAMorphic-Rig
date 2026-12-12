#include "MiniTuner.h"

#include "ui/parts/Style.h"

#include <cmath>

namespace ar
{
    namespace
    {
        constexpr int numBars = 5;                                          // 한쪽 | 개수 (10 cents 씩, ±50 = 이웃 음까지의 절반 전부)
        constexpr double barCents[numBars - 1] { 10.0, 20.0, 30.0, 40.0 };  // 안쪽 | 들이 맡는 오차의 끝 (마지막 | 는 그 너머 ~ 50)

        // 가로 폭 합 = noteWidth + 2 x (barSpacing x numBars + arrowGap + arrowSize) = 170 (칸 3개 약 212 안, 양옆 약 21)
        constexpr float noteWidth = 32.0f;      // 음 이름 칸
        constexpr float barSpacing = 10.0f;     // | 사이 (음 이름 칸 끝에서 첫 | 까지도 같은 값)
        constexpr float barWidth = 3.0f, barHeight = 22.0f;
        constexpr float arrowGap = 7.0f;        // 바깥 | 와 화살표 사이
        constexpr float arrowSize = 12.0f;
        constexpr float rowOverlap = 6.0f;      // 윗줄·아랫줄 글자 칸이 겹치는 만큼 (두 줄 간격을 좁힌다)

        const juce::Colour unlit = style::miniTunerUnlit;   // 꺼진 | 와 화살표

        // 어긋난 정도에 맞는 | (0 = 음 이름 바로 옆)
        int barIndex (double absCents)
        {
            for (int i = 0; i < numBars - 1; ++i)
                if (absCents <= barCents[i])
                    return i;

            return numBars - 1;
        }
    }

    MiniTuner::MiniTuner()
    {
        setInterceptsMouseClicks (false, false);
    }

    void MiniTuner::setState (const TunerState& newState)
    {
        state = newState;
        repaint();
    }

    void MiniTuner::paint (juce::Graphics& g)
    {
        // 어두운 표시 칸. 튜너가 꺼져 있으면 비활성: 칸·| ·화살표·글자 모두 비활성 색 (Style.h 상태 세 단계)
        const bool enabled = isEnabled();
        const auto colourOf = [enabled] (juce::Colour c) { return style::enabledOr (enabled, c); };
        style::drawDisplayBox (g, getLocalBounds().toFloat(), enabled);

        // 윗줄(음 이름·|) 높이 = 음 이름 글자, 아랫줄(cents) 높이 = cents 글자, 두 줄은 rowOverlap 만큼 겹친다.
        // 두 줄을 칸 세로 가운데에 (남는 높이는 위아래 같게)
        auto area = getLocalBounds().toFloat().withSizeKeepingCentre ((float) getWidth(),
                                                                      style::miniTunerNoteSize + style::miniTunerCentsSize - rowOverlap);
        const auto top = area.removeFromTop (style::miniTunerNoteSize);
        const auto bottom = area.withTop (top.getBottom() - rowOverlap);
        const float cx = top.getCentreX(), cy = top.getCentreY();

        const double absCents = std::abs (state.cents);
        const bool inTune = state.hasSignal && absCents <= TunerAnalyzer::inTuneCents;
        const bool off = state.hasSignal && ! inTune;
        const bool flat = state.cents < 0.0;
        const int litBar = off ? barIndex (absCents) : -1;
        const auto noteColour = ! state.hasSignal ? style::tunerNoSignal : (inTune ? style::tunerInTune : style::tunerOffPitch);

        // | : 음 이름 칸 양옆으로 barSpacing 마다. 낮으면 왼쪽, 높으면 오른쪽 하나만 칠한다
        for (int side = -1; side <= 1; side += 2)
        {
            const bool litSide = off && (side < 0) == flat;

            for (int i = 0; i < numBars; ++i)
            {
                const float x = cx + (float) side * (noteWidth * 0.5f + barSpacing * (float) (i + 1));
                g.setColour (colourOf (litSide && i == litBar ? style::tunerOffPitch : unlit));
                g.fillRect (juce::Rectangle<float> (barWidth, barHeight).withCentre ({ x, cy }));
            }

            // 화살표: 왼쪽 ▶ (올려라), 오른쪽 ◀ (내려라). 어긋난 쪽만 켠다
            const float tipDistance = noteWidth * 0.5f + barSpacing * (float) numBars + arrowGap;
            const float tipX = cx + (float) side * tipDistance;
            const float baseX = tipX + (float) side * arrowSize;
            juce::Path arrow;
            arrow.addTriangle (baseX, cy - arrowSize * 0.5f, baseX, cy + arrowSize * 0.5f, tipX, cy);
            g.setColour (colourOf (litSide ? style::tunerOffPitch : unlit));
            g.fillPath (arrow);
        }

        g.setColour (colourOf (noteColour));
        g.setFont (juce::FontOptions (style::miniTunerNoteSize, juce::Font::bold));
        g.drawText (state.hasSignal ? juce::String (state.note) : juce::String ("-"),
                    juce::Rectangle<float> (noteWidth, top.getHeight()).withCentre ({ cx, cy }), juce::Justification::centred, false);

        // 오차 cents 숫자만 (+3 / 0 / -3, 신호 없으면 -)
        const int cents = juce::roundToInt (state.cents);
        g.setColour (colourOf (state.hasSignal ? style::miniTunerText : style::tunerNoSignal));
        g.setFont (juce::FontOptions (style::miniTunerCentsSize));
        g.drawText (state.hasSignal ? (cents >= 0 ? "+" : "") + juce::String (cents) : juce::String ("-"),
                    bottom, juce::Justification::centred, false);
    }
}
