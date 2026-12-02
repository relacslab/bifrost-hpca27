"""Sec. VII-F: background daemon overheads (page table scan, APS selection, coalescing, packing,
MMU cache flushes) with a 10M-instruction invocation period.

The CPU time of a daemon pass is measured on a real system with Kernel_Daemon/ (see README).
"""
from common import MIMICOS, MTHP, RADIX, g, native

EXP_ID = "sec7f_daemon_overhead"
PAPER = "Sec. VII-F"

CONFIGS = {
    "TYPE_Bifrost_10M": native("mmu_bifrost_rmthp.cfg", g(f"{MTHP}/mthp_size", 256),
                               g(f"{MTHP}/target_fragmentation", "0.800"), g(f"{RADIX}/selection_aps", 1),
                               g(f"{MIMICOS}/scan_period", 10000000), g(f"{MIMICOS}/flush_pwc", 1)),
}
