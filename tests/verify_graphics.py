"""Check GPU timing, presentation counters and backing pixels from --graphics-check."""
import argparse
import csv
import math
from pathlib import Path
import re
import struct


def check(ok, scenario, reason):
    if not ok:
        raise ValueError(f"{scenario}: {reason}")


def validate(directory, required=(), backend=None):
    with (directory / "graphics.csv").open(encoding="utf-8", newline="") as stream:
        rows = list(csv.DictReader(stream))
    all_names = {r["scenario"] for r in rows}
    check(len(rows) == len(all_names), "report", "duplicate scenario")
    expected = {"01-raster", "profile-0", "profile-1", "profile-2", "night",
                "weather-1", "weather-2", "weather-3", "weather-4", "city",
                "atlas", "headquarters", "director", "office"}
    if all_names == {"compat"}:
        expected = all_names
    missing = (expected | set(required)) - all_names
    check(not missing, "report", f"missing scenarios {sorted(missing)}")
    for row in rows:
        name = row["scenario"]
        check(re.fullmatch(r"[\w-]+", name), "report", "invalid scenario name")
        if backend:
            check(row["backend"] == backend, name, row["backend"])
        w, h = int(row["output_w"]), int(row["output_h"])
        with (directory / (name + ".bmp")).open("rb") as bmp:
            header = bmp.read(30)
            width, height = struct.unpack_from("<ii", header, 18)
            check(header[:2] == b"BM" and (width, abs(height)) == (w, h), name, "wrong screenshot extent")
            offset = struct.unpack_from("<I", header, 10)[0]
            bits = struct.unpack_from("<H", header, 28)[0]
            check(bits in {24, 32} and w > 0 and h > 0, name, "invalid screenshot format")
            check(bmp.seek(0, 2) >= offset + ((w * bits + 31) // 32 * 4) * h, name, "truncated screenshot")
            # Sample the viewport, excluding the right-hand book and UI chrome.
            colours = set()
            for i in range(1, 10):
                bmp.seek(offset + (h * i // 12 + h // 12) * ((w * bits + 31) // 32 * 4))
                line = bmp.read(w * 3 // 5 * (bits // 8))
                colours.update(line[k:k+3] for k in range(0, len(line)-2, 8 * (bits // 8)))
            check(len(colours) > 18, name, "viewport has no visible detail")
        if name != "compat":
            check(0 < int(row["internal_w"]) <= w and 0 < int(row["internal_h"]) <= h,
                  name, "invalid internal resolution")
            check(int(row["primitives"]) > 0, name, "empty scene")
        frames, shown = int(row["real_frames"]), int(row["presented"])
        generated = int(row["generated_frames"])
        check(frames > 0 and shown == frames + generated and generated >= 0, name, "inconsistent frame counts")
        fps, submitted = float(row["render_fps"]), float(row["display_fps"])
        check(fps > 0 and abs(submitted - fps * shown / frames) < .05, name, "inconsistent frame rates")
        check(math.isfinite(float(row["frame_p95_ms"])) and float(row["frame_p95_ms"]) > 0, name, "invalid P95")
        if not name.startswith(("generation-", "multiframe-")):
            check(not generated, name, "unexpected interpolation")
        elif name in required:
            check(generated > (frames if name.startswith("multiframe-") else 0), name,
                  "no extra frames at the requested rate")
        if name in required and name.startswith("scaler-"):
            wanted = {"2": "DLSS", "3": "FSR", "4": "XeSS", "5": "MetalFX"}[name[-1]]
            check(wanted in row["scaler"], name, "unexpected reconstruction fallback")
        if name.startswith("dlss-"):
            label = ("超级性能", "性能", "平衡", "质量", "DLAA")[int(name[-1])-1]
            check(row["scaler"] == "DLSS · " + label, name, "wrong DLSS mode")
            if name == "dlss-5":
                native = next(r for r in rows if r["scenario"] == "01-raster")
                check(all(row[k] == native[k] for k in ("internal_w", "internal_h")), name,
                      "DLAA is not using native pixels")
                widths = [int(r["internal_w"]) for r in rows if r["scenario"].startswith("dlss-")]
                check(len(widths) == 5 and sorted(set(widths)) == widths, name, "incorrect DLSS resolutions")
        if name == "03-path":
            check(row["lighting"] == "路径追踪", name, "unexpected lighting fallback")
        stages = [row["gpu_" + key + "_ms"] for key in ("setup", "shadow", "shading", "resolve", "compose", "fg_input")]
        if any(stages):
            costs = list(map(float, stages))
            check(all(math.isfinite(c) and c >= 0 for c in costs)
                  and abs(sum(costs) - float(row["gpu_mean_ms"])) < .02, name, "incorrect GPU timing breakdown")
    print(f"{len(rows)} verified scenarios on {rows[0]['backend']}")
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--require", nargs="+", default=[])
    parser.add_argument("--backend")
    args = parser.parse_args()
    validate(args.directory, args.require, args.backend)
