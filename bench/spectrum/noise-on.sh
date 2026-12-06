#!/usr/bin/env bash
# Spectrum 창 시연용: PipeWire 기본 입력을 화이트 노이즈로 바꾼다 (앱 오디오 설정이 ALSA Default 일 때)
#   ./noise-on.sh [RMS dBFS, 기본 -18]   → 앱을 --spectrum 으로 켜서 Spectrum 창 열기
#   끝나면 ./noise-off.sh (기본 입력 원래대로 + 가상 장치 삭제)
# 앱을 켜기 전에 실행한다 (이미 켜진 앱은 예전 입력을 계속 쓸 수 있음)
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
RUN="${XDG_RUNTIME_DIR:-/tmp}/rig-spectrum-noise"
SINK=rig_noise
LEVEL="${1:--18}"

if [[ -e "$RUN/state" ]]; then
    echo "이미 켜져 있음. 먼저 ./noise-off.sh" >&2
    exit 1
fi
mkdir -p "$RUN"

python3 "$DIR/make_noise.py" "$RUN/noise.wav" "$LEVEL" 60

# 지금 기본 입력을 기록해 두고 (끌 때 되돌림) 가상 출력 장치를 만든다
ORIG_SOURCE="$(pactl get-default-source)"
MODULE="$(pactl load-module module-null-sink sink_name=$SINK sink_properties=device.description=RigSpectrumNoise)"
pactl set-sink-volume $SINK 100%

# 노이즈를 가상 장치에 반복 재생
( while true; do pw-play --target $SINK "$RUN/noise.wav"; done ) >/dev/null 2>&1 &
PLAYER=$!

printf 'ORIG_SOURCE=%q\nMODULE=%q\nPLAYER=%q\n' "$ORIG_SOURCE" "$MODULE" "$PLAYER" > "$RUN/state"

# 가상 장치가 듣는 소리(monitor)를 기본 입력으로
pactl set-default-source $SINK.monitor

echo "노이즈 켬: ${LEVEL} dBFS RMS, 기본 입력 = $SINK.monitor (원래 $ORIG_SOURCE)"
