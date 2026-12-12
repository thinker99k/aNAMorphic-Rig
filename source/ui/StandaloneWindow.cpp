#include "StandaloneWindow.h"

#include "ui/MainView.h"
#include "ui/parts/Modal.h"

namespace ar
{
    StandaloneWindow::StandaloneWindow (const juce::String& name, DeviceBridge& audio)
        : LeftClickOnly (name,
                         juce::Desktop::getInstance().getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
                         DocumentWindow::closeButton)
    {
        // 제목 표시줄은 JUCE 가 직접 그린다 (세 OS 모두 같은 모양, 닫기 버튼만)
        setUsingNativeTitleBar (false);
        setContentOwned (new MainView (&audio.getDeviceManager(), audio.getProcessor()), true);
        // 창 크기 고정 (1024 x 768)
        setResizable (false, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    // 창이 지워질 때 여기서 띄운 모달도 같이 닫는다 (PluginWindow 와 같음, Modal.h closeModals)
    StandaloneWindow::~StandaloneWindow()
    {
        closeModals (*this);
        clearContentComponent();
    }

    void StandaloneWindow::closeButtonPressed()
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

    void StandaloneWindow::requestQuit()
    {
        if (askingQuit)   // 이미 묻고 있다
            return;

        // 떠 있는 알림·경고는 먼저 닫는다 (Unsaved Changes 도 Cancel: 하려던 동작은 하지 않음. Modal.h closeTopAlerts).
        // 그 위에 남은 모달이 있으면 맨 위 모달 위에, 없으면 이 창 가운데에
        closeTopAlerts();
        auto* top = juce::ModalComponentManager::getInstance()->getModalComponent (0);
        auto& origin = top != nullptr ? *top : static_cast<juce::Component&> (*this);

        askingQuit = true;
        juce::Component::SafePointer<StandaloneWindow> safeThis (this);

        showAlert (origin, "Quit", "Quit " + juce::JUCEApplication::getInstance()->getApplicationName() + "?",
                   { { "Quit", 1 }, { "Cancel", 0 } },
                   [safeThis] (int result)
                   {
                       if (safeThis == nullptr)
                           return;

                       safeThis->askingQuit = false;

                       if (result != 1)
                           return;

                       // 떠 있던 모달을 위에서부터 닫는 버튼으로 닫고 (Unsaved Changes 도 Cancel), 저장 안 한 편집은 버린 채 끝낸다.
                       // 닫힌 모달이 스스로 지워지는 메시지 뒤에 끝내도록 callAsync
                       closeModals (*safeThis);
                       juce::MessageManager::callAsync ([] { juce::JUCEApplication::quit(); });
                   });
    }
}
