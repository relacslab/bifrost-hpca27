"""Fig. 20: fixed coalescing sizes (8KB-256KB, APS 1-6) vs. adaptive APS selection at FMFI 0.8."""
from common import MTHP, RADIX, g, native

EXP_ID = "fig20_coalescing_size"
PAPER = "Fig. 20"

BASE = (g(f"{MTHP}/mthp_size", 256), g(f"{MTHP}/target_fragmentation", "0.800"))
BIFROST = g(f"{RADIX}/selection_aps", 1)

CONFIGS = {"TYPE_Baseline": native("mmu_bifrost_rmthp.cfg", *BASE)}
CONFIGS.update({
    f"TYPE_Bifrost{aps}": native("mmu_bifrost_rmthp.cfg", *BASE, BIFROST, g(f"{RADIX}/default_aps", aps))
    for aps in range(1, 7)          # 2^APS x 4KB: 8KB ... 256KB
})
CONFIGS["TYPE_Bifrost"] = native("mmu_bifrost_rmthp.cfg", *BASE, BIFROST)   # adaptive
