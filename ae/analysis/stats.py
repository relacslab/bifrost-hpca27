"""Readers for Sniper outputs (sim.out, sim.stats) and table helpers shared by make_csv.py and plot.py."""
import math
import re
import sys
from functools import lru_cache
from pathlib import Path

import pandas as pd

AE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(AE / "experiments"))
import common  # noqa: E402

FREQ_GHZ = 2.9          # core frequency of every evaluated configuration
CSV_DIR = AE / "analysis" / "csv"
PLOT_DIR = AE / "analysis" / "plots"


class Run:
    """One simulation result directory: <exp>/<app>/<config>/"""

    def __init__(self, path):
        self.path = Path(path)

    @property
    def ok(self):
        return (self.path / "sim.out").exists() and (self.path / "sim.stats").exists()

    @property
    @lru_cache(maxsize=None)
    def stats(self):
        values = {}
        for line in open(self.path / "sim.stats"):
            key, sep, value = line.partition("=")
            if sep:
                try:
                    values[key.strip()] = float(value)
                except ValueError:
                    pass
        return values

    @property
    @lru_cache(maxsize=None)
    def out(self):
        """sim.out rows of the first core, e.g. out['Cycles']"""
        values = {}
        for line in open(self.path / "sim.out"):
            key, sep, value = line.partition("|")
            m = re.match(r"\s*([-0-9.e+]+)", value)
            if sep and m and key.strip() not in values:
                values[key.strip()] = float(m.group(1))
        return values

    def stat(self, key, default=math.nan):
        return self.stats.get(key, default)

    @property
    def cycles(self):
        return self.out.get("Cycles", math.nan)

    def fs_to_cycles(self, femtoseconds):
        """Sniper SubsecondTime stats are in femtoseconds."""
        return femtoseconds * FREQ_GHZ / 1e6


def ptw_latency(run, key="mmu.tlb_miss_latency"):
    """Average latency (cycles) per page table walk."""
    return run.fs_to_cycles(run.stat(key)) / run.stat("mmu.num_page_table_walks")


def l1_entry_hit_rate(run):
    """Cache hit rate (%) of L1-entry (leaf PTE) loads across the cache hierarchy."""
    loads = lambda where: run.stat(f"L1-D.loads-where-page-table-1-{where}", 0)
    hits = sum(loads(w) for w in ("L1", "L2", "L3", "nuca-cache"))
    misses = sum(loads(w) for w in ("dram", "dram-local", "dram-remote"))
    return 100 * hits / (hits + misses) if hits + misses else math.nan


def result_root(exp_id, tag=None):
    return common.result_dir(exp_id, tag)


def table(root, apps, configs, metric):
    """DataFrame (rows: apps, columns: configs) of metric(run, app); NaN for missing runs."""
    data = {}
    for config in configs:
        col = {}
        for app in apps:
            run = Run(root / app / config)
            col[app] = metric(run, app) if run.ok else math.nan
        data[config] = col
    return pd.DataFrame(data, index=apps)


def with_avg(df):
    """Append the arithmetic mean over workloads as 'avg' (same as the original evaluation_csv.py)."""
    out = df.copy()
    out.loc["avg"] = df.mean(skipna=True)
    return out


def speedup(root, apps, baseline, configs):
    cycles = table(root, apps, [baseline] + list(configs), lambda r, a: r.cycles)
    return with_avg(cycles[configs].rdiv(cycles[baseline], axis=0))


def mean_speedup(root, apps, pairs):
    """Average speedup over workloads for each (label, baseline config, config) in pairs."""
    return pd.Series({label: speedup(root, apps, base, [config]).loc["avg", config]
                      for label, base, config in pairs})


def write_csv(df, exp_dir_name, name):
    path = CSV_DIR / exp_dir_name / f"{name}.csv"
    path.parent.mkdir(parents=True, exist_ok=True)
    df.round(4).to_csv(path, index_label=df.index.name or "app")
    return path
