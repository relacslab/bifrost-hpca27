"""Fig. 18: PTW latency of Bifrost techniques (coalescing, coalescing + packing).
Sec. V-A: concurrent requests vs. an oracle walker that knows the correct offset in advance.
"""
from common import MTHP, RADIX, g, native

EXP_ID = "fig18_techniques"
PAPER = "Fig. 18, Sec. V-A"

BASE = (g(f"{MTHP}/mthp_size", 256), g(f"{MTHP}/target_fragmentation", "0.800"))
BIFROST = g(f"{RADIX}/selection_aps", 1)

CONFIGS = {
    "TYPE_Baseline": native("mmu_bifrost_rmthp.cfg", *BASE),
    "TYPE_Bifrost_Coal": native("mmu_bifrost_rmthp.cfg", *BASE, BIFROST, g(f"{RADIX}/default_aps", 9)),    # coalescing only
    "TYPE_Bifrost": native("mmu_bifrost_rmthp.cfg", *BASE, BIFROST),                                         # coalescing + packing
    "TYPE_Bifrost_Oracle": native("mmu_bifrost_rmthp.cfg", *BASE, BIFROST, g(f"{RADIX}/default_aps", 7)),  # oracle (one request)
}
