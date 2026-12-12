#pragma once

#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"
#include "ui/parts/WindowOrder.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace ar
{
    // 프로그램 화면의 맨 위 컴포넌트: Standalone = 메인 창, 플러그인 = Editor.
    // 노브 값 팝업처럼 화면 위에 덮는 것은 여기에 붙이고, 모달은 이 창을 기준으로 띄운다.
    // (콤보박스 목록은 JUCE 기본대로 별도 팝업 창: 모달 창 안 콤보의 목록이 작은 모달 창 경계에서 잘리지 않게)
    // 플러그인에서 getTopLevelComponent() 는 Editor 가 아니라 포맷 래퍼의 컴포넌트다 (AU 는 화면을 닫을 때 그 자식을 전부 delete 한다):
    // 거기에 붙이면 우리가 주인인 컴포넌트가 두 번 지워진다
    inline juce::Component* screenRoot (juce::Component& component)
    {
        for (auto* c = &component; c != nullptr; c = c->getParentComponent())
            if (dynamic_cast<juce::AudioProcessorEditor*> (c) != nullptr)
                return c;

        return component.getTopLevelComponent();
    }

    // 모달 창 (경고창, 알림창, ModalWindow, 튜너)은 별도 창 (s·p 공통). 프로그램 창 밖으로도 옮길 수 있다.
    // (화면 안 자식으로 그리던 것은 AUv3 에서 별도 창이 호스트 창 뒤로 숨어서였다. AU v2 는 해당 없음)

    // 모달 창이 가운데를 맞출 기준: origin 이 든 창 (설정창 안이면 설정창, 그 밖에는 프로그램 화면)
    inline juce::Component* modalAnchor (juce::Component& origin)
    {
        if (auto* window = origin.findParentComponentOfClass<juce::TopLevelWindow>())
            return window;

        return screenRoot (origin);
    }

    // 모달 창 공통 (경고창·알림창, ModalWindow, 튜너): 띄운 곳과 닫는 길 (CLAUDE.md 6절).
    // 닫는 길: ① 창 안 버튼 ② 제목 표시줄 X ③ Esc ④ OS 창 닫기 요청 (Windows Alt+F4·작업 표시줄, GNOME Alt+F4·개요 X. 맥은 모달 창에 없음)
    //  closable 이면 ② ③ ④ 가 모두 requestClose 로 와서 닫는 버튼을 누른 것과 같고, 아니면 ② ③ ④ 는 무시 (① 만)
    //   closable  = Preset Browser, 튜너, Open Source, 알림 (알림은 X 가 없다)
    //   ① 만      = Save, Settings, 경고
    //  종료(Quit)·플러그인 창 닫기는 closable 과 상관없이 pressClose (closeModals)
    struct OwnedModal
    {
        OwnedModal (juce::Component* shownFrom, bool canClose) : owner (shownFrom), closable (canClose) {}
        virtual ~OwnedModal() = default;

        // 닫는 버튼 (Close / Cancel / OK) 을 누른 것처럼 닫는다
        virtual void pressClose() = 0;

        // ② ③ ④ 는 모두 여기로: closable 이면 닫는다. 받아서 처리했으면 true
        bool requestClose()
        {
            if (closable)
                pressClose();

            return closable;
        }

        juce::Component::SafePointer<juce::Component> owner;   // 띄운 창 (가운데 맞추기·위에 붙이기 기준)
        const bool closable;
    };

    // AlertWindow 와 같은 모양의 경고창 / 알림창. 버튼만 LeftClickOnly 로 직접 만든다 (AlertWindow::addButton 은 JUCE TextButton 을 만든다).
    // 버튼 자리는 AlertWindow::updateLayout 과 같다: 버튼 높이만큼 빈 칸(spacer)을 넣어 창 크기를 맞추고, 아래 95 % 선에 가운데 정렬
    //  content 가 있으면 글과 버튼 사이에 넣는다. 닫는 버튼 = 맨 오른쪽 버튼 (Cancel / OK).
    //  closable (알림창) 이면 Esc 와 OS 창 닫기 요청도 닫는 버튼과 같다 (Enter 는 닫지 않는다)
    class LeftClickAlertWindow final : public LeftClickOnly<juce::AlertWindow>,
                                       public OwnedModal
    {
    public:
        LeftClickAlertWindow (const juce::String& title, const juce::String& message, juce::Component* associatedComponent,
                              const std::vector<std::pair<juce::String, int>>& buttonList,
                              juce::MessageBoxIconType icon = juce::MessageBoxIconType::WarningIcon,
                              std::unique_ptr<juce::Component> contentToOwn = nullptr, bool canClose = false)
            : LeftClickOnly (title, message, icon, associatedComponent),
              OwnedModal (associatedComponent, canClose),
              content (std::move (contentToOwn)),
              closeResult (buttonList.empty() ? 0 : buttonList.back().second)
        {
            setEscapeKeyCancels (false);   // Esc 는 keyPressed 가 closable 로 가린다 (AlertWindow 기본은 늘 닫음)

            if (content != nullptr)
                addCustomComponent (content.get());

            for (const auto& [name, result] : buttonList)
            {
                auto* button = buttons.add (new LeftClickOnly<juce::TextButton> (name));
                button->onClick = [this, value = result] { exitModalState (value); };
                addAndMakeVisible (button);
            }

            juce::Array<juce::TextButton*> buttonArray (buttons.begin(), buttons.size());
            const auto widths = getLookAndFeel().getWidthsForTextButtons (*this, buttonArray);
            const auto height = getLookAndFeel().getAlertWindowButtonHeight();
            int totalWidth = 40;

            for (int i = 0; i < buttons.size(); ++i)
            {
                buttons[i]->setSize (widths[i], height);
                totalWidth += 16 + widths[i];
            }

            spacer.setSize (totalWidth * 80 / 100, 10 + height);
            spacer.setInterceptsMouseClicks (false, false);   // 빈 칸이 버튼과 겹치므로 클릭은 통과시킨다
            addCustomComponent (&spacer);
        }

        ~LeftClickAlertWindow() override { releaseAbove (*this); }

        // 띄운 창 위에 붙여 둔다 (WindowOrder.h). enterModalState 직전에
        void enterModalAbove (juce::ModalComponentManager::Callback* callback)
        {
            keepAbove (*this, owner);
            enterModalState (true, callback, true);
        }

        void resized() override
        {
            juce::AlertWindow::resized();

            int totalWidth = -spacing;
            for (auto* b : buttons)
                totalWidth += b->getWidth() + spacing;

            auto x = (getWidth() - totalWidth) / 2;

            for (auto* b : buttons)
            {
                b->setTopLeftPosition (x, proportionOfHeight (0.95f) - b->getHeight());
                x += b->getWidth() + spacing;
            }
        }

        void pressClose() override { exitModalState (closeResult); }

        bool keyPressed (const juce::KeyPress& key) override
        {
            if (key == juce::KeyPress::escapeKey)
                return requestClose();   // ③

            return juce::AlertWindow::keyPressed (key);
        }

        void userTriedToCloseWindow() override { requestClose(); }   // ④ (제목 표시줄 X 는 없다)

    private:
        static constexpr int spacing = 16;
        std::unique_ptr<juce::Component> content;
        const int closeResult;   // 닫는 버튼 (맨 오른쪽) 의 값
        juce::OwnedArray<juce::TextButton> buttons;
        juce::Component spacer;
    };

    // 알림·경고(같은 크기의 작은 창) 위에는 다른 알림·경고를 겹쳐 띄우지 않는다 (나중 것이 먼저 것을 가리므로, CLAUDE.md 6절):
    // 새로 띄우기 전에 떠 있는 알림·경고를 닫는 버튼(경고 = Cancel, 알림 = OK)으로 닫는다. 큰 모달(Browser, Settings 등)은 그대로.
    // 앱 안에서는 알림·경고 위에 또 띄우는 길이 없고, 아무 때나 오는 종료 요청(Quit?)만 해당한다
    inline void closeTopAlerts()
    {
        auto& manager = *juce::ModalComponentManager::getInstance();

        while (auto* alert = dynamic_cast<LeftClickAlertWindow*> (manager.getModalComponent (0)))
            alert->pressClose();   // 곧바로 모달 목록에서 빠진다 (지우기는 나중에)
    }

    // 경고창을 프로그램 창 가운데에 모달로 띄운다. 버튼으로만 닫힌다 (Esc, OS 창 닫기 요청 무시, X 없음). 버튼을 누르면 onResult (그 버튼의 값)
    inline void showAlert (juce::Component& origin, const juce::String& title, const juce::String& message,
                           const std::vector<std::pair<juce::String, int>>& buttons,
                           std::function<void (int)> onResult = nullptr)
    {
        auto* alert = new LeftClickAlertWindow (title, message, modalAnchor (origin), buttons);
        alert->enterModalAbove (juce::ModalCallbackFunction::create ([onResult] (int result)
        {
            if (onResult != nullptr)
                onResult (result);
        }));
    }

    // 알림창 (사용자가 한 동작의 결과): 같은 자리에 OK 하나, OK / Esc / OS 창 닫기 요청으로 닫힌다 (Enter 는 아님).
    // 아이콘은 결과에 따라: 모두 잘 됨 = 정보(i), 실패가 있음 = 경고(!). list 가 있으면 글 아래에 읽기 전용 목록
    // (모두 볼 수 있게 noticeListRows 줄을 넘으면 스크롤)
    inline void showNotice (juce::Component& origin, const juce::String& title, const juce::String& message,
                            const juce::StringArray& list = {},
                            juce::MessageBoxIconType icon = juce::MessageBoxIconType::InfoIcon)
    {
        constexpr int noticeListRows = 8;      // 목록이 한 번에 보여 주는 최대 줄 수
        constexpr int noticeListWidth = 280;   // AlertWindow 최소 폭 350 의 80 % (커스텀 칸은 폭의 10 % 에서 시작)
        constexpr float noticeListBrighter = 0.3f;   // 목록 바탕 = 알림창 바탕보다 밝은 회색 (같은 색이면 목록 칸이 구분되지 않는다)

        std::unique_ptr<juce::Component> content;

        if (! list.isEmpty())
        {
            auto box = std::make_unique<LeftClickOnly<juce::TextEditor>>();
            box->setFont (juce::FontOptions (style::noticeListSize));
            box->setMultiLine (true, true);
            box->setReadOnly (true);
            box->setCaretVisible (false);
            box->setPopupMenuEnabled (false);   // 입력칸 오른쪽 클릭 메뉴는 쓰지 않는다 (마우스 규칙)
            box->setScrollbarsShown (true);
            box->setWantsKeyboardFocus (false);   // Esc 는 알림창이 받는다
            box->setMouseClickGrabsKeyboardFocus (false);
            box->setColour (juce::TextEditor::backgroundColourId,
                            juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::AlertWindow::backgroundColourId).brighter (noticeListBrighter));
            box->setText (list.joinIntoString ("\n"), false);

            const int rows = juce::jmin (list.size(), noticeListRows);
            const auto border = box->getBorder();
            const int height = juce::roundToInt (box->getFont().getHeight() * (float) rows)
                             + border.getTopAndBottom() + box->getTopIndent() * 2;
            box->setSize (noticeListWidth, height);
            content = std::move (box);
        }

        auto* alert = new LeftClickAlertWindow (title, message, modalAnchor (origin), { { "OK", 0 } },
                                                icon, std::move (content), true);
        alert->enterModalAbove (nullptr);
    }

    // 모달 창 (설정, Save, Preset Browser, Open Source). 제목 표시줄 끌기는 왼쪽 클릭만.
    //  - 기본: 내용물의 버튼으로만 닫는다 (제목 표시줄 X 없음, Esc·OS 창 닫기 요청 무시)
    //  - closable (Preset Browser, Open Source): X / Esc / OS 창 닫기 요청도 닫는 버튼(closeButton)을 누른 것과 같다
    // parent 가운데에 뜨고, 내용물이 창을 찾아 exitModalState 를 부르면 닫히면서 스스로 삭제된다
    struct ModalWindow final : public LeftClickOnly<juce::DialogWindow>,
                               public OwnedModal
    {
        ModalWindow (const juce::String& title, std::unique_ptr<juce::Component> content, juce::Component* parent,
                     juce::Button& closeButtonInContent, bool canClose)
            : LeftClickOnly (title,
                             parent != nullptr ? parent->getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId)
                                               : style::modalFallbackBackground,
                             false,   // ESC 는 escapeKeyPressed 가 받는다 (닫기 버튼 단축키로 걸면 입력칸의 Esc 취소에도 닫힌다)
                             true,    // 별도 창
                             parent != nullptr ? juce::Component::getApproximateScaleFactorForComponent (parent) : 1.0f),
              OwnedModal (parent, canClose),
              closeButton (closeButtonInContent)
        {
            setContentOwned (content.release(), true);
            centreAroundComponent (parent, getWidth(), getHeight());
            setResizable (false, false);
            setUsingNativeTitleBar (false);   // JUCE 타이틀바를 써야 닫기 버튼을 없앨 수 있음
            setTitleBarButtonsRequired (closable ? juce::DocumentWindow::closeButton : 0, false);
            setWantsKeyboardFocus (closable);   // ESC 를 받는다
        }

        ~ModalWindow() override { releaseAbove (*this); }

        // 내용물의 닫는 버튼 (Close / Cancel) 이 하는 일을 그대로
        void pressClose() override
        {
            if (closeButton.onClick != nullptr)
                closeButton.onClick();
        }

        void closeButtonPressed() override { requestClose(); }               // ② (OS 창 닫기 요청 ④ 도 JUCE 가 여기로 보낸다)
        bool escapeKeyPressed() override   { return requestClose(); }        // ③

        // closeButton = 내용물 안의 닫는 버튼 (Close / Cancel)
        static void show (const juce::String& title, std::unique_ptr<juce::Component> content, juce::Component* parent,
                          juce::Button& closeButton, bool canClose = false)
        {
            // 이 창이 닫히기 전에는 아래 화면을 조작할 수 없음 (닫히면 창은 스스로 삭제)
            auto* window = new ModalWindow (title, std::move (content), parent, closeButton, canClose);
            keepAbove (*window, parent);   // 띄운 창 위에 붙여 둔다 (WindowOrder.h)
            window->enterModalState (true, nullptr, true);
        }

        // 내용물 안에서: 자기가 든 모달 창을 닫는다
        static void close (juce::Component& content, int result = 0)
        {
            if (auto* window = content.findParentComponentOfClass<juce::DialogWindow>())
                window->exitModalState (result);
        }

    private:
        juce::Button& closeButton;   // 내용물이 가진다 (창이 내용물을 가지므로 창보다 오래 산다)
    };

    // 파일 쓰기 결과 알림 (설정창 Save 의 audio-device.xml). 앱 전체에 상태 하나:
    // 성공하다가 실패로 바뀔 때만 경고 한 번. 실패가 이어지는 동안은 다시 띄우지 않고, 쓰기가 성공하면 다음 실패에 또 띄운다.
    // 시작·종료 때의 쓰기와 settings.json(볼륨)은 알리지 않는다
    inline void reportWriteResult (juce::Component& origin, bool ok, const juce::File& file)
    {
        static bool failing = false;

        if (ok)
        {
            failing = false;
            return;
        }

        if (failing)
            return;

        failing = true;
        showAlert (origin, "Could not save file",
                   file.getFullPathName() + "\n\nCheck disk space and folder permissions. Changes may be lost.",
                   { { "OK", 0 } });
    }

    // 초기화 경고: File not found 창과 같은 모양. [Reset] / [Cancel] 버튼으로만 닫힌다 (ESC, X 없음).
    // Reset 을 누르면 onReset 을 부른다. 프로그램 창 가운데에 띄운다.
    // 리셋 단계 (CLAUDE.md 6절):
    //   큰 리셋   = 씬 여러 개가 한꺼번에 바뀜 (프리셋 이름 메뉴 Reset, Scene Reset) -> 항상 이 경고. 이름 끝에 말줄임표.
    //               메뉴면 구분선 아래, 버튼이면 바 위아래를 꽉 채움
    //   중간 리셋 = 한 씬 안에서 값 여러 개 (씬 메뉴 Reset, Param Reset, Level Reset) -> 경고 없음 (의도한 동작일 가능성이 큼).
    //               버튼이면 큰 리셋 높이의 2/3
    //   작은 리셋 = 값 하나 (노브·슬라이더 더블클릭) -> 경고 없음
    inline void showResetWarning (juce::Component& origin, const juce::String& title, const juce::String& message,
                                  std::function<void()> onReset)
    {
        showAlert (origin, title, message, { { "Reset", 1 }, { "Cancel", 0 } }, [onReset] (int result)
        {
            if (result == 1 && onReset != nullptr)
                onReset();
        });
    }

    // root 화면에서 띄운 모달(위에 겹쳐 띄운 것까지)을 위에서부터 모두 닫는다: 각자 닫는 버튼(Close / Cancel / OK)을 누른 것과 같음.
    // 종료(Quit)에서도 부른다 (StandaloneWindow).
    // 프로그램 화면이 지워질 때 부른다 (s·p 같음: StandaloneWindow / PluginWindow 소멸자).
    // 플러그인 창을 닫으면 호스트가 Editor 를 지운다 (Logic AU v2 확인, 다시 열면 새 Editor 와 새 창):
    // 남겨 두면 다시 연 플러그인 창에 가려지고, 버튼을 눌러도 지워진 화면에는 닿지 않는다
    inline void closeModals (juce::Component& root)
    {
        const auto shownFrom = [&root] (juce::Component* c)
        {
            while (c != nullptr)
            {
                if (c == &root || root.isParentOf (c))
                    return true;

                // c 를 든 모달 창으로 올라가 그 창을 띄운 곳으로 (모달 안에서 띄운 모달: Settings -> Open Source 등)
                auto* p = c;
                while (p != nullptr && dynamic_cast<OwnedModal*> (p) == nullptr)
                    p = p->getParentComponent();

                auto* modal = dynamic_cast<OwnedModal*> (p);
                c = modal != nullptr ? modal->owner.getComponent() : nullptr;
            }

            return false;
        };

        auto& manager = *juce::ModalComponentManager::getInstance();
        juce::Array<juce::Component::SafePointer<juce::Component>> found;

        for (int i = 0; i < manager.getNumModalComponents(); ++i)
            if (shownFrom (manager.getModalComponent (i)))
                found.add (manager.getModalComponent (i));

        for (auto& modal : found)   // 0 = 맨 위
        {
            if (modal == nullptr || ! modal->isCurrentlyModal())
                continue;

            if (auto* owned = dynamic_cast<OwnedModal*> (modal.getComponent()))
                owned->pressClose();
            else
                modal->exitModalState (0);
        }
    }
}
