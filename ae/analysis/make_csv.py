#!/usr/bin/env python3
"""Generate CSV files from AE results.

Examples:
    python3 make_csv.py all
    python3 make_csv.py fig24_virtualization
    python3 make_csv.py fig24_virtualization --tag 50M     # results of a short run (run.py --tag 50M)

Output: ae/analysis/csv/<EXP_ID>[_<tag>]/*.csv
"""
import argparse
import importlib

import pandas as pd

from stats import Run, l1_entry_hit_rate, mean_speedup, ptw_latency, result_root, speedup, table, with_avg, write_csv
import common


def present(root, apps, configs):
    """Configurations with at least one finished run."""
    return [c for c in configs if any((root / a / c / "sim.out").exists() for a in apps)]


def fig16_prior_works(root, apps, mod):
    # Fig. 16: speedup over the baseline (SpOT runs with its own setting)
    order = ["Anchor", "Pmmu", "Victima", "Spot",
             "Asap", "Lvm", "Dpt", "Bifrost"]
    return {"fig16_speedup": speedup(root, apps, "Baseline", present(root, apps, order))}


FMFI = {"0.000": "no", "0.400": "low", "0.800": "avg", "0.990": "high", "0.999": "very high"}


def fig17_fragmentation(root, apps, mod):
    schemes = ["Arm16", "Arm64", "Mthp", "Thp", "Bifrost", "Mthp_Bifrost"]
    # Fig. 17(a): average speedup over the baseline of the same fragmentation level
    avg = pd.DataFrame({FMFI[f]: mean_speedup(root, apps, [(s, f"{f}_Baseline", f"{f}_{s}") for s in schemes])
                        for f in FMFI}).T
    avg.index.name = "fmfi"
    # Fig. 17(b): per-workload speedup of ARM64 (NaN: allocation failure or not finished)
    arm64 = pd.concat({FMFI[f]: speedup(root, apps, f"{f}_Baseline", [f"{f}_Arm64"])[f"{f}_Arm64"]
                       for f in FMFI}, axis=1)
    return {"fig17a_speedup": avg, "fig17b_arm64_speedup": arm64}


def fig18_techniques(root, apps, mod):
    configs = present(root, apps, list(mod.CONFIGS))
    # Fig. 18 and Sec. V-A (oracle APS): average PTW latency in cycles
    return {"fig18_ptw_latency": with_avg(table(root, apps, configs, lambda r, a: ptw_latency(r)))}


def fig20_coalescing_size(root, apps, mod):
    configs = present(root, apps, list(mod.CONFIGS))
    return {
        "fig20a_hit_rate": with_avg(table(root, apps, configs, lambda r, a: l1_entry_hit_rate(r))),
        "fig20b_ptw_latency": with_avg(table(root, apps, configs, lambda r, a: ptw_latency(r))),
    }


def fig21_free_page(root, apps, mod):
    ratios = sorted({c.split("_")[0] for c in mod.CONFIGS})
    schemes = ["THP", "Bifrost6", "Bifrost0", "Bifrost5"]
    # Fig. 21(a): average speedup over the baseline of the same free ratio
    speed = pd.DataFrame({float(r) * 100: mean_speedup(root, apps, [(s, f"{r}_Baseline", f"{r}_{s}") for s in schemes])
                          for r in ratios}).T

    # Fig. 21(b): fraction of PTWs served by L2-entries (THP) and by coalesced / packed L1-entries (Bifrost adaptive)
    def served(config, *keys):
        def metric(r, a):
            total = r.stat("radix_4level.page_size_discovery_0") + r.stat("radix_4level.page_size_discovery_1")
            return 100 * sum(r.stat(f"radix_4level.{k}") for k in keys) / total
        return table(root, apps, [config], metric)[config].mean()

    serve = pd.DataFrame({float(r) * 100: {
        "THP": served(f"{r}_THP", "page_size_discovery_1"),
        "Bifrost_coalesced": served(f"{r}_Bifrost0", "coalescing_page_size_discovery_0",
                                    "reordering_page_size_discovery_0"),
        "Bifrost_packed": served(f"{r}_Bifrost0", "reordering_page_size_discovery_0"),
    } for r in ratios}).T
    speed.index.name = serve.index.name = "free_ratio_percent"
    return {"fig21a_speedup": speed, "fig21b_served_ratio": serve}


def fig22_co_running(root, apps, mod):
    schemes = ["THP", "Bifrost5", "Bifrost6", "Bifrost0"]
    df = pd.DataFrame({n: mean_speedup(root, apps, [(s, f"Baseline_{n}", f"{s}_{n}") for s in schemes])
                       for n in mod.PROCESSES}).T
    df.index.name = "processes"
    return {"fig22_speedup": df}


def fig23_frag_hole(root, apps, mod):
    holes = [c for c in mod.CONFIGS if c.startswith("TYPE_Bifrost_Hole")]

    def ratio(key):
        def metric(r, a):
            total = r.stat("radix_4level.final_total_pte")
            return 100 * r.stat(f"radix_4level.{key}") / total if total else float("nan")
        return metric

    df = pd.DataFrame({
        "speedup": speedup(root, apps, "TYPE_Baseline", holes).loc["avg"],
        "coalescing_success": with_avg(table(root, apps, holes, ratio("final_coalesced_pte"))).loc["avg"],
        "packing_success": with_avg(table(root, apps, holes, ratio("final_packed_pte"))).loc["avg"],
    })
    df.index = [int(c[len("TYPE_Bifrost_Hole"):]) for c in holes]
    df.index.name = "holes"
    return {"fig23_speedup_success": df}


def fig24_virtualization(root, apps, mod):
    base = "TYPE_BASELINE"
    configs = [c for c in present(root, apps, list(mod.CONFIGS)) if c != base]
    out = {"speedup": speedup(root, apps, base, configs)}

    # L2 TLB miss latency (guest + host PTW), normalized to the baseline
    walk = table(root, apps, [base] + configs, lambda r, a: r.stat("mmu.total_walk_latency"))
    out["ptw_latency_norm"] = with_avg(walk.div(walk[base], axis=0) * 100)

    # Guest / host breakdown of the PTW latency, normalized to the baseline total (original metric)
    guest = table(root, apps, [base] + configs, lambda r, a: r.stat("mmu.total_guest_walk_latency"))
    host = table(root, apps, [base] + configs, lambda r, a: r.stat("mmu.total_host_walk_latency"))
    total = guest[base] + host[base]
    out["guest_walk_norm"] = with_avg(guest.div(total, axis=0) * 100)
    out["host_walk_norm"] = with_avg(host.div(total, axis=0) * 100)

    # Victima: nested TLB block (gPA->hPA) hit rate and host PTW reduction
    v = "TYPE_VICTIMA"
    if v in configs:
        hits = table(root, apps, [v], lambda r, a: r.stat("mmu.host_victima_hits"))[v]
        lookups = table(root, apps, [v], lambda r, a: r.stat("mmu.host_victima_lookups"))[v]
        walks = table(root, apps, [base, v], lambda r, a: r.stat("radix_4level_host.page_table_walks"))
        victima = pd.DataFrame({"nested_tlb_block_hit_rate": 100 * hits / lookups,
                                "host_ptw_reduction": 100 * (1 - walks[v] / walks[base])})
        out["victima_stats"] = with_avg(victima)
    return out


def fig19_status_sharing(root, apps, mod):
    lat = table(root, apps, list(mod.CONFIGS), lambda r, a: ptw_latency(r))
    out = {"ptw_latency": with_avg(lat)}
    # PTW latency increase of status sharing (Base) over the ideal design with enough bits (Idle)
    inc = pd.DataFrame(index=lat.index)
    for size, k in (("8KB", 2), ("16KB", 3)):
        base, ideal = lat[f"TYPE_Bifrost{k}_Base"], lat[f"TYPE_Bifrost{k}_Idle"]
        inc[f"{size}_cycles"] = base - ideal
        inc[f"{size}_percent"] = 100 * (base - ideal) / ideal
    out["ptw_latency_increase"] = with_avg(inc)
    return out


def sec7f_daemon_overhead(root, apps, mod):
    # Per daemon pass: scanned / rewritten / invalidated page table (8B entries) and the extra memory traffic (MB)
    mb = 8 / 2**20

    def metric(r, a):
        cached = max(r.stat("L2.average_pt_portion"), r.stat("nuca-cache.average_pt_portion")) * 8
        scanned = r.stat("radix_4level.average_scanned_entry")
        return pd.Series({
            "scanned_mb": scanned * mb,
            "updated_mb": r.stat("radix_4level.average_updated_entry") * mb,
            "invalidated_mb": r.stat("radix_4level.average_invalidated_entry") * mb,
            "memory_traffic_mb": max(scanned - cached, 0) * mb,
        })

    runs = {a: Run(root / a / "TYPE_Bifrost_10M") for a in apps}
    df = pd.DataFrame({a: metric(r, a) for a, r in runs.items() if r.ok}).T
    return {"daemon": with_avg(df)}


def sec7f_daemon_period(root, apps, mod):
    configs = present(root, apps, [c for c in mod.CONFIGS if c != "TYPE_Baseline"])
    return {"speedup": speedup(root, apps, "TYPE_Baseline", configs)}


ANALYSES = {
    "fig16_prior_works": fig16_prior_works,
    "fig17_fragmentation": fig17_fragmentation,
    "fig18_techniques": fig18_techniques,
    "fig19_status_sharing": fig19_status_sharing,
    "fig20_coalescing_size": fig20_coalescing_size,
    "fig21_free_page": fig21_free_page,
    "fig22_co_running": fig22_co_running,
    "fig23_frag_hole": fig23_frag_hole,
    "fig24_virtualization": fig24_virtualization,
    "sec7f_daemon_overhead": sec7f_daemon_overhead,
    "sec7f_daemon_period": sec7f_daemon_period,
}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("experiments", nargs="+", help="experiment IDs or 'all': " + ", ".join(ANALYSES))
    parser.add_argument("--tag", help="suffix of the result directory")
    args = parser.parse_args()

    for exp_id in (list(ANALYSES) if args.experiments == ["all"] else args.experiments):
        mod = importlib.import_module(exp_id)
        root = result_root(exp_id, args.tag)
        apps = getattr(mod, "APPS", common.APPS)
        print(f"== {exp_id} ({mod.PAPER}) <- {root}")
        if not any(root.glob("*/*/sim.out")):
            print("   no finished runs yet\n")
            continue
        for name, df in ANALYSES[exp_id](root, apps, mod).items():
            path = write_csv(df, root.name, name)
            print(f"-- {name} -> {path}")
            print(df.round(3).to_string(), "\n")


if __name__ == "__main__":
    main()
