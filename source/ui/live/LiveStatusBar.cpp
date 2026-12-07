#include "LiveStatusBar.h"

#include "ui/live/LiveStyle.h"

namespace rig
{
    namespace
    {
        // 칸: 편집 화면 씬 바와 같은 14칸 격자 (bottomBarCell). Scene / Stomp, Live 는 씬 바와 같은 칸
        //   [빈칸 0~7] [간이 튜너 8~10] [튜너 스위치 11] [Scene / Stomp 12] [Live 13]
        constexpr int stripCell = 8, stripCells = 3, tunerCell = 11, modeCell = 12;

        constexpr float offAlpha = 0.35f;      // 튜너가 꺼져 있을 때 간이 튜너 칸
    }

    LiveStatusBar::LiveStatusBar (RigModel& m, AudioEngine& e)
        : model (m), engine (e), modeSwitch (m)
    {
        addAndMakeVisible (modeSwitch);

        tunerButton.setTriggeredOnMouseDown (true);   // Live 는 누르는 순간
        tunerButton.onClick = [this] { setTunerOn (! tunerOn); };
        addAndMakeVisible (tunerButton);

        tunerStrip.setAlpha (offAlpha);
        addAndMakeVisible (tunerStrip);

    }

    LiveStatusBar::~LiveStatusBar()
    {
        setTunerOn (false);
    }

    void LiveStatusBar::setTunerOn (bool shouldBeOn)
    {
        if (tunerOn == shouldBeOn)
            return;

        tunerOn = shouldBeOn;
        engine.setTunerActive (tunerOn);   // 켜져 있는 동안 출력 무음. 켜고 끌 때 페이드는 엔진이 한다
        analyzer.reset();
        tunerStrip.setState ({});
        tunerStrip.setAlpha (tunerOn ? 1.0f : offAlpha);   // 꺼져 있으면 튜너 칸 전체를 흐리게

        if (tunerOn)
            startTimerHz (TunerAnalyzer::refreshHz);
        else
            stopTimer();

        tunerButton.setActive (tunerOn);
    }

    void LiveStatusBar::timerCallback()
    {
        tunerStrip.setState (analyzer.update (engine, model.getTunerPitchHz()));
    }

    void LiveStatusBar::resized()
    {
        const auto area = getLocalBounds().reduced (live::gap);
        tunerButton.setBounds (bottomBarCell (area, tunerCell));
        tunerStrip.setBounds (bottomBarCell (area, stripCell, stripCells));
        modeSwitch.setBounds (bottomBarCell (area, modeCell));
        liveBounds = bottomBarCell (area, bottomBarCells - 1);
    }

    void LiveStatusBar::paint (juce::Graphics& g)
    {
        g.fillAll (live::barFill);
        g.setColour (live::border);
        g.drawRect (getLocalBounds(), 1);

        // Live: 켜짐 표시 (편집 화면 Live 버튼과 같은 글자 크기를 굵게)
        const auto liveArea = liveBounds.toFloat();
        live::drawIndicatorBox (g, liveArea, live::liveFill, live::liveGreen);
        g.setColour (live::liveGreen);
        g.setFont (live::boldFont (live::buttonFontSize (liveArea.getHeight())));
        g.drawText ("Live", liveArea, juce::Justification::centred, false);
    }

    void LiveStatusBar::mouseDown (const juce::MouseEvent& e)
    {
        if (! isLeftClick (e))
            return;

        if (liveBounds.contains (e.getPosition()) && onLiveOff)
            onLiveOff();
    }
}
