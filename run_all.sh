#!/bin/bash
# Run the whole Bifrost artifact evaluation with one command:
#   0. Install packages (sudo; skipped with SKIP_DEPS=1)
#   1. Build Sniper
#   2. Check that the simulator works
#   3. Download traces (bc, bfs, cc, dlrm, gc, gen, pr, rnd, sssp, tc, xs)
#   4. Run all experiments (500M instructions by default)
#   5. Generate CSV files and figures
#
# Usage (from the repository root):
#   ./run_all.sh
#   JOBS=50 ./run_all.sh     # number of simulations run in parallel (default: number of CPUs)
#   INSTRUCTIONS=50M ./run_all.sh # instructions per simulation (default: 500M, as in the paper);
#                            # other values are kept in ae/results/<experiment>_<INSTRUCTIONS>/
#   SKIP_DEPS=1 ./run_all.sh # skip the package installation (already installed)
#
# Finished simulations are skipped, so the script can be rerun to resume.
set -euo pipefail

ROOT=$(cd "$(dirname "$0")" && pwd)
JOBS=${JOBS:-$(nproc)}
INSTRUCTIONS=${INSTRUCTIONS:-500M}
# 500M writes to the default result directories; other counts get their own directories (--tag)
if [ "$INSTRUCTIONS" = 500M ]; then RUN_ARGS=(); TAG_ARGS=(); else
    RUN_ARGS=(--icount "$INSTRUCTIONS" --tag "$INSTRUCTIONS"); TAG_ARGS=(--tag "$INSTRUCTIONS"); fi
APPS="bc bfs cc dlrm gc gen pr rnd sssp tc xs"

if [ "${SKIP_DEPS:-0}" != 1 ]; then
    echo "== [0/5] Install packages"
    sudo apt-get update
    sudo apt-get install -y build-essential g++ g++-10 make zlib1g-dev libbz2-dev libsqlite3-dev libboost-dev wget python3 python3-pip python3-dev
    # Ubuntu 23.04+ blocks pip on the system Python (PEP 668): use the distribution packages instead
    python3 -m pip install --user pandas numpy matplotlib \
        || sudo apt-get install -y python3-pandas python3-numpy python3-matplotlib
fi

echo "== [1/5] Build Sniper"
cd "$ROOT/simulator/sniper"
make -j"$(nproc)"

echo "== [2/5] Check that the simulator works"
sh run_example.sh
[ -f example_output/sim.stats ] || { echo "Simulator check failed"; exit 1; }

echo "== [3/5] Download traces"
missing=0
for app in $APPS; do
    [ -f "$ROOT/traces/$app.sift" ] || missing=1
done
if [ "$missing" = 1 ]; then
    sh download_traces.sh                 # extracts the traces to ./traces/
    mv traces/*.sift "$ROOT/traces/"
    rm -rf traces traces_victima
fi
for app in $APPS; do
    [ -f "$ROOT/traces/$app.sift" ] && [ -f "$ROOT/traces/$app.sift.vma" ] \
        || { echo "Missing trace: $ROOT/traces/$app.sift(.vma)"; exit 1; }
done

echo "== [4/5] Run all experiments ($INSTRUCTIONS instructions)"
cd "$ROOT/ae/experiments"
python3 run.py all ${RUN_ARGS[@]+"${RUN_ARGS[@]}"} --jobs "$JOBS" || echo "Some simulations failed (see the list above); continuing with the finished ones"

echo "== [5/5] Generate CSV files and figures"
cd "$ROOT/ae/analysis"
python3 make_csv.py all ${TAG_ARGS[@]+"${TAG_ARGS[@]}"}
python3 plot.py all ${TAG_ARGS[@]+"${TAG_ARGS[@]}"}

echo "Done. CSV files: ae/analysis/csv/, figures: ae/analysis/plots/"
