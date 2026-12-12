import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


BENCHMARKS = Path(__file__).resolve().parent / "benchmarks"


def plot(data_type,
         names,
         labels,
         title,
         filename,
         minimum=4,
         maximum=1024,
         log_size=True):
    directory = BENCHMARKS / data_type
    plots = directory / "plots"
    plots.mkdir(parents=True, exist_ok=True)
    data = []
    for name in names:
        with (directory / (name + ".csv")).open(newline="") as file:
            data.append(list(csv.DictReader(file)))

    fig, axes = plt.subplots(1, 3, figsize=(16, 5))
    for ax, array_type in zip(axes, ["sorted", "random", "all equal"]):
        for rows, label in zip(data, labels):
            sizes = []
            times = []
            for row in rows:
                size = int(row["size"])
                if row["array_type"] == array_type and minimum <= size <= maximum:
                    sizes.append(size)
                    times.append(float(row["time_ns"]))
            ax.plot(sizes, times, label=label)

        ax.set_title(array_type.capitalize())
        ax.set_xlabel("Array size (log scale)" if log_size else "Array size")
        ax.set_ylabel("Time per sort, ns")
        if log_size:
            ax.set_xscale("log", base=2)
        ax.set_xlim(minimum, maximum)
        ax.set_ylim(bottom=0)
        ax.grid(True, which="both", alpha=0.25)
        ax.legend(fontsize=8)

    prefix = "int" if data_type == "int" else "std::string (256 characters)"
    fig.suptitle(prefix + ": " + title)
    fig.tight_layout()
    fig.savefig(plots / filename, dpi=160)
    plt.close(fig)
    print("Saved", plots / filename)


def plot_all(data_type):
    plot(data_type, ["InsertionSort", "InsertionSortV2"],
         ["Insertion sort", "Insertion sort v2"],
         "Insertion sorts", "insertion_sorts.png", maximum=64)

    plot(data_type, ["SwapQuickSort2Recursions", "SwapQuickSort1Recursion"],
         ["Two recursive calls", "One recursive call"],
         "Quicksort: two recursive calls vs one", "quicksort_recursions.png")

    plot(data_type, ["SwapQuickSort1Recursion", "GapQuickSort1Recursion"],
         ["Swap quicksort", "Gap quicksort"],
         "Swap vs gap quicksort", "quicksort_partitions.png")

    plot(data_type, ["InsertionSortV2", "GapQuickSort1Recursion"],
         ["Insertion sort v2", "Gap quicksort (one recursive call)"],
         "Insertion sort v2 vs gap quicksort", "insertion_v2_vs_gap.png", maximum=128)

    plot(data_type, ["SwapQuickInsertionSort-32", "GapQuickInsertionSort-32",
                     "QuickInsertionSortOneInsertion-32"],
         ["Swap hybrid", "Gap hybrid", "One final insertion sort"],
         "Hybrid sorts: threshold = 32", "hybrids_32.png", minimum=2, maximum=128)

    thresholds = [24, 32, 40, 48, 56, 64]
    for name in ["SwapQuickInsertionSort", "GapQuickInsertionSort",
                 "QuickInsertionSortOneInsertion"]:
        plot(data_type, [name + "-" + str(t) for t in thresholds],
             ["Threshold " + str(t) for t in thresholds],
             name + ": thresholds 24 to 64", name + "_thresholds.png", maximum=128)

    names = ["InsertionSortV2", "GapQuickSort1Recursion", "GapQuickInsertionSort-32"]
    labels = ["Insertion sort v2", "Gap quicksort (one recursive call)",
              "Gap hybrid (one recursive call, threshold 32)"]
    plot(data_type, names, labels, "Insertion v2 vs gap quicksort vs gap hybrid: 4 to 64",
         "three_sorts_4_64.png", maximum=64, log_size=False)
    plot(data_type, names, labels, "Insertion v2 vs gap quicksort vs gap hybrid: 64 to 4096",
         "three_sorts_64_4096.png", minimum=64, maximum=4096)


for data_type in ["int", "string"]:
    plot_all(data_type)
