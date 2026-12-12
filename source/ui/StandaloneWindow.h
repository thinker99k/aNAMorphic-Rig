#pragma once

#include "processor/DeviceBridge.h"
#include "ui/parts/Mouse.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // Standalone 화면: MainView 를 담은 창 (1024 x 768 고정, JUCE 제목 표시줄, 닫기 버튼만). 플러그인의 PluginWindow 에 해당.
    // 소리·장치는 DeviceBridge 몫 (창은 화면만). 제목 표시줄 끌기도 왼쪽 클릭만 (마우스 규칙)
    class StandaloneWindow final : public LeftClickOnly<juce::DocumentWindow>
    {
    public:
        StandaloneWindow (const juce::String& name, DeviceBridge& audio);
        ~StandaloneWindow() override;

        void closeButtonPressed() override;

        // 종료 요청 (창 X, 시스템): 저장 안 한 편집이 있으면 MainView 가 Save / Ignore / Cancel 을 묻는다.
        // 이미 모달(경고, 설정, Save 등)이 떠 있으면 그 모달부터 닫아야 하므로 무시한다
        void requestQuit();

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StandaloneWindow)
    };
}
