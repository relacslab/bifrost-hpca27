"""Fig. 22: 1-4 instances of the same workload running concurrently on one core (FMFI 0.95).

Each instance runs 500M instructions, i.e. N instances run N x 500M instructions in total.
"""
from common import MTHP, NATIVE, RADIX, cfg, free_huge_page, g, opts

EXP_ID = "fig22_co_running"
PAPER = "Fig. 22"

PROCESSES = [1, 2, 3, 4]

# Round-robin scheduling of the instances on a single core
SCHEDULER = ("-g scheduler/type=pinned -g scheduler/pinned/quantum=1000000 "
             "-g scheduler/pinned/core_mask=1 -g scheduler/pinned/interleaving=1")

# Workloads with a large footprint get 512GB of memory so that four instances fit
LARGE_MEMORY_APPS = {"bc", "gc", "gen", "sssp"}
LARGE_MEMORY = opts(g("perf_model/dram/localdram_size", 524288), g(f"{MTHP}/memory_size", 524288))

MTHP_256 = g(f"{MTHP}/mthp_size", 256)
BIFROST = g(f"{RADIX}/selection_aps", 1)

SCHEMES = {
    "Baseline": (MTHP_256,),
    "THP": (g(f"{MTHP}/mthp_size", 512),),
    "Bifrost0": (MTHP_256, BIFROST, g(f"{RADIX}/default_aps", 0)),   # adaptive
    "Bifrost5": (MTHP_256, BIFROST, g(f"{RADIX}/default_aps", 5)),   # 128KB
    "Bifrost6": (MTHP_256, BIFROST, g(f"{RADIX}/default_aps", 6)),   # 256KB
}


def config(items, n):
    return lambda app: opts(
        cfg(NATIVE, "mmu_bifrost_rmthp.cfg"), SCHEDULER, *items,
        g(f"{MTHP}/target_fragmentation", "0.950"),
        LARGE_MEMORY if app in LARGE_MEMORY_APPS else "",
        g("traceinput/num_apps", n),
        free_huge_page(app, scale=4),           # free memory for up to four instances
    )


CONFIGS = {f"{name}_{n}": config(items, n) for name, items in SCHEMES.items() for n in PROCESSES}


def processes(config_name):
    return int(config_name.rsplit("_", 1)[1])


def icount_for(config_name, icount):
    return icount * processes(config_name)


def traces_for(app, config_name):
    return [app] * processes(config_name)
