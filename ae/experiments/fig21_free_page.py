"""Fig. 21: robustness to frequent mapping changes; 0-0.02% of 4KB pages are freed every 10M instructions."""
from common import MTHP, RADIX, g, native

EXP_ID = "fig21_free_page"
PAPER = "Fig. 21"

FREE_RATIO = ["0.00000", "0.00004", "0.00008", "0.00012", "0.00016", "0.00020"]   # 0% ... 0.02%

BASE = g(f"{MTHP}/target_fragmentation", "0.800")
MTHP_256 = g(f"{MTHP}/mthp_size", 256)
BIFROST = g(f"{RADIX}/selection_aps", 1)

SCHEMES = {
    "Baseline": ("mmu_bifrost_rmthp.cfg", MTHP_256, BASE),
    "THP": ("mmu_bifrost_rmthp.cfg", g(f"{MTHP}/mthp_size", 512), BASE),
    "Bifrost0": ("mmu_bifrost_rmthp.cfg", MTHP_256, BASE, BIFROST, g(f"{RADIX}/default_aps", 0)),   # adaptive
    "Bifrost5": ("mmu_bifrost_rmthp.cfg", MTHP_256, BASE, BIFROST, g(f"{RADIX}/default_aps", 5)),   # 128KB
    "Bifrost6": ("mmu_bifrost_rmthp.cfg", MTHP_256, BASE, BIFROST, g(f"{RADIX}/default_aps", 6)),   # 256KB
}

CONFIGS = {
    f"{ratio}_{name}": native(cfg_file, *items, g(f"{RADIX}/free_page_ratio", ratio))
    for ratio in FREE_RATIO for name, (cfg_file, *items) in SCHEMES.items()
}
