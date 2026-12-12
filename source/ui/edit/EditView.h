#pragma once

#include "model/Model.h"
#include "ui/edit/Selector.h"
#include "ui/edit/Map.h"
#include "ui/edit/ParamBar.h"
#include "ui/edit/EditFootBar.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ar
{
    // 편집 화면 (EditTopBar 와 BottomBar 사이)
    //  ┌──────────────────────────────────────────────┐
    //  │ Map   : Map (3/8)                   │
    //  ├──────────────────────────────────────────────┤
    //  │ ParamBar    : 선택 블록 파라미터 (1/8)         │
    //  ├──────────────────────────────────────────────┤
    //  │ Selector : Selector (3/8)               │
    //  ├──────────────────────────────────────────────┤
    //  │ EditFootBar : [1]…[8] (1/8)                    │
    //  └──────────────────────────────────────────────┘
    // 끌어 놓기의 컨테이너: Selector → Map, Map 안 블록 이동, EditFootBar 칸끼리, Map 블록 → EditFootBar Stomp 칸 (Stomp 모드).
    // 끌기 시작·끝을 EditFootBar 에 알려 놓을 수 있는 칸을 보이게 하고, Map 블록이 Selector 높이 아래로 오면 EditFootBar 로 가는 것으로 본다
    class EditView final : public juce::Component,
                           public juce::DragAndDropContainer
    {
    public:
        EditView (Model& model, juce::AudioDeviceManager* deviceManager, const juce::AudioProcessor& processor);

        std::function<void()> onLiveClicked;    // EditFootBar 의 Live 버튼
        std::function<void()> onTunerClicked;   // EditFootBar 의 Tuner 버튼
        std::function<void()> onRefresh;        // Selector 의 Refresh 버튼 (nam / ir 을 디스크에서 다시 읽는다)
        void setTunerActive (bool active) { footBar.setTunerActive (active); }

        void refreshLibrary() { selector.refreshLibrary(); }                                          // Refresh: NAM / IR 전체 재스캔
        void addLibraryFiles (const juce::Array<juce::File>& files) { selector.addFiles (files); }   // 드롭 가져오기

        void showSpectrumButton (std::function<void()> onClick) { map.showSpectrumButton (std::move (onClick)); }   // [SPECTRUM]

        void cancelEditing() { footBar.cancelEditing(); }   // EditFootBar 의 씬 이름 편집을 끝낸다

        // 화면이 직접 가진 값 (Processor::viewState): { "map": Map, "selector": Selector }. ParamBar 와 EditFootBar 는 가진 값이 없다
        juce::var getViewState() const;
        void setViewState (const juce::var&);

        void resized() override;
        void visibilityChanged() override;   // 숨겨진 동안(Live 모드) 무거운 갱신을 멈추고, 다시 보이면 한 번 맞춘다

    private:
        void dragOperationStarted (const juce::DragAndDropTarget::SourceDetails&) override;
        void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override;

        Map map;
        ParamBar paramBar;
        Selector selector;
        EditFootBar footBar;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditView)
    };
}
