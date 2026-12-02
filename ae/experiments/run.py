#!/usr/bin/env python3
"""Run AE experiments.

Examples:
    python3 run.py fig24_virtualization                      # 500M instructions, all workloads
    python3 run.py fig24_virtualization --icount 50M --tag 50M
    python3 run.py fig24_virtualization --apps bc rnd --configs TYPE_BASELINE TYPE_ALL
    python3 run.py all --jobs 104 --max-sims 104      # share the machine with other runners
    python3 run.py all --dry-run                             # only write the jobfiles

Results: ae/results/<EXP_ID>[_<tag>]/<app>/<config>/ (sim.out, sim.stats, ..., run.log)
"""
import argparse
import importlib
import os
import re
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import common  # noqa: E402

EXPERIMENTS = sorted(p.stem for p in Path(__file__).resolve().parent.glob("*.py")
                     if p.stem[:3] in ("fig", "sec"))


def build_jobs(module, icount, apps, configs, tag):
    jobs = []
    out_root = common.result_dir(module.EXP_ID, tag)
    icount_for = getattr(module, "icount_for", lambda config, n: n)
    traces_for = getattr(module, "traces_for", lambda app, config: [app])
    for app in apps:
        for name in configs:
            options = module.CONFIGS[name]
            options = options(app) if callable(options) else options
            out_dir = out_root / app / name
            cmd = common.sniper_command(options, icount_for(name, icount), out_dir, traces_for(app, name))
            jobs.append((out_dir, cmd))
    return out_root, jobs


SLOT_LOCK = threading.Lock()
OWN_RUNS = set()


def running_runs():
    """Output directories of every simulation running on this machine (by any runner)."""
    ps = subprocess.run(["ps", "-eo", "args"], capture_output=True, text=True).stdout
    return {m.group(1) for line in ps.splitlines() if line.startswith("python") and "run-sniper" in line
            for m in [re.search(r" -d (\S+)", line)] if m}


def acquire_slot(out_dir, force, max_sims):
    """Wait until fewer than max_sims simulations run on this machine; None if the run is done or running elsewhere."""
    with SLOT_LOCK:
        while True:
            if (out_dir / "sim.out").exists() and not force:
                return "skipped"
            running = running_runs()
            if str(out_dir) in running - OWN_RUNS:
                return "skipped (running elsewhere)"
            if not max_sims or len(running | OWN_RUNS) < max_sims:
                OWN_RUNS.add(str(out_dir))
                return None
            time.sleep(30)


def run_job(job, force, max_sims=None):
    out_dir, cmd = job
    skip = acquire_slot(out_dir, force, max_sims)
    if skip:
        return out_dir, skip
    out_dir.mkdir(parents=True, exist_ok=True)
    try:
        with open(out_dir / "run.log", "w") as log:
            ret = subprocess.run(cmd, shell=True, stdout=log, stderr=subprocess.STDOUT).returncode
    finally:
        OWN_RUNS.discard(str(out_dir))
    ok = ret == 0 and (out_dir / "sim.out").exists()
    return out_dir, "done" if ok else f"failed (exit {ret})"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("experiments", nargs="+", help="experiment IDs or 'all': " + ", ".join(EXPERIMENTS))
    parser.add_argument("--icount", help="instructions per run (e.g. 50M), default: experiment's ICOUNT")
    parser.add_argument("--apps", nargs="+", help="workloads to run (default: all)")
    parser.add_argument("--configs", nargs="+", help="configurations to run (default: all)")
    parser.add_argument("--tag", help="suffix of the result directory (e.g. 50M for a short run)")
    parser.add_argument("--jobs", type=int, default=os.cpu_count(), help="parallel simulations")
    parser.add_argument("--max-sims", type=int,
                        help="limit on simulations running on the whole machine (including other runners)")
    parser.add_argument("--force", action="store_true", help="rerun even if sim.out exists")
    parser.add_argument("--dry-run", action="store_true", help="only write the jobfiles")
    args = parser.parse_args()

    exp_ids = EXPERIMENTS if args.experiments == ["all"] else args.experiments
    all_jobs = []
    for exp_id in exp_ids:
        if exp_id not in EXPERIMENTS:
            parser.error(f"unknown experiment: {exp_id}")
        module = importlib.import_module(exp_id)
        icount = common.parse_icount(args.icount) if args.icount else getattr(module, "ICOUNT", common.ICOUNT)
        apps = args.apps or getattr(module, "APPS", common.APPS)
        configs = args.configs or list(module.CONFIGS)
        out_root, jobs = build_jobs(module, icount, apps, configs, args.tag)

        out_root.mkdir(parents=True, exist_ok=True)
        with open(out_root / "jobfile.sh", "w") as f:
            f.write("#!/bin/bash\n")
            f.write("".join(f"{cmd}\n" for _, cmd in jobs))
        print(f"[{exp_id}] {module.PAPER}: {len(jobs)} runs, {common.icount_label(icount)} instructions -> {out_root}")
        all_jobs += jobs

    if args.dry_run:
        return
    failed = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for out_dir, status in pool.map(lambda j: run_job(j, args.force, args.max_sims), all_jobs):
            print(f"  {status:8s} {out_dir.relative_to(common.RESULTS)}", flush=True)
            if status.startswith("failed"):
                failed.append(out_dir)
    print(f"finished: {len(all_jobs) - len(failed)}/{len(all_jobs)} succeeded")
    for out_dir in failed:
        print(f"  see {out_dir / 'run.log'}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
