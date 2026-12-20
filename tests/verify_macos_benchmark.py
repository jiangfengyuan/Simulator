"""Validate a complete on-device --benchmark recording including Cocoa window transitions."""

import argparse
import csv
import math
from pathlib import Path
from statistics import median
import struct

from verify_graphics import check


def validate(directory, seconds, pixels=None):
    scenes = ("office", "world", "reports")
    phases = [(s, p) for s in scenes for p in ("idle", "hidden", "minimized")]
    phases += [(scenes[i % 3], f"switch-{i + 1}") for i in range(24)]
    with (directory / "performance.csv").open(encoding="utf-8", newline="") as stream:
        rows = list(csv.DictReader(stream))
    check([(r["scene"], r["phase"]) for r in rows] == phases, "benchmark", "incomplete or reordered run")
    config = {(r["renderer"], r["window"], r["pixels"], r["scale"]) for r in rows}
    check(len(config) == 1, "benchmark", "display settings changed during sampling")
    renderer, window, backing, scale = config.pop()
    w, h = map(int, backing.split("x"))
    check(renderer == "metal" and min(w, h) > 0, "benchmark", "expected Metal backing")
    check(not pixels or tuple(pixels) == (w, h), "benchmark", "unexpected output resolution")
    print(f"{window} window, {backing} backing, {scale}% text. Cadence includes idle waits.")
    switches = []
    for r in rows:
        phase = r["phase"]
        label = f'{r["scene"]}/{phase}'
        elapsed, frames = float(r["seconds"]), int(r["frames"])
        suspended = phase in ("hidden", "minimized")
        minimum = 5 if suspended else seconds if phase == "idle" else .5
        check(math.isfinite(elapsed) and elapsed >= minimum, label, "short sample")
        # Both duration and FPS are rounded to three decimal places in the CSV.
        check(math.isclose(frames / elapsed, float(r["fps"]), abs_tol=.00051, rel_tol=.0011),
              label, "inconsistent frame rate")
        check(all(0 <= int(r[k]) <= frames for k in ("focused_frames", "occluded_frames")),
              label, "impossible focus or occlusion count")
        check(all(0 < float(r[k]) < math.inf for k in ("rss_start_mib", "rss_peak_mib", "rss_end_mib"))
              and 0 <= float(r["cpu_pct_one_core"]) < math.inf, label, "invalid resource counters")
        if suspended:
            check(frames == 0 and not r["p95_ms"] and not r["render_p95_ms"], label, "drew while suspended")
        else:
            check(frames > 0 and all(0 < float(r[k]) < math.inf for k in ("p95_ms", "render_p95_ms")),
                  label, "no usable frame timing")
        if phase.startswith("switch-"):
            switches.append(float(r["rss_end_mib"]))
        else:
            print(f'{label} {elapsed}s, {frames} frames, focused {r["focused_frames"]}, '
                  f'occluded {r["occluded_frames"]}, CPU {r["cpu_pct_one_core"]}% of one core, '
                  f'peak {r["rss_peak_mib"]} MiB, render P95 {r["render_p95_ms"] or "n/a"} ms')
    for name in (*scenes, "first-week"):
        path = directory / f"benchmark-{name}.bmp"
        with path.open("rb") as stream:
            header = stream.read(26)
        width, height = struct.unpack_from("<ii", header, 18)
        check(header[:2] == b"BM" and (width, abs(height)) == (w, h) and path.stat().st_size >= 3*w*h,
              name, "missing pixels or incorrect backing size")
    print(f"24 switches, median RSS for first and last six: "
          f"{median(switches[:6]):.3f} -> {median(switches[-6:]):.3f} MiB")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("directory", type=Path)
    cli.add_argument("--seconds", type=int, default=300, help="minimum idle duration per scene")
    cli.add_argument("--pixels", nargs=2, type=int, metavar=("WIDTH", "HEIGHT"))
    args = cli.parse_args()
    if args.seconds <= 0:
        cli.error("--seconds must be positive")
    validate(args.directory, args.seconds, args.pixels)
