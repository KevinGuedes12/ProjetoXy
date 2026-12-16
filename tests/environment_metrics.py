"""Export per-phase render and process measurements for the last successful runs."""
import argparse
import csv
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read_run(folder):
    log = (folder / "godot.log").read_text(encoding="utf-8")
    if "XY_SMOKE PASS" not in log:
        raise ValueError(f"Incomplete run {folder.name}")
    with (folder / "process.csv").open(encoding="utf-8-sig") as stream:
        samples = list(csv.DictReader(stream))
    for line in log.splitlines():
        if not line.startswith(("XY_RENDER ", "XY_GENERATION ", "XY_SAVE ", "XY_LOAD ")):
            continue
        tag, payload = line.split(" ", 1)
        data = json.loads(payload)
        phase = data.get("phase", tag[3:].lower())
        subset = [r for r in samples if r["phase"] == phase]
        first, last = subset[0], subset[-1]
        def delta(field):
            return float(last[field].replace(",", ".")) - float(first[field].replace(",", "."))
        cpu = 100 * delta("processor_time_ms") / delta("time_ms")
        rss = sum(int(r["working_set_bytes"]) for r in subset) / len(subset) / 1048576
        peak = max(int(r["peak_working_set_bytes"]) for r in subset) / 1048576
        frames = [data.get(k, "") for k in ("fps","one_percent_low","mean_ms","p99_ms","ticks_s")]
        yield [folder.name, phase, *frames, cpu, rss, peak, data.get("wall_ms",""),
               data.get("native_ms",""), data.get("bytes",data.get("initial_bytes",""))]


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("model", choices=["air", "water", "climate", "soil", "biomes"])
    parser.add_argument("--runs", type=int, default=2)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    folders = sorted((ROOT / "build").glob(args.model + "-render-20*"))
    if args.runs < 1 or len(folders) < args.runs:
        parser.error("Missing runs")
    records = [row for run in folders[-args.runs:] for row in read_run(run)]
    destination = args.output or ROOT / "build" / (args.model + "-rodadas.csv")
    with destination.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow("file phase fps low mean_ms p99_ms ticks_s cpu mem peak wall_ms native_ms bytes".split())
        writer.writerows(records)
