# Bifrost-HPCA27

[![DOI](https://zenodo.org/badge/DOI/10.5281/zenodo.24816648.svg)](https://doi.org/10.5281/zenodo.24816648)

This repository contains the [Virtuoso](https://github.com/CMU-SAFARI/Virtuoso)-based simulation infrastructure for **Bifrost** proposed in the paper:

> **Bifrost: Improving Translation Reach across Cache Hierarchy with In-Place Table Entry Coalescing**  
> *Proceedings of the* [IEEE International Symposium on High-Performance Computer Architecture (HPCA 2027)](https://hpca-conf.org/2027/).

*To touch our implementation*: Majority of our source codes is implemented in `simulator/sniper/common`.
- **Page table**: `system/memory_management/page_tables/`
- **MMU**: `core/memory_subsystem/parametric_dram_directory_msi/`
- **Memory allocator**: `system/memory_management/physical_memory_allocators/`

*To run everything at once*: `./run_all.sh` installs the packages, builds the simulator, downloads the traces, runs all experiments (500M instructions by default), and generates the figures. Use `INSTRUCTIONS` to set the instructions per simulation (e.g., `50M`); the results of other counts are kept in separate directories (`ae/results/<experiment>_<INSTRUCTIONS>/`).
```bash
$ git clone https://github.com/relacslab/bifrost-hpca27.git Bifrost-HPCA27
$ cd Bifrost-HPCA27
$ ./run_all.sh                     # 500M instructions (as in the paper)
$ INSTRUCTIONS=50M ./run_all.sh    # 50M instructions
```

## Prerequisite packages

Tested on Ubuntu 20.04.6 LTS (x86-64) with Python 3.8.10.

1. Install packages (g++, zlib and SQLite development files, Python 3 and its development headers, pandas, numpy, matplotlib)
```bash
$ cd Bifrost-HPCA27/simulator/sniper
$ sh install_dependencies.sh
```

2. (Optional) Use a separate Python environment for the analysis scripts (e.g., with [Miniconda](https://docs.conda.io/en/latest/miniconda.html)).
```bash
$ conda create -n bifrost python=3.10
$ conda activate bifrost
$ pip install pandas numpy matplotlib
```

**Hardware requirements**: 1 core and 2-4GB of memory per simulation, 7.1GB of storage for the traces (tested on 104 cores and 471GB of memory).

## Build simulator

1. Download codes
```bash
$ git clone https://github.com/relacslab/bifrost-hpca27.git Bifrost-HPCA27
$ cd Bifrost-HPCA27
```

2. Build Sniper
```bash
$ cd simulator/sniper
$ make distclean  # clean up to build from scratch
$ make -j
```

3. Check that the simulator works
```bash
$ sh run_example.sh
```

## Prepare benchmarks

1. Download traces (bc, bfs, cc, dlrm, gc, gen, pr, rnd, sssp, tc, xs)
```bash
$ cd Bifrost-HPCA27/simulator/sniper
$ sh download_traces.sh
$ mv traces/*.sift ../../traces/
```

2. VMA files

    The VMA files (`<workload>.sift.vma`) are already included in `Bifrost-HPCA27/traces/`.

## Running the Simulation

Each figure (or section) of the paper is an experiment in `ae/experiments/`. To run an experiment with the default settings (500M instructions, all workloads, all configurations), use the following command:
```bash
$ cd Bifrost-HPCA27/ae/experiments
$ python3 run.py <experiment>
```

For non-default settings, use the following command line options:

| Argument       | Description                                                                       | Options                                                                                         | Default            |
| -------------- | --------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------- | ------------------ |
| `experiment`   | Target experiment(s) (one or more)                                                | `all`, `fig16_prior_works`, `fig17_fragmentation`, `fig18_techniques`, `fig19_status_sharing`, `fig20_coalescing_size`, `fig21_free_page`, `fig22_co_running`, `fig23_frag_hole`, `fig24_virtualization`, `sec7f_daemon_overhead`, `sec7f_daemon_period` | Required |
| `--icount`     | Instructions per simulation                                                       | integer with `K`/`M` suffix (e.g., `50M`)                                                       | 500M               |
| `--apps`       | Target workloads                                                                  | bc, bfs, cc, dlrm, gc, gen, pr, rnd, sssp, tc, xs                                               | all                |
| `--configs`    | Target configurations of the experiment                                           | keys of `CONFIGS` in `ae/experiments/<experiment>.py`                                            | all                |
| `--tag`        | Suffix of the result directory (keeps short runs separate from full runs)         | string                                                                                          | none               |
| `--jobs`       | Number of simulations run in parallel                                             | integer                                                                                         | number of CPUs     |
| `--max-sims`   | Limit on the simulations running on the whole machine (including other runners)  | integer                                                                                         | no limit           |
| `--force`      | Rerun simulations that already finished                                           | flag                                                                                            | disabled           |
| `--dry-run`    | Only write the jobfiles without running them                                      | flag                                                                                            | disabled           |

Example runs:
```bash
# Quick test: one experiment, one workload, 50M instructions
$ python3 run.py fig16_prior_works --icount 50M --apps xs --tag test

# Functional: all experiments with 50M instructions
$ python3 run.py all --icount 50M --tag 50M

# Reproduced: all experiments with 500M instructions (as in the paper)
$ python3 run.py all

# Selected workloads and configurations
$ python3 run.py fig16_prior_works --apps bc rnd --configs Baseline Bifrost
```

**Note**: Bifrost updates the page table every 10M instructions, so short runs may underestimate its performance. Use at least 50M instructions (500M to compare with the paper).

A finished simulation (with `sim.out`) is skipped when the command is run again, so an interrupted run can be resumed with the same command (use `--force` to rerun).

Simulation outputs will be generated under `ae/results/<experiment>[_<tag>]/<workload>/<configuration>`.

## Generating Results

After the simulations finish, collect the statistics into CSV files and draw the figures:
```bash
$ cd Bifrost-HPCA27/ae/analysis
$ python3 make_csv.py <experiment>   # CSV files: ae/analysis/csv/<experiment>[_<tag>]/
$ python3 plot.py <experiment>       # figures:   ae/analysis/plots/fig16-fig24[_<tag>].pdf/.png
```

Both scripts support the following command line options:

| Argument     | Description                                                                         | Options                                                                                         | Default  |
| ------------ | ----------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------- | -------- |
| `experiment` | Target experiment(s) (one or more)                                                  | `all`, `fig16_prior_works`, `fig17_fragmentation`, `fig18_techniques`, `fig19_status_sharing`, `fig20_coalescing_size`, `fig21_free_page`, `fig22_co_running`, `fig23_frag_hole`, `fig24_virtualization`, `sec7f_daemon_overhead`, `sec7f_daemon_period` | Required |
| `--tag`      | Suffix of the result directory; must be the same as `--tag` of `run.py` (e.g., `50M`) | string                                                                                          | None     |

Example runs:
```bash
# Quick test: one experiment, one workload, 50M instructions
$ python3 make_csv.py fig16_prior_works --tag test
$ python3 plot.py fig16_prior_works --tag test

# Functional: all experiments with 50M instructions
$ python3 make_csv.py all --tag 50M
$ python3 plot.py all --tag 50M

# Reproduced: all experiments with 500M instructions (as in the paper)
$ python3 make_csv.py all
$ python3 plot.py all

# Selected experiments
$ python3 make_csv.py fig16_prior_works fig17_fragmentation
$ python3 plot.py fig16_prior_works fig17_fragmentation
```

`plot.py` draws Fig. 16-24 in the style of the paper. The results reported only in the text (Sec. VII-F) are saved as `ae/analysis/plots/sec*.txt`.

## Contributors
+ Seonmu Oh [Lead] (smoh@dgist.ac.kr)
+ Hoon Sung Chwa (chwahs@dgist.ac.kr)
+ Hyokeun Lee (hyokeun.lee.phd@gmail.com)

## Citation
The paper:
```
TBD
```
The artifact is archived on Zenodo ([10.5281/zenodo.24816648](https://doi.org/10.5281/zenodo.24816648)):
```
@software{bifrost-hpca27-artifact,
  author    = {Oh, Seonmu and Chwa, Hoon Sung and Lee, Hyokeun},
  title     = {[Artifact Evaluation] Bifrost: Improving Translation Reach across Cache Hierarchy with In-Place Table Entry Coalescing},
  year      = {2026},
  publisher = {Zenodo},
  version   = {v1.0},
  doi       = {10.5281/zenodo.24816648},
  url       = {https://doi.org/10.5281/zenodo.24816648}
}
```
