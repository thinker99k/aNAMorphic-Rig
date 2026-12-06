#!/usr/bin/env bash
# noise-on.sh 되돌리기: 재생 멈춤, 기본 입력 원래대로, 가상 장치 삭제
set -euo pipefail

RUN="${XDG_RUNTIME_DIR:-/tmp}/rig-spectrum-noise"

if [[ ! -e "$RUN/state" ]]; then
    echo "켜져 있지 않음" >&2
    exit 1
fi
source "$RUN/state"

kill "$PLAYER" 2>/dev/null || true
pkill -f "pw-play --target rig_noise" 2>/dev/null || true
pactl set-default-source "$ORIG_SOURCE"
pactl unload-module "$MODULE"
rm -rf "$RUN"

echo "노이즈 끔: 기본 입력 = $(pactl get-default-source)"
