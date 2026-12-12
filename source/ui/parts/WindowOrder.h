#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // 모달 창(별도 창)을 그것을 띄운 창 위에 붙여 둔다: 띄운 창보다 늘 앞에 있고, 띄운 창을 옮기면 같이 움직인다.
    // 없으면 플러그인에서 모달 위에 모달을 띄울 때(Preset Browser 위 알림) 아래 모달이 호스트의 플러그인 창 뒤로 내려간다.
    // macOS 만 (NSWindow 자식 창). 다른 OS 는 아무것도 하지 않는다 (확인 안 함)
    // 닫을 때 releaseAbove 로 푼다 (숨기기만 한 자식 창은 띄운 창이 앞으로 올 때 같이 다시 나타날 수 있다)
   #if JUCE_MAC
    void keepAbove (juce::Component& window, juce::Component* owner);
    void releaseAbove (juce::Component& window);
   #else
    inline void keepAbove (juce::Component&, juce::Component*) {}
    inline void releaseAbove (juce::Component&) {}
   #endif
}
