#include "PluginWindow.h"

namespace ar
{
    PluginWindow::Look::Look()
    {
        applyAppLook (lookAndFeel);   // Standalone 은 Main.cpp
    }

    PluginWindow::Look::~Look()
    {
        removeAppLook();
    }

    PluginWindow::PluginWindow (Processor& owner)
        : AudioProcessorEditor (owner),
          main (nullptr, owner)
    {
        addAndMakeVisible (main);
        setResizable (false, false);
        setSize (MainView::minWidth, MainView::minHeight);
    }

    // 플러그인 창을 닫으면 호스트가 이 화면을 지운다: 여기서 띄운 모달도 같이 닫는다 (Modal.h closeModals)
    PluginWindow::~PluginWindow()
    {
        closeModals (*this);
    }

    void PluginWindow::resized()
    {
        main.setBounds (getLocalBounds());
    }
}
