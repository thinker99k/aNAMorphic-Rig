#include "Model.h"

#include "AppPaths.h"
#include "ValueSteps.h"
#include "engine/BlockFactory.h"

#include <map>
#include <tuple>

namespace ar
{
    namespace
    {
        // 목록 (작업본, 이력의 한 칸) 안의 모든 블록
        template <typename Fn>
        void forEachSlotIn (std::vector<Model::Item>& items, Fn&& fn)
        {
            for (auto& item : items)
            {
                if (auto* slot = std::get_if<Model::Slot> (&item))
                    fn (*slot);
                else
                    for (auto& branch : std::get<Model::Parallel> (item).branches)
                        for (auto& s : branch)
                            fn (s);
            }
        }

        bool isWholeNumber (const juce::var& v) { return v.isInt() || v.isInt64(); }
        bool isTrue (const juce::var& v)        { return v.isBool() && (bool) v; }

        juce::var idPair (juce::uint64 slot, juce::uint64 parallel)
        {
            auto obj = std::make_unique<juce::DynamicObject>();
            obj->setProperty ("slot", (juce::int64) slot);
            obj->setProperty ("parallel", (juce::int64) parallel);
            return juce::var (obj.release());
        }

        template <typename Values>
        juce::var numberList (const Values& values)
        {
            juce::Array<juce::var> list;

            for (const auto v : values)
                list.add ((juce::int64) v);

            return list;
        }

        juce::var writeTouched (const Model::Touched& t)
        {
            auto obj = std::make_unique<juce::DynamicObject>();
            obj->setProperty ("slots", numberList (t.slots));
            obj->setProperty ("parallels", numberList (t.parallels));
            obj->setProperty ("params", numberList (t.params));
            obj->setProperty ("power", t.power);
            obj->setProperty ("branchPower", numberList (t.branchPower));
            obj->setProperty ("branchLevel", numberList (t.branchLevel));
            obj->setProperty ("scenes", numberList (t.scenes));
            obj->setProperty ("stomps", numberList (t.stomps));
            return juce::var (obj.release());
        }

        std::vector<int> readNumbers (const juce::var& list)
        {
            std::vector<int> numbers;

            if (const auto* values = list.getArray())
                for (const auto& v : *values)
                    if (isWholeNumber (v))
                        numbers.push_back ((int) v);

            return numbers;
        }
    }

    // 같은 객체 = 같은 번호 (1 부터. 0 = 없음)
    struct Model::StateWriter
    {
        template <typename Map>
        static int number (Map& map, const typename Map::key_type& key)
        {
            return map.try_emplace (key, (int) map.size() + 1).first->second;
        }

        // DSP 는 그 파일·파라미터 객체로 로딩한 것까지 같아야 같은 번호 (새 파일을 로딩하는 동안은 옛 DSP 를 들고 있다)
        std::map<std::tuple<const Block*, const BlockParams*, juce::String>, int> loads;
        std::map<const BlockParams*, int> params;
        std::map<const Merge*, int> merges;
    };

    struct Model::StateReader
    {
        int& nextLoad;                                       // Model::nextSharedLoad
        std::map<juce::int64, juce::uint64> ids {};          // 덩어리의 id -> 새 id
        std::map<int, int> loads {};                         // 덩어리의 DSP 번호 -> Slot::sharedLoad
        std::map<int, std::shared_ptr<BlockParams>> params {};
        std::map<int, std::shared_ptr<Merge>> merges {};

        juce::uint64 idOf (const juce::var& saved) const
        {
            const auto found = isWholeNumber (saved) ? ids.find ((juce::int64) saved) : ids.end();
            return found != ids.end() ? found->second : 0;
        }

        std::vector<juce::uint64> idsOf (const juce::var& list) const
        {
            std::vector<juce::uint64> result;

            if (const auto* values = list.getArray())
                for (const auto& v : *values)
                    if (const auto id = idOf (v); id != 0)
                        result.push_back (id);

            return result;
        }

        Model::Touched touched (const juce::var& json) const
        {
            Model::Touched t;
            t.slots = idsOf (json.getProperty ("slots", {}));
            t.parallels = idsOf (json.getProperty ("parallels", {}));
            t.params = readNumbers (json.getProperty ("params", {}));
            t.power = isTrue (json.getProperty ("power", {}));
            t.branchPower = readNumbers (json.getProperty ("branchPower", {}));
            t.branchLevel = readNumbers (json.getProperty ("branchLevel", {}));
            t.scenes = readNumbers (json.getProperty ("scenes", {}));
            t.stomps = readNumbers (json.getProperty ("stomps", {}));
            return t;
        }
    };

    Model::Model (AudioEngine& e, Host h) : engine (e), host (h)
    {
        for (int i = 0; i < numScenes; ++i)
            sceneNames[(size_t) i] = defaultSceneName (i);

        presets.refresh();
        loadSettings();
    }

    Model::~Model()
    {
        saveSettings();   // 종료할 때 항상 저장 (드래그 끝 저장과 별개)
        loader.removeAllJobs (true, 10000);
    }

    //==============================================================================
    // 앱 전역 설정 : ~/Documents/aNAMorphic-Rig/settings.json  (JSON). Standalone 만 (플러그인은 읽지도 쓰지도 않는다)
    //
    //  { "version": 1, "inputGainDb": 0.0, "outputGainDb": -3.5, "tunerPitch": 440, "editTunerMute": true, "liveTunerMute": true,
    //    "preset": "Lead" }
    //  tunerPitch 가 숫자가 아니면 440, 범위 밖은 410 ~ 470 으로 자른다. editTunerMute / liveTunerMute 가 true / false 가 아니면 true
    //  preset = 마지막으로 열려 있던 프리셋 이름 (다음 시작 때 연다. 내장 프리셋이면 빈 글)

    void Model::loadSettings()
    {
        if (const auto file = paths::settingsFile(); host == Host::standalone && file.existsAsFile())
        {
            const auto json = juce::JSON::parse (file);
            applySettingsJson (json);
            startPreset = json.getProperty ("preset", {}).toString();
        }

        engine.setInputGainDb (inputGainDb);
        applyOutput();
    }

    void Model::applySettingsJson (const juce::var& json)
    {
        inputGainDb  = juce::jlimit (AudioEngine::inputMinDb, AudioEngine::inputMaxDb,
                                     (float) json.getProperty ("inputGainDb", 0.0));
        outputGainDb = juce::jlimit (AudioEngine::outputMinDb, AudioEngine::outputMaxDb,
                                     (float) json.getProperty ("outputGainDb", 0.0));

        const auto pitch = json.getProperty ("tunerPitch", {});

        if (pitch.isInt() || pitch.isDouble())
            setTunerPitchHz ((int) std::lround ((double) pitch));

        const auto boolOr = [] (const juce::var& v, bool fallback) { return v.isBool() ? (bool) v : fallback; };
        editTunerMute = boolOr (json.getProperty ("editTunerMute", {}), true);
        liveTunerMute = boolOr (json.getProperty ("liveTunerMute", {}), true);
    }

    void Model::saveSettings() const
    {
        if (host == Host::plugin)
            return;

        auto root = std::make_unique<juce::DynamicObject>();
        root->setProperty ("version", 1);
        root->setProperty ("inputGainDb", steps::roundTo (inputGainDb, steps::dbDecimals));    // float 꼬리 없이
        root->setProperty ("outputGainDb", steps::roundTo (outputGainDb, steps::dbDecimals));
        root->setProperty ("tunerPitch", tunerPitchHz);
        root->setProperty ("editTunerMute", editTunerMute);
        root->setProperty ("liveTunerMute", liveTunerMute);
        root->setProperty ("preset", presetBuiltIn ? juce::String() : presetName);

        // 소수 자릿수 0 = 필요한 만큼 (프리셋 파일과 같다)
        // 실패는 알리지 않는다 (Live 중에 노브를 놓을 때 경고가 뜨지 않게. 종료 때 다시 저장)
        paths::writeText (paths::settingsFile(), juce::JSON::toString (juce::var (root.release()), false, 0));
    }

    //==============================================================================
    // 프리셋 파일 : ~/Documents/aNAMorphic-Rig/preset/{이름}.json  (이름은 파일명에만. PresetLibrary)
    //  "character"  : "Clean" / "Drive" / "Hi-Gain" / "Fuzzy" / "Other", "instrument" : "Electric Guitar" / "Acoustic Guitar" /
    //                 "Electric Bass" / "Acoustic Bass" / "Other". 목록에 없는 값은 "Other"
    //  "scene"      : 열 때의 씬 1 ~ 8 (화면에 보이는 번호 그대로). 이상한 값은 1
    //  "sceneNames" : 씬 8개의 이름. 문자열이 아니거나 비면 "Scene n", 16자까지
    //  "blocks"     : 본 줄. 블록 또는 병렬. 블록이 없어도 정상
    //    블록   : "type" nam / ir / none (미지정 = 통과, "file" 은 ""), "file" = 뿌리 기준 path (구분 글자는 늘 '/', AppPaths.h),
    //             "on" = 씬별 On/Off 8개 (없거나 bool 이 아닌 값은 On), "stomp" = Stomp 칸 8개에 묶였는지 (없거나 bool 이 아닌 값은 안 묶임),
    //             "params" = 씬별 블록 파라미터 (NAM / IR 만). 이름은 각 종류의 specs + 공용 "outputDb". 없거나 이상한 값은 기본값, 숫자는 범위 안으로
    //    병렬   : "type" "parallel", "branches" = 위 / 아래 두 갈래. 갈래마다 "on" (씬별 갈래 On/Off, 이상하면 On),
    //             "level" (씬별 dB, 숫자가 아니면 -3, -60 ~ 0 으로 자름), "blocks" (블록만. 갈래 안 병렬은 버린다).
    //             갈래가 두 개가 아니면 병렬을 버리고, 블록이 없는 갈래가 있으면 남은 갈래 블록을 본 줄에 그대로 둔다
    //  씬별 값은 어디에 있든 길이 8 배열
    //
    //  {
    //    "version": 1,
    //    "character": "Drive",
    //    "instrument": "Electric Guitar",
    //    "scene": 1,
    //    "sceneNames": [ "Clean", "Scene 2", ... 8개 ],
    //    "blocks": [ { "type": "nam", "file": "nam/pack/drive.nam", "on": [ true, false, ... 8개 ], "stomp": [ false, ... 8개 ],
    //                  "params": { "gainDb": [ 0, ... 8개 ], ... } },
    //                { "type": "parallel",
    //                  "branches": [ { "on": [ true, ... 8개 ], "level": [ -3.0, ... 8개 ],
    //                                  "blocks": [ { "type": "nam", "file": "nam/clean.nam", "on": [ ... ] } ] },
    //                                { "on": [ ... ], "level": [ ... ],
    //                                  "blocks": [ { "type": "nam", "file": "nam/lead.nam", "on": [ ... ] } ] } ] },
    //                { "type": "ir", "file": "ir/cab.wav", "on": [ ... ], "stomp": [ ... ],
    //                  "params": { "lowCutOn": [ false, ... 8개 ], "lowCutHz": [ 100, ... 8개 ], ... } } ]
    //  }

    juce::String Model::sanitizeSceneName (const juce::var& value, int scene)
    {
        const auto name = value.isString() ? value.toString().trim().substring (0, maxSceneNameLength).trimEnd()
                                           : juce::String();
        return name.isNotEmpty() ? name : defaultSceneName (scene);
    }

    void Model::refreshPreset()
    {
        presets.refresh();
        sendChangeMessage();   // ◀ ▶ 의 이웃이 달라졌을 수 있다
    }

    void Model::loadStartPreset()
    {
        if (const auto* entry = presets.find (startPreset))
            openPreset (entry);
        else if (const auto first = presets.first())
            openPreset (presets.find (*first));
        else
            openPreset (nullptr);
    }

    void Model::loadPreset (const juce::String& name) { openPreset (presets.find (name)); }
    void Model::loadBuiltInPreset()                   { openPreset (nullptr); }

    void Model::discardEdits()
    {
        if (presetBuiltIn)
            loadBuiltInPreset();
        else
            loadPreset (presetName);
    }

    std::optional<juce::String> Model::neighbourPreset (int delta) const
    {
        if (presetBuiltIn)
            return delta > 0 ? presets.first() : std::nullopt;

        return delta < 0 ? presets.previous (presetName) : presets.next (presetName);
    }

    bool Model::isPresetName (const juce::String& name) const
    {
        return presets.find (name) != nullptr;
    }

    //==============================================================================
    // 플러그인 상태 덩어리의 "model" (호스트 프로젝트에 들어간다. JSON) = 모델이 가진 것 전부
    //
    //  { "name": "Lead", "modified": true, "inputGainDb": 0.0, "outputGainDb": -3.5, "muted": false, "tunerPitch": 440,
    //    "editTunerMute": true, "liveTunerMute": true, "view": "edit", "play": "scene", "stompOn": [8], "selection": { "slot": 3, "parallel": 0 },
    //    "preset": { 프리셋 파일과 같은 내용 }, "undo": [ 이력 ], "redo": [ 이력 ] }
    //  name     = 열려 있던 프리셋 이름 (내장 프리셋이면 빈 글. settings.json 의 "preset" 과 같다)
    //  modified = 저장 안 한 편집이 있었다 (화면의 *)
    //  볼륨·튜너 기준음·튜너 뮤트는 settings.json 과 같은 칸 이름, 같은 범위
    //  이력 한 칸 = { "blocks", "sceneNames", "scene", "selection", "otherSelection", "touched", "otherTouched" } (Snapshot)
    //  덩어리 안의 블록·병렬에는 프리셋 파일에 없는 칸이 더 있다 (StateWriter):
    //    id        = 선택·이력이 가리키는 번호
    //    dspRef    = 같은 번호끼리 DSP 하나를 같이 쓴다 (0 = 혼자). 이력의 블록은 대부분 작업본과 같은 DSP 다
    //    paramsRef = 같은 번호끼리 파라미터 객체 하나를,  mergeRef = 같은 번호끼리 합류 객체 하나를
    //  넣지 않는 것: 조작 도중의 상태 (끌고 있는 노브의 되돌리기 칸), Undo / Redo 뒤 잠깐 보이는 강조

    juce::var Model::getState() const
    {
        StateWriter writer;

        juce::Array<juce::var> stomps;
        for (const bool on : stompOn)
            stomps.add (on);

        auto root = std::make_unique<juce::DynamicObject>();
        root->setProperty ("name", presetBuiltIn ? juce::String() : presetName);
        root->setProperty ("modified", modified);
        root->setProperty ("inputGainDb", steps::roundTo (inputGainDb, steps::dbDecimals));
        root->setProperty ("outputGainDb", steps::roundTo (outputGainDb, steps::dbDecimals));
        root->setProperty ("muted", outputMuted);
        root->setProperty ("tunerPitch", tunerPitchHz);
        root->setProperty ("editTunerMute", editTunerMute);
        root->setProperty ("liveTunerMute", liveTunerMute);
        root->setProperty ("view", mode.view == View::live ? "live" : "edit");
        root->setProperty ("play", mode.play == PlayMode::stomp ? "stomp" : "scene");
        root->setProperty ("stompOn", stomps);
        root->setProperty ("selection", idPair (selectedSlotId, selectedParallelId));
        root->setProperty ("preset", presetToJson (&writer));
        root->setProperty ("undo", writeSnapshots (undoStack, writer));
        root->setProperty ("redo", writeSnapshots (redoStack, writer));
        return juce::var (root.release());
    }

    void Model::setState (const juce::var& state)
    {
        if (state.getDynamicObject() == nullptr)
            return;

        applySettingsJson (state);
        outputMuted = isTrue (state.getProperty ("muted", {}));   // 엔진에는 open 이 넘긴다
        mode.view = state.getProperty ("view", {}).toString() == "live" ? View::live : View::edit;
        mode.play = state.getProperty ("play", {}).toString() == "stomp" ? PlayMode::stomp : PlayMode::scene;

        const auto name = state.getProperty ("name", {}).toString();
        open (name.isEmpty(), name, state.getProperty ("preset", {}), isTrue (state.getProperty ("modified", {})), &state);
    }

    juce::var Model::writeSnapshots (const std::vector<Snapshot>& stack, StateWriter& writer)
    {
        juce::Array<juce::var> list;

        for (const auto& s : stack)
        {
            juce::Array<juce::var> names;
            for (const auto& name : s.sceneNames)
                names.add (name);

            auto obj = std::make_unique<juce::DynamicObject>();
            obj->setProperty ("blocks", writeItems (s.chain, &writer));
            obj->setProperty ("sceneNames", names);
            obj->setProperty ("scene", s.scene + 1);
            obj->setProperty ("selection", idPair (s.selection.slot, s.selection.parallel));
            obj->setProperty ("otherSelection", idPair (s.otherSelection.slot, s.otherSelection.parallel));
            obj->setProperty ("touched", writeTouched (s.touched));
            obj->setProperty ("otherTouched", writeTouched (s.otherTouched));
            list.add (juce::var (obj.release()));
        }

        return list;
    }

    std::vector<Model::Snapshot> Model::readSnapshots (const juce::var& json, StateReader& reader)
    {
        std::vector<Snapshot> stack;
        const auto* list = json.getArray();

        if (list == nullptr)
            return stack;

        // 블록을 먼저 모두 읽는다: 선택·강조가 가리키는 id 가 다른 칸에만 있을 수 있다
        for (const auto& entry : *list)
        {
            Snapshot s;
            s.chain = readItems (entry.getProperty ("blocks", {}), &reader);
            stack.push_back (std::move (s));
        }

        for (size_t k = 0; k < stack.size(); ++k)
        {
            const auto& entry = (*list)[(int) k];
            auto& s = stack[k];
            const auto* names = entry.getProperty ("sceneNames", {}).getArray();

            for (int i = 0; i < numScenes; ++i)
                s.sceneNames[(size_t) i] = sanitizeSceneName (names != nullptr ? (*names)[i] : juce::var(), i);

            const auto scene = entry.getProperty ("scene", {});
            s.scene = scene.isInt() && juce::isPositiveAndBelow ((int) scene - 1, numScenes) ? (int) scene - 1 : 0;

            const auto selection = [&reader, &entry] (const char* key)
            {
                const auto pair = entry.getProperty (key, {});
                return Selection { reader.idOf (pair.getProperty ("slot", {})), reader.idOf (pair.getProperty ("parallel", {})) };
            };

            s.selection = selection ("selection");
            s.otherSelection = selection ("otherSelection");
            s.touched = reader.touched (entry.getProperty ("touched", {}));
            s.otherTouched = reader.touched (entry.getProperty ("otherTouched", {}));
        }

        return stack;
    }

    void Model::openPreset (const PresetLibrary::Entry* entry)
    {
        if (entry != nullptr)
            open (false, entry->name, entry->json, false);
        else
            open (true, {}, {}, false);
    }

    void Model::open (bool builtIn, const juce::String& name, const juce::var& json, bool isModified, const juce::var* state)
    {
        presetBuiltIn = builtIn;
        ++presetSerial;
        presetName = builtIn ? juce::String (builtInPresetName) : name;
        modified = isModified;
        undoStack.clear();   // 되돌리기 이력은 프리셋마다 (프리셋을 바꾸면 비운다)
        redoStack.clear();
        forgetEdit();
        highlightStart = 0;
        selectedSlotId = selectedParallelId = 0;   // 프리셋은 미선택으로 연다

        StateReader reader { nextSharedLoad };
        applyPresetJson (json, state != nullptr ? &reader : nullptr);

        syncStompStates();   // Stomp 모드면 묶인 블록은 여는 씬 값으로 시작 (로딩 전에: 새 DSP 가 isOn 을 읽는다)

        if (state != nullptr)
        {
            // 덩어리: 닫기 전 그대로 (이력, 선택, Stomp On/Off)
            undoStack = readSnapshots (state->getProperty ("undo", {}), reader);
            redoStack = readSnapshots (state->getProperty ("redo", {}), reader);

            const auto selection = state->getProperty ("selection", {});
            const auto slotId = reader.idOf (selection.getProperty ("slot", {}));
            const auto parallelId = reader.idOf (selection.getProperty ("parallel", {}));
            selectedSlotId = findSlot (slotId) != nullptr ? slotId : 0;
            selectedParallelId = selectedSlotId == 0 && findParallel (parallelId) != nullptr ? parallelId : 0;

            if (const auto* stomps = state->getProperty ("stompOn", {}).getArray())
                for (int k = 0; k < numStomps; ++k)
                    if ((*stomps)[k].isBool())
                        stompOn[(size_t) k] = (bool) (*stomps)[k];
        }

        forEachSlot ([this] (Slot& slot) { applyParams (slot); });   // 로딩 전에: 새 DSP 가 준비할 때 이 값에서 시작한다

        if (state != nullptr)
            startSharedLoads();   // 작업본과 이력의 블록을 같이 (같은 DSP 를 쓰던 블록끼리는 한 번만)
        else
            forEachSlot ([this] (Slot& slot) { startLoading (slot); });

        // 새 프리셋의 Merge 는 아직 오디오 스레드가 쓰지 않으므로 바로 맞춘다
        forEachParallel ([this] (Parallel& p) { applyMerge (p, true); });

        // 뮤트 중이면 새 프리셋의 출력 값은 멤버에만 두고 엔진에는 계속 무음
        engine.setInputGainDb (inputGainDb);
        applyOutput();

        // 새 프리셋의 블록이 모두 준비(또는 실패)될 때까지 옛 프리셋 소리를 유지했다가 한 번에 크로스페이드
        waitingForLoads = true;
        rebuildChain();
        sendChangeMessage();
    }

    void Model::applyPresetJson (const juce::var& json, StateReader* reader)
    {
        presetCharacter = PresetLibrary::characterOf (json);
        presetInstrument = PresetLibrary::instrumentOf (json);

        const auto scene = json.getProperty ("scene", {});
        currentScene = scene.isInt() && juce::isPositiveAndBelow ((int) scene - 1, numScenes) ? (int) scene - 1 : 0;

        const auto* names = json.getProperty ("sceneNames", {}).getArray();

        for (int i = 0; i < numScenes; ++i)
            sceneNames[(size_t) i] = sanitizeSceneName (names != nullptr ? (*names)[i] : juce::var(), i);

        chain = readItems (json.getProperty ("blocks", {}), reader);
    }

    juce::uint64 Model::idFor (const juce::var& json, StateReader* reader)
    {
        const auto saved = json.getProperty ("id", {});

        if (reader == nullptr || ! isWholeNumber (saved))
            return nextId++;

        const auto [found, isNew] = reader->ids.try_emplace ((juce::int64) saved, nextId);

        if (isNew)
            ++nextId;

        return found->second;
    }

    // "blocks" 배열 -> 본 줄 (프리셋 파일, 덩어리의 작업본과 이력 한 칸이 같은 모양)
    std::vector<Model::Item> Model::readItems (const juce::var& json, StateReader* reader)
    {
        std::vector<Item> items;
        const auto* blocks = json.getArray();

        if (blocks == nullptr)
            return items;

        for (const auto& b : *blocks)
        {
            if (b.getProperty ("type", {}).toString() != "parallel")
            {
                items.emplace_back (readSlot (b, idFor (b, reader), reader));
                continue;
            }

            const auto* branches = b.getProperty ("branches", {}).getArray();
            if (branches == nullptr || branches->size() != 2)
                continue;   // 갈래가 두 개가 아니면 버린다

            auto parallel = makeParallel();

            if (reader != nullptr)
            {
                parallel.id = idFor (b, reader);

                if (const auto ref = b.getProperty ("mergeRef", {}); isWholeNumber (ref) && (int) ref > 0)
                    parallel.merge = reader->merges.try_emplace ((int) ref, parallel.merge).first->second;
            }

            for (size_t k = 0; k < 2; ++k)
            {
                const auto& branch = (*branches)[(int) k];
                const auto* on = branch.getProperty ("on", {}).getArray();
                const auto* level = branch.getProperty ("level", {}).getArray();

                for (int i = 0; i < numScenes; ++i)
                {
                    parallel.branchOn[k][(size_t) i] = on == nullptr || ! (*on)[i].isBool() || (bool) (*on)[i];

                    const auto v = level != nullptr ? (*level)[i] : juce::var();
                    parallel.levelDb[k][(size_t) i] = (v.isDouble() || v.isInt())
                                                          ? juce::jlimit (mergeMinDb, mergeMaxDb, (float) v)
                                                          : mergeDefaultDb;
                }

                if (auto* slots = branch.getProperty ("blocks", {}).getArray())
                    for (const auto& s : *slots)
                        if (s.getProperty ("type", {}).toString() != "parallel")   // 갈래 안 병렬은 버린다
                            parallel.branches[k].push_back (readSlot (s, idFor (s, reader), reader));
            }

            // 블록이 없는 갈래가 있으면 병렬이 아니다: 남은 갈래 블록만 본 줄에
            if (parallel.branches[0].empty() || parallel.branches[1].empty())
            {
                for (auto& branch : parallel.branches)
                    for (auto& slot : branch)
                        items.emplace_back (std::move (slot));

                continue;
            }

            items.emplace_back (std::move (parallel));
        }

        return items;
    }

    void Model::resetPreset()
    {
        remember();
        chain.clear();
        selectedSlotId = selectedParallelId = 0;
        currentScene = 0;

        for (int i = 0; i < numScenes; ++i)
            sceneNames[(size_t) i] = defaultSceneName (i);

        waitingForLoads = false;
        changed();   // 빈 체인으로 크로스페이드 + UI 알림
    }

    void Model::setInputGainDb (float db)
    {
        inputGainDb = juce::jlimit (AudioEngine::inputMinDb, AudioEngine::inputMaxDb, db);
        engine.setInputGainDb (inputGainDb);
    }

    void Model::setOutputGainDb (float db)
    {
        outputGainDb = juce::jlimit (AudioEngine::outputMinDb, AudioEngine::outputMaxDb, db);

        if (! tunerOn)   // 튜너가 켜져 있는 동안 MUTE 는 쓰이지 않으므로 켜짐 상태를 그대로 둔다 (튜너를 끄면 다시 적용)
            outputMuted = false;

        applyOutput();
    }

    void Model::saveAppSettings()
    {
        saveSettings();
    }

    void Model::setOutputMuted (bool shouldBeMuted)
    {
        // 저장하지 않는다: settings.json 에는 뮤트 전 원래 값(outputGainDb)이 남는다
        outputMuted = shouldBeMuted;
        applyOutput();
    }

    void Model::setTunerOn (bool shouldBeOn)
    {
        if (tunerOn == shouldBeOn)
            return;

        tunerOn = shouldBeOn;
        applyOutput();
        sendChangeMessage();   // BottomBar MUTE 흐리게 / 되살리기
    }

    void Model::setTunerMute (View view, bool shouldMute)
    {
        (view == View::live ? liveTunerMute : editTunerMute) = shouldMute;
        applyOutput();
        saveSettings();   // 누를 때마다 (볼륨 노브 끌기 끝과 같이)
    }

    // 출력 무음을 정하는 곳은 여기 하나: 튜너가 켜져 있으면 지금 모드의 튜너 뮤트, 아니면 MUTE.
    // 둘 다 엔진이 transitionSeconds 동안 넘긴다 (MUTE = 출력 볼륨 스무딩, 튜너 뮤트 = 등전력 페이드).
    // MUTE 의 무음은 튜너가 실제로 소리를 내보낼 때만 푼다: 튜너 뮤트로 막혀 있는 동안 MUTE 까지 풀면
    // 출력 볼륨이 올라가는 동안 튜너 페이드가 내려가 그 사이로 소리가 샌다 (MUTE 켜짐에서 튜너를 켤 때·끌 때)
    void Model::applyOutput()
    {
        const bool tunerMuted = tunerOn && getTunerMute (mode.view);
        const bool tunerPasses = tunerOn && ! tunerMuted;

        engine.setOutputGainDb (outputMuted && ! tunerPasses ? AudioEngine::outputMinDb : outputGainDb);
        engine.setTunerMuted (tunerMuted);
    }

    void Model::setTunerPitchHz (int hz)
    {
        tunerPitchHz = juce::jlimit (tunerPitchMinHz, tunerPitchMaxHz, hz);
    }

    Model::Slot Model::readSlot (const juce::var& json, juce::uint64 id, StateReader* reader)
    {
        Slot slot;
        slot.id = id;
        slot.type = blockTypeFromString (json.getProperty ("type", {}).toString());
        const auto* on = json.getProperty ("on", {}).getArray();

        for (int i = 0; i < numScenes; ++i)
            slot.on[(size_t) i] = on == nullptr || ! (*on)[i].isBool() || (bool) (*on)[i];

        // Stomp 칸: 없거나 bool 이 아닌 값은 안 묶임
        const auto* stomps = json.getProperty ("stomp", {}).getArray();

        for (int i = 0; i < numStomps; ++i)
            slot.stomps[(size_t) i] = stomps != nullptr && (*stomps)[i].isBool() && (bool) (*stomps)[i];

        // 파일이 필요한 종류인데 파일이 없으면 미지정 블록으로 (None / 파일 지정된 NAM·IR 만 존재)
        const auto path = json.getProperty ("file", {}).toString();
        if (usesFile (slot.type) && path.isNotEmpty())
            slot.file = paths::fromRelative (path);
        else
            slot.type = BlockType::None;

        resetParams (slot);
        const auto params = json.getProperty ("params", {});
        const auto& specs = BlockParams::specs (slot.type);

        for (size_t k = 0; k < specs.size(); ++k)
        {
            const auto& spec = specs[k];
            const auto* values = params.getProperty (spec.key, {}).getArray();

            for (size_t i = 0; i < (size_t) numScenes; ++i)
            {
                const auto v = values != nullptr ? (*values)[(int) i] : juce::var();

                if (spec.isSwitch ? v.isBool() : (v.isDouble() || v.isInt()))
                    slot.paramValues[i][k] = (float) spec.constrain (spec.isSwitch ? ((bool) v ? 1.0 : 0.0) : (double) v);
            }
        }

        if (reader != nullptr)
        {
            // 같은 번호끼리 파라미터 객체와 DSP 를 같이 쓴다 (DSP 는 startSharedLoads 가 번호마다 한 번 로딩)
            if (const auto ref = json.getProperty ("paramsRef", {}); slot.params != nullptr && isWholeNumber (ref) && (int) ref > 0)
                slot.params = reader->params.try_emplace ((int) ref, slot.params).first->second;

            const auto ref = json.getProperty ("dspRef", {});

            if (isWholeNumber (ref) && (int) ref > 0)
            {
                const auto [found, isNew] = reader->loads.try_emplace ((int) ref, reader->nextLoad);

                if (isNew)
                    ++reader->nextLoad;

                slot.sharedLoad = found->second;
            }
            else
            {
                slot.sharedLoad = reader->nextLoad++;
            }
        }

        return slot;
    }

    juce::var Model::writeSlot (const Slot& slot, StateWriter* writer)
    {
        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty ("type", toString (slot.type));
        obj->setProperty ("file", usesFile (slot.type) ? paths::toRelative (slot.file) : juce::String());

        juce::Array<juce::var> on;
        for (const bool b : slot.on)
            on.add (b);

        obj->setProperty ("on", on);

        juce::Array<juce::var> stomps;
        for (const bool b : slot.stomps)
            stomps.add (b);

        obj->setProperty ("stomp", stomps);

        if (const auto& specs = BlockParams::specs (slot.type); ! specs.empty())
        {
            auto params = std::make_unique<juce::DynamicObject>();

            for (size_t k = 0; k < specs.size(); ++k)
            {
                juce::Array<juce::var> values;

                // 스위치 = true / false, 정수 단위(Hz) = 정수 (100.0 이 아니라 100), 그 밖 = 단위로 반올림한 실수 (float 꼬리 없이)
                for (const auto& scene : slot.paramValues)
                {
                    const auto value = specs[k].constrain (scene[k]);
                    values.add (specs[k].isSwitch      ? juce::var (value >= 0.5)
                                : specs[k].decimals == 0 ? juce::var (juce::roundToInt (value))
                                                         : juce::var (value));
                }

                params->setProperty (specs[k].key, values);
            }

            obj->setProperty ("params", juce::var (params.release()));
        }

        if (writer != nullptr)
        {
            obj->setProperty ("id", (juce::int64) slot.id);
            obj->setProperty ("paramsRef", slot.params != nullptr ? StateWriter::number (writer->params, slot.params.get()) : 0);
            obj->setProperty ("dspRef", slot.dsp != nullptr
                                            ? StateWriter::number (writer->loads, { slot.dsp.get(), slot.params.get(), slot.file.getFullPathName() })
                                            : 0);
        }

        return juce::var (obj.release());
    }

    juce::var Model::writeParallel (const Parallel& parallel, StateWriter* writer)
    {
        juce::Array<juce::var> branches;

        for (size_t k = 0; k < 2; ++k)
        {
            juce::Array<juce::var> on, level, blocks;

            for (int i = 0; i < numScenes; ++i)
            {
                on.add (parallel.branchOn[k][(size_t) i]);
                level.add (steps::roundTo (parallel.levelDb[k][(size_t) i], steps::dbDecimals));   // 0.1 dB 단위 (float 꼬리 없이)
            }

            for (const auto& slot : parallel.branches[k])
                blocks.add (writeSlot (slot, writer));

            auto branch = std::make_unique<juce::DynamicObject>();
            branch->setProperty ("on", on);
            branch->setProperty ("level", level);
            branch->setProperty ("blocks", blocks);
            branches.add (juce::var (branch.release()));
        }

        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty ("type", "parallel");
        obj->setProperty ("branches", branches);

        if (writer != nullptr)
        {
            obj->setProperty ("id", (juce::int64) parallel.id);
            obj->setProperty ("mergeRef", parallel.merge != nullptr ? StateWriter::number (writer->merges, parallel.merge.get()) : 0);
        }

        return juce::var (obj.release());
    }

    juce::Array<juce::var> Model::writeItems (const std::vector<Item>& items, StateWriter* writer)
    {
        juce::Array<juce::var> blocks;

        for (const auto& item : items)
        {
            if (const auto* slot = std::get_if<Slot> (&item))
                blocks.add (writeSlot (*slot, writer));
            else
                blocks.add (writeParallel (std::get<Parallel> (item), writer));
        }

        return blocks;
    }

    juce::var Model::presetToJson (StateWriter* writer) const
    {
        juce::Array<juce::var> names;

        for (const auto& name : sceneNames)
            names.add (name);

        auto root = std::make_unique<juce::DynamicObject>();
        root->setProperty ("version", 1);
        root->setProperty ("character", presetCharacter);
        root->setProperty ("instrument", presetInstrument);
        root->setProperty ("scene", currentScene + 1);
        root->setProperty ("sceneNames", names);
        root->setProperty ("blocks", writeItems (chain, writer));
        return juce::var (root.release());
    }

    bool Model::savePreset (const juce::String& name, const juce::String& character, const juce::String& instrument)
    {
        const auto oldCharacter = presetCharacter, oldInstrument = presetInstrument;
        presetCharacter = PresetLibrary::characters().contains (character) ? character : PresetLibrary::characterOf ({});
        presetInstrument = PresetLibrary::instruments().contains (instrument) ? instrument : PresetLibrary::instrumentOf ({});

        if (! presets.save (name, presetToJson()))
        {
            presetCharacter = oldCharacter;
            presetInstrument = oldInstrument;
            return false;
        }

        presetBuiltIn = false;
        presetName = presets.find (name)->name;   // 있던 프리셋이면 있던 이름 그대로 (대소문자)
        modified = false;
        undoStack.clear();   // Save 하면 이력을 비운다
        redoStack.clear();
        forgetEdit();
        highlightStart = 0;
        sendChangeMessage();
        return true;
    }

    bool Model::deletePreset (const juce::String& name)
    {
        // 갈 곳은 지우기 전의 목록에서 정한다
        const bool isOpen = ! presetBuiltIn && name.equalsIgnoreCase (presetName);
        auto target = presets.next (name);

        if (! target.has_value())
            target = presets.previous (name);

        if (! presets.remove (name))
            return false;

        if (isOpen)
            openPreset (target.has_value() ? presets.find (*target) : nullptr);
        else
            sendChangeMessage();   // ◀ ▶ 의 이웃이 달라졌을 수 있다

        return true;
    }

    void Model::setParam (juce::uint64 slotId, int index, float value, bool save)
    {
        auto* slot = editSlot (slotId);
        const auto& specs = BlockParams::specs (slot != nullptr ? slot->type : BlockType::None);

        if (slot == nullptr || ! juce::isPositiveAndBelow (index, (int) specs.size()))
            return;

        // 드래그 한 번 = 되돌리기 한 단계 (합류 레벨과 같다): 첫 값에서 잡고 끝(save)의 saveEdit 에서 닫는다.
        // 전원(L. Cut / H. Cut)은 save = true 한 번이라 누를 때마다 한 단계
        remember();
        touch ({ .params = { index } });
        slot->paramValues[(size_t) currentScene][(size_t) index] = (float) specs[(size_t) index].constrain (value);
        applyParams (*slot);   // 소리는 바로 따라간다 (DSP 가 20 ms 스무딩)

        if (save)
        {
            saveEdit();
            sendChangeMessage();
        }
    }


    //==============================================================================
    template <typename Fn>
    void Model::forEachSlot (Fn&& fn)
    {
        for (auto& item : chain)
        {
            if (auto* slot = std::get_if<Slot> (&item))
                fn (*slot);
            else
                for (auto& branch : std::get<Parallel> (item).branches)
                    for (auto& s : branch)
                        fn (s);
        }
    }

    template <typename Fn>
    void Model::forEachParallel (Fn&& fn)
    {
        for (auto& item : chain)
            if (auto* p = std::get_if<Parallel> (&item))
                fn (*p);
    }

    Model::Slot* Model::editSlot (juce::uint64 id)
    {
        Slot* found = nullptr;

        if (id != 0)
            forEachSlot ([&] (Slot& s) { if (s.id == id) found = &s; });

        return found;
    }

    const Model::Slot* Model::findSlot (juce::uint64 id) const
    {
        return const_cast<Model*> (this)->editSlot (id);
    }

    Model::Parallel* Model::editParallel (juce::uint64 id)
    {
        Parallel* found = nullptr;

        if (id != 0)
            forEachParallel ([&] (Parallel& p) { if (p.id == id) found = &p; });

        return found;
    }

    const Model::Parallel* Model::findParallel (juce::uint64 id) const
    {
        return const_cast<Model*> (this)->editParallel (id);
    }

    std::optional<Model::Place> Model::findPlace (juce::uint64 slotId) const
    {
        for (int i = 0; i < (int) chain.size(); ++i)
        {
            if (const auto* slot = std::get_if<Slot> (&chain[(size_t) i]))
            {
                if (slot->id == slotId)
                    return Place { i, -1, 0 };

                continue;
            }

            const auto& branches = std::get<Parallel> (chain[(size_t) i]).branches;

            for (int b = 0; b < 2; ++b)
                for (int k = 0; k < (int) branches[(size_t) b].size(); ++k)
                    if (branches[(size_t) b][(size_t) k].id == slotId)
                        return Place { i, b, k };
        }

        return std::nullopt;
    }

    Model::Slot Model::makeSlot (BlockType type, const juce::File& file)
    {
        Slot slot;
        slot.id = nextId++;
        slot.type = usesFile (type) && file != juce::File() ? type : BlockType::None;
        slot.file = slot.type == BlockType::None ? juce::File() : file;
        resetParams (slot);
        applyParams (slot);
        return slot;
    }

    Model::Parallel Model::makeParallel()
    {
        Parallel p;
        p.id = nextId++;

        for (size_t i = 0; i < (size_t) numScenes; ++i)
            resetSceneValues (p, i);

        p.merge = std::make_shared<Merge>();
        return p;
    }

    bool Model::isValidInsertPlace (const Place& where) const
    {
        if (where.branch < 0)
            return where.item >= 0 && where.item <= (int) chain.size();

        if (! juce::isPositiveAndBelow (where.item, (int) chain.size()) || where.branch > 1)
            return false;

        const auto* p = std::get_if<Parallel> (&chain[(size_t) where.item]);
        return p != nullptr && where.index >= 0 && where.index <= (int) p->branches[(size_t) where.branch].size();
    }

    void Model::insertSlot (Place where, Slot slot)
    {
        if (where.branch < 0)
        {
            chain.emplace (chain.begin() + where.item, std::move (slot));
            return;
        }

        auto& branch = std::get<Parallel> (chain[(size_t) where.item]).branches[(size_t) where.branch];
        branch.insert (branch.begin() + where.index, std::move (slot));
    }

    void Model::eraseSlot (juce::uint64 slotId)
    {
        const auto place = findPlace (slotId);
        if (! place.has_value())
            return;

        if (place->branch < 0)
        {
            chain.erase (chain.begin() + place->item);
            return;
        }

        auto& parallel = std::get<Parallel> (chain[(size_t) place->item]);
        auto& branch = parallel.branches[(size_t) place->branch];
        branch.erase (branch.begin() + place->index);

        if (! branch.empty())
            return;

        // 갈래가 비면 병렬 해제: 남은 갈래의 블록을 병렬 자리에 본 줄로. 자리가 바뀌므로 새 인스턴스로 다시 로딩
        auto rest = std::move (parallel.branches[(size_t) (1 - place->branch)]);

        if (selectedParallelId == parallel.id)
            selectedParallelId = 0;

        chain.erase (chain.begin() + place->item);

        for (size_t i = 0; i < rest.size(); ++i)
            chain.emplace (chain.begin() + place->item + (int) i, std::move (rest[i]));

        for (size_t i = 0; i < rest.size(); ++i)
            startLoading (std::get<Slot> (chain[(size_t) place->item + i]));
    }

    //==============================================================================
    // 되돌리기 / 다시 하기. 스냅샷의 블록은 DSP 인스턴스(shared_ptr)를 함께 들고 있어서 되돌려도 다시 로딩하지 않는다.
    // 자리가 바뀌는 편집은 늘 새 인스턴스를 쓰므로, 되돌린 체인의 인스턴스가 지금 소리와 다른 자리에서 겹치는 일은 없다
    Model::Snapshot Model::snapshot (int scene) const
    {
        Snapshot s;
        s.chain = chain;
        s.sceneNames = sceneNames;
        s.selection = currentSelection();
        s.scene = scene;
        return s;
    }

    void Model::remember()
    {
        if (! pendingUndo.has_value())
            pendingUndo = snapshot (currentScene);
    }

    void Model::touch (Touched before, Touched after)
    {
        pendingBefore = std::move (before);
        pendingAfter = std::move (after);
    }

    void Model::forgetEdit()
    {
        pendingUndo.reset();
        pendingBefore = pendingAfter = {};
    }

    void Model::saveEdit()
    {
        // 조작했으면 값이 그대로여도 한 칸 (값 비교 없음). 조작이 아닌 것(누르고 떼기, 취소, 자기 자리)은 UI 가 편집 함수를 부르지 않는다
        if (pendingUndo.has_value())
        {
            // 이 칸을 Undo 하면 편집 직전 선택·강조로, 그 뒤 Redo 하면 지금(편집 직후) 선택·강조로
            pendingUndo->otherSelection = currentSelection();
            pendingUndo->touched = pendingBefore;
            pendingUndo->otherTouched = pendingAfter;
            undoStack.push_back (std::move (*pendingUndo));

            if ((int) undoStack.size() > maxUndoSteps)
                undoStack.erase (undoStack.begin());

            redoStack.clear();
            forgetEdit();
        }

        modified = true;   // 디스크에는 Save 로만 쓴다
    }

    void Model::undo() { step (undoStack, redoStack); }
    void Model::redo() { step (redoStack, undoStack); }

    // from 의 마지막 상태로 돌아가고, 지금 상태는 to 에 쌓는다. 그 편집을 한 씬으로 함께 바꾼다
    void Model::step (std::vector<Snapshot>& from, std::vector<Snapshot>& to)
    {
        if (from.empty())
            return;

        auto target = std::move (from.back());
        from.pop_back();

        // 지금 상태를 반대쪽에 쌓는다: 다시 건너오면 target 의 반대쪽 선택·강조
        auto current = snapshot (target.scene);
        current.selection = target.otherSelection;
        current.otherSelection = target.selection;
        current.touched = target.otherTouched;
        current.otherTouched = target.touched;
        to.push_back (std::move (current));
        forgetEdit();

        chain = std::move (target.chain);
        sceneNames = target.sceneNames;
        currentScene = target.scene;
        selectedSlotId = findSlot (target.selection.slot) != nullptr ? target.selection.slot : 0;
        selectedParallelId = findParallel (target.selection.parallel) != nullptr ? target.selection.parallel : 0;
        highlight = std::move (target.touched);
        highlightStart = juce::jmax ((juce::uint32) 1, juce::Time::getMillisecondCounter());

        // 스냅샷을 찍을 때 로딩 중이던 블록은 그 결과가 이미 다른 상태로 갔을 수 있으므로 다시 로딩
        forEachSlot ([this] (Slot& slot)
        {
            if (slot.loading)
                startLoading (slot);
        });

        applyCurrentScene();
        changed();   // 바뀐 구간 크로스페이드 + UI 알림
    }

    //==============================================================================
    void Model::setSelectedSlot (juce::uint64 id)
    {
        selectedSlotId = findSlot (id) != nullptr ? id : 0;
        selectedParallelId = 0;
    }

    void Model::selectSlot (juce::uint64 id)
    {
        setSelectedSlot (id);
        sendChangeMessage();
    }

    void Model::selectParallel (juce::uint64 id)
    {
        selectedParallelId = findParallel (id) != nullptr ? id : 0;
        selectedSlotId = 0;
        sendChangeMessage();
    }

    void Model::insertBlock (Place where, BlockType type, const juce::File& file)
    {
        if (! isValidInsertPlace (where))
            return;

        remember();
        auto slot = makeSlot (type, file);
        const auto id = slot.id;
        touch ({}, { .slots = { id } });
        insertSlot (where, std::move (slot));
        startLoading (*editSlot (id));
        setSelectedSlot (id);
        changed();
    }

    bool Model::canWrapInParallel (juce::uint64 belowSlotId) const
    {
        // 병렬은 한 단계만: 본 줄의 블록 아래에만 만든다
        const auto place = findPlace (belowSlotId);
        return place.has_value() && place->branch < 0;
    }

    bool Model::wrapInParallel (juce::uint64 belowSlotId, Slot lower)
    {
        if (! canWrapInParallel (belowSlotId))
            return false;

        const auto place = findPlace (belowSlotId);

        auto parallel = makeParallel();
        parallel.branches[0].push_back (std::move (std::get<Slot> (chain[(size_t) place->item])));
        parallel.branches[1].push_back (std::move (lower));
        applyMerge (parallel, true);   // 아직 오디오 스레드가 쓰지 않는다
        chain[(size_t) place->item] = std::move (parallel);

        // 두 갈래 블록 모두 자리가 바뀌었으므로 새 인스턴스로 (이미 로딩 중이면 그 결과가 새 인스턴스)
        for (auto& branch : std::get<Parallel> (chain[(size_t) place->item]).branches)
            if (! branch.front().loading)
                startLoading (branch.front());

        return true;
    }

    void Model::addParallel (juce::uint64 belowSlotId, BlockType type, const juce::File& file)
    {
        if (! canWrapInParallel (belowSlotId))
            return;

        remember();
        auto slot = makeSlot (type, file);
        const auto id = slot.id;

        if (! wrapInParallel (belowSlotId, std::move (slot)))
        {
            forgetEdit();   // 못 넣었다: 아무것도 안 바뀌었으니 이력을 건드리지 않는다
            return;
        }

        touch ({ .slots = { belowSlotId } }, { .slots = { id }, .parallels = { parallelOf (id) } });
        setSelectedSlot (id);
        changed();
    }

    void Model::moveBlockBelow (juce::uint64 slotId, juce::uint64 belowSlotId)
    {
        if (slotId == belowSlotId || findSlot (slotId) == nullptr || ! canWrapInParallel (belowSlotId))
            return;

        remember();

        // moveBlock 과 같이 먼저 새 자리(병렬 아래 갈래)에 넣고 나중에 옛 자리를 지운다. 새 자리의 블록은 새 id, 새 인스턴스
        auto moved = *findSlot (slotId);
        moved.id = nextId++;
        moved.loading = false;   // 옛 id 로 진행 중이던 로딩 결과는 버려진다
        const auto movedId = moved.id;

        if (! wrapInParallel (belowSlotId, std::move (moved)))
        {
            forgetEdit();   // 못 넣었다: 아무것도 안 바뀌었으니 이력을 건드리지 않는다
            return;
        }

        eraseSlot (slotId);
        touch ({ .slots = { slotId, belowSlotId } }, { .slots = { movedId }, .parallels = { parallelOf (movedId) } });
        setSelectedSlot (movedId);
        changed();
    }

    void Model::moveBlock (juce::uint64 slotId, Place where)
    {
        const auto from = findPlace (slotId);
        if (! from.has_value() || ! isValidInsertPlace (where))
            return;

        // 같은 목록에서 바로 앞이나 바로 뒤 자리 = 제자리 (아무 일도 없다)
        const bool sameList = from->branch < 0 ? where.branch < 0
                                               : where.branch == from->branch && where.item == from->item;
        const int position = from->branch < 0 ? from->item : from->index;
        const int target = where.branch < 0 ? where.item : where.index;

        if (sameList && (target == position || target == position + 1))
            return;

        remember();

        // 먼저 새 자리에 넣고 나중에 옛 자리를 지운다 (지우면서 병렬이 풀려도 넣을 자리가 사라지지 않게).
        // 새 자리의 블록은 새 id, 새 인스턴스
        auto moved = *findSlot (slotId);
        moved.id = nextId++;
        moved.loading = false;   // 옛 id 로 진행 중이던 로딩 결과는 버려진다
        const auto movedId = moved.id;

        insertSlot (where, std::move (moved));
        eraseSlot (slotId);

        if (auto* slot = editSlot (movedId); ! slot->loading)   // 병렬 해제로 이미 다시 로딩 중일 수 있다
            startLoading (*slot);

        touch ({ .slots = { slotId } }, { .slots = { movedId } });
        setSelectedSlot (movedId);
        changed();
    }

    void Model::moveMerge (juce::uint64 parallelId, int delta)
    {
        int item = -1;

        for (int i = 0; i < (int) chain.size(); ++i)
            if (const auto* p = std::get_if<Parallel> (&chain[(size_t) i]); p != nullptr && p->id == parallelId)
                item = i;

        if (item < 0 || delta == 0)
            return;

        remember();   // 옮길 블록이 하나도 없으면 아래에서 버린다
        touch ({ .parallels = { parallelId } });
        std::vector<juce::uint64> moved;

        // 넣기: 병렬 바로 뒤 본 줄 블록부터 (병렬을 만나면 멈춘다)
        for (; delta > 0 && item + 1 < (int) chain.size() && std::holds_alternative<Slot> (chain[(size_t) item + 1]); --delta)
        {
            auto slot = std::move (std::get<Slot> (chain[(size_t) item + 1]));
            chain.erase (chain.begin() + item + 1);
            moved.push_back (slot.id);
            std::get<Parallel> (chain[(size_t) item]).branches[0].push_back (std::move (slot));
        }

        // 빼기: 위 갈래 끝 블록부터 (위 갈래에 1개는 남긴다). 뺀 순서대로 병렬 바로 뒤에 넣으면 원래 순서가 유지된다
        // (chain 에 넣으면 벡터가 다시 잡힐 수 있으므로 위 갈래는 매번 다시 찾는다)
        for (; delta < 0 && std::get<Parallel> (chain[(size_t) item]).branches[0].size() > 1; ++delta)
        {
            auto& upper = std::get<Parallel> (chain[(size_t) item]).branches[0];
            auto slot = std::move (upper.back());
            upper.pop_back();
            moved.push_back (slot.id);
            chain.emplace (chain.begin() + item + 1, std::move (slot));
        }

        if (moved.empty())
        {
            forgetEdit();   // 아무것도 안 바뀌었다: 이력을 건드리지 않는다
            return;
        }

        // 합류 앞뒤로 옮겨진 블록은 처리 자리가 바뀌었으므로 새 인스턴스로 (이미 로딩 중이면 그 결과가 새 인스턴스)
        for (const auto id : moved)
            if (auto* slot = editSlot (id); ! slot->loading)
                startLoading (*slot);

        changed();
    }

    bool Model::canJoinParallel (juce::uint64 parallelId) const
    {
        for (size_t i = 0; i + 1 < chain.size(); ++i)
            if (const auto* p = std::get_if<Parallel> (&chain[i]); p != nullptr && p->id == parallelId)
                return std::holds_alternative<Parallel> (chain[i + 1]);

        return false;
    }

    void Model::joinParallel (juce::uint64 parallelId)
    {
        if (! canJoinParallel (parallelId))
            return;

        size_t item = 0;
        while (std::get_if<Parallel> (&chain[item]) == nullptr || std::get<Parallel> (chain[item]).id != parallelId)
            ++item;

        remember();

        // 합류 버튼이 남는 쪽 = 뒤 병렬 (id·Merge·씬별 갈래 값 유지). 앞 병렬의 블록이 뒤 병렬 갈래 앞으로 들어간다
        auto front = std::move (std::get<Parallel> (chain[item]));
        chain.erase (chain.begin() + (int) item);
        auto& joined = std::get<Parallel> (chain[item]);
        touch ({ .parallels = { front.id, joined.id } }, { .parallels = { joined.id } });

        if (selectedParallelId == front.id)
            selectedParallelId = joined.id;

        for (size_t b = 0; b < 2; ++b)
        {
            auto& branch = joined.branches[b];
            const auto count = front.branches[b].size();
            branch.insert (branch.begin(), std::make_move_iterator (front.branches[b].begin()), std::make_move_iterator (front.branches[b].end()));

            // 앞 병렬 블록은 처리 자리(속한 병렬)가 바뀌므로 새 인스턴스로 (같은 인스턴스를 두 번 처리할 수 없다)
            for (size_t k = 0; k < count; ++k)
                if (! branch[k].loading)
                    startLoading (branch[k]);
        }

        changed();
    }

    void Model::splitParallel (juce::uint64 parallelId, int upperCount, int lowerCount)
    {
        size_t item = 0;
        while (item < chain.size() && (std::get_if<Parallel> (&chain[item]) == nullptr || std::get<Parallel> (chain[item]).id != parallelId))
            ++item;

        if (item == chain.size())
            return;

        // 두 갈래 모두 블록 사이에서 나눠야 네 갈래가 비지 않는다
        const std::array<int, 2> counts { upperCount, lowerCount };
        const auto& original = std::get<Parallel> (chain[item]);

        for (size_t b = 0; b < 2; ++b)
            if (counts[b] < 1 || counts[b] >= (int) original.branches[b].size())
                return;

        remember();

        // 앞 병렬 = 새 합류 버튼 (기본값), 뒤 병렬 = 원래 합류 버튼 (값 유지). 앞으로 옮긴 블록은 새 인스턴스로
        auto front = makeParallel();

        for (size_t b = 0; b < 2; ++b)
        {
            auto& branch = std::get<Parallel> (chain[item]).branches[b];
            front.branches[b].assign (std::make_move_iterator (branch.begin()), std::make_move_iterator (branch.begin() + counts[b]));
            branch.erase (branch.begin(), branch.begin() + counts[b]);
        }

        applyMerge (front, true);   // 아직 오디오 스레드가 쓰지 않는다
        const auto frontId = front.id;
        chain.insert (chain.begin() + (int) item, std::move (front));
        touch ({ .parallels = { parallelId } }, { .parallels = { frontId, parallelId } });

        for (auto& branch : std::get<Parallel> (chain[item]).branches)
            for (auto& slot : branch)
                if (! slot.loading)
                    startLoading (slot);

        changed();
    }

    void Model::swapBlocks (juce::uint64 slotId, juce::uint64 otherSlotId)
    {
        const auto a = findPlace (slotId), b = findPlace (otherSlotId);
        if (slotId == otherSlotId || ! a.has_value() || ! b.has_value())
            return;

        remember();

        // 자리만 맞바꾼다 (모양 그대로). 두 블록 모두 처리 자리가 바뀌므로 새 id, 새 인스턴스
        const auto slotAt = [this] (const Place& place) -> Slot&
        {
            if (place.branch < 0)
                return std::get<Slot> (chain[(size_t) place.item]);

            return std::get<Parallel> (chain[(size_t) place.item]).branches[(size_t) place.branch][(size_t) place.index];
        };

        std::swap (slotAt (*a), slotAt (*b));
        auto& first = slotAt (*b);    // 옮겨 간 slotId 블록
        auto& second = slotAt (*a);   // 옮겨 간 otherSlotId 블록

        for (auto* slot : { &first, &second })
        {
            slot->id = nextId++;
            slot->loading = false;   // 옛 id 로 진행 중이던 로딩 결과는 버려진다
            startLoading (*slot);
        }

        touch ({ .slots = { slotId, otherSlotId } }, { .slots = { first.id, second.id } });
        setSelectedSlot (first.id);
        changed();
    }

    juce::uint64 Model::parallelOf (juce::uint64 slotId) const
    {
        const auto place = findPlace (slotId);
        return place.has_value() && place->branch >= 0 ? std::get<Parallel> (chain[(size_t) place->item]).id : 0;
    }

    void Model::removeBlock (juce::uint64 slotId)
    {
        const auto place = findPlace (slotId);
        if (! place.has_value())
            return;

        remember();

        // 지운 뒤 선택: 신호 흐름상 바로 앞 블록 (갈래 첫 블록이면 병렬 앞), 앞에 블록이 없으면(체인 맨 앞) 미선택
        juce::uint64 previous = 0;

        if (place->branch >= 0 && place->index > 0)
        {
            previous = std::get<Parallel> (chain[(size_t) place->item]).branches[(size_t) place->branch][(size_t) place->index - 1].id;
        }
        else if (place->item > 0)
        {
            const auto& before = chain[(size_t) place->item - 1];
            previous = std::holds_alternative<Slot> (before) ? std::get<Slot> (before).id
                                                              : std::get<Parallel> (before).branches[0].back().id;
        }

        eraseSlot (slotId);
        touch ({ .slots = { slotId } }, previous != 0 ? Touched { .slots = { previous } } : Touched {});
        setSelectedSlot (previous);   // 0 = 미선택
        changed();
    }

    void Model::setOn (juce::uint64 slotId, bool shouldBeOn)
    {
        auto* slot = editSlot (slotId);
        if (slot == nullptr)
            return;

        // Stomp 모드의 묶인 블록: 씬 값이 아니라 Stomp 상태 (편집 아님, 저장·Undo 없음). 같은 블록이 묶인 칸은 같이
        if (isStompMode() && std::find (slot->stomps.begin(), slot->stomps.end(), true) != slot->stomps.end())
        {
            for (size_t k = 0; k < (size_t) numStomps; ++k)
                if (slot->stomps[k])
                    stompOn[k] = shouldBeOn;
        }
        else
        {
            remember();
            touch ({ .slots = { slotId }, .power = true });
            slot->on[(size_t) currentScene] = shouldBeOn;
            saveEdit();
        }

        // 프로그램은 그대로 두고 블록의 wet/dry 목표만 바꾼다 (오디오 스레드가 크로스페이드)
        if (slot->dsp != nullptr)
            slot->dsp->setOn (shouldBeOn);

        sendChangeMessage();
    }

    //==============================================================================
    void Model::setBranchOn (juce::uint64 parallelId, int branch, bool shouldBeOn)
    {
        auto* p = editParallel (parallelId);
        if (p == nullptr || ! juce::isPositiveAndBelow (branch, 2))
            return;

        remember();
        touch ({ .parallels = { parallelId }, .branchPower = { branch } });
        p->branchOn[(size_t) branch][(size_t) currentScene] = shouldBeOn;
        mergeEdited (*p);
    }

    void Model::setBranchLevel (juce::uint64 parallelId, int branch, float db, bool save)
    {
        auto* p = editParallel (parallelId);
        if (p == nullptr || ! juce::isPositiveAndBelow (branch, 2))
            return;

        // 드래그 한 번 = 되돌리기 한 단계: 첫 값에서 잡고(이미 잡혀 있으면 그대로) 끝(save)의 saveEdit 에서 닫는다
        remember();
        touch ({ .parallels = { parallelId }, .branchLevel = { branch } });
        p->levelDb[(size_t) branch][(size_t) currentScene] = juce::jlimit (mergeMinDb, mergeMaxDb, db);

        if (save)
        {
            mergeEdited (*p);
            return;
        }

        applyMerge (*p);   // 드래그 중: 소리만 따라가고 저장·알림은 드래그 끝에
    }

    void Model::resetLevels (juce::uint64 parallelId)
    {
        auto* p = editParallel (parallelId);
        if (p == nullptr)
            return;

        remember();
        touch ({ .parallels = { parallelId }, .branchLevel = { 0, 1 } });
        resetLevelValues (*p, (size_t) currentScene);
        mergeEdited (*p);
    }

    void Model::resetBlockParams (juce::uint64 slotId)
    {
        auto* slot = editSlot (slotId);
        if (slot == nullptr || slot->params == nullptr)
            return;

        remember();
        Touched all { .slots = { slotId } };
        for (int k = 0; k < (int) BlockParams::specs (slot->type).size(); ++k)
            all.params.push_back (k);
        touch (all);
        resetParamValues (*slot, (size_t) currentScene);
        applyParams (*slot);   // DSP 가 20 ms 동안 기본값으로 따라간다
        saveEdit();
        sendChangeMessage();
    }

    void Model::applyMerge (Parallel& p, bool immediately)
    {
        // 갈래 Off = 게인 0, 레벨은 mergeMinDb 이하가 -inf
        const auto gain = [&] (int b)
        {
            return isBranchOn (p, b) ? juce::Decibels::decibelsToGain (getBranchLevel (p, b), mergeMinDb) : 0.0f;
        };

        p.merge->setGains (gain (0), gain (1), immediately);
    }

    void Model::mergeEdited (Parallel& p)
    {
        // 프로그램은 그대로 두고 Merge 의 게인 목표만 바꾼다 (오디오 스레드가 따라간다)
        applyMerge (p);
        saveEdit();
        sendChangeMessage();
    }

    //==============================================================================
    void Model::selectScene (int scene)
    {
        if (! juce::isPositiveAndBelow (scene, numScenes))
            return;

        currentScene = scene;
        applyCurrentScene();
        sendChangeMessage();
    }

    void Model::copyScene (int source, int destination)
    {
        if (! juce::isPositiveAndBelow (source, numScenes) || ! juce::isPositiveAndBelow (destination, numScenes)
            || source == destination)
            return;

        remember();
        touch ({ .scenes = { destination } });
        const auto s = (size_t) source, d = (size_t) destination;
        sceneNames[d] = sceneNames[s];

        forEachSlot ([&] (Slot& slot) { copySceneValues (slot, s, d); });
        forEachParallel ([&] (Parallel& p) { copySceneValues (p, s, d); });

        sceneEdited (destination);
    }

    void Model::swapScene (int source, int destination)
    {
        if (! juce::isPositiveAndBelow (source, numScenes) || ! juce::isPositiveAndBelow (destination, numScenes)
            || source == destination)
            return;

        remember();
        touch ({ .scenes = { source, destination } });
        const auto s = (size_t) source, d = (size_t) destination;
        std::swap (sceneNames[s], sceneNames[d]);

        forEachSlot ([&] (Slot& slot) { swapSceneValues (slot, s, d); });
        forEachParallel ([&] (Parallel& p) { swapSceneValues (p, s, d); });

        sceneEdited (source == currentScene ? source : destination);
    }

    void Model::resetScene (int scene)
    {
        if (! juce::isPositiveAndBelow (scene, numScenes))
            return;

        // 블록 모두 On, 병렬 갈래 모두 On + 기본 레벨, 기본 이름
        remember();
        touch ({ .scenes = { scene } });
        const auto i = (size_t) scene;
        sceneNames[i] = defaultSceneName (scene);

        forEachSlot ([&] (Slot& slot) { resetSceneValues (slot, i); });
        forEachParallel ([&] (Parallel& p) { resetSceneValues (p, i); });

        sceneEdited (scene);
    }

    void Model::resetAllScenes()
    {
        remember();
        Touched all;
        for (int i = 0; i < numScenes; ++i)
            all.scenes.push_back (i);
        touch (all);

        for (size_t i = 0; i < (size_t) numScenes; ++i)
        {
            sceneNames[i] = defaultSceneName ((int) i);
            forEachSlot ([&] (Slot& slot) { resetSceneValues (slot, i); });
            forEachParallel ([&] (Parallel& p) { resetSceneValues (p, i); });
        }

        sceneEdited (currentScene);
    }

    void Model::renameScene (int scene, const juce::String& name)
    {
        if (! juce::isPositiveAndBelow (scene, numScenes))
            return;

        remember();
        touch ({ .scenes = { scene } });
        sceneNames[(size_t) scene] = sanitizeSceneName (name, scene);
        saveEdit();
        sendChangeMessage();
    }

    //==============================================================================
    bool Model::isOn (const Slot& slot) const noexcept
    {
        if (isStompMode())
            for (size_t k = 0; k < (size_t) numStomps; ++k)
                if (slot.stomps[k])
                    return stompOn[k];   // 같은 블록이 묶인 칸은 늘 같은 값 (setOn, toggleStomp)

        return slot.on[(size_t) currentScene];
    }

    void Model::setView (View view)
    {
        if (mode.view == view)
            return;

        mode.view = view;
        sendChangeMessage();
    }

    void Model::setPlayMode (PlayMode play)
    {
        if (mode.play == play)
            return;

        mode.play = play;
        syncStompStates();
        applyCurrentScene();
        sendChangeMessage();
    }

    void Model::syncStompStates()
    {
        for (int k = 0; k < numStomps; ++k)
            if (const auto* slot = getStompSlot (k))
                stompOn[(size_t) k] = slot->on[(size_t) currentScene];
    }

    Model::Slot* Model::editStompSlot (int stomp)
    {
        Slot* found = nullptr;

        if (juce::isPositiveAndBelow (stomp, numStomps))
            forEachSlot ([&] (Slot& slot) { if (found == nullptr && slot.stomps[(size_t) stomp]) found = &slot; });

        return found;
    }

    const Model::Slot* Model::getStompSlot (int stomp) const
    {
        return const_cast<Model*> (this)->editStompSlot (stomp);
    }

    bool Model::isStompOn (int stomp) const
    {
        const auto* slot = getStompSlot (stomp);
        return slot != nullptr && isOn (*slot);
    }

    void Model::toggleStomp (int stomp)
    {
        if (const auto* slot = getStompSlot (stomp); slot != nullptr && isStompMode())
            setOn (slot->id, ! isOn (*slot));
    }

    void Model::bindStomp (int stomp, juce::uint64 slotId)
    {
        auto* slot = editSlot (slotId);
        if (slot == nullptr || ! juce::isPositiveAndBelow (stomp, numStomps))
            return;

        const auto k = (size_t) stomp;
        const bool wasOn = isOn (*slot);   // 묶기 전 지금 소리 그대로 시작

        remember();
        touch ({ .slots = { slotId }, .stomps = { stomp } });
        forEachSlot ([&] (Slot& s) { s.stomps[k] = false; });
        slot->stomps[k] = true;
        stompOn[k] = wasOn;
        stompEdited();
    }

    void Model::unbindStomp (int stomp)
    {
        if (getStompSlot (stomp) == nullptr)
            return;

        remember();
        touch ({ .stomps = { stomp } });
        forEachSlot ([&] (Slot& s) { s.stomps[(size_t) stomp] = false; });
        stompEdited();
    }

    void Model::copyStomp (int source, int destination)
    {
        if (! juce::isPositiveAndBelow (source, numStomps) || ! juce::isPositiveAndBelow (destination, numStomps)
            || source == destination)
            return;

        remember();
        touch ({ .stomps = { destination } });
        const auto s = (size_t) source, d = (size_t) destination;
        forEachSlot ([&] (Slot& slot) { slot.stomps[d] = slot.stomps[s]; });
        stompOn[d] = stompOn[s];
        stompEdited();
    }

    void Model::swapStomp (int source, int destination)
    {
        if (! juce::isPositiveAndBelow (source, numStomps) || ! juce::isPositiveAndBelow (destination, numStomps)
            || source == destination)
            return;

        remember();
        touch ({ .stomps = { source, destination } });
        const auto s = (size_t) source, d = (size_t) destination;
        forEachSlot ([&] (Slot& slot) { std::swap (slot.stomps[s], slot.stomps[d]); });
        std::swap (stompOn[s], stompOn[d]);
        stompEdited();
    }

    void Model::resetStomps()
    {
        remember();
        Touched all;
        for (int i = 0; i < numStomps; ++i)
            all.stomps.push_back (i);
        touch (all);

        forEachSlot ([] (Slot& slot) { slot.stomps.fill (false); });
        stompEdited();
    }

    void Model::stompEdited()
    {
        applyCurrentScene();   // Stomp 모드면 묶이거나 풀린 블록의 소리가 바뀐다
        saveEdit();
        sendChangeMessage();
    }

    //==============================================================================
    void Model::resetSceneValues (Slot& slot, size_t scene)
    {
        slot.on[scene] = true;
        resetParamValues (slot, scene);
    }

    void Model::resetParamValues (Slot& slot, size_t scene)
    {
        slot.paramValues[scene] = BlockParams::defaults (slot.type);
    }

    void Model::resetParams (Slot& slot)
    {
        slot.params = BlockParams::create (slot.type);
        slot.paramValues.fill (BlockParams::defaults (slot.type));
    }

    void Model::applyParams (Slot& slot)
    {
        if (slot.params == nullptr)
            return;

        const auto& values = slot.paramValues[(size_t) currentScene];

        for (size_t k = 0; k < values.size(); ++k)
            slot.params->set ((int) k, values[k]);
    }

    void Model::resetSceneValues (Parallel& p, size_t scene)
    {
        for (auto& on : p.branchOn)
            on[scene] = true;

        resetLevelValues (p, scene);
    }

    void Model::resetLevelValues (Parallel& p, size_t scene)
    {
        for (auto& level : p.levelDb)
            level[scene] = mergeDefaultDb;
    }

    void Model::copySceneValues (Slot& slot, size_t source, size_t destination)
    {
        slot.on[destination] = slot.on[source];
        slot.paramValues[destination] = slot.paramValues[source];
    }

    void Model::copySceneValues (Parallel& p, size_t source, size_t destination)
    {
        for (size_t b = 0; b < 2; ++b)
        {
            p.branchOn[b][destination] = p.branchOn[b][source];
            p.levelDb[b][destination] = p.levelDb[b][source];
        }
    }

    void Model::swapSceneValues (Slot& slot, size_t a, size_t b)
    {
        std::swap (slot.on[a], slot.on[b]);
        std::swap (slot.paramValues[a], slot.paramValues[b]);
    }

    void Model::swapSceneValues (Parallel& p, size_t a, size_t b)
    {
        for (size_t k = 0; k < 2; ++k)
        {
            std::swap (p.branchOn[k][a], p.branchOn[k][b]);
            std::swap (p.levelDb[k][a], p.levelDb[k][b]);
        }
    }

    void Model::sceneEdited (int scene)
    {
        if (scene == currentScene)
            applyCurrentScene();

        saveEdit();
        sendChangeMessage();
    }

    void Model::applyCurrentScene()
    {
        forEachSlot ([this] (Slot& slot)
        {
            if (slot.dsp != nullptr)
                slot.dsp->setOn (isOn (slot));

            applyParams (slot);   // DSP 가 20 ms 동안 새 씬의 값으로 따라간다
        });

        forEachParallel ([this] (Parallel& p) { applyMerge (p); });
    }

    void Model::assignBlock (juce::uint64 slotId, BlockType type, const juce::File& file)
    {
        auto* slot = editSlot (slotId);
        if (slot == nullptr)
            return;

        const auto newFile = usesFile (type) ? file : juce::File();

        if (usesFile (type) && newFile == juce::File())
            return;

        remember();
        touch ({ .slots = { slotId } });

        // 같은 지정도 조작이라 Undo 한 칸 (다시 로딩하지는 않는다). 단 로딩 실패한 파일은 다시 시도한다
        if (slot->type == type && slot->file == newFile
            && (type == BlockType::None || slot->dsp != nullptr || slot->loading))
        {
            saveEdit();
            sendChangeMessage();
            return;
        }

        // 교체 = 같은 종류여도 8 씬 모두 기본값. 같은 파일을 다시 시도할 때만 (로딩 실패 후) 값을 둔다
        // 옛 DSP 는 옛 객체를 들고 있어서 크로스페이드가 끝날 때까지 옛 값으로 소리를 낸다
        const bool replaced = slot->type != type || slot->file != newFile;
        slot->type = type;
        slot->file = newFile;

        if (replaced)
        {
            resetParams (*slot);
            applyParams (*slot);
        }

        startLoading (*slot);
        changed();
    }

    void Model::deviceChanged()
    {
        const auto sr = engine.getSampleRate();
        const auto bs = engine.getMaxBlockSize();

        // 엔진이 처리 중인 블록은 엔진이 이미 다시 준비했으므로, 나머지(아직 엔진에 넘기지 않은 블록)만 처리
        forEachSlot ([&] (Slot& slot)
        {
            if (slot.dsp != nullptr && ! engine.isInUse (slot.dsp.get())
                && slot.dsp->needsPrepare (sr, bs))
                slot.dsp->prepare (sr, bs);
        });

        sendChangeMessage();
    }

    // 지금 체인의 블록은 옛 소리를 내다가 새 DSP 가 준비되면 크로스페이드 (블록 교체와 같은 경로).
    // 이력 안의 같은 파일 블록은 로딩 중으로 표시만 한다: 되돌리면 step() 이 로딩 중이던 블록을 다시 로딩하므로 옛 DSP 가 되살아나지 않는다
    void Model::reloadFile (const juce::File& file)
    {
        const auto mark = [&file] (std::vector<Item>& items)
        {
            for (auto& item : items)
            {
                if (auto* slot = std::get_if<Slot> (&item))
                    slot->loading = slot->loading || slot->file == file;
                else
                    for (auto& branch : std::get<Parallel> (item).branches)
                        for (auto& s : branch)
                            s.loading = s.loading || s.file == file;
            }
        };

        for (auto* stack : { &undoStack, &redoStack })
            for (auto& past : *stack)
                mark (past.chain);

        if (pendingUndo.has_value())
            mark (pendingUndo->chain);

        bool reloading = false;

        forEachSlot ([&] (Slot& slot)
        {
            if (slot.file == file)
            {
                startLoading (slot);
                reloading = true;
            }
        });

        if (reloading)
            sendChangeMessage();
    }

    //==============================================================================
    void Model::startLoading (Slot& slot)
    {
        ++slot.loadGeneration;
        slot.error.clear();
        slot.loading = false;
        slot.sharedLoad = 0;   // 덩어리의 같이 쓰는 로딩을 기다리던 블록이면 이제 따로 간다

        if (! usesFile (slot.type) || slot.file == juce::File())
        {
            slot.dsp.reset();
            return;
        }

        // slot.dsp(옛 DSP)는 새 DSP 가 준비될 때까지 그대로 소리를 낸다 (onLoaded 에서 크로스페이드로 교체).
        // 로딩 중에는 체인 전체를 옛 소리로 둔다 (자리가 바뀐 블록의 옛 인스턴스를 새 자리에서 돌릴 수 없으므로)
        slot.loading = true;
        waitingForLoads = true;
        loadPending.store (true, std::memory_order_release);

        const auto slotId = slot.id;
        const auto generation = slot.loadGeneration;
        const auto type = slot.type;
        const auto file = slot.file;
        const auto sr = engine.getSampleRate();
        const auto bs = engine.getMaxBlockSize();
        juce::WeakReference<Model> weakThis (this);

        // 블록의 파라미터 객체를 값으로 넘긴다 (로더 스레드에서 슬롯을 읽지 않는다). 새 DSP 도 같은 객체를 읽는다
        const auto paramsSnapshot = slot.params;

        // 무거운 작업(파일 파싱, 모델 생성, Reset/prewarm)은 로더 스레드에서
        loader.addJob ([weakThis, slotId, generation, type, file, sr, bs, paramsSnapshot]
        {
            juce::String error;
            auto block = loadBlock (type, file, error, paramsSnapshot);

            if (block != nullptr)
                block->prepare (sr, bs);

            // 결과는 메시지 스레드로 넘겨서 반영
            juce::MessageManager::callAsync ([weakThis, slotId, generation, block, error]
            {
                if (auto* self = weakThis.get())
                    self->onLoaded (slotId, generation, block, error);
            });
        });
    }

    // 덩어리에서 되살린 블록: 작업본과 이력 (Undo / Redo) 을 통틀어 번호마다 한 번 로딩하고, 그 번호의 블록이 모두 같은 DSP 를 받는다.
    // 닫기 전에 메모리에 있던 모양 그대로라 (이력의 블록은 대부분 작업본과 같은 DSP) 다시 열어도 Undo 가 바로 된다.
    // 작업본의 로딩이 먼저다 (번호가 작다, 로더는 한 줄)
    void Model::startSharedLoads()
    {
        struct Job
        {
            BlockType type;
            juce::File file;
            std::shared_ptr<BlockParams> params;
        };

        std::map<int, Job> jobs;

        const auto collect = [&jobs] (Slot& slot)
        {
            if (! usesFile (slot.type) || slot.file == juce::File())
                slot.sharedLoad = 0;

            slot.loading = slot.sharedLoad != 0;

            if (slot.loading)
                jobs.try_emplace (slot.sharedLoad, Job { slot.type, slot.file, slot.params });
        };

        forEachSlotIn (chain, collect);

        for (auto* stack : { &undoStack, &redoStack })
            for (auto& past : *stack)
                forEachSlotIn (past.chain, collect);

        const auto sr = engine.getSampleRate();
        const auto bs = engine.getMaxBlockSize();
        juce::WeakReference<Model> weakThis (this);

        for (const auto& entry : jobs)
        {
            loader.addJob ([weakThis, sharedLoad = entry.first, job = entry.second, sr, bs]
            {
                juce::String error;
                auto block = loadBlock (job.type, job.file, error, job.params);

                if (block != nullptr)
                    block->prepare (sr, bs);

                juce::MessageManager::callAsync ([weakThis, sharedLoad, block, error]
                {
                    if (auto* self = weakThis.get())
                        self->onSharedLoaded (sharedLoad, block, error);
                });
            });
        }
    }

    void Model::onSharedLoaded (int sharedLoad, std::shared_ptr<Block> block, juce::String error)
    {
        const auto take = [&] (Slot& slot)
        {
            if (slot.sharedLoad != sharedLoad)
                return false;   // 그 사이 따로 로딩을 시작했거나 (startLoading) 다른 번호

            slot.sharedLoad = 0;
            slot.loading = false;
            slot.dsp = block;
            slot.error = error;
            return true;
        };

        for (auto* stack : { &undoStack, &redoStack })
            for (auto& past : *stack)
                forEachSlotIn (past.chain, take);

        if (pendingUndo.has_value())
            forEachSlotIn (pendingUndo->chain, take);

        bool inChain = false;

        forEachSlotIn (chain, [&] (Slot& slot)
        {
            if (! take (slot))
                return;

            inChain = true;

            // 아직 오디오 스레드가 쓰지 않는 새 블록이므로 On/Off 를 바로 맞춘다
            if (block != nullptr)
                block->setOn (isOn (slot), true);
        });

        if (inChain)
        {
            rebuildChain();
            sendChangeMessage();
        }
    }

    void Model::onLoaded (juce::uint64 slotId, int generation, std::shared_ptr<Block> block, juce::String error)
    {
        auto* slot = editSlot (slotId);

        if (slot == nullptr || slot->loadGeneration != generation)
            return; // 그 사이 슬롯이 지워졌거나 다른 파일로 바뀜

        slot->loading = false;
        slot->dsp = block;
        slot->error = error;

        // 아직 오디오 스레드가 쓰지 않는 새 블록이므로 On/Off 를 바로 맞춘다
        if (block != nullptr)
            block->setOn (isOn (*slot), true);

        rebuildChain();
        sendChangeMessage();
    }

    void Model::rebuildChain()
    {
        if (waitingForLoads)
        {
            bool loading = false;
            forEachSlot ([&] (const Slot& s) { loading = loading || s.loading; });

            if (loading)
            {
                loadPending.store (true, std::memory_order_release);
                return;
            }

            waitingForLoads = false;
        }

        // 엔진이 지금 소리와 비교해 바뀐 구간만 크로스페이드한다 (장치 설정에 맞춘 준비도 엔진에서).
        // 꺼진 블록도 계속 계산하므로 프로그램에 넣는다 (On/Off 는 블록의 wet/dry). DSP 가 없는 블록은 통과
        const auto addSlot = [] (const Slot& slot, AudioEngine::Program& program)
        {
            if (slot.dsp != nullptr)
                program.push_back ({ slot.dsp, nullptr, {} });
        };

        AudioEngine::Program program;

        for (const auto& item : chain)
        {
            if (const auto* slot = std::get_if<Slot> (&item))
            {
                addSlot (*slot, program);
                continue;
            }

            const auto& parallel = std::get<Parallel> (item);
            AudioEngine::Node node { nullptr, parallel.merge, {} };

            for (size_t b = 0; b < 2; ++b)
                for (const auto& slot : parallel.branches[b])
                    addSlot (slot, node.branches[b]);

            program.push_back (std::move (node));
        }

        engine.setProgram (std::move (program));
        loadPending.store (false, std::memory_order_release);
    }

    void Model::changed()
    {
        saveEdit();
        rebuildChain();
        sendChangeMessage();
    }
}
