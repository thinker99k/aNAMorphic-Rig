#include "PluginWindow.h"

namespace ar
{
    PluginWindow::Look::Look()
    {
        applyAppLook (lookAndFeel);   // Standalone 은 Main.cpp
    }

    PluginWindow::Look::~Look()
    {
        removeAppLook();
    }

    PluginWindow::PluginWindow (Processor& owner)
        : AudioProcessorEditor (owner),
          main (nullptr, owner)
    {
        addAndMakeVisible (main);
        setResizable (false, false);
        setSize (MainView::minWidth, MainView::minHeight);
    }

    void PluginWindow::resized()
    {
        main.setBounds (getLocalBounds());
    }
}
