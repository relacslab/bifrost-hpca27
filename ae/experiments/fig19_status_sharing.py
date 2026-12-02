"""Fig. 19 (Sec. VII-C): status sharing of the packing region field for 8KB/16KB coalescing vs. an ideal design
with enough packing region bits. mTHP allocates pages at the target coalescing size.
"""
from common import MTHP, RADIX, g, native

EXP_ID = "fig19_status_sharing"
PAPER = "Fig. 19"


def bifrost(mthp_size, aps):
    return native("mmu_bifrost_rmthp.cfg", g(f"{MTHP}/mthp_size", mthp_size),
                  g(f"{MTHP}/target_fragmentation", "0.800"),
                  g(f"{RADIX}/selection_aps", 1), g(f"{RADIX}/default_aps", aps))


CONFIGS = {
    "TYPE_Bifrost2_Base": bifrost(4, 1),     # 8KB, status sharing
    "TYPE_Bifrost2_Idle": bifrost(4, 10),    # 8KB, ideal
    "TYPE_Bifrost3_Base": bifrost(8, 2),     # 16KB, status sharing
    "TYPE_Bifrost3_Idle": bifrost(8, 11),    # 16KB, ideal
}
