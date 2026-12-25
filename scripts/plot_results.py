"""Plot evolab CSV files and compare experiments.

Usage:
    python3 scripts/plot_results.py runs/*.csv
    python3 scripts/plot_results.py runs/*.csv --save comparison.png

Files from a multi-seed run (names ending in _seedN.csv) are grouped by the
part of the name before "_seed". Each group gets one colour:
  - faint thin lines: the individual seeds
  - bold line:        the average across seeds
  - shaded band:      +/- one standard deviation ACROSS SEEDS
So a wide band means "this depends a lot on chance", and two groups whose
bands don't overlap differ by more than chance alone.

A single file on its own (no _seedN) is drawn as before: its mean trait,
with a band of +/- one standard deviation WITHIN the population.

Needs matplotlib:  python3 -m pip install matplotlib
"""

import argparse
import csv
import math
import os
import re
from collections import OrderedDict

import matplotlib.pyplot as plt

PANELS = [
    ("population", None, "creatures"),
    ("speed_mean", "speed_sd", "speed (px/s)"),
    ("size_mean", "size_sd", "size (px)"),
    ("sense_mean", "sense_sd", "sense (px)"),
    ("diet_mean", "diet_sd", "diet (0 = plants, 1 = meat)"),
    ("hunters", None, "hunters (diet above 0.7)"),
]


def read_csv(path):
    """Return a dict of column name -> list of floats."""
    columns = {}
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            for key, value in row.items():
                columns.setdefault(key, []).append(float(value))
    return columns


def group_name(path):
    """'runs/predation_seed3.csv' -> 'predation';  'scarce.csv' -> 'scarce'."""
    name = os.path.splitext(os.path.basename(path))[0]
    return re.sub(r"_seed\d+$", "", name)


def mean_and_sd_across_runs(runs, key):
    """For each time index, the mean and standard deviation of `key` over the
    runs that are still alive at that time (extinct runs end early)."""
    longest = max(len(run[key]) for run in runs)
    means, sds = [], []
    for i in range(longest):
        values = [run[key][i] for run in runs if i < len(run[key])]
        mean = sum(values) / len(values)
        sd = math.sqrt(sum((v - mean) ** 2 for v in values) / len(values))
        means.append(mean)
        sds.append(sd)
    return means, sds


def plot_group(axes, label, runs, color):
    if len(runs) == 1:
        # Single run: band = spread within the population.
        run = runs[0]
        for ax, (mean_key, sd_key, _) in zip(axes, PANELS):
            ax.plot(run["time"], run[mean_key], color=color, label=label)
            if sd_key:
                low = [m - s for m, s in zip(run[mean_key], run[sd_key])]
                high = [m + s for m, s in zip(run[mean_key], run[sd_key])]
                ax.fill_between(run["time"], low, high, color=color, alpha=0.15)
        return

    # Several seeds: faint individual lines, bold average, band = spread across seeds.
    time = max((run["time"] for run in runs), key=len)
    for ax, (mean_key, _, _) in zip(axes, PANELS):
        for run in runs:
            ax.plot(run["time"], run[mean_key], color=color, alpha=0.2, linewidth=0.8)
        means, sds = mean_and_sd_across_runs(runs, mean_key)
        ax.plot(time, means, color=color, linewidth=2.2, label=f"{label} (avg of {len(runs)} seeds)")
        ax.fill_between(time, [m - s for m, s in zip(means, sds)], [m + s for m, s in zip(means, sds)],
                        color=color, alpha=0.18)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("csv_files", nargs="+")
    parser.add_argument("--save", help="write the figure to this file instead of opening a window")
    args = parser.parse_args()

    groups = OrderedDict()
    for path in sorted(args.csv_files):
        groups.setdefault(group_name(path), []).append(read_csv(path))

    # CSV files from before the diet gene don't have its columns: skip those panels.
    all_runs = [run for runs in groups.values() for run in runs]
    PANELS[:] = [panel for panel in PANELS if all(panel[0] in run for run in all_runs)]

    fig, axes = plt.subplots(2, len(PANELS) // 2, figsize=(4 * len(PANELS) // 2 + 4, 8), sharex=True)
    colors = plt.rcParams["axes.prop_cycle"].by_key()["color"]
    for i, (label, runs) in enumerate(groups.items()):
        plot_group(axes.flat, label, runs, colors[i % len(colors)])

    for ax, (_, _, title) in zip(axes.flat, PANELS):
        ax.set_title(title)
    for ax in axes[1]:
        ax.set_xlabel("simulated time (s)")
    axes[0][0].legend()
    fig.suptitle("Bold line: average across seeds. Band: +/- one standard deviation")
    fig.tight_layout()

    if args.save:
        fig.savefig(args.save, dpi=120)
        print(f"Saved {args.save}")
    else:
        plt.show()


if __name__ == "__main__":
    main()
