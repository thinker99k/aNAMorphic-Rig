#include "LiveTopBar.h"

#include "ui/parts/Style.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Grid.h"

namespace ar
{
    namespace
    {
        constexpr int stepCells = 2;       // 14칸 격자: 이전 2, 이름 10, 다음 2
        constexpr int iconSize = 34;
        constexpr int triangleInset = 4;   // 아이콘 칸 안에서 삼각형이 줄어드는 만큼

    }

    namespace style
    {
        namespace
        {
            // iconSize x iconSize 안에 채워진 삼각형 (◀ / ▶)
            void drawTriangle (juce::Graphics& g, juce::Rectangle<float> box, bool pointsLeft)
            {
                const auto inner = box.reduced ((float) triangleInset);
                juce::Path p;

                if (pointsLeft)
                    p.addTriangle (inner.getRight(), inner.getY(), inner.getRight(), inner.getBottom(), inner.getX(), inner.getCentreY());
                else
                    p.addTriangle (inner.getX(), inner.getY(), inner.getX(), inner.getBottom(), inner.getRight(), inner.getCentreY());

                g.fillPath (p);
            }

            // 이전 / 다음 버튼: 화살표만 가운데에. 이웃이 없으면 흐리게
            void drawStepButton (juce::Graphics& g, juce::Rectangle<int> bounds, bool isPrev, bool enabled)
            {
                const auto area = bounds.toFloat();
                style::drawButtonBox (g, area, enabled ? style::buttonBoxBorder : style::stepButtonBorderOff);
                g.setColour (enabled ? style::stepArrow : style::stepArrowOff);
                style::drawTriangle (g, juce::Rectangle<float> ((float) iconSize, (float) iconSize).withCentre (area.getCentre()), isPrev);
            }
        }
    }

    LiveTopBar::LiveTopBar (Model& m) : TopBar (m) {}

    void LiveTopBar::resized()
    {
        const auto area = getLocalBounds().reduced (style::liveBarInset);
        previousPresetBounds = bottomBarCell (area, 0, stepCells);
        nameBounds = bottomBarCell (area, stepCells, bottomBarCells - 2 * stepCells);
        nextPresetBounds = bottomBarCell (area, bottomBarCells - stepCells, stepCells);
    }

    void LiveTopBar::paint (juce::Graphics& g)
    {
        g.fillAll (style::liveBarFill);
        g.setColour (style::liveBarBorder);
        g.drawRect (getLocalBounds(), 1);

        style::drawStepButton (g, previousPresetBounds, true, hasPreviousPreset());
        style::drawStepButton (g, nextPresetBounds, false, hasNextPreset());

        // Live 는 늘 저장된 상태로만 들어오므로 * 가 없다
        style::drawPresetTitle (g, nameBounds, model.getPresetName(), false, style::livePresetTitleSize);
    }

    void LiveTopBar::mouseDown (const juce::MouseEvent& e)
    {
        if (! isLeftClick (e) || onPresetStep == nullptr)
            return;

        const auto pos = e.getPosition();

        if (previousPresetBounds.contains (pos) && hasPreviousPreset())
            onPresetStep (-1);
        else if (nextPresetBounds.contains (pos) && hasNextPreset())
            onPresetStep (1);
    }
}
