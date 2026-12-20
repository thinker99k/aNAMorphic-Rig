#pragma once

#include "engine/AudioEngine.h"
#include "engine/Block.h"
#include "engine/param/common/BlockParams.h"
#include "library/PresetLibrary.h"

#include <juce_events/juce_events.h>

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace ar
{
    // 어디서 도는가. Standalone = 우리 앱, plugin = 호스트 안.
    // 플러그인은 settings.json 을 읽지도 쓰지도 않는다: 모델이 가진 것 전부를 호스트가 달라 할 때 덩어리로 넘긴다 (getState / setState)
    enum class Host { standalone, plugin };

    // 체인 편집 상태 (메시지 스레드 전용).
    //
    // 체인 = IN → 직렬/병렬 트리 → OUT. 본 줄은 블록과 병렬이 섞인 목록, 병렬은 위/아래 두 갈래(각각 블록 1개 이상)와
    // 합류(Merge). 병렬은 한 단계만 (갈래 안에 병렬 없음), 갈래는 반드시 다시 합쳐진다.
    //
    // 씬: 프리셋마다 8개. 씬은 블록별 On/Off·파라미터, 병렬 갈래별 On/Off·레벨, 이름을 가진다.
    //
    // Stomp: 프리셋마다 8칸. 칸마다 블록 하나를 묶는다 (Bind, 프리셋에 저장). 한 블록이 여러 칸에 묶일 수 있다 (Copy).
    //  Stomp 모드에서 묶인 블록의 On/Off 는 씬 값과 무관한 Stomp 상태 (저장하지 않음, Stomp 모드에 들어갈 때·묶을 때 지금 씬 값으로 시작)
    //  - 현재 씬 번호는 프리셋에 저장한다 (Save 한 때의 씬으로 열린다). 씬만 바꾼 것은 편집이 아니다 (* 아님)
    //  - 씬 편집(On/Off, 복사/교환/초기화/이름)은 편집이다
    //
    // 블록 파라미터(NAM EQ / IR 컷)는 블록마다, 씬별 값(On/Off 와 같다). 블록을 옮기면 따라가고, 교체하면 기본값
    //
    // 작업본은 메모리에만 있다. 디스크(preset/{이름}.json)에는 savePreset 으로만 쓴다 (자동 저장 없음).
    // UI 는 Model 만 보고 편집하고, Model 은 변경될 때마다
    //  1) 저장 안 한 편집이 있다고 표시하고 (isModified, 화면의 *)
    //  2) 오디오 엔진에 새 Chain 을 넘기고
    //  3) ChangeBroadcaster 로 UI 에 알린다.
    class Model final : public juce::ChangeBroadcaster
    {
    public:
        static constexpr int numScenes = 8;
        static constexpr int numStomps = 8;
        static constexpr int maxSceneNameLength = 16;   // 글자(코드 포인트) 수

        static constexpr std::array<bool, numScenes> allScenesOn()
        {
            std::array<bool, numScenes> on {};
            on.fill (true);
            return on;
        }

        struct Slot
        {
            juce::uint64 id = 0;                 // 슬롯 고유 번호 (비동기 로딩 결과를 찾을 때 사용)
            BlockType type = BlockType::None;
            juce::File file;                     // None 이면 비어 있고, NAM / IR 이면 항상 지정되어 있다
            std::array<bool, numScenes> on = allScenesOn();   // 씬별 On/Off: 블록을 옮기거나 종류가 바뀌어도 블록에 남는다
            std::array<std::vector<float>, numScenes> paramValues;   // 씬별 블록 파라미터 (BlockParams::specs 순서, 없는 종류면 비어 있다)
            std::array<bool, numStomps> stomps {};   // 이 블록이 묶인 Stomp 칸 (블록을 옮기거나 종류가 바뀌어도 블록에 남는다)
            std::shared_ptr<BlockParams> params; // 지금 씬의 파라미터 값 (DSP 가 같은 객체를 읽는다. 없는 종류면 nullptr). 교체하면 새 객체

            std::shared_ptr<Block> dsp;          // 소리를 내는 DSP (없으면 통과). 새 파일을 로딩하는 동안은 옛 DSP 를 그대로 둔다
            bool loading = false;
            juce::String error;
            int loadGeneration = 0;              // 늦게 도착한 옛 로딩 결과를 버리기 위함
            int sharedLoad = 0;                  // 덩어리에서 되살린 블록: 같은 번호끼리 DSP 하나를 같이 쓴다 (0 = 없음, 로딩이 끝나면 0)
        };

        // 병렬 갈래 레벨 (dB, 씬별). mergeMinDb 이하 = -inf
        static constexpr float mergeMinDb = -60.0f;
        static constexpr float mergeMaxDb = 0.0f;
        static constexpr float mergeDefaultDb = -3.0f;   // 병렬을 만들 때, Level Reset, 씬 Reset

        // 병렬 하나: 위(0) / 아래(1) 두 갈래와 합류. 갈래 Off = 그 갈래 무음 (블록 Off 의 바이패스와 다르다)
        struct Parallel
        {
            juce::uint64 id = 0;                                    // 슬롯과 같은 번호 공간
            std::array<std::vector<Slot>, 2> branches;              // 둘 다 비지 않는다
            std::array<std::array<bool, numScenes>, 2> branchOn;    // 씬별 갈래 On/Off
            std::array<std::array<float, numScenes>, 2> levelDb;    // 씬별 갈래 레벨
            std::shared_ptr<Merge> merge;                           // 두 갈래를 합치는 DSP
        };

        using Item = std::variant<Slot, Parallel>;   // 본 줄의 한 칸

        // 트리 안의 자리. branch < 0 이면 본 줄의 item 번째, 아니면 item 번째 병렬의 branch 갈래 안 index 번째.
        // 넣을 자리로 쓸 때는 그 번째 앞 (item / index 가 목록 크기면 맨 뒤)
        struct Place
        {
            int item = 0;
            int branch = -1;
            int index = 0;
        };

        Model (AudioEngine& engine, Host host);
        ~Model() override;

        bool isPlugin() const noexcept { return host == Host::plugin; }

        // 플러그인 상태 덩어리의 "model" (호스트 프로젝트에 들어간다) = 모델이 가진 것 전부:
        // 프리셋 이름, *, 볼륨, MUTE, 튜너 기준음, 모드, Stomp On/Off, 선택, 작업본 내용, Undo / Redo 이력.
        // 플러그인은 꺼지지 않는 Standalone 이다: 프로젝트를 다시 열면 닫기 전 그대로 (Undo 도 바로 되도록 이력의 블록까지 미리 로딩).
        // setState 는 덩어리의 이름과 * 를 그대로 믿는다 (라이브러리와 비교하지 않는다). JSON 객체가 아니면 아무것도 바꾸지 않는다
        juce::var getState() const;
        void setState (const juce::var& state);

        // 프리셋. 이름이 프리셋을 가리키는 유일한 값이고 파일명에만 있다 (PresetLibrary).
        // 내장 프리셋 = 코드에 든 프리셋 (파일이 아니라 목록에 없다. 같은 이름의 파일이 있어도 다른 프리셋)
        static constexpr const char* builtInPresetName = "Default";

        const PresetLibrary& getPresets() const noexcept { return presets; }
        void refreshPreset();   // 디스크의 preset/ 를 다시 읽는다 (Preset Browser 의 Refresh). 작업본은 건드리지 않는다

        bool isBuiltInPreset() const noexcept { return presetBuiltIn; }
        int getPresetSerial() const noexcept { return presetSerial; }   // 프리셋을 열 때마다 달라진다 (같은 프리셋을 다시 열어도)
        const juce::String& getPresetName() const noexcept { return presetName; }
        const juce::String& getPresetCharacter() const noexcept { return presetCharacter; }
        const juce::String& getPresetInstrument() const noexcept { return presetInstrument; }
        // 저장 안 한 편집이 있다 (씬만 바꾼 것은 편집이 아니다). 내장 Default 는 파일이 없는 상태라 늘 그렇다 (저장 안 하면 사라짐)
        bool isModified() const noexcept { return modified || presetBuiltIn; }

        void loadPreset (const juce::String& name);   // 메모리의 목록에서 연다. 목록에 없는 이름이면 내장 프리셋
        void loadBuiltInPreset();
        void loadStartPreset();          // 앱 시작: settings.json 의 마지막 프리셋. 목록에 없으면 이름순 첫 프리셋, 프리셋이 없으면 내장
        void discardEdits();             // 저장 안 한 편집 버리기 (* 와 Undo 가 사라진다)

        // ◀ ▶ 가 갈 프리셋 (이름순 이웃, 끝에서 돌지 않는다). 내장 프리셋에서는 ▶ = 첫 프리셋, ◀ 없음
        std::optional<juce::String> neighbourPreset (int delta) const;

        // 그 이름의 프리셋이 이미 있는가 (지금 열려 있는 프리셋 포함, 대소문자 무시). Save 모달의 덮어쓰기 확인
        bool isPresetName (const juce::String& name) const;

        // 작업본을 그 이름에 쓴다. 없는 이름 = 새 프리셋 (옛 것은 남는다), 있는 이름 = 덮어쓰기.
        // 써지면 작업본이 그 프리셋이 되고 * 와 Undo 를 비운다. 못 쓰면 false, 아무것도 바뀌지 않는다
        bool savePreset (const juce::String& name, const juce::String& character, const juce::String& instrument);

        // 프리셋 파일을 휴지통으로 보낸다. 열려 있는 프리셋이면 이름순 다음 -> 없으면 이전 -> 없으면 내장 프리셋을 연다.
        // 못 보내면 false, 아무것도 바뀌지 않는다
        bool deletePreset (const juce::String& name);

        void resetPreset();   // 블록 없음, 기본 씬으로 (이름·Character·Instrument 는 그대로). 크로스페이드

        // 모드 = 화면 {Edit, Live} x 연주 {Scene, Stomp} 네 가지. 둘은 따로 바뀐다.
        // 파일에 저장하지 않고 앱 시작 때 (Edit, Scene). 프리셋을 바꾸거나 Preset Reset 해도 그대로 (플러그인은 덩어리에 넣는다)
        enum class View { edit, live };
        enum class PlayMode { scene, stomp };

        struct Mode
        {
            View view = View::edit;
            PlayMode play = PlayMode::scene;
        };

        const Mode& getMode() const noexcept { return mode; }
        bool isLive() const noexcept { return mode.view == View::live; }
        bool isStompMode() const noexcept { return mode.play == PlayMode::stomp; }
        void setView (View);              // 알림만 (화면 전환은 MainView 가 알림을 받아서)
        void setPlayMode (PlayMode);      // Stomp 로 들어가면 묶인 블록의 Stomp 상태를 지금 씬 값으로

        // 입력/출력 볼륨 (dB, 프리셋과 무관. Standalone 은 settings.json, 플러그인은 덩어리에 저장). UI 재구성을 막기 위해 변경 알림은 보내지 않는다
        float getInputGainDb() const noexcept  { return inputGainDb; }
        float getOutputGainDb() const noexcept { return outputGainDb; }
        void setInputGainDb (float db);
        void setOutputGainDb (float db);   // 값만 바꾼다 (MUTE 를 푸는 길은 MUTE 버튼 하나. MUTE 중에는 출력 노브가 비활성)
        void saveAppSettings();             // 볼륨 노브·튜너 기준음 끌기가 끝났을 때, 기준음 입력 적용 때 settings.json 에 저장 (플러그인은 아무것도 안 한다)

        // 출력 뮤트 (BottomBar MUTE): settings.json 에 저장하지 않고 프리셋을 바꿔도 유지된다. 뮤트 중에도 outputGainDb 는 원래 값.
        // 튜너가 켜져 있는 동안은 쓰이지 않는다 (켜짐 상태만 그대로 두었다가 튜너를 끄면 다시 적용)
        bool isOutputMuted() const noexcept { return outputMuted; }
        void setOutputMuted (bool shouldBeMuted);
        // 출력이 지금 막혀 있다 (OUT 노브·dB 칸·미터 비활성): 튜너가 켜져 있으면 그 모드의 튜너 뮤트, 아니면 MUTE (applyOutput 과 같은 판단)
        bool isOutputSilenced() const noexcept { return tunerOn ? getTunerMute (mode.view) : outputMuted; }

        // 튜너 (Edit = 튜너 모달, Live = LiveFootBar 튜너 스위치). 켜져 있는 동안 출력 무음은 MUTE 대신 그 모드의 튜너 뮤트로 정한다.
        // 튜너는 저장하지 않는다 (늘 꺼진 채로 시작). 켜고 끌 때 변경 알림 (BottomBar MUTE 흐리게)
        bool isTunerOn() const noexcept { return tunerOn; }
        void setTunerOn (bool shouldBeOn);

        // 튜너 뮤트: Edit / Live 따로, 기본 true. 볼륨과 같은 곳에 저장 (settings.json editTunerMute / liveTunerMute, 플러그인은 덩어리)
        bool getTunerMute (View view) const noexcept { return view == View::live ? liveTunerMute : editTunerMute; }
        void setTunerMute (View view, bool shouldMute);   // settings.json 에도 바로 저장

        // 튜너 A4 기준음 (Hz 정수, 볼륨과 같은 곳에 저장). settings.json 저장 시점은 볼륨과 같다 (노브 드래그 끝, 앱 종료)
        static constexpr int tunerPitchMinHz = 410, tunerPitchMaxHz = 470, tunerPitchDefaultHz = 440;
        int getTunerPitchHz() const noexcept { return tunerPitchHz; }
        void setTunerPitchHz (int hz);   // 범위 밖은 끝 값으로

        // 체인 편집 (블록 개수 제한 없음: CPU 가 버티는 만큼). 블록과 병렬은 id 로 가리킨다
        const std::vector<Item>& getChain() const noexcept { return chain; }
        const Slot* findSlot (juce::uint64 id) const;
        const Parallel* findParallel (juce::uint64 id) const;
        std::optional<Place> findPlace (juce::uint64 slotId) const;   // 블록의 자리

        // 선택은 블록 하나 또는 병렬(합류) 하나. 하나를 고르면 다른 쪽은 풀린다 (IN / OUT 은 표시만, 고를 수 없다)
        juce::uint64 getSelectedSlotId() const noexcept { return selectedSlotId; }
        const Slot* getSelectedSlot() const { return findSlot (selectedSlotId); }
        juce::uint64 getSelectedParallelId() const noexcept { return selectedParallelId; }
        void selectSlot (juce::uint64 id);   // 0 = 미선택 (Map 빈 바탕 클릭)
        void selectParallel (juce::uint64 id);

        // 편집 (모두 * 표시 + 크로스페이드 + 알림). 자리가 바뀌는 블록은 새 인스턴스로 다시 로딩하고, 준비될 때까지 옛 소리 유지
        void insertBlock (Place where, BlockType type, const juce::File& file);   // where 에 새 블록을 넣고 선택한다
        void addParallel (juce::uint64 belowSlotId, BlockType type, const juce::File& file);   // 본 줄 블록 아래에 새 블록 → 병렬
        void moveBlock (juce::uint64 slotId, Place where);   // where 는 옮기기 전 트리 기준 (먼저 넣고 나중에 지운다)
        void moveBlockBelow (juce::uint64 slotId, juce::uint64 belowSlotId);   // 본 줄 블록 아래로 옮겨 병렬 (먼저 넣고 나중에 지운다)
        void swapBlocks (juce::uint64 slotId, juce::uint64 otherSlotId);       // 두 블록 자리 맞바꾸기 (씬별 값은 블록을 따라간다, 둘 다 새 인스턴스)
        // 합류 지점 옮기기: delta > 0 이면 병렬 바로 뒤 본 줄 블록을 delta 개 위 갈래 끝으로 넣고,
        // delta < 0 이면 위 갈래 끝 블록을 -delta 개 병렬 바로 뒤 본 줄로 뺀다. 위 갈래는 블록 1개 이상, 다른 병렬은 넘지 못한다
        void moveMerge (juce::uint64 parallelId, int delta);
        // 합류 버튼의 씬별 갈래 값: 남거나 원래 있던 합류 버튼은 값 유지, 새로 생긴 합류 버튼은 기본값 (사용자 눈에 병렬 = 합류 버튼)
        // 이어붙이기: 바로 뒤가 병렬이면 위 갈래는 위끼리, 아래 갈래는 아래끼리 이어 병렬 하나로. 합류 버튼이 남는 뒤 병렬의 값
        bool canJoinParallel (juce::uint64 parallelId) const;
        void joinParallel (juce::uint64 parallelId);
        // 나누기 (이어붙이기의 역): 위 갈래 upperCount 개 / 아래 갈래 lowerCount 개 뒤에 합류+갈림을 넣어 병렬 둘로.
        // 두 갈래 모두 블록 사이여야 한다 (1 <= count < 갈래 길이). 뒤 병렬 = 원래 합류 버튼(값 유지), 앞 병렬 = 새 합류(기본값)
        void splitParallel (juce::uint64 parallelId, int upperCount, int lowerCount);
        void removeBlock (juce::uint64 slotId);   // 갈래가 비면 병렬 해제. 선택은 신호 흐름상 바로 앞 블록, 없으면(체인 맨 앞) 미선택
        // 현재 씬의 값만 바꾼다. Stomp 모드에서 묶인 블록이면 씬 값 대신 Stomp 상태 (저장·Undo 없음)
        void setOn (juce::uint64 slotId, bool shouldBeOn);
        bool isOn (const Slot& slot) const noexcept;   // 지금 소리의 On/Off (Stomp 모드의 묶인 블록 = Stomp 상태)

        // 씬 (index 0~7). 범위를 벗어나면 무시
        int getCurrentScene() const noexcept { return currentScene; }
        const juce::String& getSceneName (int scene) const { return sceneNames[(size_t) scene]; }
        void selectScene (int scene);                  // 편집이 아니다 (* 아님, Undo 없음)
        void copyScene (int source, int destination);  // 이름까지 모두 복사
        void swapScene (int source, int destination);  // 이름과 On/Off 를 맞바꾼다
        void resetScene (int scene);                   // 모두 On, 기본 이름
        void resetAllScenes();                         // 8개 씬 모두 resetScene
        void renameScene (int scene, const juce::String& name);

        // 블록을 짧게 부르는 이름 (Stomp 칸): 파일명 (확장자 없이), 미지정 블록은 "Empty"
        static juce::String shortName (const Slot& slot) { return slot.type == BlockType::None ? juce::String ("Empty") : slot.file.getFileNameWithoutExtension(); }

        // Stomp 칸 (index 0~7). 범위를 벗어나면 무시. 편집(Bind / Unbind / Copy / Swap / Reset)은 * 표시 + Undo
        const Slot* getStompSlot (int stomp) const;            // 그 칸에 묶인 블록 (없으면 nullptr)
        bool isStompOn (int stomp) const;                      // 묶인 블록의 지금 On/Off (묶인 게 없으면 false)
        void toggleStomp (int stomp);                          // 묶인 블록을 켜고 끈다 (같은 블록이 묶인 칸은 같이). Stomp 모드에서만
        void bindStomp (int stomp, juce::uint64 slotId);       // 그 칸에 있던 블록은 풀린다
        void unbindStomp (int stomp);
        void copyStomp (int source, int destination);          // destination 에 source 의 블록을 묶는다 (source 가 비었으면 destination 도 풀린다)
        void swapStomp (int source, int destination);
        void resetStomps();                                    // Stomp Reset: 8칸 모두 풀기

        // 지금 장치의 샘플레이트 (NAM 모델 레이트와 다르면 ParamBar 에 경고)
        double getDeviceSampleRate() const noexcept { return engine.getSampleRate(); }

        // 블록에 장치를 지정한다. None 이면 file 은 무시되고 비워진다. 블록별 값(on)은 그대로
        void assignBlock (juce::uint64 slotId, BlockType type, const juce::File& file);

        // 병렬 합류 (현재 씬의 값만 바꾼다). branch 0 = 위, 1 = 아래
        void setBranchOn (juce::uint64 parallelId, int branch, bool shouldBeOn);
        void setBranchLevel (juce::uint64 parallelId, int branch, float db, bool save = true);   // 슬라이더 드래그 중에는 save = false, 끝에 true
        void resetLevels (juce::uint64 parallelId);   // Level Reset: 현재 씬의 두 갈래를 mergeDefaultDb 로
        void resetBlockParams (juce::uint64 slotId);  // Param Reset: 블록의 현재 씬 파라미터를 기본값으로 (경고 없음, Undo 1단계)
        bool isBranchOn (const Parallel& p, int branch) const noexcept { return p.branchOn[(size_t) branch][(size_t) currentScene]; }
        float getBranchLevel (const Parallel& p, int branch) const noexcept { return p.levelDb[(size_t) branch][(size_t) currentScene]; }

        // 되돌리기 / 다시 하기 (프리셋마다 메모리에만, 프리셋을 바꾸면 비운다. 최대 maxUndoSteps 단계).
        // 대상: 블록·병렬·합류·On/Off·씬 편집·프리셋 리셋. 제외: 프리셋 전환, 볼륨 / MUTE, 씬 전환, 선택. Save 하면 비운다.
        // Undo = 그 편집 직전 상태와 직전 화면(씬·선택), Redo = 그 편집 직후 상태와 직후 화면. 사이에 고른 선택은 무관.
        // 소리는 다른 편집과 같이 크로스페이드
        static constexpr int maxUndoSteps = 100;
        // Undo / Redo 로 되돌아간 것 (UI 가 노란 테두리로 잠깐 강조). 편집 함수가 touch 로 정한 대상, 되돌아간 쪽 상태의 id
        struct Touched
        {
            std::vector<juce::uint64> slots {}, parallels {};   // Map 블록 타일 / 합류 버튼
            std::vector<int> params {};                         // 선택된 블록의 파라미터 번호 (ParamBar)
            bool power = false;                                 // 선택된 블록의 전원 (ParamBar [14])
            std::vector<int> branchPower {}, branchLevel {};    // 선택된 합류의 갈래 전원 / 레벨 (ParamBar)
            std::vector<int> scenes {};                         // 씬 버튼
            std::vector<int> stomps {};                         // Stomp 칸 버튼
        };

        const Touched& getHighlight() const noexcept { return highlight; }
        juce::uint32 getHighlightStart() const noexcept { return highlightStart; }   // Undo / Redo 한 때 (Time::getMillisecondCounter, 0 = 없음)

        bool canUndo() const noexcept { return ! undoStack.empty(); }
        bool canRedo() const noexcept { return ! redoStack.empty(); }
        void undo();
        void redo();

        // 로딩을 시작한 블록이 아직 소리에 들어가지 않았다 (그동안은 옛 소리). 어느 스레드에서나 읽는다:
        // 플러그인의 오프라인 바운스가 이것이 풀릴 때까지 기다린다 (Processor::processBlock)
        bool isLoadPending() const noexcept { return loadPending.load (std::memory_order_acquire); }

        // 오디오 장치(샘플레이트 등)가 바뀐 뒤 호출: 꺼진(Off) 블록까지 다시 준비
        void deviceChanged();

        // 라이브러리 파일의 내용이 바뀐 뒤 호출 (드롭 가져오기가 같은 이름을 덮어씀): 그 파일을 쓰는 블록을 새 내용으로 다시 로딩.
        // 경로는 그대로라 프리셋 편집이 아니다 (Undo·* 없음, 파라미터 유지). 되돌리기 이력도 파일 경로 단위로 새 내용을 쓴다
        void reloadFile (const juce::File& file);

        // 블록 파라미터 (현재 씬의 값). index 는 BlockParams::specs (slot.type) 순서, 스위치는 0 / 1
        float getParam (const Slot& slot, int index) const noexcept { return slot.paramValues[(size_t) currentScene][(size_t) index]; }
        void setParam (juce::uint64 slotId, int index, float value, bool save = true);   // 노브 드래그 중에는 save = false, 끝에 true. 드래그 한 번 = Undo 한 단계

    private:
        Slot* editSlot (juce::uint64 id);              // findSlot 의 수정용 (0 이나 없는 id 면 nullptr)
        Parallel* editParallel (juce::uint64 id);
        template <typename Fn> void forEachSlot (Fn&& fn);
        template <typename Fn> void forEachParallel (Fn&& fn);

        Slot makeSlot (BlockType type, const juce::File& file);
        Parallel makeParallel();
        juce::uint64 parallelOf (juce::uint64 slotId) const;   // 블록이 들어 있는 병렬 (본 줄이면 0)
        void setSelectedSlot (juce::uint64 id);   // 알림 없이 (편집 함수가 마지막에 한 번 알린다)
        bool isValidInsertPlace (const Place&) const;
        void insertSlot (Place where, Slot slot);
        bool canWrapInParallel (juce::uint64 belowSlotId) const;
        bool wrapInParallel (juce::uint64 belowSlotId, Slot lower);   // 본 줄 블록을 위 갈래, lower 를 아래 갈래로 하는 병렬로 바꾼다
        void eraseSlot (juce::uint64 slotId);   // 갈래가 비면 병렬 해제 (남은 갈래 블록은 본 줄로 옮겨 다시 로딩)
        void applyMerge (Parallel&, bool immediately = false);   // 현재 씬의 갈래 On/Off·레벨을 Merge 게인으로
        void mergeEdited (Parallel&);   // 합류 값 편집 후: DSP 반영, 이력, UI 알림

        // 씬별 값의 초기화·복사·교환 (값만 바꾼다. Undo·저장·DSP 반영·알림은 부르는 쪽이 한 번).
        // Level Reset, 씬 Reset / Copy / Swap, Scene Reset(씬 8개) 이 모두 이것을 쓴다. 씬별 값을 더하면 여기에만 더한다
        static void resetSceneValues (Slot&, size_t scene);
        static void resetParams (Slot&);   // 지금 종류의 새 파라미터 (8 씬 모두 기본값). 새 블록, 교체
        void applyParams (Slot&);          // 현재 씬의 파라미터 값을 DSP 가 읽는 값으로
        static void resetSceneValues (Parallel&, size_t scene);
        static void resetLevelValues (Parallel&, size_t scene);   // 합류 레벨만 (Level Reset)
        static void resetParamValues (Slot&, size_t scene);       // 블록 파라미터만 (Param Reset)
        static void copySceneValues (Slot&, size_t source, size_t destination);
        static void copySceneValues (Parallel&, size_t source, size_t destination);
        static void swapSceneValues (Slot&, size_t a, size_t b);
        static void swapSceneValues (Parallel&, size_t a, size_t b);

        // 덩어리를 쓰고 읽을 때만 넘긴다 (프리셋 파일은 nullptr): 블록·병렬의 id 와, 어느 블록들이 DSP·파라미터·합류 객체를 같이 쓰는지
        struct StateWriter;
        struct StateReader;

        static Slot readSlot (const juce::var& json, juce::uint64 id, StateReader* = nullptr);
        static juce::var writeSlot (const Slot&, StateWriter* = nullptr);
        static juce::var writeParallel (const Parallel&, StateWriter* = nullptr);
        static juce::Array<juce::var> writeItems (const std::vector<Item>&, StateWriter*);
        std::vector<Item> readItems (const juce::var& blocks, StateReader*);
        juce::uint64 idFor (const juce::var& json, StateReader*);   // 덩어리에 적힌 id 는 새 id 로 바꿔 쓴다 (같은 id 는 같은 새 id)

        struct Selection
        {
            juce::uint64 slot = 0, parallel = 0;
        };

        // 되돌리기 한 단계 = 돌아갈 상태 (Undo 쪽이면 편집 직전, Redo 쪽이면 편집 직후).
        // other* = 반대쪽(이 상태에서 다시 건너갈 쪽)의 화면 선택과 강조 대상
        struct Snapshot
        {
            std::vector<Item> chain;
            std::array<juce::String, numScenes> sceneNames;
            Selection selection, otherSelection;
            Touched touched, otherTouched;
            int scene = 0;   // 그 편집을 한 씬 (Undo / Redo 모두 이 씬으로)
        };

        Snapshot snapshot (int scene) const;
        static juce::var writeSnapshots (const std::vector<Snapshot>&, StateWriter&);
        std::vector<Snapshot> readSnapshots (const juce::var&, StateReader&);
        // 되돌리기 원칙: 값을 바꾸려는 조작을 했으면 값이 그대로여도 이력에 한 칸 (값을 비교하지 않는다).
        //  조작이 아닌 것(노브를 누르고 떼기만, 이름 편집 취소, 끌어서 자기 자리에 놓기 = src == dst)은 UI 가 편집 함수를 부르지 않는다
        //  - remember()   : 편집 함수가 바꾸기 직전에 부른다. 직전 상태를 잡아 두기만 한다 (이미 잡혀 있으면 = 드래그 중이면 그대로)
        //  - saveEdit()   : 편집이 끝났을 때. 잡아 둔 상태를 Undo 에 넣고 Redo 를 비운 뒤 * 표시 (디스크에는 쓰지 않는다)
        //  - 슬라이더·노브 드래그는 첫 값에서 잡고 끝(save)에서 닫으므로 한 번 끌기 = 한 단계 (제자리로 돌아와도 한 단계)
        void remember();
        void touch (Touched before, Touched after);                 // 편집 함수가 바꾼 대상 (편집 직전 상태 / 직후 상태의 id)
        void touch (const Touched& both) { touch (both, both); }
        void forgetEdit();                                           // 잡아 둔 편집을 버린다 (편집 함수가 조작을 할 수 없었던 경우)
        void saveEdit();
        Selection currentSelection() const { return { selectedSlotId, selectedParallelId }; }
        void step (std::vector<Snapshot>& from, std::vector<Snapshot>& to);

        void startLoading (Slot& slot);
        void startSharedLoads();   // 덩어리에서 되살린 블록 (작업본 + 이력) 을 번호마다 한 번씩 로딩
        void onSharedLoaded (int sharedLoad, std::shared_ptr<Block> block, juce::String error);
        void onLoaded (juce::uint64 slotId, int generation, std::shared_ptr<Block> block, juce::String error);
        void rebuildChain();
        juce::var presetToJson (StateWriter* = nullptr) const;            // 작업본 -> 프리셋 파일 내용
        void applyPresetJson (const juce::var&, StateReader* = nullptr);   // 프리셋 파일 내용 -> 작업본 (빈 값이면 블록 없는 기본 프리셋)
        void loadSettings();
        void saveSettings() const;
        void applyOutput();   // 출력 볼륨·MUTE·튜너 뮤트를 엔진에 (출력 무음을 정하는 곳은 여기 하나)
        void applySettingsJson (const juce::var&);   // 볼륨·튜너 기준음 (settings.json 과 덩어리가 같은 칸 이름)
        void changed();   // 이력 + 체인 재구성 + UI 알림
        void applyCurrentScene();   // 모든 DSP 의 On/Off 와 Merge 게인을 현재 씬 값으로
        void sceneEdited (int scene);   // 씬 편집 후: 현재 씬이면 DSP 반영, 이력, UI 알림
        void stompEdited();             // Stomp 편집 후: DSP 반영, 이력, UI 알림
        Slot* editStompSlot (int stomp);
        void syncStompStates();         // 묶인 칸의 Stomp 상태를 지금 씬 값으로

        static juce::String defaultSceneName (int scene) { return "Scene " + juce::String (scene + 1); }
        static juce::String sanitizeSceneName (const juce::var& value, int scene);

        AudioEngine& engine;
        const Host host;
        juce::ThreadPool loader { 1 };          // 모델/IR 로딩 전용 스레드

        PresetLibrary presets;
        void openPreset (const PresetLibrary::Entry* entry);   // nullptr = 내장 프리셋
        // 작업본을 통째로 바꾼다. state = 덩어리 (setState): 선택, Stomp On/Off, Undo / Redo 이력까지 되살린다
        void open (bool builtIn, const juce::String& name, const juce::var& json, bool isModified, const juce::var* state = nullptr);
        bool presetBuiltIn = true;
        int presetSerial = 0;
        juce::String presetName { builtInPresetName };
        juce::String presetCharacter, presetInstrument;
        bool modified = false;
        juce::String startPreset;               // settings.json 에서 읽은 마지막 프리셋 이름 (빈 글 = 내장)
        float inputGainDb = 0.0f, outputGainDb = 0.0f;
        bool outputMuted = false;               // loadPreset() 에서 초기화하지 않는다
        bool tunerOn = false;                   // 저장하지 않는다
        bool editTunerMute = true, liveTunerMute = true;
        int tunerPitchHz = tunerPitchDefaultHz;
        std::vector<Item> chain;
        juce::uint64 selectedSlotId = 0, selectedParallelId = 0;   // 0 = 선택 없음
        int currentScene = 0;
        Mode mode;                              // 파일에 저장하지 않는다
        std::array<bool, numStomps> stompOn {};   // Stomp 모드의 칸별 On/Off (파일에 저장하지 않는다)
        std::array<juce::String, numScenes> sceneNames;
        bool waitingForLoads = false;           // 로딩을 시작한 블록(프리셋 전환, 추가, 이동 등)이 다 준비될 때까지 옛 소리 유지
        std::atomic<bool> loadPending { false }; // 로딩 시작 ~ 그 결과를 엔진에 넘길 때까지 (isLoadPending)
        juce::uint64 nextId = 1;                // 슬롯과 병렬의 id (0 = 없음)
        int nextSharedLoad = 1;                 // Slot::sharedLoad 번호 (0 = 없음). 덩어리를 다시 받아도 겹치지 않게 계속 올라간다
        std::vector<Snapshot> undoStack, redoStack;
        std::optional<Snapshot> pendingUndo;    // remember() 로 잡아 둔 편집 직전 상태 (saveEdit 에서 닫는다)
        Touched pendingBefore, pendingAfter;    // touch() 로 정한 강조 대상
        Touched highlight;                      // 마지막 Undo / Redo 로 되돌아간 것
        juce::uint32 highlightStart = 0;

        JUCE_DECLARE_WEAK_REFERENCEABLE (Model)
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Model)
    };
}
