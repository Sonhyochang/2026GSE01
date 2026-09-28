"""Summarize a completed profiling session; Python standard library only."""
import argparse
import csv
from collections import defaultdict
from pathlib import Path
from statistics import fmean


GROUP_FIELDS = (
    "scene", "seed", "mixed_batch", "width", "height", "zoom", "hdr", "effect_mask",
    "exposure", "bloom_strength", "bloom_threshold", "bloom_radius",
    "vignette_strength", "edge_blur_strength",
)
METRICS = (
    "interval_ms", "display_cpu_ms", "update_ms", "scene_update_ms", "scene_draw_ms",
    "gather_sort_ms", "flush_ms", "upload_ms", "postprocess_ms", "text_ms", "swap_ms",
    "drawcalls", "world_draws", "ui_draws", "copy_draws", "extract_draws", "blur_draws",
    "composite_draws", "reference_batches", "instances", "triangles", "quads", "ellipses",
    "rings", "useful_vertices", "submitted_vertices", "upload_bytes", "buffer_growths",
    "flushes", "text_barriers", "world_barriers", "explicit_barriers", "text_strings",
    "glyph_calls", "glyph_misses", "mesh_builds", "scene_visited", "scene_culled",
    "scene_drawn", "gpu_skipped",
)


def percentile(values, fraction):
    ordered = sorted(values)
    index = (len(ordered) - 1) * fraction
    lower = int(index)
    upper = min(lower + 1, len(ordered) - 1)
    return ordered[lower] + (ordered[upper] - ordered[lower]) * (index - lower)


def read_frames(path):
    rows = []
    invalid = 0
    with path.open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        required = set(GROUP_FIELDS + METRICS) | {
            "frame_id", "time_s", "camera_x", "camera_y", "log_dropped_blocks", "log_io_failed"
        }
        missing = required - set(reader.fieldnames or [])
        if missing:
            raise ValueError("Missing CSV columns: " + ", ".join(sorted(missing)))
        for row in reader:
            try:
                values = {key: float(row[key]) for key in required}
            except (ValueError, TypeError):
                invalid += 1
                continue
            rows.append(values)
    return rows, invalid


def summarize(path, warmup):
    rows, invalid = read_frames(path)
    gpu_path = path.with_name(path.name.removesuffix("_frames.csv") + "_gpu.csv")
    gpu = {}
    if gpu_path.exists():
        with gpu_path.open(encoding="utf-8-sig", newline="") as stream:
            for row in csv.DictReader(stream):
                try:
                    gpu[int(row["frame_id"])] = float(row["gpu_ms"])
                except (ValueError, TypeError, KeyError):
                    continue
    groups = defaultdict(list)
    previous = None
    segment_start = 0.0
    for row in rows:
        key = tuple(row[field] for field in GROUP_FIELDS)
        if key != previous:
            previous = key
            segment_start = row["time_s"]
        if row["time_s"] - segment_start >= warmup and row["interval_ms"] > 0:
            groups[key].append(row)
    output = [
        "# Performance session report", "", f"Source: `{path.name}`", "",
        f"Valid rows: {len(rows)}; incomplete rows skipped: {invalid}.",
        f"Warm-up excluded after each configuration change: {warmup:.1f} seconds.",
        "CPU timers are inclusive and must not be added together. GPU samples join by frame_id.",
        "Groups may contain moving actors/cameras. A/B comparisons require the same scene and workload.",
        "Reference mode shares the new mesh cache and shader; it is not the historical 536-call build.", "",
    ]
    if rows:
        output += [
            f"Dropped log blocks (max): {max(r['log_dropped_blocks'] for r in rows):.0f}; "
            f"I/O failures observed: {max(r['log_io_failed'] for r in rows):.0f}.",
            "Check the events log for final shutdown errors and unavailable GPU queries.", "",
        ]
    if not groups:
        output += ["No samples remain after warm-up. Capture a longer stable scene.", ""]
    for number, (key, samples) in enumerate(groups.items(), 1):
        config = dict(zip(GROUP_FIELDS, key))
        mode = "mixed" if config["mixed_batch"] else "reference"
        output += [f"## Group {number}: {mode}", ""]
        output += [", ".join(f"{name}={value:g}" for name, value in config.items()), ""]
        interval = fmean(r["interval_ms"] for r in samples)
        reference = sum(r["reference_batches"] for r in samples)
        actual = sum(r["world_draws"] + r["ui_draws"] for r in samples)
        useful = sum(r["useful_vertices"] for r in samples)
        submitted = sum(r["submitted_vertices"] for r in samples)
        output += [f"Frames: {len(samples)}; throughput from mean interval: {1000 / interval:.2f} FPS."]
        if reference:
            output += [f"Geometry submissions vs adjacent-mesh reference: {actual}/{reference} "
                       f"({100 * (1 - actual / reference):.2f}% fewer)."]
        if useful:
            output += [f"Submitted/useful vertices: {submitted / useful:.3f}x."]
        output += [
            f"Camera X: {min(r['camera_x'] for r in samples):.2f}..{max(r['camera_x'] for r in samples):.2f}; "
            f"Y: {min(r['camera_y'] for r in samples):.2f}..{max(r['camera_y'] for r in samples):.2f}.", "",
            "| Metric | Mean | p50 | p95 | p99 | Max |", "|---|---:|---:|---:|---:|---:|",
        ]
        def add_metric(name, values):
            output.append(f"| {name} | {fmean(values):.3f} | {percentile(values, .5):.3f} | "
                          f"{percentile(values, .95):.3f} | {percentile(values, .99):.3f} | {max(values):.3f} |")
        for metric in METRICS:
            add_metric(metric, [r[metric] for r in samples])
        gpu_values = [gpu[int(r["frame_id"])] for r in samples if int(r["frame_id"]) in gpu]
        if gpu_values:
            add_metric("gpu_ms", gpu_values)
        output += ["", f"Available GPU samples: {len(gpu_values)}/{len(samples)}. Missing samples are not zero.", ""]
    return "\n".join(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frames", type=Path, help="Completed perf_*_frames.csv file")
    parser.add_argument("--warmup", type=float, default=2.0)
    parser.add_argument("-o", "--output", type=Path, help="Write a Markdown report")
    args = parser.parse_args()
    if args.warmup < 0:
        parser.error("--warmup must be non-negative")
    if not args.frames.name.endswith("_frames.csv"):
        parser.error("input must end with _frames.csv")
    try:
        report = summarize(args.frames, args.warmup)
    except (OSError, ValueError) as error:
        parser.exit(1, f"Cannot read session: {error}\n")
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(report, encoding="utf-8")
        print(args.output)
    else:
        print(report)


if __name__ == "__main__":
    main()
