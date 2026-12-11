#include "PluginEditor.h"

namespace rig
{
    PluginEditor::Look::Look()
    {
        // Main.cpp 의 Application::initialise 와 같다
        juce::Font::setDefaultMinimumHorizontalScaleFactor (1.0f);
        lookAndFeel.initialiseFonts();
        juce::Typeface::clearTypefaceCache();
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    }

    PluginEditor::Look::~Look()
    {
        juce::Typeface::clearTypefaceCache();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    PluginEditor::PluginEditor (RigProcessor& owner)
        : AudioProcessorEditor (owner),
          main (nullptr, owner)
    {
        addAndMakeVisible (main);
        setResizable (false, false);
        setSize (MainComponent::minWidth, MainComponent::minHeight);
    }

    void PluginEditor::resized()
    {
        main.setBounds (getLocalBounds());
    }
}
