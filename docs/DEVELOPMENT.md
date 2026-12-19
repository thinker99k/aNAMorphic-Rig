# aNAMorphic-Rig 개발 문서

사용법은 [README](../README.md) 를 보세요. 이 문서는 소스 빌드, 코드 구조, 저장 파일의 세부 동작을 다룹니다.

## 1. Build

0. clone this repo, change directory to project root(`..../aNAMorphic-Rig/`)

1. run setup script
   - Windows : `powershell -ExecutionPolicy Bypass .\script\setup.ps1` (UAC will appear)
   - macOS : `./script/setup.zsh` (can ask password to access system area)
   - linux : `sudo ./script/setup.bash` (package manager require root privilege, apt / dnf only)

2. close and open new terminal window (must be new process)

3. run build script
   - normal build
     - Windows : `powershell -ExecutionPolicy Bypass .\build.ps1`
     - macOS : `./build.zsh` (이 맥의 아키텍처 하나로 앱만 나온다. Xcode 명령줄 도구면 된다)
   - 빌드 스크립트는 기본값(옵션 없음, Standalone 앱만)으로 빌드합니다. 플러그인까지 만들려면 `cmake` 를 직접 돌리면서 `-DAR_PLUGIN=ON` 를 줍니다: macOS = 앱 + AU (Xcode 필요, 이 맥의 아키텍처 하나), Windows·Linux = 앱만 (Windows VST3 는 아직 구현 전)
     - Linux : `./build.bash`
   - clean build (use if normal build fail) : `build/` 안을 비우고 처음부터 다시 빌드
     - Windows : `powershell -ExecutionPolicy Bypass .\build2.ps1`
     - macOS : `./build2.zsh`
     - Linux : `./build2.bash`

## 2. Binary Location

| OS | path (from project root) |
|---|---|
| Windows | `build\aNAMorphic-Rig_artefacts\Release\aNAMorphic-Rig.exe` |
| macOS | `build/aNAMorphic-Rig_artefacts/Release/aNAMorphic-Rig.app` (`-DAR_PLUGIN=ON` 면 `aNAMorphic-Rig_<amd64\|arm64>.app` 과 AU 플러그인 `aNAMorphic-Rig_<amd64\|arm64>.component`) |
| Linux | `build/aNAMorphic-Rig_artefacts/Release/aNAMorphic-Rig` |

`-DAR_PLUGIN=ON` 일 때 macOS 의 AU 플러그인은 빌드가 이 맥의 아키텍처에 맞는 쪽을 `~/Library/Audio/Plug-Ins/Components/aNAMorphic-Rig.component` 에 설치합니다(다른 맥에는 맞는 `.component` 를 그 자리에 복사). 호스트(Logic 등)가 켜져 있었다면 다시 켭니다.

실행 인자 `--spectrum` 을 주면 Map 오른쪽 위에 **Spectrum** 버튼이 생깁니다 (출력 주파수 분석 창, 개발·테스트용).
Windows `aNAMorphic-Rig.exe --spectrum`, macOS `open aNAMorphic-Rig.app --args --spectrum`, Linux `./aNAMorphic-Rig --spectrum`.

## 3. Build Rules

`CMakeLists.txt` 와 빌드 스크립트의 규칙입니다.

- 컴파일러는 clang 으로 통일 (Windows 는 clang-cl). 다른 컴파일러면 CMake 가 멈춥니다
- 빌드 타입을 주지 않으면 Release. NAM 은 Debug 로는 실시간 처리가 안 될 만큼 느립니다
- 프로젝트 루트에 직접 빌드할 수 없습니다. `build/` 같은 별도 폴더를 쓰세요
- 직접 빌드하려면:
  ```
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
  cmake --build build
  ```

프로젝트를 Dropbox 폴더에 두는 경우 `script/dropbox-ignore.*` 를 실행하면 `build/`, `cmake-build-debug/`, `cmake-build-release/` 가 동기화에서 빠집니다.

## 4. Directory Structure

```
~/aNAMorphic-Rig/
├── library/
│   ├── JUCE/juce-9.0.4-linux/JUCE      <- OS에 맞는 JUCE 프레임워크 폴더를 CMake가 자동 선택
│   ├── JUCE/juce-9.0.4-osx/JUCE
│   ├── JUCE/juce-9.0.4-windows/JUCE
│   └── NeuralAmpModelerCore-0.6.0      <- Dependencies/eigen, nlohmann 까지 받아져 있어야 함
├── script/                             <- 각 플랫폼용 스크립트 (Windows - ps1, macOS - zsh, Linux - bash)
│   ├── setup.*                         빌드 도구/의존 패키지 설치
│   └── dropbox-ignore.*                빌드 폴더를 Dropbox 동기화에서 제외
├── source/                             <- 모든 소스
│   ├── Main.cpp                        Standalone 앱 시작·종료 (앱 모양 켜기, DeviceBridge·StandaloneWindow 만들기)
│   ├── AppPaths.*                      사용자 데이터(~/Documents/aNAMorphic-Rig) 경로 모음, 처음 실행 시 기본 폴더/설정 파일 생성·깨진 설정 파일 복구
│   ├── ValueSteps.h                    값 단위 (dB 소수 1자리, Hz 정수, Q 소수 2자리): 노브 조작과 저장
│   ├── engine/                         오디오 처리 (UI 모름)
│   │   ├── Block.h                     블록 공통 인터페이스, 블록 종류 (None / NAM / IR), 전환 시간 20 ms
│   │   ├── BlockFactory.*              블록 종류별 로딩 (블록 종류를 늘릴 때 여기에 한 줄)
│   │   ├── NamBlock.*                  .nam 캡처 (NAM Core) + 뒤에 EQ
│   │   ├── IrBlock.*                   .wav IR (juce::dsp::Convolution) + 뒤에 L. Cut / H. Cut
│   │   ├── Merge.h                     병렬 두 갈래 합류 (갈래별 게인)
│   │   ├── AudioEngine.*               처리 핵심 (prepare / process / release): 직렬/병렬 체인 처리, 크로스페이드, 입출력 볼륨, 튜너 뮤트(출력 무음 페이드) + 튜너 입력 기록
│   │   └── param/                      블록 파라미터
│   │       ├── common/                 BlockParams (파라미터 정의 + 지금 씬 값), ParamStage (블록 뒤 처리 틀), Biquad
│   │       ├── nam/                    NamParams (B / M / T, Freq, Middle Q), EqStage (3밴드 peak EQ)
│   │       └── ir/                     IrParams (L. Cut / H. Cut), CutStage (Butterworth 24 dB/oct)
│   ├── library/
│   │   ├── NamMetadata.*               .nam 파일의 메타데이터(이름, 장비 종류 등)만 읽기
│   │   ├── PresetLibrary.*             preset/ 의 프리셋 파일 목록(이름순), 이웃 찾기, Save, 삭제(휴지통)
│   │   └── LibraryImport.*             외부 NAM / WAV 파일을 라이브러리로 복사(같은 이름은 덮어쓰기), 성공 / 실패 집계
│   ├── model/
│   │   └── Model.*                     체인(직렬/병렬 트리) 편집 상태(작업본은 메모리에만), 프리셋 열기·Save, 씬, 백그라운드 로딩
│   ├── processor/
│   │   ├── Processor.*                 엔진·모델의 주인 (juce::AudioProcessor). 처리 핵심 호출, CPU 부하 측정, 엔진 정리 타이머, 플러그인 진입점(createPluginFilter)
│   │   └── DeviceBridge.*              Standalone 의 오디오 담당: 장치 열기·저장(audio-device.xml), 장치 콜백 → 프로세서
│   ├── tuner/                          튜너 분석 (화면 없음)
│   │   ├── PitchDetector.*             YIN 피치 검출, 주파수 → 음 이름·cents
│   │   └── TunerAnalyzer.*             엔진 입력 → 튜너 상태(TunerState), 중앙값·신호 없음 판단
│   └── ui/                             화면
│       ├── MainView.*                  전체 배치, Edit / Live 모드 전환, 저장 안 한 편집 경고(Save / Ignore / Cancel), 외부 파일 드롭과 가져오기 큐
│       ├── PluginWindow.*              플러그인 화면 (MainView 를 그대로 담음, 1024 x 768 고정)
│       ├── StandaloneWindow.*          Standalone 화면 (MainView 를 담은 창, 1024 x 768 고정, 종료 확인 Quit / Cancel)
│       ├── TopBar.h                    TopBar 기반 (◀ / 프리셋 이름 / ▶). EditTopBar, LiveTopBar 가 상속
│       ├── FootBar.*                   FootBar 기반 (Tuner, Scene / Stomp 스위치, Live 칸). EditFootBar, LiveFootBar 가 상속
│       ├── BottomBar.*                 입출력 볼륨 노브, IN / OUT 미터, CPU, 출력 뮤트
│       ├── VolumeKnob.*                볼륨 노브
│       ├── parts/                      화면을 만드는 재료 (헤더만, Edit·Live 공용)
│       │   ├── Mouse.h                 마우스 규칙 (왼쪽 클릭만: LeftClickOnly, isLeftClick)
│       │   ├── LookAndFeel.h           앱 기본 모양 (AppLookAndFeel), 노브 모양 (KnobLookAndFeel)
│       │   ├── Modal.h                 모달 창, 경고창(버튼으로만 닫힘) / 알림창(Esc·OS 창 닫기도), 리셋 경고, 저장 실패 경고, 닫는 길 판단(OwnedModal)
│       │   ├── Controls.h              조작 부품: 전원 버튼, 귀퉁이 버튼, 이름 편집, 편집 슬라이더, 값 칸, Undo 강조 다시 그리기
│       │   ├── Grid.h                  아래 줄 14칸 격자, ParamBar 구분선
│       │   ├── ValueText.h             dB 글자·입력 해석, 장치 채널 글자·목록
│       │   ├── Style.h                 스타일 그리기 도우미 (style::): 사각 테두리, 글자 줄바꿈, 칸·표시 칸·켜짐 표시, 프리셋 이름 칸, Undo 강조
│       │   ├── Colors.h                프로그램의 모든 색 (style::, 쓰임새 이름)
│       │   └── FontSizes.h             프로그램의 모든 글자 크기 (style::, 고정값)
│       ├── edit/                       Edit 모드 화면
│       │   ├── EditView.*              Edit 화면 배치
│       │   ├── EditTopBar.*            Preset Browser, 이전/다음, Undo / Redo, 프리셋 이름(`*` = 저장 안 한 편집), Save, Reset..., 설정 버튼
│       │   ├── Map.*                   Map (직렬/병렬 체인, 합류 버튼), 왼쪽 위 오류·경고 문구
│       │   ├── ParamBar.*              선택 블록 / 합류 파라미터, Param Reset / Level Reset
│       │   ├── ParamPanel.h            블록 종류별 파라미터 패널 틀, 영역 묶음(ParamGroup)
│       │   ├── NamParamPanel.*         NAM 파라미터 패널
│       │   ├── IrParamPanel.*          IR 파라미터 패널
│       │   ├── Selector.*              블록 고르기 (Built-in / NAM / IR 라이브러리 표, Search / Folder / Refresh)
│       │   ├── ParamKnob.*             블록 파라미터 노브 ([노브][이름 / 값])
│       │   ├── PresetSaveModal.*       Save 모달 (이름, Character, Instrument)
│       │   ├── PresetBrowserModal.*    프리셋 목록 모달 (정렬, 검색, 더블클릭으로 열기. Close / X / Esc 로 닫힘)
│       │   ├── SettingsModal.*         설정 모달 (오디오 장치·입출력 채널·형식, 저장/취소, Open Source)
│       │   ├── LicenseModal.*          라이선스 고지 모달 (이 프로그램 AGPLv3, 오픈 소스 목록과 원문)
│       │   ├── TunerModal.*            튜너 모달 (게이지 + 기준음 값 상자), 20 Hz 로 엔진 입력 분석
│       │   ├── TunerGauge.*            튜너 모달의 반원 게이지
│       │   ├── Tile.h                  Map Tile(블록, IN / OUT)·Stomp 칸·끄는 그림의 모양과 끌기 내용 (tile::)
│       │   ├── Table.h                 표 행 모양·머리줄, 행 마우스 규칙 (Selector, Preset Browser)
│       │   ├── SpectrumWindow.*        출력 주파수 분석 창 (실행 인자 --spectrum 일 때만, 테스트용)
│       │   └── EditFootBar.*           씬 버튼, Copy / Swap, Scene Reset, Live 버튼
│       └── live/                       Live 모드 화면
│           ├── LiveView.*              Live 화면 배치
│           ├── PadGrid.*               Pad 4 x 2
│           ├── MiniTuner.*             LiveFootBar 의 간이 튜너
│           └── LiveTopBar.*            이전/다음 프리셋, 프리셋 이름
├── build.*                             <- 각 플랫폼용 빌드 스크립트 (Windows - ps1, macOS - zsh, Linux - bash)
├── build2.*                            <- 클린 빌드 스크립트
├── CMakeLists.txt

(빌드 완료 시)
└── build/                              <- 빌드 결과물 (git 올리지 말것!!!!)
```

## 5. User Data

앱이 쓰는 파일은 OS별 문서 폴더 아래에 있습니다. 처음 실행할 때 빠진 폴더와 파일은 자동으로 만들어집니다.

```
~/Documents/aNAMorphic-Rig/             (Windows: C:\Users\<user>\Documents\aNAMorphic-Rig)
├── settings.json                       앱 전역 설정: 입력/출력 볼륨 dB(소수 1자리), 튜너 기준음 Hz(정수, 410~470, 기본 440), 튜너 뮤트 `editTunerMute` / `liveTunerMute`(기본 true), 마지막으로 열려 있던 프리셋 이름 `preset` (없거나 깨지면 기본값으로 생성, 볼륨 노브·튜너 기준음 드래그 끝, 기준음 입력 적용, 튜너 뮤트 누를 때, 종료 시 저장)
├── settings.json.bak                   깨진 settings.json 을 다시 만들 때 남기는 백업
├── audio-device.xml                    오디오 장치 설정 (처음 실행 시 기본 장치로 생성, Settings 에서 Save 하거나 종료할 때 저장). 입력 채널 하나, 출력 채널 하나 또는 스테레오 쌍도 여기에 (JUCE 형식, 고른 채널만 연다)
├── nam/                                *.nam 캡처를 여기에 넣으면 Selector NAM 목록에 표시
├── ir/                                 *.wav IR 을 여기에 넣으면 Selector IR 목록에 표시
└── preset/
    ├── {이름}.json                     프리셋 (JSON). 이름 32자까지, 대소문자 구분 없음. Save 를 누를 때만 씀
    └── *.json.bak                      JSON 객체로 읽히지 않는(깨진) 프리셋 파일은 이 이름으로 바꿔 두고 목록에서 뺌
```

출력 뮤트는 저장하지 않습니다 (프리셋을 바꿔도 유지, 앱을 다시 켜면 해제).

라이브러리 가져오기와 갱신

- `MainView`가 OS 파일 드롭을 Edit 모드에서만 받습니다(Live 모드는 `isInterestedInFileDrag`가 false). 제목표시줄은 부모 `DocumentWindow`이므로 제외되며, Edit의 모든 자식 영역은 메인 컴포넌트로 전달됩니다. 앱 내부의 블록 드래그와는 별도 경로입니다.
- 드롭한 항목마다 성공 / 실패만 있습니다. `.nam` / `.wav`는 대소문자 구분 없이 받아 `nam/` / `ir/` 바로 아래에 같은 이름으로 저장하고(확장자는 소문자), 같은 이름이 있으면 덮어씁니다. 라이브러리 안의 파일도 예외 없이 다시 씁니다. 폴더, 다른 확장자, 복사 오류는 실패입니다(이유는 따로 보여 주지 않음).
- `LibraryImport`는 UI·모델·오디오를 참조하지 않습니다. 단일 `ThreadPool`에서 드롭 순서대로 복사합니다. 같은 폴더의 숨은 임시 파일에 다 쓴 뒤 교체하므로(`paths::writeText`와 같은 방식) 실패·취소해도 기존 파일은 그대로이고, 자기 자신을 다시 드롭해도 안전합니다.
- 종료 시 대기 작업을 취소하고 진행 중 작업은 버퍼 단위로 중단합니다(최대 10초, `Model` 로더와 같음). 완료 콜백은 메시지 스레드에서 `SafePointer`를 확인한 뒤 드롭당 한 번 결과 알림(`showNotice`: `x imported` / `y failed` + 실패 이름 목록)을 띄웁니다.
- 드롭 뒤 목록은 전체 스캔(`refreshLibrary()`) 대신 `EditView::addLibraryFiles()` → `Selector::addFiles()`로 저장한 파일만 메타데이터를 읽어 캐시에 넣습니다(같은 경로면 교체). 검색어만 지웁니다(탭·강조는 그대로).
- 같은 이름을 덮어써 지금 프리셋이 그 파일을 쓰고 있으면 `Model::reloadFile()`이 그 블록을 다시 로딩합니다(옛 소리 유지 → 준비되면 20 ms 크로스페이드, 파라미터 유지, Undo·저장 없음). 되돌리기 이력은 파일 경로 단위라, 이력 안의 같은 파일 블록에 로딩 표시를 해 두어 되돌릴 때 `step()`이 새 내용으로 다시 로딩합니다.
- Selector 오른쪽 Refresh는 `EditView::refreshLibrary()` → `Selector::refreshLibrary()`(NAM / IR 하위 폴더 재귀)로 다시 읽은 뒤 "Library refreshed." 알림을 띄웁니다. Selector 는 블록을 다시 고른 것처럼 맞춥니다(검색어 지움, 정렬·열 폭 유지). 스캔은 심볼릭 링크를 따라가지 않습니다. 프리셋 목록은 Preset Browser 의 Refresh(`Model::refreshPreset()`, `preset/` 바로 아래만)가 따로 읽습니다.
- Selector 의 `Folder`는 보고 있는 카테고리의 폴더(`paths::namDir()` / `paths::irDir()`)를, Preset Browser 의 `Folder`는 `paths::presetDir()`를 `startAsProcess()`로 엽니다(Linux xdg-open, macOS Finder, Windows 탐색기). Selector 것은 합류 버튼 선택 중과 Built-in 카테고리에서 비활성입니다. 파일 관리자가 뜨지 않아도 경고는 띄우지 않습니다. 파일 이동 추적이나 프리셋 경로 마이그레이션은 하지 않으므로, 사용 중인 파일을 옮겼다면 블록에 새 경로를 다시 지정해야 합니다.

프리셋

- 디스크는 시작할 때와 Preset Browser 의 Refresh 때만 읽습니다(`PresetLibrary::refresh()`). 읽은 프리셋은 이름순 map(대소문자 무시, 숫자는 크기순)에 두고, ◀ ▶ 와 Preset Browser 가 같은 순서를 씁니다(끝에서 돌지 않음).
- 작업본은 메모리에만 있고 Save 로만 파일에 씁니다(`Model::savePreset()` → `PresetLibrary::save()`). 프리셋은 이름으로만 구분합니다. 없는 이름이면 바로 새 프리셋(옛 것은 남음), 이미 있는 이름이면 지금 열린 프리셋의 이름이어도 덮어쓰기 확인(Overwrite / Cancel) 뒤 덮어씁니다. Save 하면 Undo 이력을 비웁니다. 씬만 바꾼 것은 편집이 아닙니다.
- 내장 프리셋 `Default` 는 코드에 든 빈 프리셋이고 파일이 아닙니다(목록에 없음, ◀ 없음, ▶ = 이름순 첫 프리셋). 시작할 때 `settings.json` 의 `preset` 이름이 목록에 없으면 이름순 첫 프리셋, 프리셋이 하나도 없으면 내장 프리셋으로 엽니다.
- 이름은 파일명에만 있습니다(`Lead Boost.json`). 이름에는 `/ : \ * ? " < > |` 를 쓸 수 없습니다. 삭제는 Preset Browser 의 Delete...(`Model::deletePreset()`, 파일을 휴지통으로)이고, 열려 있는 프리셋을 지우면 이름순 다음 → 이전 → 내장 프리셋을 엽니다.

프리셋 파일 형식

```json
{
  "version": 1,
  "character": "Clean",
  "instrument": "Electric Guitar",
  "scene": 1,
  "sceneNames": [ "Scene 1", ... 8개 ],
  "blocks": [
    { "type": "nam", "file": "nam/pack/drive.nam", "on": [true, true, false, ...8개],
      "params": { "bassDb": [0.0, ...8개], "bassHz": [100, ...8개], ... } },
    { "type": "parallel",
      "branches": [
        { "on": [true, ...8개], "level": [-3.0, ...8개],
          "blocks": [ { "type": "nam", "file": "nam/clean.nam", "on": [true, ...8개] } ] },
        { "on": [true, false, ...8개], "level": [-3.0, ...8개],
          "blocks": [ { "type": "nam", "file": "nam/lead.nam", "on": [true, ...8개] } ] }
      ] },
    { "type": "ir",  "file": "ir/cab.wav",  "on": [true, ...8개],
      "params": { "lowCutOn": [false, ...8개], "lowCutHz": [100, ...8개], "highCutOn": [false, ...8개], "highCutHz": [5000, ...8개] } }
  ]
}
```

- `character` : `Clean` / `Drive` / `Hi-Gain` / `Fuzzy` / `Other`, `instrument` : `Electric Guitar` / `Acoustic Guitar` / `Electric Bass` / `Acoustic Bass` / `Other`. 목록에 없는 값은 `Other`
- `scene` : 열 때의 씬 1~8 (화면에 보이는 번호 그대로). 이상한 값은 1
- `sceneNames` : 씬 1~8 의 이름. 이상한 값은 `Scene n`
- `blocks` : IN 에서 OUT 까지의 본 줄. 블록 또는 병렬
- `type` : `nam` / `ir` / `none`(미지정 블록, 소리 그대로 통과) / `parallel`(병렬)
- `file` : 사용자 데이터 폴더 기준 경로(`nam/...`, `ir/...`), 구분 글자는 OS 와 상관없이 `/`. 폴더 밖을 가리키면 로딩 실패(빨간 빗금). 파일이 필요한 종류인데 경로가 비어 있으면 미지정 블록으로 읽음
- `on` : 씬 1~8 에서 이 블록의 On/Off (Off = 바이패스)
- `params` : NAM / IR 블록의 파라미터. 이름마다 씬 1~8 의 값. 스위치는 true / false, dB 는 소수 1자리, Hz 는 정수, Q 는 소수 2자리.
  없거나 이상한 값은 기본값, 범위 밖은 범위 안으로
  - NAM (모델 앞 Gain, 모델 뒤 3밴드 EQ(세 밴드 모두 peak) + Presence / Resonance, 모두 항상 켜짐)

    | 이름 | 범위 | 기본 |
    |---|---|---|
    | `gainDb` | -18 ~ 18 dB (모델 앞 입력 게인) | 0 |
    | `bassDb` / `middleDb` / `trebleDb` | -18 ~ 18 dB | 0 |
    | `bassHz` | 25 ~ 400 Hz | 100 |
    | `middleHz` | 400 ~ 2500 Hz | 1000 |
    | `middleQ` | 0.2 ~ 3.2 (Middle 폭, Bass / Treble 은 0.8 고정) | 0.8 |
    | `trebleHz` | 2500 ~ 10000 Hz | 5000 |
    | `presenceDb` | -18 ~ 18 dB (high shelf 4 kHz) | 0 |
    | `resonanceDb` | -18 ~ 18 dB (low shelf + peak 80 Hz) | 0 |

  - IR (블록 뒤 L. Cut / H. Cut, 24 dB/oct)

    | 이름 | 범위 | 기본 |
    |---|---|---|
    | `lowCutOn` / `highCutOn` | true / false | false |
    | `lowCutHz` | 25 ~ 400 Hz | 100 |
    | `highCutHz` | 1250 ~ 20000 Hz | 5000 |

  - 공용 (모든 블록 종류, 블록 소리 맨 끝)

    | 이름 | 범위 | 기본 |
    |---|---|---|
    | `outputDb` | -18 ~ 18 dB | 0 |

- `branches` : 병렬의 위 / 아래 두 갈래. 갈래 안에는 블록만 (병렬은 한 단계). 두 갈래는 합류에서 다시 합쳐짐
  - `on` : 씬 1~8 에서 이 갈래의 On/Off (Off = 그 갈래 무음)
  - `level` : 씬 1~8 에서 이 갈래의 레벨 dB, 소수 1자리 (-60 = -inf ~ 0, 기본 -3)
  - 갈래가 두 개가 아니면 병렬을 버리고, 블록이 없는 갈래가 있으면 남은 갈래의 블록만 본 줄에 둠

플러그인 (AU) 의 화면

- 플러그인 화면은 Standalone 과 같은 `MainView` 입니다(`PluginWindow`). 플러그인에는 Settings 버튼만 없습니다(`Model::isPlugin()`. 오디오 장치·채널은 호스트가 정합니다). 그 밖에는 Live 모드까지 Standalone 과 같습니다.
- Map IN / OUT 은 호스트가 정한 버스의 채널을 보여 줍니다(Standalone 은 Settings 에서 고른 장치 채널).
- 모달(경고창, 알림창, Settings, Save, Preset Browser, 튜너)은 별도 창이라 프로그램 창 밖으로도 옮길 수 있습니다(Standalone 도 같음, `Modal.h`). 콤보박스 목록도 별도 팝업 창이라 모달 창 경계에서 잘리지 않습니다(JUCE 기본). 노브 값 팝업은 프로그램 화면 맨 위 컴포넌트의 자식으로 그립니다(`screenRoot`).

플러그인 (AU) 의 상태

- 플러그인은 `settings.json` 과 `audio-device.xml` 을 읽지도 쓰지도 않습니다(`Model` 의 `Host::plugin`). 새 인스턴스는 내장 프리셋, 볼륨 0 dB, 튜너 기준음 440 Hz 로 시작합니다.
- 상태는 호스트가 달라 할 때 덩어리(JSON 글, UTF-8)로 넘기고 호스트 프로젝트에 들어갑니다(`Processor::getStateInformation()` / `setStateInformation()` → `Model::getState()` / `setState()`).
- 플러그인은 꺼지지 않는 Standalone 입니다: 창을 닫았다 열어도, 프로젝트를 다시 열어도 닫기 전 그대로입니다. 덩어리 = `{ "version", "model", "view" }`.
  - `model` = 모델(`Model`)이 가진 것 전부: 프리셋 이름(내장이면 빈 글), 저장 안 한 편집 표시(`*`), 볼륨, MUTE, 튜너 기준음, 튜너 뮤트, 모드(Edit / Live, Scene / Stomp), Stomp On/Off, 선택, 작업본 내용(프리셋 파일과 같은 내용), Undo / Redo 이력. 다시 열 때 이력의 블록까지 미리 로딩해 Undo 가 바로 됩니다(같은 DSP 를 쓰던 블록끼리는 한 번만).
  - `view` = 화면이 직접 가진 값 전부: Selector 의 탭·검색어·강조한 행·스크롤·표의 열 폭과 정렬, Map 스크롤. 화면 객체는 창을 닫으면 지워지므로 프로세서가 맡아 두고(`Processor::viewState`) 새 화면이 읽어 맞춥니다.
  - 돌아오지 않는 것: 모달(닫힌 상태로), 튜너(꺼진 상태로), 조작 도중의 순간 상태.
  - Standalone 은 지금처럼 켤 때 기본값으로 시작합니다(`model` / `view` 를 어디에도 적지 않음).
- 다시 열 때 이름과 `*` 는 덩어리의 것을 그대로 씁니다(라이브러리와 비교하지 않음: 그사이 라이브러리가 바뀌어도 프로젝트의 소리는 그대로).
- 오프라인 바운스(호스트가 실시간이 아닌 처리로 부를 때, `isNonRealtime()`)는 블록 로딩이 끝나 소리에 들어갈 때까지 처리를 멈추고 기다립니다(`Processor::waitForLoadsOffline()`, `Model::isLoadPending()`). 한도는 30초(`offlineLoadWaitMs`)이고 넘으면 옛 소리로 계속합니다. 실시간 연주에서는 기다리지 않습니다.

```json
{ "version": 1, "name": "Lead", "modified": true, "inputGainDb": 0.0, "outputGainDb": -3.5, "tunerPitch": 440,
  "editTunerMute": true, "liveTunerMute": true, "preset": { 프리셋 파일과 같은 내용 } }
```
