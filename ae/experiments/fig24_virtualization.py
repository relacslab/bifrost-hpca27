"""Fig. 24: Victima vs. Bifrost applied to the host, guest, and both page tables (nested paging)."""
from common import FREE_HUGE_PAGE, cfg, g, opts

EXP_ID = "fig24_virtualization"
PAPER = "Fig. 24"
CONFIG_DIR = "evaluation_10_11"

HOST = "perf_model/mimicos_host/radix_4level_host"
GUEST = "perf_model/mimicos_guest/radix_4level_guest"
HOST_MTHP = "perf_model/recursive_mthp_allocator_host"
GUEST_MTHP = "perf_model/recursive_mthp_allocator_guest"

# mTHP allocator (256 pages, FMFI 0.8) shared by every configuration
ALLOCATOR = opts(
    g(f"{GUEST_MTHP}/mthp_size", 256),
    g(f"{HOST_MTHP}/mthp_size", 256),
    g(f"{GUEST_MTHP}/target_fragmentation", "0.800"),
    g(f"{HOST_MTHP}/target_fragmentation", "0.800"),
)


def bifrost(guest_aps, host_aps):
    """Bifrost page table on both guest and host; adaptive APS selection turned on per page table."""
    return lambda app: opts(
        cfg(CONFIG_DIR, "mmu_bifrost_mthp_no.cfg"), ALLOCATOR,
        g(f"{GUEST}/selection_aps", guest_aps),
        g(f"{HOST}/selection_aps", host_aps),
        g(f"{GUEST_MTHP}/free_huge_page", FREE_HUGE_PAGE[app]),
        g(f"{HOST_MTHP}/free_huge_page", FREE_HUGE_PAGE[app]),
    )


def victima(app):
    return opts(
        cfg(CONFIG_DIR, "mmu_victima_recursive_no.cfg"), ALLOCATOR,
        g(f"{GUEST_MTHP}/free_huge_page", FREE_HUGE_PAGE[app]),
        g(f"{HOST_MTHP}/free_huge_page", FREE_HUGE_PAGE[app]),
    )


CONFIGS = {
    "TYPE_BASELINE": bifrost(0, 0),
    "TYPE_VICTIMA": victima,
    "TYPE_HOST": bifrost(0, 1),
    "TYPE_GUEST": bifrost(1, 0),
    "TYPE_ALL": bifrost(1, 1),
}
