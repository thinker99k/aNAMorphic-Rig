#pragma once

#include "ValueSteps.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>
#include <utility>

namespace ar
{
    // 장치 채널 번호 표시 (first 는 0부터, 화면은 1부터): 하나 = "3", 둘 = "1+2"
    inline juce::String channelText (int first, int count)
    {
        return count == 2 ? juce::String (first + 1) + "+" + juce::String (first + 2) : juce::String (first + 1);
    }

    // 입출력 채널 목록 (설정창)
    //  - 항목 id: 단일 채널 = 1 + 채널(0부터), 출력 스테레오 쌍 = channelPairIdBase + 첫 채널(0부터)
    //  - 입력은 단일 채널만. 출력은 엔진이 모노 결과를 열린 채널에 복사하므로 스테레오 쌍 먼저, 그다음 단일 채널
    //  - 장치에 없는 채널이면 아무것도 선택하지 않고 번호만 보인다
    constexpr int channelPairIdBase = 1000;

    inline void fillChannelList (juce::ComboBox& box, const juce::StringArray& names, bool isInput, int first, bool stereo)
    {
        box.clear (juce::dontSendNotification);

        if (! isInput)
            for (int i = 0; i + 1 < names.size(); i += 2)
                box.addItem (channelText (i, 2) + ": " + names[i] + " / " + names[i + 1], channelPairIdBase + i);

        for (int i = 0; i < names.size(); ++i)
            box.addItem (channelText (i, 1) + ": " + names[i], i + 1);

        const bool pair = ! isInput && stereo;
        const int selectedId = pair ? channelPairIdBase + first : first + 1;
        box.setTextWhenNothingSelected (channelText (first, pair ? 2 : 1));
        box.setSelectedId (box.indexOfItemId (selectedId) >= 0 ? selectedId : 0, juce::dontSendNotification);
        box.setEnabled (! names.isEmpty());
    }

    // 고른 항목의 (첫 채널, 스테레오 쌍인지). 고른 것이 없으면 nullopt
    inline std::optional<std::pair<int, bool>> chosenChannel (const juce::ComboBox& box)
    {
        const int id = box.getSelectedId();

        if (id <= 0)
            return std::nullopt;

        return id >= channelPairIdBase ? std::pair { id - channelPairIdBase, true } : std::pair { id - 1, false };
    }

    // dB 값 글자 (파라미터 노브 팝업, 블록 타일의 중요 값): "+3.0 dB", "0.0 dB", "-3.0 dB".
    // 0.1 단위로 맞춘 뒤 판단해야 -0.04 같은 값이 "-0.0" 으로 보이지 않는다
    inline juce::String dbText (double value)
    {
        const int tenths = juce::roundToInt (value * 10.0);
        const auto text = juce::String (tenths / 10.0, 1) + " dB";
        return tenths > 0 ? "+" + text : tenths == 0 ? juce::String ("0.0 dB") : text;
    }

    // 손으로 친 값 글자에서 숫자를 읽는다 ("+3.0 dB", "-3", "250 hz"). 숫자가 없으면 값 없음 (고치기 취소).
    // "inf" 가 들어 있으면 infValue (최솟값이 -inf 인 컨트롤만 준다), "k" 가 들어 있으면 1000 배 (2.5k = 2500)
    inline std::optional<double> parseValueText (const juce::String& typed, std::optional<double> infValue = {})
    {
        const auto text = typed.trim().toLowerCase();

        if (infValue.has_value() && text.contains ("inf"))
            return infValue;

        if (! text.containsAnyOf ("0123456789"))
            return {};

        return text.getDoubleValue() * (text.containsChar ('k') ? 1000.0 : 1.0);
    }
}
