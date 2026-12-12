#pragma once

#include "ui/parts/Mouse.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace ar
{
    // 라이선스 고지 모달 (Settings 의 Open Source): 이 프로그램(AGPLv3)과 들어 있는 오픈 소스의 저작권 고지·라이선스 원문.
    //  - 위쪽 탭 줄 (브라우저 탭처럼): aNAMorphic-Rig / JUCE / NAM Core / Eigen / nlohmann/json / Noto Sans.
    //    지금 탭 = 아래 글 상자와 같은 바탕에 위·양옆 테두리, 아래는 글 상자와 이어진다 (그 자리 글 상자 윗선 없음), 글자 굵게.
    //    다른 탭 = 창 바탕, 흐린 글자, 탭 사이 세로 구분선. 왼쪽 클릭으로 바꾼다. 모서리는 각지게 (앱 원칙)
    //  - 누른 탭의 글이 아래 읽기 전용 글 상자에 (원문은 실행 파일에 들어 있다, LicenseData)
    //  - aNAMorphic-Rig 탭: 이 프로그램 고지, 오픈 소스 목록, GNU AGPL v3 원문 (JUCE 도 이 원문을 쓴다)
    //  - 닫기: Close, 창 X, Esc (Preset Browser 처럼 나가는 동작이 있는 모달)
    class LicenseModal final : public juce::Component
    {
    public:
        LicenseModal();

        static void show (juce::Component* parent);   // parent 위에 띄운다 (설정창 안이면 설정창 위)

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;

        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;

    private:
        void showTab (int index);
        int tabAt (juce::Point<int> position) const;   // 없으면 -1

        struct Tab
        {
            juce::String name, text;
        };

        std::vector<Tab> tabs;
        std::vector<juce::Rectangle<int>> tabBounds;   // tabs 와 같은 순서 (resized)
        int currentTab = 0, hoverTab = -1;
        LeftClickOnly<juce::TextEditor> text;
        LeftClickOnly<juce::TextButton> closeButton { "Close" };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LicenseModal)
    };
}
