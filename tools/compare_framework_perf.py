"""Compare existing FrameProfiler CSVs; no game, build or third-party package is run."""
import argparse
import csv
import json
import math
import statistics
from pathlib import Path

METRICS = ("interval_ms", "display_cpu_ms", "update_ms", "scene_update_ms", "scene_draw_ms", "swap_ms", "drawcalls", "upload_bytes")
CONDITIONS = ("scene", "seed", "width", "height", "hdr", "effect_mask", "mixed_batch", "zoom")


def read(path, skip):
    with path.open(encoding="utf-8-sig", newline="") as file:
        rows = list(csv.DictReader(file))
    required = {"time_s", *METRICS, *CONDITIONS}
    if not rows or not required.issubset(rows[0]):
        raise ValueError(f"{path}: expected a nonempty FrameProfiler frames CSV")
    start = float(rows[0]["time_s"])
    rows = [r for r in rows if float(r["time_s"]) >= start + skip]
    if len(rows) < 2:
        raise ValueError(f"{path}: insufficient frames after warm-up")
    summary = {"frames": len(rows), "conditions": {key: sorted({r[key] for r in rows}) for key in CONDITIONS}}
    for key in METRICS:
        values = sorted(float(r[key]) for r in rows)
        if not all(math.isfinite(v) for v in values):
            raise ValueError(f"{path}: non-finite {key}")
        summary[key] = {"mean": statistics.mean(values), "median": statistics.median(values), "p95": values[math.ceil(len(values) * .95) - 1]}
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--skip-seconds", type=float, default=10)
    parser.add_argument("--output", type=Path, help="Optional JSON report path")
    args = parser.parse_args()
    if not math.isfinite(args.skip_seconds) or args.skip_seconds < 0:
        parser.error("--skip-seconds must be finite and nonnegative")
    try:
        old = read(args.baseline, args.skip_seconds)
        new = read(args.candidate, args.skip_seconds)
    except (ValueError, KeyError, OSError) as error:
        parser.error(str(error))
    mismatch = [key for key in CONDITIONS if old["conditions"][key] != new["conditions"][key]]
    report = {"baseline": old, "candidate": new, "condition_mismatches": mismatch, "mean_change_pct": {}}
    print(f"Frames: {old['frames']} -> {new['frames']}; warm-up excluded: {args.skip_seconds}s")
    if mismatch:
        print("CAUTION: differing render conditions: " + ", ".join(mismatch))
    print("metric | baseline mean | candidate mean | change % | baseline p95 | candidate p95")
    for key in METRICS:
        a, b = old[key], new[key]
        delta = (b["mean"] / a["mean"] - 1) * 100 if a["mean"] else None
        report["mean_change_pct"][key] = delta
        change = "n/a" if delta is None else f"{delta:+.2f}"
        print(f"{key} | {a['mean']:.3f} | {b['mean']:.3f} | {change} | {a['p95']:.3f} | {b['p95']:.3f}")
    print("Interpretation requires matched pacing, scene, camera, duration and machine; capped FPS alone is not a throughput benchmark.")
    if args.output:
        args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
