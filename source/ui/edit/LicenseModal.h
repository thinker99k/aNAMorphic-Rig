#pragma once

#include "ui/parts/Mouse.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace ar
{
    // 라이선스 고지 모달 (Settings 의 Open Source): 이 프로그램(AGPLv3)과 들어 있는 오픈 소스의 저작권 고지·라이선스 원문.
    //  - 위쪽 탭 줄 (브라우저 탭처럼): aNAMorphic-Rig / JUCE / NAM Core / Eigen / nlohmann/json / Noto Sans / AudioUnitSDK.
    //    탭이 창보다 길면 좌우로 스크롤한다: 탭 줄 위의 얇은 가로 스크롤바(넘칠 때만 보임), 마우스 휠, 누른 탭은 다 보이게 당겨 온다.
    //    지금 탭 = 아래 글 상자와 같은 바탕에 위·양옆 테두리, 아래는 글 상자와 이어진다 (그 자리 글 상자 윗선 없음), 글자 굵게.
    //    다른 탭 = 창 바탕, 흐린 글자, 탭 사이 세로 구분선. 왼쪽 클릭으로 바꾼다. 모서리는 각지게 (앱 원칙)
    //  - 누른 탭의 글이 아래 읽기 전용 글 상자에 (원문은 실행 파일에 들어 있다, LicenseData)
    //  - aNAMorphic-Rig 탭: 이 프로그램 고지, 오픈 소스 목록, GNU AGPL v3 원문 (JUCE 도 이 원문을 쓴다)
    //  - 닫기: Close, 창 X, Esc (Preset Browser 처럼 나가는 동작이 있는 모달)
    class LicenseModal final : public juce::Component,
                               private juce::ScrollBar::Listener
    {
    public:
        LicenseModal();

        static void show (juce::Component* parent);   // parent 위에 띄운다 (설정창 안이면 설정창 위)

        void paintOverChildren (juce::Graphics&) override;
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void showTab (int index);
        void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;

        struct Tab
        {
            juce::String name, text;
        };

        // 탭 줄 (스크롤 안의 내용물): 탭을 그리고 누름을 받는다
        class TabRow final : public juce::Component
        {
        public:
            explicit TabRow (LicenseModal& owner);

            void layout (int height);   // 탭 폭을 다시 재고 자기 크기를 맞춘다
            juce::Rectangle<int> bounds (int index) const { return tabBounds[(size_t) index]; }

            void paint (juce::Graphics&) override;
            void mouseDown (const juce::MouseEvent&) override;
            void mouseMove (const juce::MouseEvent&) override;
            void mouseExit (const juce::MouseEvent&) override;

        private:
            int tabAt (juce::Point<int> position) const;   // 없으면 -1

            LicenseModal& owner;
            std::vector<juce::Rectangle<int>> tabBounds;   // owner.tabs 와 같은 순서
            int hoverTab = -1;
        };

        std::vector<Tab> tabs;
        int currentTab = 0;
        TabRow tabRow { *this };
        juce::Viewport tabViewport;                      // 자기 스크롤바는 숨김 (아래에 붙어 탭과 글 상자를 끊으므로)
        LeftClickOnly<juce::ScrollBar> tabScroll { false };   // 탭 줄 위의 가로 스크롤바, tabViewport 와 맞물림
        LeftClickOnly<juce::TextEditor> text;
        LeftClickOnly<juce::TextButton> closeButton { "Close" };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LicenseModal)
    };
}
