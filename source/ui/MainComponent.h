#pragma once

#include "processor/RigProcessor.h"
#include "ui/edit/EditView.h"
#include "ui/live/LiveView.h"
#include "ui/edit/SpectrumWindow.h"   // [SPECTRUM]
#include "ui/StatusBar.h"
#include "ui/edit/EditTopBar.h"
#include "tuner/TunerDialog.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace rig
{
    struct LibraryImportResult;

    // 화면 배치
    //  ┌──────────────────────────────────────────────┐
    //  │ EditTopBar : [Preset Browser][◀][▶] [번호|이름][Save] [Settings] │
    //  ├──────────────────────────────────────────────┤
    //  │ 중앙   : EditView or LiveView                 │
    //  ├──────────────────────────────────────────────┤
    //  │ StatusBar (62): [노브] IN | CPU | [MUTE] OUT [노브] │
    //  └──────────────────────────────────────────────┘
    //  StatusBar 는 두 모드에서 그대로. 그 위가 모드마다 바뀐다
    //   - Edit 모드: EditTopBar(40) + EditView = 패치맵 : 파라미터 바 : 블록 선택기 : EditFootBar = 3 : 1 : 3 : 1 (EditView.h 참고)
    //   - Live 모드: LiveView = LiveTopBar + 씬 패드 4 x 2 + LiveFootBar [튜너][Scene/Stomp][Live] (LiveView.h 참고)
    //   - 두 뷰는 파괴하지 않고 setVisible 로 하나만 보인다 (편집 상태 유지). Live 에서는 EditTopBar 도 숨긴다
    //   - Live 의 위·아래 줄 높이 = EditFootBar 높이 (EditView 높이의 1/8) 라, 모드를 바꿔도 Live 버튼이 같은 자리에 있다
    //
    // 저장 안 한 편집이 사라지는 동작 (프리셋 넘기기 ◀ ▶, Preset Browser 열기, Edit → Live, 종료) 앞에는 runGuarded 가
    // Save / Ignore / Cancel 을 묻는다. 그래서 Live 와 Preset Browser 는 늘 저장된 상태로만 들어간다
    class MainComponent final : public juce::Component,
                                public juce::FileDragAndDropTarget,
                                private juce::Timer,
                                private juce::ChangeListener
    {
    public:
        // Standalone 은 장치 관리자를 넘긴다. 플러그인(PluginEditor)은 nullptr: Settings 가 없다 (버튼은 EditTopBar 가 숨긴다)
        MainComponent (juce::AudioDeviceManager* deviceManager, RigProcessor& processor);
        ~MainComponent() override;

        // 창 크기 (고정)
        static constexpr int minWidth  = 1024;
        static constexpr int minHeight = 768;
        
        void paint (juce::Graphics&) override;
        void resized() override;

        // 외부 파일 드롭 (Edit 모드에서만): .nam / .wav 를 라이브러리로 가져오고 결과를 알린다 (LibraryImport.h)
        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

        // 창 닫기(X) / 시스템 종료 요청: 저장 안 한 편집이 있으면 묻고 끝낸다
        void requestQuit();

    private:
        // 저장 안 한 편집이 없으면 바로 action. 있으면 경고 (버튼으로만 닫힌다):
        //   Save   = Save 모달 -> 저장되면 action, 모달에서 Cancel 하면 전부 취소
        //   Ignore = 편집을 버리고 action (discard 면 저장된 프리셋을 메모리에서 다시 연 뒤. action 이 어차피 다른 프리셋을 열거나 끝내면 false)
        //   Cancel = 그대로
        // 목적지는 부르는 쪽이 경고가 뜨기 전에 정해 action 에 담는다
        void runGuarded (std::function<void()> action, bool discard);
        void openSaveDialog (std::function<void()> afterSave = nullptr);
        void stepPreset (int delta);   // 번호순 이웃 프리셋으로 (EditTopBar ◀ ▶, Live ◀ ▶)

        void showView (RigModel::View);   // EditTopBar + EditView ↔ LiveView (두 뷰는 파괴하지 않는다). 모드의 주인은 RigModel
        void timerCallback() override;
        void openSettings();
        void openSpectrum();   // [SPECTRUM]
        void updateMuteButton();   // 뮤트 상태(RigModel 소유)를 버튼 색으로 보여준다
        void updateVolumeKnobs();  // 볼륨 노브를 모델 값으로 (뮤트 중이면 출력 노브는 맨 아래)

        // 화면이 직접 가진 값 (RigProcessor::viewState 참고). 화면이 만들어질 때 읽어 맞추고, 지워질 때 프로세서에 맡긴다
        juce::var getViewState() const;
        void setViewState (const juce::var&);
        void changeListenerCallback (juce::ChangeBroadcaster*) override;   // 모델이 바뀌면 화면 모드
        void openTuner();          // 튜너 모달 열기 (닫기는 모달의 X / ESC). 열려 있는 동안 출력 무음 (AudioEngine::setTunerActive)
        void libraryImported (const LibraryImportResult&);   // 드롭 가져오기가 끝난 뒤 (메시지 스레드)

        juce::AudioDeviceManager* deviceManager;
        RigProcessor& processor;
        AudioEngine& engine;
        RigModel& model;

        EditTopBar topBar;
        EditView editView;
        LiveView liveView;
        StatusBar statusBar;   // 볼륨 노브와 MUTE 버튼도 여기 있다

        RigModel::View shownView = RigModel::View::edit;   // 지금 보이는 화면 (RigModel 의 모드를 따라간다)

        std::unique_ptr<TunerWindow> tunerWindow;   // 닫으면 숨기만 하고, 다음에 열 때 새로 만들거나 MainComponent 와 함께 지워진다

        std::unique_ptr<SpectrumWindow> spectrumWindow;   // [SPECTRUM] 비모달 창. 닫으면 숨기기만 하고 MainComponent 와 함께 지워진다

        juce::ThreadPool libraryImports { 1 };   // 외부 파일 복사만 순차 실행. 완료 알림은 메시지 스레드로

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
}
