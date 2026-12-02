"""Shared paths and helpers for the Bifrost AE experiment scripts.

Every experiment module (e.g. fig24_virtualization.py) defines:
    EXP_ID      : experiment ID, also used as the result directory name
    PAPER       : figure / section of the paper that the experiment reproduces
    CONFIG_DIR  : directory under simulator/sniper/config that holds the .cfg files
    CONFIGS     : {config name: sniper options or function(app) -> options}
    APPS        : (optional) workloads to run, defaults to common.APPS
    ICOUNT      : (optional) instructions per run, defaults to common.ICOUNT
    icount_for  : (optional) function(config, icount) -> instructions of that configuration
    traces_for  : (optional) function(app, config) -> list of traces (multi-programmed runs)

The options are taken from the command lines recorded in sim.info of the runs used in the paper.
"""
import os
from pathlib import Path

ROOT = Path(os.environ.get("BIFROST_ROOT", Path(__file__).resolve().parents[2]))
SNIPER = ROOT / "simulator" / "sniper"
TRACES = ROOT / "traces"
RESULTS = ROOT / "ae" / "results"

APPS = ["bc", "bfs", "cc", "dlrm", "gc", "gen", "pr", "rnd", "sssp", "tc", "xs"]
ICOUNT = 500_000_000

# Configuration directory of the native (non-virtualized) experiments
NATIVE = "evaluation_1_2_3_4_5_6_7_9"

# Frequently used configuration keys
MTHP = "perf_model/recursive_mthp_allocator"
RADIX = "perf_model/mimicos_host/radix_4level"
MIMICOS = "perf_model/mimicos_host"

# Number of 2MB huge pages each workload uses; the allocator keeps this many free 2MB regions
FREE_HUGE_PAGE = {"bc": 35263, "bfs": 8590, "cc": 8520, "dlrm": 8590, "gc": 37496, "gen": 37469,
                  "pr": 8499, "rnd": 258, "sssp": 37147, "tc": 2628, "xs": 3757}


def cfg(config_dir, cfg_file):
    """Base configuration file option."""
    return f"-c {SNIPER}/config/{config_dir}/{cfg_file}"


def g(key, value):
    """Override a single configuration key."""
    return f"-g --{key}={value}"


def opts(*items):
    return " ".join(i for i in items if i)


def free_huge_page(app, scale=1):
    return g(f"{MTHP}/free_huge_page", FREE_HUGE_PAGE[app] * scale)


def native(cfg_file, *items):
    """Native configuration: base .cfg + options + per-workload free huge pages (appended last)."""
    return lambda app: opts(cfg(NATIVE, cfg_file), *items, free_huge_page(app))


def parse_icount(text):
    """'50M' -> 50000000, '500000000' -> 500000000"""
    text = str(text).strip().upper()
    scale = {"K": 10**3, "M": 10**6, "G": 10**9, "B": 10**9}
    if text[-1] in scale:
        return int(float(text[:-1]) * scale[text[-1]])
    return int(text)


def icount_label(icount):
    for unit, scale in (("G", 10**9), ("M", 10**6), ("K", 10**3)):
        if icount >= scale and icount % scale == 0:
            return f"{icount // scale}{unit}"
    return str(icount)


def result_dir(exp_id, tag=None):
    return RESULTS / (f"{exp_id}_{tag}" if tag else exp_id)


def sniper_command(options, icount, out_dir, traces):
    trace_list = ",".join(f"{TRACES}/{t}.sift" for t in traces)
    return (f"{SNIPER}/run-sniper --no-cache-warming --genstats -s stop-by-icount:{icount} "
            f"{options} -d {out_dir} --traces={trace_list}")
