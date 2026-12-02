#!/usr/bin/env python3
"""Draw paper-style figures (Fig. 16-24) from the CSV files written by make_csv.py.
Results reported only in the text (Sec. VII-F) are printed and saved as .txt files.

Examples:
    python3 plot.py all
    python3 plot.py fig24_virtualization
    python3 plot.py fig24_virtualization --tag 50M

Output: ae/analysis/plots/<figure>[_<tag>].pdf/.png, <section>[_<tag>].txt
"""
import argparse

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
import pandas as pd  # noqa: E402

from stats import CSV_DIR, PLOT_DIR, result_root  # noqa: E402

# Excel-like grayscale palette: light -> dark
GRAYS = ["#ffffff", "#d9d9d9", "#a6a6a6", "#7f7f7f", "#595959", "#404040", "#262626", "#000000"]

plt.rcParams.update({
    "font.family": "sans-serif",
    "font.size": 8,
    "axes.linewidth": 0.6,
    "pdf.fonttype": 42,
})


def read(csv_dir, name):
    return pd.read_csv(csv_dir / f"{name}.csv", index_col=0)


def grays(n):
    if n <= 2:
        return GRAYS[1:1 + n]
    if n <= len(GRAYS):
        return GRAYS[:n]
    return [str(v) for v in np.linspace(1.0, 0.0, n)]


def legend(ax, ncol, **kw):
    ax.legend(loc="lower center", bbox_to_anchor=(0.5, 1.0), ncol=ncol, frameon=True, fancybox=False,
              edgecolor="black", fontsize=7, handlelength=1.2, columnspacing=0.8, **kw)


def grouped_bars(ax, df, labels, ylabel, ylim=None, baseline=None, ncol=None):
    """One group per row of df (workloads + avg), one bar per column."""
    n = len(df.columns)
    width = 0.8 / n
    x = np.arange(len(df.index))
    for i, (col, color) in enumerate(zip(df.columns, grays(n))):
        ax.bar(x + (i - (n - 1) / 2) * width, df[col], width, label=labels.get(col, col),
               color=color, edgecolor="black", linewidth=0.5, zorder=3)
    if baseline is not None:
        ax.axhline(baseline, color="black", linewidth=0.6, linestyle="--", zorder=2)
    ax.set_xticks(x)
    ax.set_xticklabels(df.index)
    ax.set_xlim(-0.6, len(x) - 0.4)
    ax.set_ylabel(ylabel)
    if ylim:
        ax.set_ylim(*ylim)
    ax.yaxis.grid(True, color="#d9d9d9", linewidth=0.5, zorder=0)
    legend(ax, ncol or n)


def lines(ax, df, labels, ylabel, xlabel, markers="o^sv"):
    for col, marker, color in zip(df.columns, markers, ["#a6a6a6", "#595959", "#7f7f7f", "#262626"]):
        ax.plot(df.index, df[col], marker=marker, markersize=3.5, linewidth=1, color=color,
                label=labels.get(col, col))
    ax.set_xlabel(xlabel)
    ax.set_ylabel(ylabel)
    ax.yaxis.grid(True, color="#d9d9d9", linewidth=0.5, zorder=0)
    legend(ax, 2)


def upper(v, step):
    return np.ceil(np.nanmax(np.asarray(v, dtype=float)) / step) * step


def bold_ticks(ax):
    for t in ax.get_xticklabels() + ax.get_yticklabels():
        t.set_fontweight("bold")


def paper_legend(owner, handles, names, ncol, anchor=(0.5, 1.0), **kw):
    """Frameless bold legend above the axes (or figure), filled row by row as in the paper."""
    n = len(handles)
    rows = -(-n // ncol)
    slots = [None] * (rows * ncol)
    for i in range(n):  # matplotlib fills columns first: entry i goes to row i // ncol, column i % ncol
        slots[(i % ncol) * rows + i // ncol] = i
    slots = [i for i in slots if i is not None]
    owner.legend([handles[i] for i in slots], [names[i] for i in slots], loc="lower center",
                 bbox_to_anchor=anchor, ncol=ncol, frameon=False, prop={"weight": "bold", "size": 7},
                 handlelength=kw.pop("handlelength", 0.8), handleheight=0.8, handletextpad=0.3, columnspacing=1.0,
                 borderaxespad=0.2, **kw)


def paper_axis(ax, ylabel, ylim, step, xlabel=None):
    ax.set_ylim(*ylim)
    ax.set_yticks(np.round(np.arange(ylim[0], ylim[1] + 1e-9, step), 3))
    ax.yaxis.set_major_formatter(matplotlib.ticker.FormatStrFormatter("%g"))
    ax.set_ylabel(ylabel, fontweight="bold")
    if xlabel:
        ax.set_xlabel(xlabel, fontweight="bold")
    ax.tick_params(axis="x", length=0)
    ax.yaxis.grid(True, color="#d9d9d9", linewidth=0.5, zorder=0)
    bold_ticks(ax)


def paper_bars(ax, df, labels, ylabel, ylim, step, ncol):
    """Grouped bars in the paper style (Fig. 16-17): frameless bold legend, bold labels, fixed y ticks.
    Returns the x position of every bar as {(row, column): x}."""
    n = len(df.columns)
    width = 0.8 / n
    x = np.arange(len(df.index))
    pos = {}
    colors = [str(v) for v in np.linspace(0.97, 0.3, n)]  # paper palette: near-white -> dark gray
    for i, (col, color) in enumerate(zip(df.columns, colors)):
        xs = x + (i - (n - 1) / 2) * width
        ax.bar(xs, df[col], width, label=labels.get(col, col), color=color, edgecolor="black", linewidth=0.4,
               zorder=3)
        pos.update({(row, col): xi for row, xi in zip(df.index, xs)})
    ax.set_xticks(x)
    ax.set_xticklabels(df.index)
    ax.set_xlim(-0.6, len(x) - 0.4)
    ax.set_ylim(*ylim)
    ax.set_yticks(np.round(np.arange(ylim[0], ylim[1] + 1e-9, step), 2))
    ax.yaxis.set_major_formatter(matplotlib.ticker.FormatStrFormatter("%g"))
    ax.set_ylabel(ylabel, fontweight="bold")
    ax.tick_params(axis="x", length=0)
    ax.yaxis.grid(True, color="#d9d9d9", linewidth=0.5, zorder=0)
    bold_ticks(ax)
    if ncol:
        paper_legend(ax, *ax.get_legend_handles_labels(), ncol)
    return pos


def fig16(csv_dir):
    df = read(csv_dir, "fig16_speedup")
    labels = {"Anchor": "Hybrid TLB", "Pmmu": "P-MMU cache", "Victima": "Victima",
              "Spot": "SpOT", "Asap": "ASAP", "Lvm": "LVM", "Dpt": "DPT",
              "Bifrost": "Bifrost"}
    fig, ax = plt.subplots(figsize=(7.0, 1.6))
    paper_bars(ax, df, labels, "Speedup", (0.9, max(1.4, upper(df.values, 0.1))), 0.1, len(df.columns))
    fig.tight_layout()
    return {"fig16": fig}


def fig17(csv_dir):
    avg = read(csv_dir, "fig17a_speedup")
    arm64 = read(csv_dir, "fig17b_arm64_speedup").drop(index="avg", errors="ignore")
    labels = {"Arm16": "ARM16", "Arm64": "ARM64", "Mthp": "Multi TLB", "Thp": "THP", "Bifrost": "Bifrost",
              "Mthp_Bifrost": "Bifrost+Multi TLB"}
    fig, (a, b) = plt.subplots(1, 2, figsize=(7.0, 1.9), gridspec_kw={"width_ratios": [1, 1.3]})

    # (a) average speedup per fragmentation level + number of workloads where ARM64 fails to allocate
    fails = arm64.isna().sum().reindex(avg.index)
    avg.loc[fails > 0, "Arm64"] = np.nan  # as in the paper, no ARM64 bar where some workloads fail
    paper_bars(a, avg, labels, "Speedup", (0.9, max(1.4, upper(avg.values, 0.1))), 0.1, 3)
    a.set_xlabel("(a)", fontweight="bold")
    a2 = a.twinx()
    a2.plot(np.arange(len(fails)), fails.values, color="black", linestyle="--", linewidth=0.8, marker="o",
            markersize=3, zorder=4)
    a2.set_ylim(0, 10)
    a2.set_yticks(range(0, 11, 2))
    a2.set_ylabel("Failed Workloads (ARM64)", fontweight="bold", fontsize=7)
    bold_ticks(a2)

    # (b) per-workload speedup of ARM64; "Fails" marks an allocation failure
    lo = 1.0
    top = max(1.5, upper(arm64.values, 0.05))
    pos = paper_bars(b, arm64, {}, "Speedup", (lo, top), 0.1, len(arm64.columns))
    b.set_yticks(np.round(np.arange(lo, 1.5 + 1e-9, 0.1), 2))
    bold_ticks(b)
    for app in arm64.index:
        failed = [pos[(app, level)] for level in arm64.columns if np.isnan(arm64.loc[app, level])]
        if failed:  # one label per workload, centered on its failed bars
            b.text(np.mean(failed), lo + 0.01, "Fails", rotation=90, color="#ed7d31", fontsize=6.5,
                   fontweight="bold", ha="center", va="bottom", zorder=4)
    b.set_xlabel("(b)", fontweight="bold")
    fig.tight_layout()
    return {"fig17": fig}


def fig18(csv_dir):
    df = read(csv_dir, "fig18_ptw_latency")[["TYPE_Baseline", "TYPE_Bifrost_Coal", "TYPE_Bifrost"]]
    labels = {"TYPE_Baseline": "Baseline", "TYPE_Bifrost_Coal": "Coalescing", "TYPE_Bifrost": "Coalescing + Packing"}
    fig, ax = plt.subplots(figsize=(4.2, 1.5))
    paper_bars(ax, df, labels, "Latency (cycles)", (0, max(180, upper(df.values, 30))), 30, 3)
    fig.tight_layout()
    return {"fig18": fig}


def fig20(csv_dir):
    labels = {"TYPE_Baseline": "Baseline", "TYPE_Bifrost1": "8KB", "TYPE_Bifrost2": "16KB", "TYPE_Bifrost3": "32KB",
              "TYPE_Bifrost4": "64KB", "TYPE_Bifrost5": "128KB", "TYPE_Bifrost6": "256KB", "TYPE_Bifrost": "Adaptive"}
    order = [c for c in labels]
    hit = read(csv_dir, "fig20a_hit_rate")
    lat = read(csv_dir, "fig20b_ptw_latency")
    hit, lat = hit[[c for c in order if c in hit]], lat[[c for c in order if c in lat]]
    fig, (a, b) = plt.subplots(1, 2, figsize=(7.0, 1.9))
    paper_bars(a, hit, labels, "Cache Hit Ratio (%)", (0, 100), 20, None)
    paper_bars(b, lat, labels, "PTW Latency (cycles)", (0, max(180, upper(lat.values, 30))), 30, None)
    for ax, tag in ((a, "(a)"), (b, "(b)")):
        ax.set_xticklabels(ax.get_xticklabels(), rotation=45, fontweight="bold")
        ax.set_xlabel(tag, fontweight="bold")
    paper_legend(fig, *a.get_legend_handles_labels(), len(hit.columns), anchor=(0.5, 0.93))
    fig.tight_layout(rect=(0, 0, 1, 0.92))
    return {"fig20": fig}


# Line styles of the paper (light -> dark gray)
LINE = {"light": "#bfbfbf", "mid": "#7f7f7f", "dark": "#404040"}


def paper_lines(ax, df, styles, ylabel, ylim, step, xlabel, ncol=2):
    """Lines over equally spaced x categories (paper Fig. 21 style). styles: column -> (label, color, marker)."""
    x = np.arange(len(df.index))
    for col, (label, color, marker) in styles.items():
        if col in df:
            ax.plot(x, df[col], color=color, marker=marker, markersize=4, linewidth=1.2, label=label, zorder=3)
    ax.set_xticks(x)
    ax.set_xticklabels([f"{v:g}" for v in df.index])
    ax.set_xlim(-0.4, len(x) - 0.6)
    paper_axis(ax, ylabel, ylim, step, xlabel)
    paper_legend(ax, *ax.get_legend_handles_labels(), ncol, handlelength=2.0)


def fig21(csv_dir):
    speed = read(csv_dir, "fig21a_speedup")
    serve = read(csv_dir, "fig21b_served_ratio")
    fig, (a, b) = plt.subplots(1, 2, figsize=(7.0, 1.9))
    lo = min(1.0, np.floor(np.nanmin(speed.values) / 0.04) * 0.04)
    paper_lines(a, speed, {"THP": ("THP", LINE["light"], "^"), "Bifrost0": ("Bifrost (Adaptive)", LINE["dark"], "o"),
                           "Bifrost6": ("Bifrost (256KB)", LINE["mid"], "s"),
                           "Bifrost5": ("Bifrost (128KB)", LINE["mid"], "D")},
                "Speedup", (lo, max(1.2, upper(speed.values, 0.04))), 0.04, "Free ratio (%)\n(a)")
    paper_lines(b, serve, {"THP": ("THP (2MB)", LINE["light"], "^"),
                           "Bifrost_packed": ("Bifrost (Packed)", LINE["mid"], "s"),
                           "Bifrost_coalesced": ("Bifrost (Coalesced)", LINE["dark"], "o")},
                "Served Ratio (%)", (0, 100), 20, "Free ratio (%)\n(b)")
    fig.tight_layout()
    return {"fig21": fig}


def fig22(csv_dir):
    df = read(csv_dir, "fig22_speedup")
    labels = {"THP": "THP", "Bifrost5": "Bifrost (128KB)", "Bifrost6": "Bifrost (256KB)",
              "Bifrost0": "Bifrost (Adaptive)"}
    df = df[[c for c in labels if c in df]]
    fig, ax = plt.subplots(figsize=(4.2, 1.6))
    lo = min(1.0, np.floor(np.nanmin(df.values) / 0.05) * 0.05)
    paper_bars(ax, df, labels, "Speedup", (lo, max(1.2, upper(df.values, 0.05))), 0.05, len(df.columns))
    ax.set_xlabel("Number of running processes", fontweight="bold")
    fig.tight_layout()
    return {"fig22": fig}


def fig23(csv_dir):
    df = read(csv_dir, "fig23_speedup_success")
    fig, ax = plt.subplots(figsize=(4.2, 1.6))
    x = np.arange(len(df.index))
    ax.bar(x, df["speedup"], 0.4, color="#808080", edgecolor="black", linewidth=0.4, zorder=3)
    ax.set_xticks(x)
    ax.set_xticklabels(df.index)
    paper_axis(ax, "Speedup", (0, max(1.5, upper(df["speedup"], 0.3))), 0.3, "Number of the holes")
    ax2 = ax.twinx()
    ax2.plot(x, df["coalescing_success"], color="black", linewidth=0.8, marker="o", markerfacecolor="white",
             markeredgewidth=1.2, markersize=5, label="Coalescing", zorder=4)
    ax2.plot(x, df["packing_success"], color="black", linewidth=0.8, marker="x", markeredgewidth=1.2,
             markersize=5, label="Packing", zorder=4)
    ax2.set_ylim(0, 100)
    ax2.set_yticks(range(0, 101, 25))
    ax2.set_ylabel("Success Ratio (%)", fontweight="bold")
    bold_ticks(ax2)
    paper_legend(ax2, *ax2.get_legend_handles_labels(), 2, handlelength=2.5)
    fig.tight_layout()
    return {"fig23": fig}


def fig24(csv_dir):
    df = read(csv_dir, "speedup")
    cols = [c for c in ("TYPE_VICTIMA", "TYPE_HOST", "TYPE_GUEST", "TYPE_ALL") if c in df]
    labels = {"TYPE_VICTIMA": "Victima", "TYPE_HOST": "Bifrost (host-only)", "TYPE_GUEST": "Bifrost (guest-only)",
              "TYPE_ALL": "Bifrost (all)"}
    df = df[cols]
    fig, ax = plt.subplots(figsize=(7.0, 1.6))
    paper_bars(ax, df, labels, "Speedup", (0, max(2.4, upper(df.values, 0.6))), 0.6, len(cols))
    fig.tight_layout()
    return {"fig24": fig}


def fig19(csv_dir):
    # Average PTW latency of small coalescing sizes with status sharing and with enough status bits (Ideal)
    labels = {"TYPE_Bifrost2_Base": "8KB", "TYPE_Bifrost2_Idle": "8KB (Ideal)",
              "TYPE_Bifrost3_Base": "16KB", "TYPE_Bifrost3_Idle": "16KB (Ideal)"}
    df = read(csv_dir, "ptw_latency")[list(labels)]
    fig, ax = plt.subplots(figsize=(4.2, 1.5))
    paper_bars(ax, df, labels, "PTW Latency (cycles)", (0, max(180, upper(df.values, 30))), 30, 4)
    fig.tight_layout()
    return {"fig19": fig}


def sec7f_overhead(csv_dir):
    avg = read(csv_dir, "daemon").loc["avg"]
    return [f"Per daemon pass: {name} {avg[col]:.1f} MB  (paper: {paper} MB)" for name, col, paper in (
        ("scanned", "scanned_mb", 62.5), ("rewritten", "updated_mb", 0.1),
        ("invalidated", "invalidated_mb", 1.3), ("additional memory traffic", "memory_traffic_mb", 62.3))]


def sec7f_period(csv_dir):
    avg = read(csv_dir, "speedup").loc["avg"]
    lines = [f"{c[len('TYPE_Bifrost_'):]:>5s}: {v:.3f}x" for c, v in avg.items()]
    first, last = avg.iloc[0], avg.iloc[-1]
    lines.append(f"Change from {avg.index[0][len('TYPE_Bifrost_'):]} to {avg.index[-1][len('TYPE_Bifrost_'):]}: "
                 f"{100 * (last / first - 1):+.1f}%  (paper: -2.4%)")
    return lines


# Results reported only in the text: printed and saved as plots/<name>.txt
TEXTS = {
    "sec7f_daemon_overhead": ("sec7f_daemon_overhead", sec7f_overhead),
    "sec7f_daemon_period": ("sec7f_daemon_period", sec7f_period),
}

PLOTS = {
    "fig16_prior_works": fig16,
    "fig17_fragmentation": fig17,
    "fig18_techniques": fig18,
    "fig19_status_sharing": fig19,
    "fig20_coalescing_size": fig20,
    "fig21_free_page": fig21,
    "fig22_co_running": fig22,
    "fig23_frag_hole": fig23,
    "fig24_virtualization": fig24,
}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("experiments", nargs="+", help="experiment IDs or 'all': " + ", ".join(list(PLOTS) + list(TEXTS)))
    parser.add_argument("--tag", help="suffix of the result directory")
    args = parser.parse_args()

    PLOT_DIR.mkdir(parents=True, exist_ok=True)
    suffix = f"_{args.tag}" if args.tag else ""
    for exp_id in (list(dict.fromkeys(list(PLOTS) + list(TEXTS))) if args.experiments == ["all"] else args.experiments):
        csv_dir = CSV_DIR / result_root(exp_id, args.tag).name
        if not csv_dir.exists():
            print(f"{exp_id}: no CSV files (run make_csv.py first)")
            continue
        if exp_id in TEXTS:
            name, summarize = TEXTS[exp_id]
            text = "\n".join(summarize(csv_dir))
            (PLOT_DIR / f"{name}{suffix}.txt").write_text(text + "\n")
            print(f"== {exp_id} -> {PLOT_DIR / name}{suffix}.txt\n{text}")
            if exp_id not in PLOTS:
                continue
        for name, fig in PLOTS[exp_id](csv_dir).items():
            for ext in ("pdf", "png"):
                fig.savefig(PLOT_DIR / f"{name}{suffix}.{ext}", bbox_inches="tight", dpi=200)
            plt.close(fig)
            print(f"{exp_id} -> {PLOT_DIR / name}{suffix}.pdf/.png")


if __name__ == "__main__":
    main()
