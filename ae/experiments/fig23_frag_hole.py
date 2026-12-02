"""Fig. 23: robustness to fine-grained fragmentation; 1-128 4KB holes per fragmented 2MB region (FMFI 0.8)."""
from common import MIMICOS, MTHP, RADIX, g, native

EXP_ID = "fig23_frag_hole"
PAPER = "Fig. 23"

HOLES = [1, 2, 4, 8, 16, 32, 64, 128]


def config(holes, *items):
    return native("mmu_bifrost_rmthp.cfg", g(f"{MTHP}/mthp_size", 256), g(f"{MTHP}/target_fragmentation", "0.800"),
                  g(f"{MTHP}/fragment_with_hole", "true"), g(f"{MTHP}/num_hole", holes),
                  g(f"{MIMICOS}/flush_pwc", 1), g(f"{MIMICOS}/scan_period", 10000000), *items)


CONFIGS = {"TYPE_Baseline": config(1)}
CONFIGS.update({f"TYPE_Bifrost_Hole{n}": config(n, g(f"{RADIX}/selection_aps", 1)) for n in HOLES})
