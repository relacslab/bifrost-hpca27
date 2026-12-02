"""Fig. 17: Bifrost vs. superpaging schemes across fragmentation levels (FMFI 0, 0.4, 0.8, 0.99, 0.999)."""
from common import MTHP, RADIX, g, native

EXP_ID = "fig17_fragmentation"
PAPER = "Fig. 17"

FMFI = ["0.000", "0.400", "0.800", "0.990", "0.999"]

MTHP_256 = g(f"{MTHP}/mthp_size", 256)
BIFROST = g(f"{RADIX}/selection_aps", 1)
MULTI_TLB = g(f"{RADIX}/default_aps", 8)       # mTHP TLB: separate 64KB L1 D-TLB

SCHEMES = {
    "Baseline": ("mmu_bifrost_rmthp.cfg", MTHP_256),
    "Arm16": ("mmu_arm_16.cfg", g(f"{MTHP}/mthp_size", 4)),
    "Arm64": ("mmu_arm_64.cfg", g(f"{MTHP}/mthp_size", 16)),
    "Mthp": ("mmu_bifrost_tc_rmthp.cfg", MTHP_256, MULTI_TLB),                  # Multi TLB
    "Thp": ("mmu_bifrost_rmthp.cfg", g(f"{MTHP}/mthp_size", 512)),
    "Bifrost": ("mmu_bifrost_rmthp.cfg", MTHP_256, BIFROST),
    "Mthp_Bifrost": ("mmu_bifrost_tc_rmthp.cfg", MTHP_256, MULTI_TLB, BIFROST),  # Bifrost + Multi TLB
}

CONFIGS = {
    f"{fmfi}_{name}": native(cfg_file, *items, g(f"{MTHP}/target_fragmentation", fmfi))
    for fmfi in FMFI for name, (cfg_file, *items) in SCHEMES.items()
}
