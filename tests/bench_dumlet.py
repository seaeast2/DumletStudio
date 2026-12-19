"""Measure complete scene updates, including Godot's callback dispatch."""
import json
import os
from pathlib import Path
import platform
import resource
import statistics
import subprocess
import sys

out = Path("build/cloud/bench")
out.mkdir(parents=True, exist_ok=True)
binary = sys.argv[1]
keys = "compiles exchanges steps active peak compile_ns launch_ns run_ns parse_ns apply_ns".split()


def pss(pid):
    base = Path(f"/proc/{pid}")
    children = set()
    for task in (base / "task").iterdir():
        try:
            children.update((task / "children").read_text().split())
        except FileNotFoundError:
            continue
    kb = next(int(s.split()[1]) for s in (base / "smaps_rollup").read_text().splitlines()
              if s.startswith("Pss:"))
    return kb + sum(pss(child)[0] for child in children), len(children)


def cpu():
    stats = resource.getrusage(resource.RUSAGE_CHILDREN)
    return stats.ru_utime + stats.ru_stime


def run(mode, case):
    result = {}
    start = cpu()
    with subprocess.Popen(["timeout", "120", binary, "--headless", "--fixed-fps", "30", "--path", "godot",
                           "--script", "res://bench_dumlet.gd", "--", case],
                          env=dict(os.environ, DUMLET_BACKEND=mode, DUMLET_METRICS="1"),
                          stdout=subprocess.PIPE, text=True) as proc:
        for line in proc.stdout:
            if line.startswith("SAMPLE "):
                result["pss_kb"], result["workers"] = pss(line.split()[1])
            if line.startswith("METRICS "):
                result.update(zip(keys, map(int, line.split()[1:])))
            if line.startswith("STAR "):
                result["star"] = line.strip()
            if line.startswith("DATA "):
                result["start_us"], result["stop_us"], samples = json.loads(line[5:])
                result["samples_us"] = samples
                for pct in (50, 95, 99):
                    result[f"p{pct}_us"] = sorted(samples)[len(samples) * pct // 100 - 1]
        if proc.wait():
            raise RuntimeError(f"{mode} {case} failed")
    result["cpu_s"] = cpu() - start
    count = {"mixed": 100, "starcatch": 1}.get(case) or int(case)
    assert result["steps"] == count * 1921 and result["active"] == 0
    if case == "starcatch":
        assert result["star"] == "STAR (0.0, -100.0)"
    if mode == "embedded":
        assert result["workers"] == result["exchanges"] == 0
        assert result["compiles"] == (2 if case == "mixed" else 1)
    else:
        assert result["workers"] == count and result["exchanges"] == result["steps"]
    return result


def cmd(*args):
    return subprocess.check_output(args, text=True).strip()


backends = sys.argv[2:] or ["worker", "embedded"]
compare_only = backends == ["--compare"]
for backend in ([] if compare_only else backends):
    if backend not in ("worker", "embedded"):
        raise SystemExit("Select worker, embedded, or --compare")
    metadata = dict(system=platform.platform(), cpu=cmd("lscpu").split("Flags:")[0],
                    godot=cmd(binary, "--version"), head=cmd("git", "rev-parse", "HEAD"),
                    changes=cmd("git", "status", "--short"),
                    dumlet=cmd("git", "-C", "vendor/dumlet", "rev-parse", "HEAD"))
    (out / f"{backend}-environment.json").write_text(json.dumps(metadata, indent=2))
    summary = {}
    for case in ("1", "10", "100", "mixed", "starcatch"):
        rows = []
        for i in range(5):
            row = run(backend, case)
            (out / f"{backend}-{case}-{i}.json").write_text(json.dumps(row))
            rows.append(row)
        summary[case] = {k: statistics.median(r[k] for r in rows)
                         for k, v in row.items() if isinstance(v, (float, int))}
        print(backend, case, summary[case], flush=True)
    (out / f"{backend}-summary.json").write_text(json.dumps(summary, indent=2))

if compare_only or not sys.argv[2:]:
    worker, embedded = (json.loads((out / f"{name}-summary.json").read_text())
                        for name in ("worker", "embedded"))
    target = embedded["100"]
    baseline = worker["100"]
    checks = {
        "100 movers p95": target["p95_us"] <= min(2000, baseline["p95_us"] / 2),
        "100 movers startup": target["start_us"] < baseline["start_us"],
        "100 movers PSS": target["pss_kb"] < baseline["pss_kb"],
        "Starcatch p95": embedded["starcatch"]["p95_us"] <= worker["starcatch"]["p95_us"] + 100,
    }
    for label, ok in checks.items():
        print(label, "PASS" if ok else "FAIL")
    if not all(checks.values()):
        raise SystemExit(1)
