# HERO_MULTIWAY_JOIN

Source code of **HERO: A Unified Hierarchical Framework for Pairwise and Multi-Way Set
Intersection on Graphs** (IEEE TKDE, major revision). The repository contains the SIB-tree and
its two intersection methods, the multi-way method SIB-MultiJoin, the baselines they are compared
with, the scripts that run the experiments of the paper, the results the paper reports, and the
scripts that turn the results into the numbers of every figure and table.

```
src/          HERO: the index and the intersection methods, with the programs of the authors
              (preprocess, reorder, main: triangle counting, maximal clique enumeration, the
              dominance graph, subgraph matching, the operator test)
bench/        the comparison harness: compare_tc, compare_mc, compare_dm, compare_sm, compare_ot and
              profile_tasks, with the baselines (Merge, Roaring, QFilter, PRISM, the SIMD kernels of
              RapidMatch, Leapfrog Triejoin, probing, the reduction tree) and their unit tests
ordering/     the drivers of the reordering experiments: hbgp_order (HBGP), ordtime (BFSR, DFS,
              Hybrid, SlashBurn, MLOGGAPA), index_size (the size of the index under an ordering)
scripts/      the run scripts of the authors, with the paths in environment variables
experiments/  one script per experiment of the paper, with the options the paper used
results/      the runs behind the figures and tables of the paper, as the programs wrote them,
              and the cells the figures were drawn from
analysis/     paper_numbers.py: the numbers of every figure and table from the CSV files;
              check_paper.py: those numbers against the cells of the paper; plot_figures.py
data/         where the 15 graphs come from, and the query graphs of the subgraph matching
third_party/  fmt, SIMDe, the SIMD kernels of RapidMatch, a subset of GraphSetIntersection (the
              code of QFilter); PRISM is fetched from its repository (third_party/PRISM.md)
```

## Contents

1. [Requirements](#requirements)
2. [Build](#build)
3. [Graphs](#graphs)
4. [Run the programs](#run-the-programs)
5. [Reproduce the paper](#reproduce-the-paper)
6. [The numbers of the figures and tables](#the-numbers-of-the-figures-and-tables)
7. [What the code is](#what-the-code-is)

## Requirements

- Linux, CMake 3.16 or newer, Make, OpenMP (the builds of the paper: GCC 14.3, CMake 3.28).
- A C++ compiler with C++23. The repository was built with GCC 12, 13 and 14; the PRISM methods
  need GCC 13 or newer (or Clang 17 or newer), as the README of PRISM says. With GCC 12 everything
  but the PRISM methods builds: `HERO_WITH_PRISM=OFF bash build.sh`.
- Python 3 (the analysis); matplotlib for the draft figures.
- Memory: the classes of QFilter's implementation each reserve about 28 GB of address space
  (`PACK_NODE_POOL_SIZE`), and every method runs in a process of its own that is forked. On a
  machine with little memory, or with `vm.overcommit_memory=2`, such a fork fails although almost
  nothing is used; let the kernel overcommit (`sysctl -w vm.overcommit_memory=1`) or give the
  machine more memory. The largest graph of the paper, graph500-25, needs about 400 GB of free
  memory for the dominance graph; the paper's runs were made on a machine with 1 TB.

## Build

```bash
bash build.sh                             # everything, into build/bin
HERO_WITH_PRISM=OFF bash build.sh         # without the PRISM methods
TOOLCHAIN_ENV=/path/of/a/conda/env bash build.sh
                                          # with the GCC that a conda environment ships (gxx_linux-64)
                                          # when it is newer than the compiler of the system; the
                                          # experiments of the paper were compiled that way: GCC 14.3
PRISM_DIR=/path/of/a/PRISM/checkout bash build.sh
                                          # where third_party/PRISM is not the checkout
```

`build.sh` configures with CMake and builds into `build/`; the programs end up in `build/bin`.
The code is compiled with `-O3 -march=native`, HERO as C++17 and the comparison programs as C++23.
Every PRISM method is served by `third_party/PRISM`, which has to be a checkout of the public
PRISM repository first; [third_party/PRISM.md](third_party/PRISM.md) says which one. A build
without PRISM stops with a message when one of its methods is asked for, and runs every other
method.

The tests of the harness need neither PRISM nor a graph of the paper:

```bash
bash bench/test/run_tests.sh              # a few minutes: the tests compile what they need
```

## Graphs

The paper uses 15 graphs: nine of SNAP and six of the LDBC Graphalytics data sets (Table I of the
paper). [data/README.md](data/README.md) lists them with their sources and the file names, and
`data/download.sh` fetches the ones that are served directly. They are laid out as

```
$HERO_DATA/HERO/<graph>/        the nine graphs of SNAP: the edge list, then origin/ and the orderings
$HERO_DATA/ldbc/<graph>/        the six graphs of LDBC
$HERO_DATA/sg_queries/          the query graphs of the subgraph matching (data/sg_queries)
```

`HERO_DATA` is an environment variable; `experiments/env.sh` reads it, and so does `scripts/env.sh`.
A graph is made ready by

```bash
bash experiments/prepare.sh HERO sc-TSOPF                      # the edge list is found by its name
bash experiments/prepare.sh HERO sc-TSOPF path/to/sc-TSOPF.txt # or given
```

which runs `preprocess` of `src/` (the edge list becomes `origin/csr_vlist.bin` and
`origin/csr_elist.bin`: undirected, without self-loops and duplicates, neighbours sorted, the ids
of the file kept) and `reorder` of `src/` with alpha = 0.5 (the Greedy ordering of the paper, in
`Greedy2/origin2new.txt`). The other orderings of the paper are made by `experiments/run_orderings.sh`.

## Run the programs

The programs of `src/` are those of the authors:

```
preprocess <graphdir>/ <edge list> <vertex_rehash 0|1>
reorder    <graphdir> <output origin2new file> [alpha = 0.5]       the Greedy ordering
main       tc|mc|dominance|sm|ot <graphdir> <ordering> [sm: <querydir>] [ot: d num seed [method] [reps]]
```

and `scripts/*.sh` run them with the options of the paper (`scripts/env.sh` holds `HERO_BIN`,
`HERO_DATA` and `HERO_OUT`). The comparison programs of `bench/` time every method on a task with
the same queries and check that the methods agree; [bench/README.md](bench/README.md) describes
them, their options, their methods and the columns of their CSV files.

```
compare_tc   <graphdir> <ordering> <outdir> [--graph NAME] [--modes C,S] [--reps R] [--cores FIRST-LAST] [--timeout S] [--only METHODS]
compare_mc   ... [--pivot hero|qf1|qf2|qf3]
compare_dm   ... [--methods METHODS] [--reps R] [--reps-slow R] [--modes S] [--timeout S]
compare_sm   <graphdir> <ordering> <queryroot> <outdir> ... [--queries 3,4,5,6] [--limit N]
compare_ot   ... [--num Q] [--seed S] [--reps R] [--dmin A] [--dmax B] [--dstep K] [--query global,local]
                  [--lists] [--bitmaps] [--breakdown] [--threads T] [--cores FIRST-LAST]
profile_tasks <graphdir> <ordering> <queryroot> <out prefix> [--graph NAME] [--queries 3,4,5,6] [--sample K] [--tasks dm,sm,tc,mc]
```

Every run writes a CSV file into `<outdir>` (`tc.csv`, `mc.csv`, `dm.csv`, `sm.csv`, `ot.csv`) and a
summary of the index build times and sizes; rows are appended, so a directory has to be removed
before a run is made again.

## Reproduce the paper

`experiments/` has one script per experiment of the paper, with the options the paper used; the
header of every script says what it measures, which rows of the CSV the paper shows, and how long
it takes. `experiments/run_all.sh` runs them all, in the order of the paper; every experiment can
also be run alone, on the graphs given:

```bash
bash experiments/run_all.sh ot                 # one experiment on the 15 graphs
bash experiments/run_tc.sh HERO sc-TSOPF       # one experiment on one graph
bash experiments/run_mc.sh ldbc datagen-8_0-fb 2
```

The variables of `experiments/env.sh` place the runs: `HERO_CPUS` (the CPU of a single-threaded
run), `HERO_OT_CPUS` (the 16 CPUs of `compare_ot`), `HERO_NUMA` (a NUMA node to bind to),
`HERO_OUT` (the results; `out/` of this repository by default).

| the paper | the script | what it runs |
|---|---|---|
| Table I | `data/README.md` | the 15 graphs |
| Fig. 7, Table II, Fig. S1, Tables S2, S3, S4 | `run_ot.sh` | `compare_ot` on the native ordering: global and local queries, d = 2 ... 20, 10,000 queries per length, five passes |
| Section S2-A | `run_breakdown.sh` | `compare_ot --breakdown`: where SIB-Pipeline spends its time |
| Fig. 8 (a) | `run_tc.sh` | `compare_tc`, one process per method, three passes (two or one on the large graphs) |
| Fig. 8 (b) | `run_mc.sh` | `compare_mc` under pivot rule 2, one process per method, on ten graphs |
| Fig. 9 (a) | `run_dm.sh` | `compare_dm`, two repetitions (one for the slow methods) |
| Fig. 9 (b) | `run_sm.sh` | `compare_sm` on the query graphs q3 to q6, two repetitions |
| Table III, Table S1 | `run_orderings.sh` | the seven orderings and their times, each with a limit of two hours |
| Fig. 11 | `run_size.sh` | `index_size` under every ordering |
| Fig. 10 | `run_ord.sh` | triangle counting with the SIB-tree and the dominance graph with SIB-MultiJoin under every ordering |
| Section S2-D | `run_alpha.sh`, `run_alpha_time.sh` | the Greedy ordering with alpha in {0.1, 0.25, 0.5, 1, 2}: the size of the index, and TC and DM under it |
| Table IV | `run_ot.sh` | the memory of the indexes, from the summaries of `compare_ot` |
| the profile of the tasks | `run_profile.sh` | `profile_tasks`: the length d of the intersections that the four tasks issue |

The whole takes weeks of machine time on a machine like the one of the paper; the three largest
graphs dominate. The runs of the paper were made one at a time on an otherwise idle machine, with
every single-threaded run bound to one CPU and to one NUMA node.

## The numbers of the figures and tables

`results/` holds the runs behind the paper, in the layout that `experiments/` writes
([results/README.md](results/README.md)), and `results/paper/cells` the cells that the figures were
drawn from. `analysis/paper_numbers.py` computes the numbers of every figure and table from CSV
files of that layout, from `results/` or from a run of your own:

```bash
python3 analysis/paper_numbers.py results            # the tables, printed and in analysis/out/
python3 analysis/check_paper.py                      # the computed cells against those of the paper
python3 analysis/plot_figures.py                     # drafts of the figures, in analysis/out/figures/
python3 analysis/paper_numbers.py out                # the same for a run of your own
```

On `results/` the check reports that all 3,895 cells are those of the paper.

## What the code is

- `src/` is the code of the authors as the paper describes it: `SIBTree.cpp` builds the SIB forest
  and intersects two SIB-trees (SIB) or d of them at once (SIB-MultiJoin);
  `reorder.cpp` has the Greedy ordering and HBGP; `preprocess.cpp` converts an edge list;
  `main.cpp` has the four tasks and the operator test. Two things differ from the repository of the
  conference version: the heap of HBGP in `util.cpp` grows with the data (it overran on
  sc-TSOPF and graph500-25), and the SIB-tree of the triangle counting no longer stores an empty
  first node for a list whose leading neighbours of degree 1 were skipped, which the count of the
  conference version took for a neighbour.
- `bench/` was written for the revision. It loads the index through a small interface
  (`src/hero_iface.*`), runs every method in a process of its own, and writes one CSV row per
  method and pass. The baselines are the code of their authors: Roaring (CRoaring), QFilter
  (GraphSetIntersection, with its modifications recorded in
  `third_party/GraphSetIntersection/MODIFICATIONS.patch`), PRISM, and the SIMD kernels of
  RapidMatch (`third_party/smis`). Roaring is built as its repository has it, without the
  `runOptimize` that its README mentions; the maximal clique enumeration of every method uses the
  search of QFilter's implementation under one pivot rule, the vertex of P ∪ X with the largest
  degree in the graph, so that the methods differ only in their intersection operator.
- Everything is single-threaded. The 16-thread reduction tree of Section VI-B is the only
  multi-threaded measurement.

## Licence

MIT, except for the code of the baselines under `third_party/` and in `bench/`, which keeps the
licences of their repositories; [third_party/README.md](third_party/README.md) lists them. PRISM
is not redistributed: fetch it from its repository.

## Citation

If you use the code, please cite the paper.

```bibtex
@article{yang2026hero,
  author  = {Yang, Boyu and Zheng, Weiguo and Lian, Xiang and Cai, Yuzheng and Wang, X. Sean},
  title   = {{HERO}: A Unified Hierarchical Framework for Pairwise and Multi-Way Set Intersection on Graphs},
  journal = {IEEE Transactions on Knowledge and Data Engineering},
  year    = {2026}
}
```
