#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // 마우스 규칙 (앱 전체): 조작은 왼쪽 클릭으로만 한다. 컨텍스트 메뉴는 없고 (모바일 대비, 할 일은 버튼으로),
    // 오른쪽/가운데/옆 버튼은 아무 동작도 하지 않는다. 클릭에 반응하는 컴포넌트는 LeftClickOnly<...> 로 선언하고,
    // 직접 mouseDown 을 처리하는 곳은 isLeftClick 으로 거른다
    inline bool isLeftClick (const juce::MouseEvent& e)
    {
        const auto buttons = e.mods.getRawFlags() & juce::ModifierKeys::allMouseButtonModifiers;
        return buttons == juce::ModifierKeys::leftButtonModifier && ! e.mods.isPopupMenu();   // macOS 의 Ctrl+클릭 = 오른쪽 클릭
    }

    // Base 의 마우스 동작을 왼쪽 클릭일 때만 부른다 (예: LeftClickOnly<juce::TextButton>)
    template <typename Base>
    struct LeftClickOnly : public Base
    {
        using Base::Base;

        void mouseDown (const juce::MouseEvent& e) override        { if (isLeftClick (e)) Base::mouseDown (e); }
        void mouseUp (const juce::MouseEvent& e) override          { if (isLeftClick (e)) Base::mouseUp (e); }
        void mouseDrag (const juce::MouseEvent& e) override        { if (isLeftClick (e)) Base::mouseDrag (e); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (isLeftClick (e)) Base::mouseDoubleClick (e); }
    };

    // 마우스를 올리거나 누르는 동안에도 밝아지지 않는 버튼 (Live 와 연관되거나 Live 에서도 쓰는 버튼: Live, MUTE). AppLookAndFeel 이 본다
    inline void disableHoverHighlight (juce::Button& b) { b.getProperties().set ("noHover", true); }
    inline bool hoverHighlightDisabled (juce::Button& b) { return (bool) b.getProperties()["noHover"]; }
}
