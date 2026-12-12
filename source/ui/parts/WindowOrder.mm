#include "WindowOrder.h"

#import <AppKit/AppKit.h>

namespace ar
{
    void keepAbove (juce::Component& window, juce::Component* owner)
    {
        if (owner == nullptr)
            return;

        // 컴포넌트의 창 핸들은 NSView (플러그인 화면은 호스트 창 안의 NSView)
        auto* ownerView = static_cast<NSView*> (owner->getWindowHandle());
        auto* windowView = static_cast<NSView*> (window.getWindowHandle());

        if (ownerView == nil || windowView == nil)
            return;

        NSWindow* parent = [ownerView window];
        NSWindow* child = [windowView window];

        if (parent == nil || child == nil || parent == child)
            return;

        [parent addChildWindow: child ordered: NSWindowAbove];
    }

    void releaseAbove (juce::Component& window)
    {
        auto* windowView = static_cast<NSView*> (window.getWindowHandle());

        if (windowView == nil)
            return;

        NSWindow* child = [windowView window];
        NSWindow* parent = child != nil ? [child parentWindow] : nil;

        if (parent != nil)
            [parent removeChildWindow: child];
    }
}
