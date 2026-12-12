#include "LiveFootBar.h"

#include "ui/parts/Style.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Grid.h"

namespace ar
{
    namespace
    {
        // 칸: EditFootBar 와 같은 14칸 격자 (bottomBarCell). Scene / Stomp, Live 는 EditFootBar 와 같은 칸
        //   [빈칸 0~7] [간이 튜너 8~10] [튜너 스위치 11] [Scene / Stomp 12] [Live 13]
        constexpr int stripCell = 8, stripCells = 3;

        constexpr float offAlpha = 0.35f;      // 튜너가 꺼져 있을 때 간이 튜너 칸
    }

    LiveFootBar::LiveFootBar (Model& m, AudioEngine& e)
        : FootBar (m), engine (e)
    {
        tunerButton.setTriggeredOnMouseDown (true);   // Live 는 누르는 순간
        tunerButton.onClick = [this] { setTunerOn (! tunerOn); };

        miniTuner.setAlpha (offAlpha);
        addAndMakeVisible (miniTuner);

    }

    LiveFootBar::~LiveFootBar()
    {
        setTunerOn (false);
    }

    void LiveFootBar::setTunerOn (bool shouldBeOn)
    {
        if (tunerOn == shouldBeOn)
            return;

        tunerOn = shouldBeOn;
        engine.setTunerActive (tunerOn);   // 켜져 있는 동안 출력 무음. 켜고 끌 때 페이드는 엔진이 한다
        analyzer.reset();
        miniTuner.setState ({});
        miniTuner.setAlpha (tunerOn ? 1.0f : offAlpha);   // 꺼져 있으면 튜너 칸 전체를 흐리게

        if (tunerOn)
            startTimerHz (TunerAnalyzer::refreshHz);
        else
            stopTimer();

        tunerButton.setActive (tunerOn);
    }

    void LiveFootBar::timerCallback()
    {
        miniTuner.setState (analyzer.update (engine, model.getTunerPitchHz()));
    }

    void LiveFootBar::resized()
    {
        const auto area = getLocalBounds().reduced (style::liveBarInset);
        layoutCommon (area);   // Tuner, Scene|Stomp, Live 칸 (FootBar)
        miniTuner.setBounds (bottomBarCell (area, stripCell, stripCells));
    }

    void LiveFootBar::paint (juce::Graphics& g)
    {
        g.fillAll (style::liveBarFill);
        g.setColour (style::liveBarBorder);
        g.drawRect (getLocalBounds(), 1);

        // Live: 켜짐 표시 (편집 화면 Live 버튼과 같은 글자 크기를 굵게)
        const auto liveArea = liveBounds.toFloat();
        style::drawIndicatorBox (g, liveArea, style::liveButtonOnFill, style::liveButtonOn);
        g.setColour (style::liveButtonOn);
        g.setFont (style::boldFont (style::buttonTextSize));
        g.drawText ("Live", liveArea, juce::Justification::centred, false);
    }

    void LiveFootBar::mouseDown (const juce::MouseEvent& e)
    {
        if (! isLeftClick (e))
            return;

        if (liveBounds.contains (e.getPosition()) && onLiveOff)
            onLiveOff();
    }
}
