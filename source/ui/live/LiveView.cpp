#include "LiveView.h"

namespace ar
{
    LiveView::LiveView (Model& m, AudioEngine& e)
        : topBar (m),
          padGrid (m),
          footBar (m, e)
    {
        footBar.onLiveOff = [this] { if (onLiveOff) onLiveOff(); };
        topBar.onPresetStep = [this] (int delta) { if (onPresetStep) onPresetStep (delta); };

        addAndMakeVisible (topBar);
        addAndMakeVisible (padGrid);
        addAndMakeVisible (footBar);
    }

    void LiveView::setBarHeight (int height)
    {
        barHeight = height;
        resized();
    }

    void LiveView::enter()
    {
        footBar.setTunerOn (false);
    }

    void LiveView::leave()
    {
        footBar.setTunerOn (false);
    }

    void LiveView::resized()
    {
        auto area = getLocalBounds();
        topBar.setBounds (area.removeFromTop (barHeight));
        footBar.setBounds (area.removeFromBottom (barHeight));
        padGrid.setBounds (area);
    }
}
