"""Sec. VII-F: sensitivity to the daemon invocation period (10M-100M instructions), MMU cache flushes included."""
from common import MIMICOS, MTHP, RADIX, g, native

EXP_ID = "sec7f_daemon_period"
PAPER = "Sec. VII-F"

PERIODS_M = [10, 20, 30, 40, 50, 60, 70, 80, 90, 100]

BASE = (g(f"{MTHP}/mthp_size", 256), g(f"{MTHP}/target_fragmentation", "0.800"))

CONFIGS = {"TYPE_Baseline": native("mmu_bifrost_rmthp.cfg", *BASE, g(f"{MIMICOS}/flush_pwc", 0),
                                   g(f"{MIMICOS}/scan_period", 1000000))}
CONFIGS.update({
    f"TYPE_Bifrost_{p}M": native("mmu_bifrost_rmthp.cfg", *BASE, g(f"{RADIX}/selection_aps", 1),
                                 g(f"{MIMICOS}/scan_period", p * 1000000), g(f"{MIMICOS}/flush_pwc", 1))
    for p in PERIODS_M
})
