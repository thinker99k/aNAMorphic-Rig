#include "BottomBar.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Controls.h"
#include "ui/parts/Style.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace ar
{
    namespace
    {
        constexpr float meterFloorDb = -60.0f;
        constexpr float decayDbPerTick = 1.5f;   // 30Hz 기준 약 45dB/s

        constexpr int barH = 14;                 // 막대 두께
        constexpr int captionH = 20;             // 이름 줄 높이 (막대 위로 늘어난다: 아래 여백 그대로)
        constexpr int captionGap = 6;            // 이름 / MUTE 와 막대 사이 간격
        constexpr int gaugeW = 120;              // IN / CPU / OUT 게이지 길이 (셋 모두 같다)
        constexpr int gap = 6;                   // 구성 요소 사이 간격
        constexpr int knobW = 56, knobH = 56;    // 노브 크기는 고정, 상태바가 커지면 위아래 여백만 늘어난다
        constexpr int muteW = 56;                // MUTE 는 "OUT" 글자 왼쪽, 높이는 이름 줄 위 ~ 막대 아래
        constexpr int muteShiftX = -2;           // MUTE 만 2 px 왼쪽으로
        // 위쪽 여백 추가: 노브 호 맨 위~상태바 위 끝 9 px, 노브 몸통 아래~상태바 아래 끝 7 px (상태바 62 기준)
        constexpr int topExtra = 8;
        constexpr int gaugeLift = 4;             // 게이지 묶음(이름·수치·막대·MUTE)만 노브보다 4 px 위로
    }

    Meter::Meter (juce::String c, juce::Colour col) : caption (std::move (c)), colour (col) {}

    void Meter::setValue (float f, const juce::String& text)
    {
        f = juce::jlimit (0.0f, 1.0f, f);

        if (! juce::approximatelyEqual (f, fraction) || text != valueText)
        {
            fraction = f;
            valueText = text;
            repaint();
        }
    }

    void Meter::paint (juce::Graphics& g)
    {
        auto area = getLocalBounds();

        // 이름은 세로 가운데 선 위, 막대는 아래. 둘 사이 간격의 가운데 = 노브 중심 높이
        const int midY = area.getCentreY();
        const juce::Rectangle<int> captionArea (area.getX(), midY - captionGap / 2 - captionH, area.getWidth(), captionH);
        const auto bar = juce::Rectangle<int> (area.getX(), midY + captionGap / 2, area.getWidth(), barH).toFloat();

        g.setColour (style::meterCaption);
        g.setFont (juce::FontOptions (style::meterNameSize, juce::Font::bold));
        g.drawText (caption, captionArea, juce::Justification::bottomLeft);

        // 수치는 이름 줄 오른쪽 끝 (막대 오른쪽 끝에 맞춘다)
        g.setFont (juce::FontOptions (style::meterValueSize));
        g.drawText (valueText, captionArea, juce::Justification::bottomRight);

        // 막대는 비활성이면 비활성 색 (이름·수치 글자는 그대로)
        const bool enabled = isEnabled();
        g.setColour (style::enabledOr (enabled, style::meterTrack));
        g.fillRect (bar);

        // 끝부분(위험 구간)은 빨간색
        const auto c = fraction > 0.9f ? style::meterOver : colour;
        g.setColour (style::enabledOr (enabled, c));
        g.fillRect (bar.withWidth (bar.getWidth() * fraction));
    }

    //==============================================================================
    BottomBar::BottomBar()
    {
        addAndMakeVisible (input);
        addAndMakeVisible (cpu);
        addAndMakeVisible (output);

        addAndMakeVisible (inputKnob);
        addAndMakeVisible (outputKnob);
        // 볼륨 dB 값 칸: Enter 면 노브를 돌린 것과 같다
        inputValue.onCommit  = [this] (const juce::String& typed) { inputKnob.setValueFromText (typed); };
        outputValue.onCommit = [this] (const juce::String& typed) { outputKnob.setValueFromText (typed); };
        addAndMakeVisible (inputValue);
        addAndMakeVisible (outputValue);

        style::setIndicatorColours (muteButton, style::muteOnFill, style::muteOn);   // 음소거 중 = 켜짐 표시
        disableHoverHighlight (muteButton);   // Live 에서도 쓰는 버튼
        addAndMakeVisible (muteButton);
    }

    void BottomBar::setOutputEnabled (bool enabled)
    {
        outputKnob.setEnabled (enabled);
        outputValue.setEnabled (enabled);
        output.setEnabled (enabled);
    }

    float BottomBar::toMeterFraction (float dB)
    {
        return juce::jmap (juce::jlimit (meterFloorDb, 0.0f, dB), meterFloorDb, 0.0f, 0.0f, 1.0f);
    }

    void BottomBar::update (float inputPeak, double cpuUsage, float outputPeak)
    {
        auto follow = [] (float& shown, float peak)
        {
            const auto db = juce::Decibels::gainToDecibels (peak, -100.0f);
            shown = db > shown ? db : juce::jmax (db, shown - decayDbPerTick);
        };

        follow (inputDb, inputPeak);
        follow (outputDb, outputPeak);

        // 이름(IN / OUT) 오른쪽 끝 값 칸에 노브의 dB 값
        input.setValue (toMeterFraction (inputDb));
        output.setValue (toMeterFraction (outputDb));
        inputValue.setText (inputKnob.getValueText());
        outputValue.setText (outputKnob.getValueText());
        cpu.setValue ((float) cpuUsage, juce::String (cpuUsage * 100.0, 1) + " %");   // 성능 측정용 수치
    }

    void BottomBar::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId).darker (0.3f));
    }

    void BottomBar::resized()
    {
        // 노브와 게이지는 위쪽 topExtra 를 뺀 영역의 세로 가운데를 공유한다
        auto area = getLocalBounds().withTrimmedTop (topExtra).reduced (8, 0);

        // IN (왼쪽 끝 고정): [노브] [IN 게이지]
        auto in = area.removeFromLeft (knobW + gap + gaugeW);
        inputKnob.setBounds (in.removeFromLeft (knobW).withSizeKeepingCentre (knobW, knobH));
        in.removeFromLeft (gap);
        input.setBounds (in.translated (0, -gaugeLift));

        // OUT (오른쪽 끝 고정): [MUTE] [OUT 게이지] [노브]
        auto out = area.removeFromRight (muteW + gap + gaugeW + gap + knobW);
        outputKnob.setBounds (out.removeFromRight (knobW).withSizeKeepingCentre (knobW, knobH));
        out.removeFromRight (gap);
        output.setBounds (out.removeFromRight (gaugeW).translated (0, -gaugeLift));
        out.removeFromRight (gap);

        // MUTE: "OUT" 글자 바로 왼쪽, 높이는 이름 줄 위 ~ 막대 아래 (위쪽 4 px 덜어냄)
        const int midY = area.getCentreY() - gaugeLift;
        muteButton.setBounds (juce::Rectangle<int> (out.getCentreX() - muteW / 2 + muteShiftX, midY - captionGap / 2 - captionH,
                                                    muteW, captionH + captionGap + barH).withTrimmedTop (4));

        // 볼륨 dB 값 칸: 게이지 이름 줄의 오른쪽 끝 (칸 오른쪽 끝 = 막대 오른쪽 끝)
        const auto placeValue = [] (ValueField& field, const Meter& gauge, const VolumeKnob& knob)
        {
            const int width = field.widthFor (knob.getLongestValueTexts());
            const int captionY = gauge.getBounds().getCentreY() - captionGap / 2 - captionH;
            field.setBounds (gauge.getRight() - width, captionY - (ValueField::height - captionH) / 2, width, ValueField::height);
        };
        placeValue (inputValue, input, inputKnob);
        placeValue (outputValue, output, outputKnob);

        // CPU: 창 정중앙, 고정 길이
        cpu.setBounds (area.withSizeKeepingCentre (gaugeW, area.getHeight()).withX ((getWidth() - gaugeW) / 2).translated (0, -gaugeLift));
    }
}
