#include "LiveTopBar.h"

#include "ui/LiveStyle.h"

namespace ar
{
    namespace
    {
        constexpr int stepCells = 2;       // 14칸 격자: 이전 2, 이름 10, 다음 2
        constexpr int iconSize = 34;
        constexpr int triangleInset = 4;   // 아이콘 칸 안에서 삼각형이 줄어드는 만큼
        constexpr float titleFontSize = 40.0f;   // PadGrid 의 씬 번호와 같은 글꼴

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
            live::drawButtonBox (g, area, enabled ? live::stepBorder : live::border);
            g.setColour (enabled ? live::textLight : live::textMuted);
            drawTriangle (g, juce::Rectangle<float> ((float) iconSize, (float) iconSize).withCentre (area.getCentre()), isPrev);
        }
    }

    LiveTopBar::LiveTopBar (Model& m) : model (m)
    {
        model.addChangeListener (this);
    }

    LiveTopBar::~LiveTopBar()
    {
        model.removeChangeListener (this);
    }

    void LiveTopBar::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        repaint();   // 프리셋 이름
    }

    void LiveTopBar::resized()
    {
        const auto area = getLocalBounds().reduced (live::gap);
        previousPresetBounds = bottomBarCell (area, 0, stepCells);
        nameBounds = bottomBarCell (area, stepCells, bottomBarCells - 2 * stepCells);
        nextPresetBounds = bottomBarCell (area, bottomBarCells - stepCells, stepCells);
    }

    void LiveTopBar::paint (juce::Graphics& g)
    {
        g.fillAll (live::barFill);
        g.setColour (live::border);
        g.drawRect (getLocalBounds(), 1);

        drawStepButton (g, previousPresetBounds, true, hasPrev());
        drawStepButton (g, nextPresetBounds, false, hasNext());

        // Live 는 늘 저장된 상태로만 들어오므로 * 가 없다
        live::drawPresetTitle (g, nameBounds, model.getPresetName(), false, titleFontSize);
    }

    void LiveTopBar::mouseDown (const juce::MouseEvent& e)
    {
        if (! isLeftClick (e) || onPresetStep == nullptr)
            return;

        const auto pos = e.getPosition();

        if (previousPresetBounds.contains (pos) && hasPrev())
            onPresetStep (-1);
        else if (nextPresetBounds.contains (pos) && hasNext())
            onPresetStep (1);
    }
}
