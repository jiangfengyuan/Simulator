"""Recompute reported frame statistics and compare matched real-frame captures."""
import argparse
import csv
import math
import statistics
import struct
from collections import defaultdict
from pathlib import Path


def check(ok, name, reason):
    if not ok:
        raise ValueError(f"{name}: {reason}")


PROFILES = {"standard": "时域抗锯齿", "high": "时域抗锯齿", "extreme": "时域抗锯齿", "dlaa": "DLSS · DLAA",
            "rr": "DLSS · DLAA + RR", "quality-rr": "DLSS · 质量 + RR",
            "dlss-quality": "DLSS · 质量", "fsr": "FSR · 质量",
            "xess": "XeSS · 质量", "metalfx": "MetalFX · 质量"}
LIGHT = {"base": "常规光照", "rt": "光线追踪", "pt": "路径追踪", "rt3": "光线追踪",
         "pt2": "路径追踪", "full": "全路径追踪 · 实验"}
SHOTS = ("campus", "pan", "zoom", "rain", "twilight", "night", "window", "lamp", "enter")


def validate(directory, runs=1, frames=60, rays=False, profile=None, pixels=None):
    grouped = defaultdict(list)
    observed = set()
    with (directory / "frames.csv").open(encoding="utf-8", newline="") as stream:
        for row in csv.DictReader(stream):
            grouped[row["scenario"], int(row["run"])].append(row)
            # Original 0.4 captures did not have policy or viewport columns.
            observed.add(row.get("profile", "standard"))
    check(len(observed) == 1 and observed <= PROFILES.keys(), directory, "missing or mixed profiles")
    mode = observed.pop()
    check(profile is None or mode == profile, directory, f"expected {profile}, observed {mode}")
    with (directory / "study.csv").open(encoding="utf-8", newline="") as stream:
        summary = list(csv.DictReader(stream))
    result = defaultdict(list)
    for r in summary:
        key = name, run = r["scenario"], int(r["run"])
        if pixels is not None:
            check((int(r["output_w"]), int(r["output_h"])) == tuple(pixels), key, "wrong backing pixel size")
        series = grouped.pop(key, [])
        n = int(r["real_frames"])
        check(n >= frames and len(series) == n, key, "missing or truncated frame data")
        check(all(i == int(s["frame"]) for i, s in enumerate(series)), key, "misordered frames")
        check(r["lighting"] == LIGHT.get(name.split("-")[0]) and r["scaler"] == PROFILES[mode],
              key, "unexpected lighting or reconstruction fallback")
        if "profile" in series[0]:
            rt, pt = {"extreme": ("3", "2"), "high": ("1", "1")}.get(mode, ("2", "1"))
            for s in series:
                check(s["generated_frames"] == "0" and s["rt_level"] == rt and s["pt_level"] == pt,
                      key, "manual level changed or frame generation enabled")
                for axis in ("w", "h"):
                    native = int(s["viewport_"+axis])
                    source = int(s["internal_"+axis])
                    check(0 < source <= native <= int(r["output_"+axis]), key, "invalid extent")
                    if mode in ("standard", "high", "extreme", "dlaa", "rr"):
                        check(native == source, key, "unexpected resolution reduction")
                    else:
                        check(source < native, key, "quality upscaling did not run")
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
        check(sum(x > 50 for x in dt) <= int(r["over_50ms"]) <= sum(x >= 50 for x in dt),
              key, "incorrect long frame count")
        check(all(0 <= float(s["gpu_ms"]) < math.inf for s in series), key, "invalid GPU interval")
        phases = [r["gpu_"+x+"_ms"] for x in ("setup", "shadow", "shading", "resolve", "compose", "fg_input")]
        if any(phases):
            check(all(phases) and all(float(x) >= 0 for x in phases) and
                  math.isclose(sum(map(float, phases)), float(r["gpu_mean_ms"]), abs_tol=.02), key, "GPU breakdown")
        if name.endswith("-enter"):
            check(len({s["place"] for s in series}) >= 4, key, "incomplete room traversal")
        elif run == 1:
            image = directory / (name + ".bmp")
            check(image.stat().st_size > 256, name, "missing evidence")
            with image.open("rb") as stream:
                header = stream.read(26)
            w, h = struct.unpack_from("<ii", header, 18)
            check(header[:2] == b"BM" and (w, abs(h)) == (int(r["output_w"]), int(r["output_h"])),
                  name, "captured pixels do not match the measured output")
        result[name].append(r)
    check(not grouped, "frames", "unreported scenarios")
    if mode == "high":
        check(not rays, directory, "high is a raster-only profile")
        modes = ("base",)
    elif mode == "extreme":
        modes = ("rt3", "pt2", "full")
    elif mode in ("rr", "quality-rr"):
        modes = ("rt", "pt")
    else:
        modes = ("base", "rt", "pt") if rays or "rt-campus" in result else ("base",)
    expected = {f"{prefix}-{shot}" for prefix in modes for shot in SHOTS}
    check(set(result) == expected, directory, f"unexpected scenario set {set(result) ^ expected}")
    for name, rows in result.items():
        check({int(r["run"]) for r in rows} == set(range(1, len(rows)+1)) and len(rows) >= runs, name, "missing run")
    return result


def check_targets(results, rt, pt, base=None):
    for family, target in (("base", base), ("rt", rt), ("pt", pt)):
        if target is None:
            continue
        names = [name for name in results if name.startswith(family)]
        check(names and target > 0, family, "requested target has no matching measurements")
        for name in names:
            rate = statistics.median(float(r["render_fps"]) for r in results[name])
            check(rate >= target, name, f"{rate:.2f} real FPS below {target:.2f}")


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
    cli.add_argument("--profile", choices=sorted(PROFILES))
    cli.add_argument("--pixels", type=int, nargs=2, metavar=("WIDTH", "HEIGHT"), help="required output pixels")
    cli.add_argument("--target-base", type=float, help="minimum median real FPS across every raster shot")
    cli.add_argument("--target-rt", type=float, help="minimum median real FPS across every RT shot")
    cli.add_argument("--target-pt", type=float, help="minimum median real FPS for hybrid PT, excluding full PT")
    args = cli.parse_args()
    options = (args.runs, args.frames, args.rays, args.profile, args.pixels)
    actual = validate(args.directory, *options)
    report(actual, validate(args.baseline, *options) if args.baseline else {})
    check_targets(actual, args.target_rt, args.target_pt, args.target_base)
