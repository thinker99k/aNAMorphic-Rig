#pragma once

#include "ui/parts/Style.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // 아래 줄 14칸 격자 (EditFootBar, LiveFootBar, ParamBar 의 리셋 폭이 같이 쓴다): 칸 사이 bottomBarGap (= 바깥 여백),
    // 칸 폭 = (area 폭 - 13 x 간격) / 14 (1024 창에서 약 66.7 px), 칸 높이 = area 높이. first 번 칸부터 count 칸을 덮는 사각형
    constexpr int bottomBarCells = 14, bottomBarGap = 6;

    //  first / count 는 칸 단위 (1.5 처럼 반 칸도 된다: Selector 의 왼쪽·오른쪽 열)
    inline juce::Rectangle<int> bottomBarCell (juce::Rectangle<int> area, float first, float count)
    {
        const float cell = (float) (area.getWidth() - (bottomBarCells - 1) * bottomBarGap) / (float) bottomBarCells;
        const auto edge = [&] (float i) { return area.getX() + juce::roundToInt (i * (cell + (float) bottomBarGap)); };
        const int left = edge (first);
        const int right = edge (first + count) - bottomBarGap;
        return { left, area.getY(), right - left, area.getHeight() };
    }

    // 정수 칸 (대부분의 자리)
    inline juce::Rectangle<int> bottomBarCell (juce::Rectangle<int> area, int first, int count = 1)
    {
        return bottomBarCell (area, (float) first, (float) count);
    }

    namespace style
    {
        // ParamBar 의 묶음 구분선 |: cell 번 칸과 다음 칸 사이 틈 가운데, 위아래 cellSeparatorInset 만큼 띄운다
        // (Live 프리셋 번호 | 이름 구분선과 같은 색·여백)
        constexpr float cellSeparatorInset = 14.0f;

        inline void drawCellSeparator (juce::Graphics& g, juce::Rectangle<int> area, int cell)
        {
            const int x = (bottomBarCell (area, cell).getRight() + bottomBarCell (area, cell + 1).getX()) / 2;
            g.setColour (paramBarSeparator);
            g.drawVerticalLine (x, (float) area.getY() + cellSeparatorInset, (float) area.getBottom() - cellSeparatorInset);
        }
    }
}
