#!/usr/bin/env python3
# Spectrum 창 시연용 화이트 노이즈 wav 만들기 (표준 라이브러리만)
#   python3 make_noise.py <출력.wav> [RMS dBFS, 기본 -18] [초, 기본 60]
# 48 kHz, 모노, 16 bit. 가우스 분포라 FFT 칸마다 세기가 같다 (Spectrum 창에서 평평한 선)
import array
import math
import random
import sys
import wave

RATE = 48000

out = sys.argv[1]
rms_db = float(sys.argv[2]) if len(sys.argv) > 2 else -18.0
seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 60.0

sigma = 10 ** (rms_db / 20)   # 가우스 노이즈의 RMS = 표준편차
samples = array.array("h", (max(-32767, min(32767, round(random.gauss(0.0, sigma) * 32767))) for _ in range(int(RATE * seconds))))

with wave.open(out, "wb") as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(RATE)
    w.writeframes(samples.tobytes())
