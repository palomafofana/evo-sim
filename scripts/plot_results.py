"""Plot one or more evolab CSV files side by side.

Usage:
    python3 scripts/plot_results.py scarce.csv abundant.csv
    python3 scripts/plot_results.py scarce.csv abundant.csv --save comparison.png

Each CSV becomes one coloured line on every panel, so you can compare
experiments (e.g. different food rates, predation on/off) at a glance.
Needs matplotlib:  python3 -m pip install matplotlib
"""

import argparse
import csv
import os

import matplotlib.pyplot as plt


def read_csv(path):
    """Return a dict of column name -> list of floats."""
    columns = {}
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            for key, value in row.items():
                columns.setdefault(key, []).append(float(value))
    return columns


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("csv_files", nargs="+")
    parser.add_argument("--save", help="write the figure to this file instead of opening a window")
    args = parser.parse_args()

    panels = [
        ("population", None, "creatures"),
        ("speed_mean", "speed_sd", "speed (px/s)"),
        ("size_mean", "size_sd", "size (px)"),
        ("sense_mean", "sense_sd", "sense (px)"),
    ]

    fig, axes = plt.subplots(2, 2, figsize=(12, 8), sharex=True)
    for path in args.csv_files:
        data = read_csv(path)
        label = os.path.splitext(os.path.basename(path))[0]
        time = data["time"]
        for ax, (mean_key, sd_key, title) in zip(axes.flat, panels):
            line, = ax.plot(time, data[mean_key], label=label)
            if sd_key:
                low = [m - s for m, s in zip(data[mean_key], data[sd_key])]
                high = [m + s for m, s in zip(data[mean_key], data[sd_key])]
                ax.fill_between(time, low, high, color=line.get_color(), alpha=0.15)
            ax.set_title(title)

    for ax in axes[1]:
        ax.set_xlabel("simulated time (s)")
    axes[0][0].legend()
    fig.suptitle("Mean trait (line) +/- one standard deviation (band)")
    fig.tight_layout()

    if args.save:
        fig.savefig(args.save, dpi=120)
        print(f"Saved {args.save}")
    else:
        plt.show()


if __name__ == "__main__":
    main()
