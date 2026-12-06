#!/usr/bin/env python3
# engine-bench 를 빌드(base / avx2 / avx2fma) x 시나리오 x 버퍼 x 라운드로 돌리고 결과를 raw/<날짜-시각>/ 에 모은다.
# TTY 에서 돌리므로 화면 출력은 ASCII 만. 표준 라이브러리만 쓴다.
#
# 순서: 라운드마다 (시나리오, 버퍼) 순서를 섞고, 그 안에서 세 빌드의 순서도 섞어 바로 이어서 돈다
#       (같은 조건의 빌드끼리 시간이 가까워 열·클럭 변화가 한쪽에 몰리지 않게)
# 오염 감지: 실행마다 /proc/stat 으로 측정 코어의 짝(SMT) 코어와 나머지 코어 사용률을 재고,
#            기준을 넘으면 다시 돈다 (최대 MAX_ATTEMPTS 번, 그래도 넘으면 표시만 하고 남긴다)

import argparse
import datetime
import os
import random
import subprocess
import sys
import time

VARIANTS = ["base", "avx2", "avx2fma"]
BUFFERS = [64, 128, 256, 512]

BENCH_CORE = 2              # 측정 코어 (P-core)
SIBLING_CORE = 3            # 같은 물리 코어의 짝 (비워 둔다)
RUNNER_CORE = 0             # 이 스크립트 자신

MAX_ATTEMPTS = 3
BUSY_LIMIT = 0.05           # 짝 코어 / 나머지 코어 평균 사용률 기준 (5 %)
MIN_JIFFIES = 3             # 아주 짧은 실행에서 1~2 jiffy 로 걸리지 않게


def read_cpu_jiffies():
    """cpu 번호 -> (busy, total) jiffies"""
    result = {}
    with open("/proc/stat") as f:
        for line in f:
            if not line.startswith("cpu") or line.startswith("cpu "):
                continue
            parts = line.split()
            user, nice, system, idle, iowait, irq, softirq, steal = (int(x) for x in parts[1:9])
            busy = user + nice + system + irq + softirq + steal
            result[int(parts[0][3:])] = (busy, busy + idle + iowait)
    return result


def busy_between(before, after, cpus):
    busy = sum(after[c][0] - before[c][0] for c in cpus)
    total = sum(after[c][1] - before[c][1] for c in cpus)
    return busy, (busy / total if total > 0 else 0.0)


def read_text(path, default=""):
    try:
        with open(path) as f:
            return f.read().strip()
    except OSError:
        return default


def shell(cmd):
    try:
        return subprocess.run(cmd, shell=True, capture_output=True, text=True).stdout.strip()
    except OSError:
        return ""


def write_env(path, args, scenarios):
    lines = [
        "date: " + datetime.datetime.now().isoformat(timespec="seconds"),
        "kernel: " + shell("uname -r"),
        "clang: " + shell("clang++ --version | head -1"),
        "git: " + shell("git -C '%s' log --oneline -1" % args.repo),
        "governor: " + shell("cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor | sort | uniq -c | tr -s ' '"),
        "no_turbo: " + read_text("/sys/devices/system/cpu/intel_pstate/no_turbo", "?"),
        "ac_online: " + shell("cat /sys/class/power_supply/A*/online"),
        "loadavg: " + read_text("/proc/loadavg"),
        "rounds: %d, warmup: %s s, seconds: %s s" % (args.rounds, args.warmup, args.seconds),
        "scenarios: " + ",".join(scenarios),
        "buffers: " + ",".join(str(b) for b in BUFFERS),
        "bench_core: %d, sibling_core: %d, runner_core: %d" % (BENCH_CORE, SIBLING_CORE, RUNNER_CORE),
        "busy_limit: %.2f, max_attempts: %d" % (BUSY_LIMIT, MAX_ATTEMPTS),
        "", "== lscpu", shell("lscpu"),
        "", "== top processes", shell("ps -eo pid,user,comm,%cpu --sort=-%cpu | head -20"),
        "", "== timers", shell("systemctl list-timers --all --no-pager"),
    ]
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def fmt_time(seconds):
    seconds = int(seconds)
    return "%02d:%02d:%02d" % (seconds // 3600, seconds // 60 % 60, seconds % 60)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--home", required=True)      # ~/Documents/avx2-fma-report/bench
    p.add_argument("--models", required=True)
    p.add_argument("--repo", required=True)
    p.add_argument("--rounds", type=int, default=20)
    p.add_argument("--warmup", default="2")
    p.add_argument("--seconds", default="10")
    p.add_argument("--scenarios", default="")    # 쉼표로 일부만 (비우면 전부)
    args = p.parse_args()

    os.sched_setaffinity(0, {RUNNER_CORE})

    benches = {v: os.path.join(args.home, "build", v, "engine-bench_artefacts", "Release", "engine-bench") for v in VARIANTS}
    ir = os.path.join(args.home, "input", "synthetic_ir.wav")
    for path in list(benches.values()) + [ir]:
        if not os.path.exists(path):
            sys.exit("missing: " + path + "  (run bench/performance/build.bash first)")

    known = subprocess.run([benches["base"], "--list"], capture_output=True, text=True, check=True).stdout.split()
    scenarios = args.scenarios.split(",") if args.scenarios else known
    unknown = [s for s in scenarios if s not in known]
    if unknown:
        sys.exit("unknown scenario: " + ", ".join(unknown) + "  (known: " + ", ".join(known) + ")")

    out = os.path.join(args.home, "raw", datetime.datetime.now().strftime("%Y%m%d-%H%M%S"))
    os.makedirs(os.path.join(out, "times"))
    write_env(os.path.join(out, "env.txt"), args, scenarios)

    others = [c for c in read_cpu_jiffies() if c not in (BENCH_CORE, SIBLING_CORE)]
    total_runs = args.rounds * len(scenarios) * len(BUFFERS) * len(VARIANTS)
    done = retries = flagged = 0
    started = time.time()

    print("out: " + out)
    print("runs: %d (rounds %d x scenarios %d x buffers %d x builds %d)"
          % (total_runs, args.rounds, len(scenarios), len(BUFFERS), len(VARIANTS)))

    csv = open(os.path.join(out, "results.csv"), "w")
    csv.write("round,variant,scenario,buffer,attempt,clean,sibling_busy,others_busy,"
              "callbacks,budget_us,mean_us,median_us,p99_us,max_us\n")

    try:
        for r in range(1, args.rounds + 1):
            rng = random.Random(r)
            combos = [(s, b) for s in scenarios for b in BUFFERS]
            rng.shuffle(combos)

            for scenario, buffer in combos:
                variants = VARIANTS[:]
                rng.shuffle(variants)

                for variant in variants:
                    name = "%s_%s_b%d_r%02d" % (variant, scenario, buffer, r)
                    cmd = ["taskset", "-c", str(BENCH_CORE), benches[variant],
                           "--scenario", scenario, "--buffer", str(buffer),
                           "--models", args.models, "--ir", ir,
                           "--warmup", args.warmup, "--seconds", args.seconds,
                           "--times", os.path.join(out, "times", name + ".f32")]

                    for attempt in range(1, MAX_ATTEMPTS + 1):
                        before = read_cpu_jiffies()
                        proc = subprocess.run(cmd, capture_output=True, text=True)
                        after = read_cpu_jiffies()

                        if proc.returncode != 0:
                            sys.exit("FAILED: %s\n%s" % (" ".join(cmd), proc.stderr))

                        sib_j, sib = busy_between(before, after, [SIBLING_CORE])
                        oth_j, oth = busy_between(before, after, others)
                        clean = not ((sib_j >= MIN_JIFFIES and sib > BUSY_LIMIT) or
                                     (oth_j >= MIN_JIFFIES and oth > BUSY_LIMIT))

                        stats = proc.stdout.strip().split(",")
                        csv.write("%d,%s,%s,%d,%d,%d,%.4f,%.4f,%s\n"
                                  % (r, variant, scenario, buffer, attempt, int(clean), sib, oth, ",".join(stats[2:])))
                        csv.flush()

                        if clean:
                            break
                        if attempt < MAX_ATTEMPTS:
                            retries += 1
                        else:
                            flagged += 1

                    done += 1
                    elapsed = time.time() - started
                    eta = elapsed / done * (total_runs - done)
                    print("[%4d/%d] r%02d %-7s %-6s b%-3d mean %8.1fus p99 %8.1fus %s  elapsed %s eta %s"
                          % (done, total_runs, r, variant, scenario, buffer, float(stats[4]), float(stats[6]),
                             "ok   " if clean else "BUSY ", fmt_time(elapsed), fmt_time(eta)), flush=True)
    except KeyboardInterrupt:
        csv.close()
        print("\nSTOPPED by Ctrl+C. partial results: " + out)
        print("runs done: %d / %d, retried: %d, kept busy: %d" % (done, total_runs, retries, flagged))
        sys.exit(130)

    csv.close()
    print("")
    print("DONE")
    print("results: " + out)
    print("runs: %d, retried: %d, kept busy: %d, total time: %s" % (done, retries, flagged, fmt_time(time.time() - started)))


if __name__ == "__main__":
    main()
