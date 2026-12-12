"""Recompute reported frame statistics and compare matched real-frame captures."""
import argparse
import csv
import math
import statistics
from collections import defaultdict
from pathlib import Path


def check(ok, name, reason):
    if not ok:
        raise ValueError(f"{name}: {reason}")


def validate(directory, runs=1, frames=60, rays=False):
    grouped = defaultdict(list)
    with (directory / "frames.csv").open(encoding="utf-8", newline="") as stream:
        for row in csv.DictReader(stream):
            grouped[row["scenario"], int(row["run"])].append(row)
    with (directory / "study.csv").open(encoding="utf-8", newline="") as stream:
        summary = list(csv.DictReader(stream))
    result = defaultdict(list)
    for r in summary:
        key = name, run = r["scenario"], int(r["run"])
        series = grouped.pop(key, [])
        n = int(r["real_frames"])
        check(n >= frames and len(series) == n, key, "missing or truncated frame data")
        check(all(i == int(s["frame"]) for i, s in enumerate(series)), key, "misordered frames")
        for field in ("internal_w", "internal_h", "lighting", "scaler"):
            # The close-up desk replaces the journal, with a different viewport.
            if name.endswith("-enter") and field.startswith("internal_"):
                check(series[-1][field] == r[field], key, f"wrong final {field}")
                for place in {s["place"] for s in series}:
                    values = {int(s[field]) for s in series if s["place"] == place}
                    check(len(values) == 1 and min(values) > 0, key, f"unexpected per-place {field}")
            else:
                check(all(s[field] == r[field] for s in series), key, f"unreported change to {field}")
        dt = sorted(float(s["interval_ms"]) for s in series)
        check(all(0 < x < math.inf for x in dt), key, "invalid interval")
        expected = {"render_fps": 1000 / statistics.mean(dt), "frame_p95_ms": dt[math.ceil(.95*n)-1],
                    "frame_p99_ms": dt[math.ceil(.99*n)-1], "max_ms": dt[-1],
                    "low_1_fps": 1000 / statistics.mean(dt[-math.ceil(n/100):]),
                    "gpu_mean_ms": statistics.mean(float(s["gpu_ms"]) for s in series)}
        for field, value in expected.items():
            check(math.isclose(float(r[field]), value, abs_tol=.001, rel_tol=.0002), key, field)
        if name.endswith("-enter"):
            check(len({s["place"] for s in series}) >= 4, key, "incomplete room traversal")
        elif run == 1:
            check((directory / (name + ".bmp")).stat().st_size > 256, name, "missing evidence")
        result[name].append(r)
    check(not grouped, "frames", "unreported scenarios")
    for mode in (("base", "rt", "pt") if rays or "rt-campus" in result else ("base",)):
        for shot in ("campus", "pan", "zoom", "rain", "twilight", "night", "window", "lamp", "enter"):
            name = f"{mode}-{shot}"
            check({int(r["run"]) for r in result[name]} >= set(range(1, runs+1)), name, "missing run")
    return result


def report(results, baseline):
    print("scenario           FPS     p95     p99  low 1%  gpu ms   >50ms   FPS vs base")
    for name, rows in results.items():
        def median(field, data=rows):
            return statistics.median(float(r[field]) for r in data)
        delta = ""
        if name in baseline:
            for field in ("output_w", "output_h", "internal_w", "internal_h", "scaler", "lighting"):
                check({r[field] for r in rows + baseline[name]} == {rows[0][field]}, name, field)
            delta = f"{100*(median('render_fps')/median('render_fps', baseline[name])-1):+.1f}%"
        print(f"{name:<16s}{median('render_fps'):7.2f} {median('frame_p95_ms'):7.2f} "
              f"{median('frame_p99_ms'):7.2f} {median('low_1_fps'):7.2f} {median('gpu_mean_ms'):7.2f} "
              f"{sum(int(r['over_50ms']) for r in rows):>7}   {delta}")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("directory", type=Path)
    cli.add_argument("--baseline", type=Path)
    cli.add_argument("--rays", action="store_true")
    cli.add_argument("--frames", type=int, default=60)
    cli.add_argument("--runs", type=int, default=1)
    args = cli.parse_args()
    report(validate(args.directory, args.runs, args.frames, args.rays),
           validate(args.baseline, args.runs, args.frames, args.rays) if args.baseline else {})
