#!/usr/bin/env bash
# 벤치 준비 (GNOME 안에서 해도 된다): 두 변형 빌드 (AVX2 + FMA 없는 것 / 있는 것) + 합성 IR
#   build/<변형>/        engine-bench (Release, AR_X86_SIMD=<변형>)
#   input/synthetic_ir.wav
# 모든 산출물은 ~/Documents/avx2-fma-report/bench 안에만 만든다 (레포 밖)

set -eu

BENCH_SRC="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HOME_DIR="$HOME/Documents/avx2-fma-report/bench"

mkdir -p "$HOME_DIR/build" "$HOME_DIR/input"

for v in base avx2fma; do
    cmake -S "$BENCH_SRC" -B "$HOME_DIR/build/$v" -G Ninja -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
          -DAR_BENCH_HOME="$HOME_DIR" -DAR_X86_SIMD=$v
    cmake --build "$HOME_DIR/build/$v" --target engine-bench
done

"$HOME_DIR/build/base/engine-bench_artefacts/Release/engine-bench" --make-ir "$HOME_DIR/input/synthetic_ir.wav"
echo "ready: $HOME_DIR"
