#pragma once

#include "ui/MainView.h"
#include "ui/parts/LookAndFeel.h"
#include "ui/parts/Modal.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace ar
{
    // 플러그인 화면: Standalone 과 같은 MainView 를 그대로 넣는다 (1024 x 768 고정). StandaloneWindow 의 짝.
    // JUCE 는 플러그인 화면을 "editor" 라 부른다 (AudioProcessorEditor, createEditor). Edit 모드와는 관계없다.
    // Settings 는 없다 (MainView 에 장치 관리자를 넘기지 않는다)
    class PluginWindow final : public juce::AudioProcessorEditor
    {
    public:
        explicit PluginWindow (Processor&);
        ~PluginWindow() override;

        void resized() override;

    private:
        // 앱 모양 (Standalone 은 Main.cpp 가 한다). 한 프로세스의 화면들이 같이 쓰고, 마지막 화면이 닫히면 되돌린다
        struct Look
        {
            Look();
            ~Look();
            AppLookAndFeel lookAndFeel;
        };

        juce::SharedResourcePointer<Look> look;   // main 보다 먼저 선언: 나중에 소멸한다
        MainView main;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginWindow)
    };
}
