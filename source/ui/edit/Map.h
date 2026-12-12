#pragma once

#include "model/Model.h"
#include "ui/parts/Controls.h"
#include "ui/parts/Mouse.h"
#include "ui/parts/Style.h"
#include "ui/edit/Tile.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace ar
{
    // 화면 상단: Map (직렬/병렬 체인).
    //   [IN] --- [블록1] ---+--- [블록2] ---[⚙]--- [OUT]      갈라지는 곳 = 선만, [⚙] = 합류 버튼 (누르면 선택, 끌면 합류 지점 이동)
    //                       └--- [블록3] ----┘
    // IN / OUT 은 표시만 (고를 수 없다): Settings 에서 골라 지금 열려 있는 장치 채널 번호. 열린 채널이 없으면 블록의 로딩 실패와 같은 빨간 빗금.
    // 블록 추가·교체·이동은 끌어 놓기로 (Selector 항목 → Map, Map 블록 → 다른 자리). 놓을 자리 규칙은 Strip 참고.
    // 커서 밑 놓을 자리는 결과 미리보기 (드래그앤드롭 연산): 들어갈 자리 = 블록을 반투명하게, 비는 자리 = 블록 없이 테두리 흔적만. 다른 블록은 당기지 않는다.
    // 블록 수 제한 없음. 넘치면 가로 스크롤.
    // 선택된 블록의 파일명이 블록보다 길면 이름 칸 안에서 왼쪽으로 흘러간다 (멈춤 → 흐름 → 멈춤 → 처음으로, 반복).
    class Map final : public juce::Component,
                            private juce::ChangeListener,
                            private juce::Timer
    {
    public:
        // 플러그인은 장치가 없다 (nullptr): IN / OUT 채널을 프로세서의 버스에서 읽는다
        Map (Model& model, juce::AudioDeviceManager* deviceManager, const juce::AudioProcessor& processor);
        ~Map() override;

        // 편집 화면이 숨겨진 동안(Live 모드) 변경 알림으로 다시 만들지 않는다. 다시 켜면 한 번 다시 만든다
        void setUpdatesPaused (bool paused);

        // [SPECTRUM] 오른쪽 위 고정 [Spectrum] 버튼을 보이고 누르면 onClick (실행 인자 --spectrum 일 때만 부른다)
        void showSpectrumButton (std::function<void()> onClick);   // [SPECTRUM]

        // Edit Stomp 모드에서 Map 블록을 Selector·EditFootBar 쪽으로 끌면 EditFootBar 로 가는 것 (EditView 가 EditFootBar 와 이어 준다). 화면 좌표.
        //  markAt: 그쪽이면 떼면 일어날 일 (추가 + / 대체 ↔ / none = 아무 일 없음), 아니면 nullopt (Map 규칙 그대로).
        //          그쪽에서 떼면 블록은 지워지지 않고 EditFootBar 가 받는다
        //  image : Stomp 칸 모양 끄는 그림
        struct StompDrag
        {
            std::function<std::optional<style::tile::DragMark> (juce::Point<int>)> markAt;
            std::function<juce::Image (juce::uint64 slotId, style::tile::DragMark)> image;
        };
        StompDrag stompDrag;

        // 화면이 직접 가진 값 (Processor::viewState): { "scroll": 가로 스크롤 위치 (px) }
        juce::var getViewState() const;
        void setViewState (const juce::var&);

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        class Tile;
        class MergeButton;
        class Strip;

        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void timerCallback() override;   // 흘러가는 파일명 다시 그리기 (흘러갈 블록이 있을 때만 돈다)
        void rebuild();

        // 흘러가는 위치를 처음으로 되돌리는 기준: 선택 블록, 그 파일, 프리셋, 씬
        struct MarqueeKey
        {
            juce::uint64 slotId = 0;
            juce::File file;
            int preset = 0, scene = 0;

            bool operator== (const MarqueeKey& o) const
            {
                return slotId == o.slotId && file == o.file && preset == o.preset && scene == o.scene;
            }
        };

        Model& model;
        juce::AudioDeviceManager* deviceManager;   // IN / OUT 에 보일 열린 채널 번호 (장치가 바뀌면 다시 읽는다). 플러그인은 nullptr
        const juce::AudioProcessor& processor;     // 플러그인의 IN / OUT 채널 수 (호스트가 정한 버스)
        juce::Viewport viewport;
        // 왼쪽 위 고정 문구 (스크롤 안 됨, 클릭 통과). 선택된 블록 기준, 위에서부터 오류 → 경고
        //  오류(빨강) = 블록 로딩 실패. 경고(노랑) = NAM 모델 샘플레이트 ≠ 장치 샘플레이트
        juce::Label errorLabel, warningLabel;
        LeftClickOnly<juce::TextButton> spectrumButton { "Spectrum" };   // [SPECTRUM] 오른쪽 위 고정, 평소에는 숨김
        std::unique_ptr<Strip> strip;
        juce::uint64 shownSelectedId = 0;   // 선택이 바뀌었을 때만 그 블록이 보이도록 스크롤
        MarqueeKey marqueeKey;
        juce::uint32 marqueeStartMs = 0;
        bool updatesPaused = false;
        HighlightRepaint highlightRepaint { *this, [this] { return model.getHighlightStart(); } };   // Undo / Redo 강조가 사라지는 동안

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Map)
    };
}
