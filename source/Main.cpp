#include "AppPaths.h"
#include "processor/DeviceBridge.h"
#include "ui/StandaloneWindow.h"
#include "ui/parts/LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ar
{
    // Standalone 앱의 시작·종료 (JUCE 진입점). 오디오 = DeviceBridge, 화면 = StandaloneWindow
    class Application final : public juce::JUCEApplication
    {
    public:
        const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
        const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
        bool moreThanOneInstanceAllowed() override           { return false; }

        void initialise (const juce::String&) override
        {
            applyAppLook (lookAndFeel);   // 플러그인은 PluginWindow

            // Model 이 프리셋을 읽기 전에 기본 폴더/파일부터 준비
            defaults::ensureAll();
            audio = std::make_unique<DeviceBridge>();
            window = std::make_unique<StandaloneWindow> (getApplicationName(), *audio);
        }

        void shutdown() override
        {
            // 순서 중요: 화면 제거 -> 오디오 (콜백 해제, 장치 설정 저장, 장치 닫기)
            window = nullptr;
            audio = nullptr;
            removeAppLook();
        }

        void systemRequestedQuit() override
        {
            if (window != nullptr)
                window->requestQuit();
            else
                quit();
        }

    private:
        AppLookAndFeel lookAndFeel;   // 오디오·창보다 먼저 선언: 나중에 소멸한다
        std::unique_ptr<DeviceBridge> audio;
        std::unique_ptr<StandaloneWindow> window;
    };
}

START_JUCE_APPLICATION (ar::Application)
