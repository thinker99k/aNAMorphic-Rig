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

        // 종료 요청 (메인 창 X·OS 창 닫기 요청, 맥 Cmd+Q·Dock·로그아웃, Windows 로그오프 = systemRequestedQuit):
        // 떠 있는 모달과 상관없이 맨 위에 종료 확인 [Quit] [Cancel] (버튼으로만 닫힘, CLAUDE.md 6절, TONEX 방식).
        //  떠 있던 알림·경고는 그 전에 닫는 버튼으로 닫는다 (겹쳐 가리지 않게. Quit? 에서 Cancel 해도 돌아오지 않는다).
        //  Cancel = 그대로. Quit = 떠 있는 모달을 위에서부터 닫는 버튼으로 닫고, 저장 안 한 편집은 묻지 않고 버린 채 종료.
        // 모달에 막힌 메인 창으로 온 OS 창 닫기 요청은 JUCE 가 먼저 버린다 (여기까지 오지 않음, 받아들임)
        void requestQuit();

    private:
        bool askingQuit = false;   // 종료 확인이 떠 있다

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StandaloneWindow)
    };
}
