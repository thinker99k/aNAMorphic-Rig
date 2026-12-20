#include "MainView.h"

#include "AppPaths.h"
#include "library/LibraryImport.h"
#include "ui/edit/PresetBrowserModal.h"
#include "ui/edit/PresetSaveModal.h"
#include "ui/edit/SettingsModal.h"
#include "ui/parts/Modal.h"

namespace ar
{
    MainView::MainView (juce::AudioDeviceManager* dm, Processor& p)
        : deviceManager (dm),
          processor (p),
          engine (p.getEngine()),
          model (p.getModel()),
          topBar (model),
          editView (model, dm, p),
          liveView (model, engine)
    {
        topBar.onUndo = [this] { model.undo(); };
        topBar.onRedo = [this] { model.redo(); };
        topBar.onPresetStep = [this] (int delta) { stepPreset (delta); };
        topBar.onBrowser = [this]
        {
            // Ignore 면 모달이 뜨기 전에 편집을 버린다 (안 고르고 닫아도 돌아오지 않는다)
            runGuarded ([this] { PresetBrowserModal::show (model, this); }, true);
        };
        // 새 프리셋 = 내장 Default 상태 (파일 없음). 새로 여니 Ignore 여도 따로 버릴 것이 없다
        topBar.onNewPreset = [this] { runGuarded ([this] { model.loadBuiltInPreset(); }, false); };
        topBar.onSave = [this] { openSaveDialog(); };
        topBar.onPresetReset = [this] { model.resetPreset(); };
        topBar.onSettingsClicked = [this] { openSettings(); };

        editView.onTunerClicked = [this] { openTuner(); };
        editView.onRefresh = [this]
        {
            editView.refreshLibrary();
            showNotice (*this, "Library Refresh", "Library refreshed.");
        };

        // [SPECTRUM] begin (테스트용) 실행 인자 --spectrum 을 줬을 때만 Map 오른쪽 위에 버튼
        if (! model.isPlugin() && juce::JUCEApplicationBase::getCommandLineParameterArray().contains ("--spectrum"))
            editView.showSpectrumButton ([this] { openSpectrum(); });
        // [SPECTRUM] end

        bottomBar.inputKnob.onValueChanged  = [this] (float db) { model.setInputGainDb (db); };
        bottomBar.outputKnob.onValueChanged = [this] (float db) { model.setOutputGainDb (db); };

        // 볼륨 저장은 드래그가 끝났을 때 한 번만
        bottomBar.inputKnob.onDragEnded  = [this] { model.saveAppSettings(); };
        bottomBar.outputKnob.onDragEnded = [this] { model.saveAppSettings(); };

        bottomBar.muteButton.onClick = [this]
        {
            model.setOutputMuted (! model.isOutputMuted());
            updateVolumeKnobs();
            updateMuteButton();
        };

        // 화면 전환: Live 는 늘 저장된 상태로만 들어간다 (Ignore 면 편집을 버리고). Live 의 이전 / 다음은 EditTopBar ◀ ▶ 와 같은 경로
        editView.onLiveClicked = [this] { runGuarded ([this] { model.setView (Model::View::live); }, true); };
        liveView.onLiveOff     = [this] { model.setView (Model::View::edit); };
        liveView.onPresetStep  = [this] (int delta) { stepPreset (delta); };

        addAndMakeVisible (topBar);
        addAndMakeVisible (editView);
        addAndMakeVisible (liveView);
        addAndMakeVisible (bottomBar);
        liveView.setVisible (false);   // Edit 모양으로 만든 뒤 아래에서 모델의 모드로 맞춘다

        updateVolumeKnobs();
        updateMuteButton();

        model.addChangeListener (this);

        startTimerHz (30);
        setSize (minWidth, minHeight);

        // 플러그인은 창을 닫았다 열 때마다 화면을 새로 만든다: 닫기 전 화면 상태와 모델의 모드 그대로.
        // 화면 상태를 먼저 (Edit 화면이 보이는 동안 맞춘다. Live 로 숨으면 Selector 가 갱신을 멈춘다)
        setViewState (processor.viewState);
        showView (model.getMode().view);

        processor.captureView = [this] { return getViewState(); };
        // 덩어리를 받으면 (setState) 그 상태로 처음 들어가는 것과 같다: 같은 모드여도 다시 들어간다 (CLAUDE.md 6절 모드 진입 때 다시 읽기)
        processor.applyView = [this] (const juce::var& state)
        {
            setViewState (state);
            showView (model.getMode().view, true);
        };
    }

    MainView::~MainView()
    {
        processor.viewState = getViewState();
        processor.captureView = nullptr;
        processor.applyView = nullptr;

        libraryImports.removeAllJobs (true, 10000);   // 대기 작업 취소, 진행 중 복사는 버퍼 경계에서 정리 (Model 로더와 같게 최대 10초)
        model.removeChangeListener (this);
    }

    void MainView::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        showView (model.getMode().view);

        // 덩어리를 받았을 때 (Model::setState): 볼륨과 MUTE 는 따로 알리지 않으므로 여기서 맞춘다
        updateVolumeKnobs();
        updateMuteButton();
    }

    void MainView::updateVolumeKnobs()
    {
        bottomBar.inputKnob.setValueDb (model.getInputGainDb());
        bottomBar.outputKnob.setValueDb (model.getOutputGainDb());   // MUTE 중에도 노브 값 그대로 (풀면 돌아올 크기)
        bottomBar.setOutputEnabled (! model.isOutputSilenced());      // 출력이 막혀 있으면 (MUTE, 튜너 중에는 튜너 뮤트) OUT 노브·dB 칸·미터 비활성
    }

    juce::var MainView::getViewState() const
    {
        return editView.getViewState();
    }

    void MainView::setViewState (const juce::var& state)
    {
        editView.setViewState (state);
    }

    //==============================================================================
    void MainView::runGuarded (std::function<void()> action, bool discard)
    {
        if (! model.isModified())
            return action();

        juce::Component::SafePointer<MainView> safeThis (this);

        showAlert (*this, "Unsaved Changes",
                   "Preset \"" + model.getPresetName() + "\" has unsaved changes.",
                   { { "Save", 1 }, { "Ignore", 2 }, { "Cancel", 0 } },
                   [safeThis, run = std::move (action), discard] (int result)
                   {
                       if (safeThis == nullptr || result == 0)
                           return;

                       if (result == 1)
                           return safeThis->openSaveDialog (run);

                       if (discard)
                           safeThis->model.discardEdits();

                       run();
                   });
    }

    void MainView::openSaveDialog (std::function<void()> afterSave)
    {
        PresetSaveModal::show (model, this, [then = std::move (afterSave)] (bool saved)
        {
            if (saved && then != nullptr)
                then();
        });
    }

    // 목적지는 지금(경고가 뜨기 전) 목록의 이웃으로 정한다. 다른 프리셋을 여니 Ignore 여도 따로 버릴 것이 없다
    void MainView::stepPreset (int delta)
    {
        if (const auto target = model.neighbourPreset (delta))
            runGuarded ([this, name = *target] { model.loadPreset (name); }, false);
    }

    // [SPECTRUM] begin (테스트용)
    void MainView::openSpectrum()
    {
        if (spectrumWindow == nullptr)
        {
            spectrumWindow = std::make_unique<SpectrumWindow> (engine);

            // 처음 열 때: 메인 창 바로 아래에 들어가면 거기, 아니면 메인 창 가운데
            const auto mainBounds = getTopLevelComponent()->getScreenBounds();
            const juce::Rectangle<int> below (mainBounds.getX(), mainBounds.getBottom() + 8,
                                              spectrumWindow->getWidth(), spectrumWindow->getHeight());
            const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (mainBounds);

            if (display != nullptr && display->userBounds.contains (below.toFloat()))
                spectrumWindow->setBounds (below);
            else
                spectrumWindow->centreAroundComponent (this, spectrumWindow->getWidth(), spectrumWindow->getHeight());
        }

        // 이미 있으면(숨겨져 있든 보이든) 새로 만들지 않고 앞으로 가져온다
        spectrumWindow->setVisible (true);
        spectrumWindow->toFront (true);
    }
    // [SPECTRUM] end

    void MainView::openSettings()
    {
        if (deviceManager == nullptr)
            return;

        juce::Component::SafePointer<MainView> safeThis (this);

        SettingsModal::show (*deviceManager, this, [safeThis] (bool saved)
        {
            if (safeThis != nullptr && saved)
                safeThis->model.deviceChanged();
        });
    }

    // Edit 모드에서만 받는다. 받은 항목은 모두 처리하고 결과를 알린다 (폴더, 다른 파일도 실패로 보여 준다)
    bool MainView::isInterestedInFileDrag (const juce::StringArray&)
    {
        return ! model.isLive();
    }

    void MainView::filesDropped (const juce::StringArray& files, int x, int y)
    {
        // MainView 만 파일 드롭 대상이다. 제목 표시줄은 부모 DocumentWindow 영역.
        if (model.isLive() || ! getLocalBounds().contains (x, y) || isCurrentlyBlockedByAnotherModalComponent())
            return;

        const auto namDirectory = paths::namDir();
        const auto irDirectory = paths::irDir();
        juce::Component::SafePointer<MainView> safeThis (this);

        libraryImports.addJob ([files, namDirectory, irDirectory, safeThis]
        {
            auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob();
            auto imported = importLibraryFiles (files, namDirectory, irDirectory, [job] { return job->shouldExit(); });
            if (imported.cancelled || job->shouldExit())
                return;

            // SafePointer 는 이 UI 콜백에서만 검사한다 (작업 스레드는 UI 에 접근하지 않는다).
            juce::MessageManager::callAsync ([safeThis, result = std::move (imported)]
            {
                if (safeThis != nullptr)
                    safeThis->libraryImported (result);
            });
        });
    }

    // 드롭 한 번에 결과 알림 하나: 성공 x / 실패 y, 실패가 있으면 그 이름 목록
    void MainView::libraryImported (const LibraryImportResult& result)
    {
        editView.addLibraryFiles (result.imported);

        for (const auto& file : result.imported)
            model.reloadFile (file);   // 같은 이름을 덮어써 지금 쓰는 블록이 있으면 새 내용으로

        const int succeeded = result.imported.size(), failed = result.failed.size();
        juce::StringArray lines;

        if (succeeded > 0)
            lines.add (juce::String (succeeded) + " imported");
        if (failed > 0)
            lines.add (juce::String (failed) + " failed");

        // 성공만 = 정보, 실패가 하나라도 있으면 (일부 실패, 실패만) 경고 아이콘
        showNotice (*this, "Library Import", lines.joinIntoString ("\n"), result.failed,
                    failed > 0 ? juce::MessageBoxIconType::WarningIcon : juce::MessageBoxIconType::InfoIcon);
    }

    void MainView::updateMuteButton()
    {
        // 상태의 주인은 Model. 버튼 토글 상태는 보여주기만 한다 (켜짐 표시 주황, 색은 BottomBar).
        // 튜너가 켜져 있는 동안은 MUTE 가 쓰이지 않으므로 비활성 (켜짐 상태는 그대로, 표시만 감춘다)
        bottomBar.muteButton.setToggleState (model.isOutputMuted(), juce::dontSendNotification);
        bottomBar.muteButton.setEnabled (! model.isTunerOn());
    }

    void MainView::timerCallback()
    {
        bottomBar.update (engine.takeInputPeak(), processor.getCpuLoad(), engine.takeOutputPeak());
    }

    void MainView::paint (juce::Graphics& g)
    {
        g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));


    }

    void MainView::resized()
    {
        constexpr int bottomBarHeight = 62;   // 노브 호 위 여백 9 px, 몸통 아래 여백 7 px (BottomBar.cpp topExtra 참고)

        auto area = getLocalBounds();

        bottomBar.setBounds (area.removeFromBottom (bottomBarHeight));
        liveView.setBounds (area);   // EditTopBar 자리까지. 보이는 쪽만 그려진다

        topBar.setBounds (area.removeFromTop (40));

        editView.setBounds (area);
        liveView.setBarHeight (area.getHeight() / 8);   // EditFootBar 와 같은 높이 (EditView::resized)
    }

    // 모드에 들어갈 때 그 모드 화면이 표시할 값을 Model 에서 다시 읽고 튜너를 끈다 (enter / leave).
    // reenter = 덩어리를 받았을 때: 지금과 같은 모드여도 다시 들어간다
    void MainView::showView (Model::View view, bool reenter)
    {
        if (view == shownView && ! reenter)
            return;

        shownView = view;
        const bool live = (view == Model::View::live);

        if (live)
        {
            editView.cancelEditing();   // 열려 있던 Copy/Swap 모드, 이름 편집을 끝낸다
            liveView.enter();           // 튜너 꺼짐
        }
        else
        {
            liveView.leave();           // 튜너 끄기 (무음 해제)

            if (tunerWindow != nullptr && tunerWindow->isCurrentlyModal())
                tunerWindow->close();   // Edit 튜너도 끈 채로 (덩어리를 받을 때만 열려 있을 수 있다)
        }

        topBar.setVisible (! live);
        editView.setVisible (! live);
        liveView.setVisible (live);
    }

    void MainView::openTuner()
    {
        // 튜너가 열려 있는 동안 출력은 엔진이 무음으로 한다 (MUTE 버튼·출력 노브는 그대로)
        editView.setTunerActive (true);
        tunerWindow = std::make_unique<TunerWindow> (engine, model, this, [this] { editView.setTunerActive (false); });   // X / ESC 로 닫혀도
    }
}
