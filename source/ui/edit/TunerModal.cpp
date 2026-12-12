#include "TunerModal.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Modal.h"
#include "ui/parts/WindowOrder.h"
#include "ui/parts/Style.h"

namespace ar
{
    namespace
    {
        // 배치 (내용물 420 x 270 안의 좌표). 게이지는 도면 크기 그대로 (값 상자 자리 pitchArea 가 맞도록)
        constexpr int contentWidth = 420, contentHeight = 270;   // 제목 표시줄은 JUCE 기본 26 (다른 창·모달과 같다)
        const juce::Rectangle<int> gaugeBounds  { 8, 8, TunerGauge::panelWidth, TunerGauge::panelHeight };

        constexpr int pixelsPerHz = 2;   // 값 상자를 위아래로 끌 때 1 Hz 당 픽셀 (위 = 올림)

        // M (튜너 뮤트): 오른쪽 아래, cents 글자 줄(게이지 y 208 ~ 232)과 가운데를 맞춘다
        constexpr int muteSize = 28;
        const juce::Rectangle<int> muteBounds { contentWidth - 12 - muteSize, 8 + 220 - muteSize / 2, muteSize, muteSize };
    }

    TunerWindow::TunerWindow (AudioEngine& engine, Model& model, juce::Component* parent, std::function<void()> onClosed)
        : LeftClickOnly ("Tuner",
                         parent != nullptr ? parent->getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId)
                                           : style::tunerModalFallbackBackground,
                         false,   // ESC 는 escapeKeyPressed 가 받는다 (닫기 버튼 단축키로 걸면 값 입력칸의 Esc 취소에도 닫힌다)
                         true,    // 별도 창 (Modal.h 모달 창)
                         parent != nullptr ? juce::Component::getApproximateScaleFactorForComponent (parent) : 1.0f),
          OwnedModal (parent, true),   // X / Esc / OS 창 닫기 요청으로 닫힌다
          dialog (*new TunerModal (engine, model))
    {
        dialog.onClosed = std::move (onClosed);

        setUsingNativeTitleBar (false);
        setContentOwned (&dialog, true);
        setResizable (false, false);
        setTitleBarButtonsRequired (juce::DocumentWindow::closeButton, false);   // X 만
        setWantsKeyboardFocus (true);   // ESC 를 받는다
        centreAroundComponent (parent, getWidth(), getHeight());

        // 모달: 닫기 전에는 메인 창을 조작할 수 없다. 버튼 설정(위)이 창(peer)을 다시 만들므로 반드시 그 뒤에 (ModalWindow::show 와 같은 순서).
        // 창은 주인이 들고 있으므로 닫혀도 스스로 지우지 않는다. 포커스도 가져와 바로 ESC 를 받는다
        keepAbove (*this, parent);   // 띄운 창 위에 붙여 둔다 (WindowOrder.h)
        enterModalState (true, nullptr, false);
    }

    void TunerWindow::close()
    {
        dialog.close();
        exitModalState (0);
        releaseAbove (*this);   // 숨긴 채 붙어 있으면 띄운 창이 앞으로 올 때 다시 나타날 수 있다
        setVisible (false);
    }

    void TunerWindow::closeButtonPressed()
    {
        requestClose();
    }

    bool TunerWindow::escapeKeyPressed()
    {
        return requestClose();   // DialogWindow 기본 동작(숨기기만)이 아니라 튜너도 끈다
    }

    TunerModal::TunerModal (AudioEngine& e, Model& m)
        : engine (e),
          model (m)
    {
        addAndMakeVisible (gauge);

        // 기준음 값: 클릭하면 Hz 숫자를 직접 입력 (Enter 또는 바깥 클릭 = 적용, Esc = 취소). 범위 밖은 끝 값으로
        //          위아래로 끌면 값이 바뀐다 (끌었으면 Label 이 입력 칸을 열지 않는다). 끌기는 mouseDown / mouseDrag 에서
        //          게이지의 음 이름 왼쪽에 글자만 (Logic 튜너처럼 상자 테두리 없음)
        pitchLabel.setJustificationType (juce::Justification::centred);
        pitchLabel.setFont (juce::FontOptions (style::tunerTextSize));
        pitchLabel.setColour (juce::Label::textColourId, style::tunerPitchText);
        pitchLabel.setEditable (true, false, false);
        pitchLabel.onEditorShow = [this]
        {
            if (auto* ed = pitchLabel.getCurrentTextEditor())
            {
                ed->setPopupMenuEnabled (false);   // 입력칸의 오른쪽 클릭 메뉴는 쓰지 않는다 (마우스 규칙)
                ed->setInputRestrictions (3, "0123456789");   // 예: 442
                ed->setJustification (juce::Justification::centred);
                ed->setText (juce::String (model.getTunerPitchHz()), false);
                ed->selectAll();
            }
        };
        pitchLabel.onTextChange = [this] { pitchTyped(); };
        pitchLabel.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        pitchLabel.addMouseListener (this, false);
        addAndMakeVisible (pitchLabel);

        updatePitchLabel();

        // 튜너 뮤트 (Edit): 켜짐 = 출력 무음 (MUTE 대신 이 값. Model::applyOutput). 누를 때마다 settings.json 에 저장
        style::setIndicatorColours (muteButton, style::tunerMuteOnFill, style::tunerMuteOn);
        disableHoverHighlight (muteButton);
        muteButton.setToggleState (model.getTunerMute (Model::View::edit), juce::dontSendNotification);
        muteButton.onClick = [this]
        {
            model.setTunerMute (Model::View::edit, ! model.getTunerMute (Model::View::edit));
            muteButton.setToggleState (model.getTunerMute (Model::View::edit), juce::dontSendNotification);
        };
        addAndMakeVisible (muteButton);

        setSize (contentWidth, contentHeight);

        model.setTunerOn (true);
        startTimerHz (TunerAnalyzer::refreshHz);
    }

    TunerModal::~TunerModal()
    {
        stopTimer();

        // close() 를 거치지 않고 지워질 때만 (창이 통째로 지워질 때). 이미 닫힌 튜너를 다시 열면 MainView 가 새 튜너를 먼저 만들고
        // 옛 것을 지우므로, 여기서 늘 끄면 방금 켠 새 튜너를 꺼 버린다
        if (! closed)
            model.setTunerOn (false);
    }

    void TunerModal::close()
    {
        if (closed)
            return;

        closed = true;
        auto callback = onClosed;

        stopTimer();
        model.setTunerOn (false);   // 출력 무음은 다시 MUTE 가 정한다 (페이드는 엔진이 한다)

        if (callback)
            callback();
    }

    void TunerModal::pitchTyped()
    {
        const auto typed = pitchLabel.getText().retainCharacters ("0123456789");

        if (typed.isNotEmpty())
        {
            setPitchHz (typed.getIntValue());
            model.saveAppSettings();   // 입력을 마치면 바로 저장 (끌기 끝과 같이)
        }
        else
            updatePitchLabel();   // 빈 값이면 원래 값으로 되돌려 보인다
    }

    void TunerModal::setPitchHz (int hz)
    {
        model.setTunerPitchHz (hz);   // 범위 밖은 Model 이 끝 값으로
        updatePitchLabel();
    }

    void TunerModal::updatePitchLabel()
    {
        pitchLabel.setText (juce::String (model.getTunerPitchHz()) + " Hz", juce::dontSendNotification);
    }

    void TunerModal::timerCallback()
    {
        gauge.setState (analyzer.update (engine, model.getTunerPitchHz()));
    }

    // 값 상자 끌기 (pitchLabel 의 마우스 이벤트를 받는다). 왼쪽 버튼만, 입력 중에는 무시
    void TunerModal::mouseDown (const juce::MouseEvent& e)
    {
        if (e.eventComponent == &pitchLabel && isLeftClick (e))
            dragStartHz = model.getTunerPitchHz();
    }

    void TunerModal::mouseDrag (const juce::MouseEvent& e)
    {
        if (e.eventComponent != &pitchLabel || ! isLeftClick (e) || pitchLabel.isBeingEdited())
            return;

        setPitchHz (dragStartHz - e.getDistanceFromDragStartY() / pixelsPerHz);
    }

    void TunerModal::mouseUp (const juce::MouseEvent& e)
    {
        if (e.eventComponent == &pitchLabel && isLeftClick (e) && e.mouseWasDraggedSinceMouseDown() && ! pitchLabel.isBeingEdited())
            model.saveAppSettings();
    }

    void TunerModal::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    }

    void TunerModal::resized()
    {
        gauge.setBounds (gaugeBounds);

        pitchLabel.setBounds (TunerGauge::pitchArea() + gaugeBounds.getPosition());   // 게이지 위에 겹친다
        muteButton.setBounds (muteBounds);
    }
}
