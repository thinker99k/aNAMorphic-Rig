#pragma once

#include "ui/parts/Mouse.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // 라이선스 고지 모달 (Settings 의 Open Source): 이 프로그램(AGPLv3)과 들어 있는 오픈 소스의 저작권 고지·라이선스 원문.
    //  - 읽기 전용 글 상자 하나에 위에서부터: 이 프로그램 고지, 오픈 소스 목록, 각 라이선스 원문 (원문은 실행 파일에 들어 있다, LicenseData)
    //  - 닫기: Close, 창 X, Esc (Preset Browser 처럼 나가는 동작이 있는 모달)
    class LicenseModal final : public juce::Component
    {
    public:
        LicenseModal();

        static void show (juce::Component* parent);   // parent 위에 띄운다 (설정창 안이면 설정창 위)

        void resized() override;

    private:
        LeftClickOnly<juce::TextEditor> text;
        LeftClickOnly<juce::TextButton> closeButton { "Close" };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LicenseModal)
    };
}
