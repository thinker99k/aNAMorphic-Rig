#!/usr/bin/env python3
# raw/<날짜-시각>/results.csv → data/<날짜-시각>/summary.csv
# (시나리오, 버퍼, 빌드)마다: 라운드별 값의 중앙값 = 대표값. 평균·중앙값·p95·p99(튀는 값 제외)와 각 예산 대비 %. 표준 라이브러리만 쓴다.
#   python3 bench/performance/summarize.py ~/Documents/avx2-fma-report/bench/raw/<날짜-시각>

import array
import csv
import math
import os
import statistics
import sys

VARIANTS = ["base", "avx2", "avx2fma"]


def percentile(raw, r, p):
    """그 실행의 콜백 시간 원본(times/*.f32)에서 p 백분위수. engine-bench 의 p99 와 같은 방식(정렬 후 floor(p·n)번째)"""
    name = "%s_%s_b%s_r%02d.f32" % (r["variant"], r["scenario"], r["buffer"], int(r["round"]))
    t = array.array("f")
    with open(os.path.join(raw, "times", name), "rb") as f:
        t.frombytes(f.read())
    v = sorted(t)
    return v[min(len(v) - 1, math.floor(p * len(v)))]


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: summarize.py <raw dir>")
    raw = os.path.realpath(sys.argv[1])
    home = os.path.dirname(os.path.dirname(raw))      # .../bench
    out_dir = os.path.join(home, "data", os.path.basename(raw))
    os.makedirs(out_dir, exist_ok=True)

    # 채택된 실행 = (round, variant, scenario, buffer) 의 마지막 attempt
    runs = {}
    with open(os.path.join(raw, "results.csv")) as f:
        for r in csv.DictReader(f):
            runs[(int(r["round"]), r["variant"], r["scenario"], int(r["buffer"]))] = r

    scenarios, buffers = [], []
    for (_, _, s, b) in runs:
        if s not in scenarios: scenarios.append(s)
        if b not in buffers: buffers.append(b)
    scenarios.sort(); buffers.sort()
    rounds = sorted({k[0] for k in runs})

    path = os.path.join(out_dir, "summary.csv")
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["scenario", "buffer", "variant", "rounds", "budget_us", "mean_us", "median_us", "p95_us", "p99_us", "max_us",
                    "budget_pct", "median_budget_pct", "p95_budget_pct", "p99_budget_pct", "vs_base_pct"])
        for s in scenarios:
            for b in buffers:
                base_mean = None
                for v in VARIANTS:
                    rs = [runs[(r, v, s, b)] for r in rounds if (r, v, s, b) in runs]
                    if not rs:
                        continue
                    med = lambda key: statistics.median(float(x[key]) for x in rs)
                    budget = float(rs[0]["budget_us"])
                    mean = med("mean_us")
                    if v == "base":
                        base_mean = mean
                    median, p99 = med("median_us"), med("p99_us")
                    p95 = statistics.median(percentile(raw, x, 0.95) for x in rs)
                    w.writerow([s, b, v, len(rs), "%.3f" % budget, "%.3f" % mean, "%.3f" % median,
                                "%.3f" % p95, "%.3f" % p99, "%.3f" % max(float(x["max_us"]) for x in rs),
                                "%.2f" % (100 * mean / budget), "%.2f" % (100 * median / budget),
                                "%.2f" % (100 * p95 / budget), "%.2f" % (100 * p99 / budget),
                                "" if base_mean is None else "%+.2f" % (100 * (mean / base_mean - 1))])
    print("summary: " + path)


if __name__ == "__main__":
    main()
