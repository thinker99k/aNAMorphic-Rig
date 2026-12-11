#include "TopBar.h"

#include "ui/LiveStyle.h"

namespace ar
{
    TopBar::TopBar (Model& m) : model (m)
    {
        model.addChangeListener (this);
    }

    TopBar::~TopBar()
    {
        model.removeChangeListener (this);
    }

    void TopBar::drawPresetTitle (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& name, bool modified, float fontSize)
    {
        live::drawDisplayBox (g, bounds.toFloat());

        const int inset = juce::roundToInt (fontSize * 0.375f);   // 글자 좌우 여백 (40 pt 에서 15 px)

        g.setColour (live::textLight);
        g.setFont (live::boldFont (fontSize));
        g.drawText (modified ? name + " *" : name, bounds.reduced (inset, 0), juce::Justification::centred, true);
    }
}
