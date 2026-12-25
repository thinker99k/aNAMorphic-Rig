# aNAMorphic-Rig
#
# 빌드는 프로젝트 루트의 build 스크립트로 (build.ps1 / build.zsh / build.bash). 직접 하려면:
#   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
#         -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++    (Windows: clang-cl)
#   cmake --build build
#
# 빌드 분기 (옵션 하나, 아래 "빌드 분기" 블록):
#   옵션 없음 (기본, 매뉴얼의 설치 방법) : Standalone 앱만, 이 컴퓨터의 아키텍처 하나
#       Windows : build/aNAMorphic-Rig_artefacts/Release/aNAMorphic-Rig.exe
#       macOS   : build/aNAMorphic-Rig_artefacts/Release/aNAMorphic-Rig.app   (Xcode 명령줄 도구면 된다)
#       Linux   : build/aNAMorphic-Rig_artefacts/Release/aNAMorphic-Rig
#   -DAR_PLUGIN=ON (플러그인까지)
#       macOS   : 앱 + AU 플러그인 (Xcode 필요). 이 맥의 아키텍처 하나
#                   build/aNAMorphic-Rig_artefacts/Release/aNAMorphic-Rig_<amd64|arm64>.app / .component
#                 Universal 은 안 만든다
#                 이 맥의 아키텍처에 맞는 플러그인은 ~/Library/Audio/Plug-Ins/Components/ 에도 설치한다
#       Windows : 앱만 (VST3 는 아직 구현 전이라 Standalone 과 같다)
#       Linux   : 앱만 (Standalone 과 같다)
#   그 밖의 OS : 산출물 없음 (CMake 가 멈춘다)

cmake_minimum_required(VERSION 3.22)

# 컴파일러를 따로 지정하지 않으면 clang 사용 (CLion 기본 설정 대비)
if(NOT CMAKE_CXX_COMPILER)
    if(CMAKE_HOST_WIN32)
        set(CMAKE_C_COMPILER clang-cl)
        set(CMAKE_CXX_COMPILER clang-cl)
    else()
        set(CMAKE_C_COMPILER clang)
        set(CMAKE_CXX_COMPILER clang++)
    endif()
endif()

# Windows: clang 19 (VS Build Tools 동봉) 우회. clang 내장 intrin.h 의 _xend 선언과 rtmintrin.h 의 정의가 충돌해
# "multiversioning ... always_inline" 에러가 난다. rtmintrin.h 의 include guard 를 미리 정의해 건너뛴다.
# -D 옵션이 아니라 환경변수인 이유: JUCE 가 configure 중 따로 돌리는 juceaide 빌드에는 환경변수만 전달된다.
# CFLAGS 는 첫 configure 때만 읽힌다 (project() 보다 앞이어야 한다).
if(CMAKE_HOST_WIN32)
    set(ENV{CFLAGS}   "$ENV{CFLAGS} -D__RTMINTRIN_H")
    set(ENV{CXXFLAGS} "$ENV{CXXFLAGS} -D__RTMINTRIN_H")
endif()

# macOS: 지원 하한 13.0 (project() 보다 앞이어야 한다)
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "macOS deployment target")

project(aNAMorphic-Rig VERSION 0.0.1 LANGUAGES C CXX)

# 빌드 타입을 안 주면 Release. NAM은 Debug로 돌리면 실시간 처리가 안 될 만큼 느림.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()


set(CMAKE_CXX_STANDARD 20)              # NAM Core가 C++20을 요구
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # clangd / IDE 자동완성용

# 팀 규칙: 컴파일러는 clang으로 통일 (Windows는 clang-cl도 Clang으로 잡힘)
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR
        "clang으로 빌드해야 합니다. 현재 컴파일러: ${CMAKE_CXX_COMPILER_ID}\n"
        "예) -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++  (Windows: clang-cl)")
endif()

# ---------------------------------------------------------------------------
# x86-64: AVX2 + FMA 로 컴파일 (기본 켜짐). NAM 의 행렬 연산(Eigen)이 컴파일 때 켜진 명령어로 SIMD 를 고른다.
#   JUCE 모듈까지 포함해 이 프로젝트의 모든 소스에 같은 플래그 (아래 add_subdirectory 보다 앞이어야 한다).
#   AVX2 / FMA 가 없는 CPU (Haswell / Zen 이전) 에서는 실행되지 않는다: 그런 CPU 용은 -DAR_X86_AVX2_FMA=OFF
#   측정은 bench/performance (플래그 없는 것 / 있는 것 두 바이너리)
# ---------------------------------------------------------------------------
option(AR_X86_AVX2_FMA "x86-64 에서 AVX2 + FMA 로 컴파일" ON)

# ---------------------------------------------------------------------------
# 빌드 분기 (맨 위 주석의 표)
#   AR_PLUGIN : 안 주면(OFF) Standalone 앱만 / ON = 플러그인까지 (지금은 macOS AU 만, Windows VST3 는 구현 전)
# ---------------------------------------------------------------------------
option(AR_PLUGIN "플러그인까지 빌드 (안 주면 Standalone 앱만)" OFF)

if(WIN32)
    set(AR_BUILD_OS "windows")
elseif(APPLE)
    set(AR_BUILD_OS "osx")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(AR_BUILD_OS "linux")
else()
    message(FATAL_ERROR "failed to detect OS: ${CMAKE_SYSTEM_NAME} (Windows / macOS / Linux 만 빌드)")
endif()

# ---------------------------------------------------------------------------
# macOS 플러그인 빌드 (AR_PLUGIN=ON): 앱 + AU 플러그인. 안쪽 빌드는 Xcode 생성기 (묶음 ad-hoc 서명까지, Xcode 설치 필요)
#   아키텍처를 지정하지 않은 바깥 빌드는 이 맥의 아키텍처로 안쪽 빌드(build/<아키텍처>)를 한 번 돌리고,
#   다 된 앱과 플러그인을 결과물 자리에 이름 뒤 _amd64 / _arm64 를 붙여 복사한다 (묶음 안의 이름은 그대로 aNAMorphic-Rig)
#   플러그인은 호스트가 찾는 자리에도 복사한다
#   -DCMAKE_OSX_ARCHITECTURES=<하나> 를 직접 주면 그 아키텍처만 이 폴더에 바로 빌드한다
# ---------------------------------------------------------------------------
if(APPLE AND AR_PLUGIN AND NOT CMAKE_OSX_ARCHITECTURES)
    include(ExternalProject)

    set(_products "${CMAKE_BINARY_DIR}/aNAMorphic-Rig_artefacts/Release")
    set(_components "$ENV{HOME}/Library/Audio/Plug-Ins/Components")

    # 이 맥의 아키텍처 하나
    set(_arch ${CMAKE_HOST_SYSTEM_PROCESSOR})
    if(_arch STREQUAL "x86_64")
        set(_suffix amd64)
    else()
        set(_suffix ${_arch})
    endif()

    set(_install_plugin
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${_components}"
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_components}/aNAMorphic-Rig.component"
        COMMAND ditto "<BINARY_DIR>/aNAMorphic-Rig_artefacts/Release/AU/aNAMorphic-Rig.component"
                      "${_components}/aNAMorphic-Rig.component")

    ExternalProject_Add(aNAMorphic-Rig-${_arch}
        SOURCE_DIR "${CMAKE_SOURCE_DIR}"
        BINARY_DIR "${CMAKE_BINARY_DIR}/${_arch}"
        CMAKE_GENERATOR Xcode
        CMAKE_ARGS
            -DCMAKE_OSX_ARCHITECTURES=${_arch}
            -DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}
            -DAR_X86_AVX2_FMA=${AR_X86_AVX2_FMA}
            -DAR_PLUGIN=ON
        # ZERO_CHECK 먼저: CMakeLists.txt 가 바뀌었으면 Xcode 프로젝트를 다시 만든 뒤에 빌드한다
        # (한 번에 하면 Xcode 가 다시 만들기 전의 프로젝트로 빌드해서, 소스 파일을 추가한 첫 빌드가 링크에서 실패한다)
        BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release --target ZERO_CHECK
              COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release
        BUILD_ALWAYS TRUE
        USES_TERMINAL_BUILD TRUE
        # ditto: 번들 안의 심볼릭 링크·서명을 그대로 복사
        INSTALL_COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_products}/aNAMorphic-Rig_${_suffix}.app"
                COMMAND ditto "<BINARY_DIR>/aNAMorphic-Rig_artefacts/Release/aNAMorphic-Rig.app"
                              "${_products}/aNAMorphic-Rig_${_suffix}.app"
                COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_products}/aNAMorphic-Rig_${_suffix}.component"
                COMMAND ditto "<BINARY_DIR>/aNAMorphic-Rig_artefacts/Release/AU/aNAMorphic-Rig.component"
                              "${_products}/aNAMorphic-Rig_${_suffix}.component"
                ${_install_plugin})

    return()
endif()

# 빌드 대상 아키텍처 (macOS 에서 아키텍처를 정해 줬으면 그것, 그 밖에는 이 컴퓨터)
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
    set(AR_TARGET_ARCH "${CMAKE_OSX_ARCHITECTURES}")
else()
    set(AR_TARGET_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
endif()

if(AR_X86_AVX2_FMA AND AR_TARGET_ARCH MATCHES "^(x86_64|AMD64|amd64)$")
    if(MSVC)   # clang-cl. /arch:AVX2 는 FMA 도 켠다
        add_compile_options(/arch:AVX2)
    else()
        add_compile_options(-mavx2 -mfma)
    endif()
    message(STATUS "SIMD : AVX2 + FMA")
else()
    message(STATUS "SIMD : 컴파일러 기본")
endif()

# ---------------------------------------------------------------------------
# 라이브러리 경로 (OS별 JUCE 폴더 자동 선택)
# ---------------------------------------------------------------------------
set(AR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")

# 루트에서 바로 cmake 를 돌리면 루트가 빌드 산출물로 어질러지므로 막는다
if(CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
    message(FATAL_ERROR
        "프로젝트 루트에 직접 빌드하지 마세요. build/ 폴더를 쓰세요:\n"
        "  cmake -S . -B build ...\n"
        "(이미 생긴 CMakeCache.txt 와 CMakeFiles/ 는 지우고 다시 실행)")
endif()

set(AR_JUCE_VER "9.0.4")
set(AR_NAMCORE_VER "0.6.0")

set(AR_JUCE_DIR "${AR_ROOT}/library/JUCE/juce-${AR_JUCE_VER}-${AR_BUILD_OS}/JUCE")
set(AR_NAMCORE_DIR "${AR_ROOT}/library/NeuralAmpModelerCore-${AR_NAMCORE_VER}")

foreach(_req "${AR_JUCE_DIR}/CMakeLists.txt"
             "${AR_NAMCORE_DIR}/NAM/dsp.h"
             "${AR_NAMCORE_DIR}/Dependencies/eigen/Eigen/Core"
             "${AR_NAMCORE_DIR}/Dependencies/nlohmann/json.hpp")
    if(NOT EXISTS "${_req}")
        message(FATAL_ERROR "필요한 파일이 없습니다: ${_req}\n"
                            "library/ 폴더 구성과 git 서브모듈(eigen 등)을 확인하세요.")
    endif()
endforeach()

message(STATUS "JUCE : ${AR_JUCE_DIR}")
message(STATUS "NAM  : ${AR_NAMCORE_DIR}")

add_subdirectory("${AR_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")

# ---------------------------------------------------------------------------
# macOS (Xcode 생성기): 로컬 빌드는 ad-hoc 서명. 배포용 서명·공증은 따로
# ---------------------------------------------------------------------------
if(CMAKE_GENERATOR STREQUAL "Xcode")
    set(CMAKE_XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "-")
    set(CMAKE_XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Manual")
    set(CMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "")
endif()

# ---------------------------------------------------------------------------
# namcore : NAM Core에는 라이브러리 타깃이 없어서 직접 묶음
#
# 주의: STATIC 이 아니라 OBJECT 라이브러리여야 하고, .o 가 최종 실행 파일에 직접 링크되어야 한다.
# NAM은 WaveNet/LSTM 등 아키텍처를 전역 static 객체로 "자가 등록"하는데,
# 정적 라이브러리(.a/.lib)로 만들면 링커가 아무도 참조하지 않는 .o 를 버려서
# 실행 시 "No config parser registered for architecture: WaveNet" 오류가 난다.
# 우리 코드는 정적 라이브러리(플러그인 공용 코드)에 들어가므로, 최종 타깃마다 .o 를 따로 넣는다 (아래 TARGET_OBJECTS).
# (STATIC + 통째 링크(WHOLE_ARCHIVE)는 동작은 하지만 느리다: 같은 프리셋에서 프로세스 CPU 약 36 % -> 40 %, 2026-12-08 인텔 맥 실측)
# ---------------------------------------------------------------------------
file(GLOB NAMCORE_SOURCES CONFIGURE_DEPENDS
    "${AR_NAMCORE_DIR}/NAM/*.cpp"
    "${AR_NAMCORE_DIR}/NAM/*/*.cpp")

add_library(namcore OBJECT ${NAMCORE_SOURCES})

# SYSTEM: 외부 코드의 경고가 우리 빌드 로그를 덮지 않게
target_include_directories(namcore SYSTEM PUBLIC
    "${AR_NAMCORE_DIR}"
    "${AR_NAMCORE_DIR}/Dependencies/eigen"
    "${AR_NAMCORE_DIR}/Dependencies/nlohmann")

target_compile_definitions(namcore
    PUBLIC
        NAM_SAMPLE_FLOAT        # NAM 샘플 타입을 float로 (기본은 double). 앱과 반드시 동일해야 함
        NAM_ENABLE_A2_FAST      # A2 계열 WaveNet 고속 경로
    PRIVATE
        $<$<BOOL:${WIN32}>:NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES>)

set_target_properties(namcore PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Xcode 는 기본으로 경고를 더 켠다 (-Wshorten-64-to-32 등). 외부 코드라 고치지 않고 끈다
if(CMAKE_GENERATOR STREQUAL "Xcode")
    target_compile_options(namcore PRIVATE -w)
endif()

# ---------------------------------------------------------------------------
# 앱 : 세 OS 모두 플러그인 타깃 (juce_add_plugin)
#   Standalone = 우리 앱 그대로 (Main.cpp. JUCE 기본 Standalone 창을 쓰지 않는다)
#   AR_PLUGIN=ON 일 때만: AU (macOS, .component) = 호스트 프로세스 안에서 도는 플러그인 (Windows VST3 는 구현 전이라 아직 없음)
#   다른 포맷은 AR_FORMATS 에 추가
# ---------------------------------------------------------------------------
set(AR_FORMATS Standalone)
if(AR_PLUGIN AND APPLE)
    list(APPEND AR_FORMATS AU)
endif()

set(AR_SOURCES
        source/AppPaths.cpp
        source/Main.cpp
        source/engine/AudioEngine.cpp
        source/engine/BlockFactory.cpp
        source/engine/IrBlock.cpp
        source/engine/NamBlock.cpp
        source/engine/param/common/BlockParams.cpp
        source/engine/param/ir/CutStage.cpp
        source/engine/param/nam/EqStage.cpp
        source/library/LibraryImport.cpp
        source/library/NamMetadata.cpp
        source/library/PresetLibrary.cpp
        source/model/Model.cpp
        source/processor/DeviceBridge.cpp
        source/processor/Processor.cpp
        source/tuner/PitchDetector.cpp
        source/tuner/TunerAnalyzer.cpp
        source/ui/BottomBar.cpp
        source/ui/FootBar.cpp
        source/ui/MainView.cpp
        source/ui/PluginWindow.cpp
        source/ui/StandaloneWindow.cpp
        source/ui/VolumeKnob.cpp
        source/ui/edit/EditFootBar.cpp
        source/ui/edit/EditTopBar.cpp
        source/ui/edit/EditView.cpp
        source/ui/edit/IrParamPanel.cpp
        source/ui/edit/LicenseModal.cpp
        source/ui/edit/Map.cpp
        source/ui/edit/NamParamPanel.cpp
        source/ui/edit/ParamBar.cpp
        source/ui/edit/ParamKnob.cpp
        source/ui/edit/ParamPanel.cpp
        source/ui/edit/PresetBrowserModal.cpp
        source/ui/edit/PresetSaveModal.cpp
        source/ui/edit/Selector.cpp
        source/ui/edit/SettingsModal.cpp
        source/ui/edit/SpectrumWindow.cpp   # [SPECTRUM] 테스트용
        source/ui/edit/TunerGauge.cpp
        source/ui/edit/TunerModal.cpp
        source/ui/live/LiveFootBar.cpp
        source/ui/live/LiveTopBar.cpp
        source/ui/live/LiveView.cpp
        source/ui/live/MiniTuner.cpp
        source/ui/live/PadGrid.cpp
)

# 모달 창을 띄운 창 위에 붙여 두기 (macOS NSWindow 자식 창, 다른 OS 는 WindowOrder.h 의 빈 함수)
if(APPLE)
    list(APPEND AR_SOURCES source/ui/parts/WindowOrder.mm)
endif()

# Noto Sans v2.015 (OFL): https://github.com/notofonts/latin-greek-cyrillic/releases/tag/NotoSans-v2.015
# 사용자 컴퓨터의 글꼴 설치 상태와 관계없이 같은 글꼴을 쓴다.
juce_add_binary_data(NotoSansFonts
    HEADER_NAME NotoFontData.h
    NAMESPACE NotoFontData
    SOURCES
        resources/fonts/NotoSans-Regular.ttf
        resources/fonts/NotoSans-Bold.ttf)

# 라이선스 고지 (Settings > Open Source): 원문을 실행 파일에 넣는다
# AudioUnitSDK 원문은 이 프로그램의 LICENSE.txt 와 이름이 겹쳐서 빌드 폴더에 이름을 바꿔 복사한 뒤 넣는다
configure_file("${AR_JUCE_DIR}/modules/juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt"
               "${CMAKE_BINARY_DIR}/licenses/AudioUnitSDK.txt" COPYONLY)

juce_add_binary_data(LicenseTexts
    HEADER_NAME LicenseData.h
    NAMESPACE LicenseData
    SOURCES
        LICENSE.txt
        OFL.txt
        "${AR_JUCE_DIR}/LICENSE.md"
        "${AR_NAMCORE_DIR}/LICENSE"
        "${AR_NAMCORE_DIR}/Dependencies/eigen/COPYING.MPL2"
        resources/licenses/nlohmann_json.txt
        "${CMAKE_BINARY_DIR}/licenses/AudioUnitSDK.txt")

juce_add_plugin(aNAMorphic-Rig
    VERSION "${PROJECT_VERSION}"
    PRODUCT_NAME "aNAMorphic-Rig"
    COMPANY_NAME "thinker99k"
    BUNDLE_ID "com.thinker99k.anamorphic-rig"
    FORMATS ${AR_FORMATS}
    PLUGIN_MANUFACTURER_CODE T99k
    PLUGIN_CODE Arig
    AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE   # macOS: 없으면 입력이 무음
    MICROPHONE_PERMISSION_TEXT "Guitar input is needed to process audio."
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(aNAMorphic-Rig PRIVATE
    ${AR_SOURCES})

# NAM 의 .o 를 최종 타깃마다 직접 링크 (위 namcore 주석)
foreach(_final aNAMorphic-Rig_Standalone aNAMorphic-Rig_AU)
    if(TARGET ${_final})
        target_sources(${_final} PRIVATE $<TARGET_OBJECTS:namcore>)
    endif()
endforeach()

# Standalone 결과물 자리는 앱 하나만 만들던 때와 같게 (JUCE 기본은 한 단계 아래 Standalone/)
set_target_properties(aNAMorphic-Rig_Standalone PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/aNAMorphic-Rig_artefacts/$<CONFIG>")

target_include_directories(aNAMorphic-Rig PRIVATE source)

# PUBLIC: 포맷별 래퍼 타깃도 JUCE 모듈을 같은 설정으로 봐야 한다
target_compile_definitions(aNAMorphic-Rig PUBLIC
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1   # Standalone 은 Main.cpp 의 앱
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISABLE_COREGRAPHICS_FONT_SMOOTHING=1   # 맥: OS 의 글자 두껍게 하기(font smoothing)를 끈다. 다른 OS 는 읽지 않음
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:aNAMorphic-Rig,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")

# Linux: JACK 드라이버 (PipeWire 의 JACK). libjack 은 실행 중에 dlopen 하므로 없으면 목록에만 안 보인다.
# 빌드에는 jack 헤더가 필요하다 (Fedora: pipewire-jack-audio-connection-kit-devel)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(aNAMorphic-Rig PUBLIC JUCE_JACK=1)
endif()

# NAM 은 헤더 경로·정의만 (링크하면 .o 가 공용 코드 .a 에도 들어간다. .o 는 위 TARGET_OBJECTS 로 최종 타깃에만)
target_include_directories(aNAMorphic-Rig SYSTEM PRIVATE
    $<TARGET_PROPERTY:namcore,INTERFACE_INCLUDE_DIRECTORIES>)
target_compile_definitions(aNAMorphic-Rig PRIVATE
    $<TARGET_PROPERTY:namcore,INTERFACE_COMPILE_DEFINITIONS>)

target_link_libraries(aNAMorphic-Rig
    PRIVATE
        NotoSansFonts
        LicenseTexts
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
