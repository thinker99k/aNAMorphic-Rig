#include "LiveView.h"

namespace rig
{
    LiveView::LiveView (RigModel& m, AudioEngine& e)
        : presetBar (m),
          scenePads (m),
          statusBar (m, e)
    {
        statusBar.onLiveOff = [this] { if (onLiveOff) onLiveOff(); };
        presetBar.onPresetStep = [this] (int delta) { if (onPresetStep) onPresetStep (delta); };

        addAndMakeVisible (presetBar);
        addAndMakeVisible (scenePads);
        addAndMakeVisible (statusBar);
    }

    void LiveView::setBarHeight (int height)
    {
        barHeight = height;
        resized();
    }

    void LiveView::enter()
    {
        statusBar.setTunerOn (false);
    }

    void LiveView::leave()
    {
        statusBar.setTunerOn (false);
    }

    void LiveView::resized()
    {
        auto area = getLocalBounds();
        presetBar.setBounds (area.removeFromTop (barHeight));
        statusBar.setBounds (area.removeFromBottom (barHeight));
        scenePads.setBounds (area);
    }
}
