# engine-bench : 오디오 엔진 AVX2/FMA 벤치마크. 앱(루트 CMakeLists.txt)과 완전히 분리된 독립 프로젝트
#
# 루트 CMakeLists.txt 는 이 폴더를 모른다. 앱 빌드에 벤치가 딸려오지 않는다.
# 보통은 bench/performance/build.bash 로 세 변형을 한 번에 빌드한다. 직접 하려면:
#   cmake -S bench/performance -B ~/Documents/avx2-fma-report/bench/build/<변형> -G Ninja \
#         -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DAR_X86_SIMD=<변형>
#
# 빌드 폴더는 AR_BENCH_HOME/build 안이어야 한다 (기본 ~/Documents/avx2-fma-report/bench).
# 레포(Dropbox) 안에 빌드 산출물이 생기지 않게 막는다.
#
# 루트와 같게 맞춰야 하는 것 (루트가 바뀌면 여기도 손으로 고친다):
#   namcore 의 소스 목록·정의(NAM_SAMPLE_FLOAT, NAM_ENABLE_A2_FAST)·OBJECT 라이브러리, 엔진 소스 목록

cmake_minimum_required(VERSION 3.22)

if(NOT CMAKE_CXX_COMPILER)
    set(CMAKE_C_COMPILER clang)
    set(CMAKE_CXX_COMPILER clang++)
endif()

project(engine-bench VERSION 1.0.0 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "clang 으로 빌드해야 합니다. 현재 컴파일러: ${CMAKE_CXX_COMPILER_ID}")
endif()

# ---------------------------------------------------------------------------
# 산출물 위치: AR_BENCH_HOME/build 안에서만
# ---------------------------------------------------------------------------
set(AR_BENCH_HOME "$ENV{HOME}/Documents/avx2-fma-report/bench" CACHE PATH "벤치 작업 폴더 (build/ raw/ data/ input/)")
file(REAL_PATH "${AR_BENCH_HOME}/build" _bench_build_root EXPAND_TILDE)
file(REAL_PATH "${CMAKE_BINARY_DIR}" _binary_dir)

string(FIND "${_binary_dir}/" "${_bench_build_root}/" _pos)
if(NOT _pos EQUAL 0)
    message(FATAL_ERROR
        "빌드 폴더는 ${_bench_build_root}/ 안이어야 합니다. 지금: ${_binary_dir}\n"
        "  bench/performance/build.bash 를 쓰거나 -B ${_bench_build_root}/<변형> 로 지정하세요.")
endif()

# ---------------------------------------------------------------------------
# 빌드 변형 (독립변수)
#   base    : 컴파일러 기본 (x86-64 = SSE2)
#   avx2    : -mavx2
#   avx2fma : -mavx2 -mfma
# ---------------------------------------------------------------------------
set(AR_X86_SIMD "base" CACHE STRING "base / avx2 / avx2fma")
set_property(CACHE AR_X86_SIMD PROPERTY STRINGS base avx2 avx2fma)

if(NOT AR_X86_SIMD MATCHES "^(base|avx2|avx2fma)$")
    message(FATAL_ERROR "AR_X86_SIMD 는 base / avx2 / avx2fma 중 하나: ${AR_X86_SIMD}")
endif()

if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    message(FATAL_ERROR "x86-64 전용 벤치입니다: ${CMAKE_SYSTEM_PROCESSOR}")
endif()

set(_simd_flags "")
if(AR_X86_SIMD STREQUAL "avx2")
    set(_simd_flags -mavx2)
elseif(AR_X86_SIMD STREQUAL "avx2fma")
    set(_simd_flags -mavx2 -mfma)
endif()

# JUCE 모듈까지 포함해 이 프로젝트의 모든 소스에 같은 플래그
add_compile_options(${_simd_flags})
message(STATUS "SIMD : ${AR_X86_SIMD} ${_simd_flags}")

# ---------------------------------------------------------------------------
# 라이브러리 (레포의 library/ 를 그대로 쓴다)
# ---------------------------------------------------------------------------
get_filename_component(AR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)   # 레포 루트 (bench/performance 기준 두 단계 위)
set(AR_JUCE_DIR "${AR_ROOT}/library/JUCE/juce-9.0.4-linux/JUCE")
set(AR_NAMCORE_DIR "${AR_ROOT}/library/NeuralAmpModelerCore-0.6.0")

add_subdirectory("${AR_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")

# namcore: 루트와 같게 OBJECT 라이브러리 (STATIC 이면 아키텍처 자가 등록이 링크에서 빠진다)
file(GLOB NAMCORE_SOURCES CONFIGURE_DEPENDS
    "${AR_NAMCORE_DIR}/NAM/*.cpp"
    "${AR_NAMCORE_DIR}/NAM/*/*.cpp")

add_library(namcore OBJECT ${NAMCORE_SOURCES})

target_include_directories(namcore SYSTEM PUBLIC
    "${AR_NAMCORE_DIR}"
    "${AR_NAMCORE_DIR}/Dependencies/eigen"
    "${AR_NAMCORE_DIR}/Dependencies/nlohmann")

target_compile_definitions(namcore PUBLIC
    NAM_SAMPLE_FLOAT
    NAM_ENABLE_A2_FAST)

# ---------------------------------------------------------------------------
# engine-bench: 앱의 엔진 소스 그대로 + 가짜 장치
# ---------------------------------------------------------------------------
juce_add_console_app(engine-bench PRODUCT_NAME "engine-bench")

target_sources(engine-bench PRIVATE
    engine_bench.cpp
    "${AR_ROOT}/source/AppPaths.cpp"
    "${AR_ROOT}/source/engine/AudioEngine.cpp"
    "${AR_ROOT}/source/engine/NamBlock.cpp"
    "${AR_ROOT}/source/engine/IrBlock.cpp"
    "${AR_ROOT}/source/engine/BlockFactory.cpp"
    "${AR_ROOT}/source/engine/param/common/BlockParams.cpp"
    "${AR_ROOT}/source/engine/param/nam/EqStage.cpp"
    "${AR_ROOT}/source/engine/param/ir/CutStage.cpp")

target_include_directories(engine-bench PRIVATE "${AR_ROOT}/source")

target_compile_definitions(engine-bench PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(engine-bench
    PRIVATE
        namcore
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
