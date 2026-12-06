#!/usr/bin/env bash
# 벤치마크 실행 (TTY 에서 Jeff 가 직접). 화면 출력은 ASCII 만.
#   bench/performance/run.bash                 본 측정 (20 라운드)
#   bench/performance/run.bash --rounds 1      시험 (1 라운드)
#   bench/performance/run.bash --scenarios A-s-1,B-s-1   일부 시나리오만
# 빌드·합성 IR 은 미리 만들어 둔다 (bench/performance/build.bash). 결과: ~/Documents/avx2-fma-report/bench/raw/<날짜-시각>/

set -u

BENCH_SRC="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$BENCH_SRC/../.." && pwd)"
HOME_DIR="$HOME/Documents/avx2-fma-report/bench"
MODELS="$REPO/library/NeuralAmpModelerCore-0.6.0/example_models"

warn=0
check() {   # check <ok?> <message>
    if [ "$1" = 1 ]; then echo "  [ok]   $2"; else echo "  [WARN] $2"; warn=1; fi
}

echo "== pre-check"
gov="$(cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor | sort -u)"
check "$([ "$gov" = performance ] && echo 1 || echo 0)" "governor: $gov"
ac="$(cat /sys/class/power_supply/A*/online 2>/dev/null | head -1)"
check "$([ "$ac" = 1 ] && echo 1 || echo 0)" "AC power: $ac"
gui="$(pgrep -u "$USER" -l 'gnome-shell|gnome-software|localsearch|dropbox|flatpak-session|chrome|clion|rider|Discord|soffice' | tr '\n' ' ')"
check "$([ -z "$gui" ] && echo 1 || echo 0)" "session programs: ${gui:-none}"
dnf="$(systemctl is-active dnf-makecache.timer 2>/dev/null)"
check "$([ "$dnf" != active ] && echo 1 || echo 0)" "dnf-makecache.timer: $dnf"
pk="$(systemctl is-active packagekit.service 2>/dev/null)"
check "$([ "$pk" != active ] && echo 1 || echo 0)" "packagekit: $pk"
for v in base avx2 avx2fma; do
    b="$HOME_DIR/build/$v/engine-bench_artefacts/Release/engine-bench"
    check "$([ -x "$b" ] && echo 1 || echo 0)" "bench $v"
done
check "$([ -f "$HOME_DIR/input/synthetic_ir.wav" ] && echo 1 || echo 0)" "synthetic IR"
check "$([ -f "$MODELS/wavenet_a1_standard.nam" ] && [ -f "$MODELS/A2.nam" ] && echo 1 || echo 0)" "models A1, A2"
echo "  load: $(cat /proc/loadavg)"

if [ "$warn" = 1 ]; then
    printf "WARN above. continue anyway? [y/N] "
    read -r answer
    [ "$answer" = y ] || { echo "aborted"; exit 1; }
fi

echo "== run"
exec python3 -I -B "$BENCH_SRC/run.py" --home "$HOME_DIR" --models "$MODELS" --repo "$REPO" "$@"
