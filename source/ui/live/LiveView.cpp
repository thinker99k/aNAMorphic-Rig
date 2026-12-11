#include "LiveView.h"

namespace rig
{
    LiveView::LiveView (RigModel& m, AudioEngine& e)
        : topBar (m),
          scenePads (m),
          footBar (m, e)
    {
        footBar.onLiveOff = [this] { if (onLiveOff) onLiveOff(); };
        topBar.onPresetStep = [this] (int delta) { if (onPresetStep) onPresetStep (delta); };

        addAndMakeVisible (topBar);
        addAndMakeVisible (scenePads);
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
        scenePads.setBounds (area);
    }
}
