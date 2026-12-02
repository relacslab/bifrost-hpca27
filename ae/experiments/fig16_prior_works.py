"""Fig. 16: speedup of Bifrost vs. prior works."""
from common import FREE_HUGE_PAGE, MTHP, RADIX, g, native

EXP_ID = "fig16_prior_works"
PAPER = "Fig. 16"

MTHP_256 = g(f"{MTHP}/mthp_size", 256)
FMFI_08 = g(f"{MTHP}/target_fragmentation", "0.800")

CONFIGS = {
    "Baseline": native("mmu_bifrost_rmthp.cfg", MTHP_256),
    "Anchor": native("mmu_anchor.cfg", MTHP_256),                                # Hybrid TLB coalescing
    "Pmmu": native("mmu_bifrost_rmthp.cfg", g("perf_model/mmu/pwc/perfect", "true"), MTHP_256),  # P-MMU cache
    "Victima": native("mmu_victima_rmthp.cfg", MTHP_256),
    "Asap": native("mmu_asap_rmthp.cfg", MTHP_256, FMFI_08),
    "Lvm": native("mmu_lvm.cfg"),
    # DPT sizes its table by the number of huge pages of the workload
    "Dpt": lambda app: native("mmu_dpt.cfg", FMFI_08, g(f"{RADIX}/frame_size", FREE_HUGE_PAGE[app]))(app),
    "Bifrost": native("mmu_bifrost_rmthp.cfg", g(f"{RADIX}/selection_aps", 1), MTHP_256),
    "Spot": native("mmu_spot.cfg", FMFI_08, g("perf_model/cache_usage/enabled", "true")),  # SpOT
}
