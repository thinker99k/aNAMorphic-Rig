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
        if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0)
            return;

        if (auto* main = dynamic_cast<MainView*> (getContentComponent()))
            main->requestQuit();
    }
}
