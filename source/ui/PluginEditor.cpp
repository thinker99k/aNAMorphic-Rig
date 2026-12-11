#include "PluginEditor.h"

namespace ar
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

    PluginEditor::PluginEditor (Processor& owner)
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
