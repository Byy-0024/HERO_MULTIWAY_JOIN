# The comparison programs

`bench/` holds the harness of the paper's experiments: six programs that run a task with the
methods of the paper and the baselines on the same graph, check that the methods agree, and time
every method; the baselines themselves; and their tests. They are built by `build.sh` of the
repository into `build/bin` and need no graph of the paper.

| program | the task | the methods |
|---|---|---|
| `compare_ot` | the multi-way set intersection operator (Section VI-B) | Merge-Pipeline, SIB-Pipeline, SIB-MultiJoin, Roaring-Pipeline, QFilter-Pipeline, PRISM, and with `--lists` the intersections over sorted arrays: Leapfrog Triejoin, probing, the SIMD pipelines, the reduction tree |
| `compare_tc` | triangle counting | merge, sib, sib_fixed, qfilter, roaring, prism |
| `compare_mc` | maximal clique enumeration | the search of QFilter's code with every intersection operator: merge, sib, qfilter, roaring, prism, under a pivot rule |
| `compare_dm` | the dominance graph | sib_multijoin, sib_pipeline, merge, roaring_pipeline, qfilter_pipeline, PRISM |
| `compare_sm` | subgraph matching | the search of HERO written down once, with every operator: sib_multijoin, merge, sib_pipeline, the bitmap pipelines, PRISM, and the classes of the authors' baseline |
| `profile_tasks` | the four tasks | counts the calls of the intersection operator and the number of sets in them |

`src/hero_iface.*` is the interface through which the programs use the code of `src/`:
`Graph::get_common_neighbors` (Merge-Pipeline), `SIB_Forest::get_intersection_pipeline`
(SIB-Pipeline), `SIB_Forest::get_intersection` (SIB-MultiJoin). `src/prism_iface.*` is the
interface to PRISM (`src/prism_none.cpp` takes its place in a build without PRISM).
`src/bitmap_iface.*` and `gsi/` are the Roaring and the QFilter classes.

## Run

```
compare_tc   <graphdir> <ordering> <outdir> [--graph NAME] [--modes C,S] [--reps R] [--cores FIRST-LAST] [--timeout S] [--only METHODS]
compare_mc   ... [--pivot hero|qf1|qf2|qf3]
compare_dm   ... [--methods METHODS] [--reps R] [--reps-slow R] [--timeout S] [--modes S]
compare_sm   <graphdir> <ordering> <queryroot> <outdir> ... [--queries 3,4,5,6] [--limit N] [--methods METHODS]
compare_ot   ... [--num Q] [--seed S] [--reps R] [--dmin A] [--dmax B] [--dstep K] [--ds 2,4,6] [--query global,local]
                  [--no-cascade] [--modes C,S] [--lists] [--bitmaps] [--breakdown] [--threads T] [--cores FIRST-LAST]
profile_tasks <graphdir> <ordering> <queryroot> <out prefix> [--graph NAME] [--queries 3,4,5,6] [--sample K] [--tasks dm,sm,tc,mc]
```

The graph directory holds `origin/` (made by `preprocess` of `src/`) and the ordering directories;
the programs do not make `<outdir>`, and they append their rows to the CSV file in it.

Every method runs in a forked child of its own that starts with evicted caches and the TLB, so
that a crash or a timeout in one method cannot touch the others and a result of several hundred
GB is freed when the child exits. A pass of a method is stopped at `--timeout` seconds (row flag
`timed_out`). Every method's result is compared with that of the reference method of the task
(`mismatch` in `tc.csv` and `mc.csv`: the count differs from that of merge; `bad` in `sm.csv`:
the matches of a query differ from those of merge; `bad_vertices` in `dm.csv`: the vertices whose
list differs from that of SIB-MultiJoin). `experiments/` runs the programs with the options of the
paper.

`--cores FIRST-LAST` names the CPUs the process may use: its own thread is put on the first, and
the OpenMP workers of the multi-threaded methods (`reduction_tree_mt`, PRISM's mode `C`) get the
range.

## Timing protocol

A method is timed over `--reps` passes. The first starts right after the caches and the TLB are
evicted and the heap has been trimmed (`s_cold`, `us_cold`); the following ones run warm
(`s_min`, `s_med`, `s_mean`). Nothing is freed inside a timed loop, and every query gets a fresh
result vector, as in the programs of `src/`. The paper takes the best pass (`s_min`, `us_min`).

The tasks are single-threaded; `--modes S` selects PRISM's scalar mode, which is the one of the
paper.

## The tasks

- **compare_ot**: for every query length d it samples `--num` queries (`global`: d vertices drawn
  from the whole graph proportionally to degree, seed 0, a fresh generator per d, as the operator
  test of `src/main.cpp`; `local`: d distinct neighbours of one vertex, so that every answer is
  non-empty), checks that every method returns the answer of the merge pipeline on every query,
  and then times each method over the whole query set. Rows are appended to `ot.csv` as soon as a
  value of d is finished. PRISM: `prism_kway_tree` (the k-way intersection into a result tree,
  what PRISM's own benchmark measures), `prism_kway_list` (the k-way intersection with the
  elements extracted into a list, the output of SIB-MultiJoin, and the row of the paper),
  `prism_kway_pairlist`, `prism_cascade_list`.
- **compare_tc**: the triangle counting of `tc.cpp` of QFilter's repository with each operator.
  `sib` is the loop as the code of the conference version has it, `sib_fixed` the SIB-tree of the
  paper: the same loop with the empty first node of a list left out. PRISM has the modes `S` and
  `C`.
- **compare_mc**: the search of `mc.cpp` of QFilter's repository (`gsi_mc_pivot.*`), which every
  method runs with the pivot rule that `--pivot` names (`hero`: the vertex of P ∪ X with the
  largest degree in the graph; `qf1`, `qf2`, `qf3`: the rules of QFilter's code). A method is
  written `<operator>:<rule>`, e.g. `sib:qf2`; `merge_native_copy:hero` runs Merge-Pipeline on a
  copy of the adjacency lists, as the classes of QFilter take them; `qfilter_p2` and `roaring_p2`
  are the two classes of QFilter under pivot rule 2. The paper compares under one rule, 2.
- **compare_dm**: for every vertex u the neighbour sets of all neighbours of u are intersected,
  so one call has deg(u) sets. The child reports the size and a hash of every vertex's list, and
  every method is compared with SIB-MultiJoin through those. One baseline fails that comparison
  by construction: the lists of `qfilter_pipeline` differ from those of SIB-MultiJoin on most
  vertices (`bad_vertices`, as in the results of the paper), because the code of QFilter decodes
  an element with `__builtin_popcount` where it takes `__builtin_ctz`
  (`third_party/GraphSetIntersection/src/bitpack_dominance_graph.cpp`). The number of elements of
  every list, the number of edges and the time are right, and the paper compares the time; the
  code is kept as its authors wrote it. `prism_kway64` / `prism_kway16`:
  PRISM's k-way intersection in blocks of at most 64 / 16 sets (its per-node state has fixed
  arrays); `_idx` reads the neighbour lists through PRISM's `Iterator` (the row of the paper is
  `prism_kway64_idx`), `_val` through `getValues()`, without a suffix from a plain copy.
  `prism_cascade` chains pairwise intersections.
- **compare_sm**: the matches of a query graph are counted up to `--limit` (the default is the
  limit the paper ran with, 10,000,000). The query graphs are the files `q<i>_csr_vlist.bin` and
  `q<i>_csr_elist.bin` of `<queryroot>` (int32; `data/sg_queries` has those of the paper). The
  search is in `src/sm_engine.cpp`: the query vertices are matched in a depth-first order that
  starts at a vertex of minimum degree, the candidates of a query vertex are the common
  neighbours of the vertices its matched neighbours are mapped to, and every candidate list comes
  from the operator. The methods differ in nothing but the operator. `roaring_pipeline` and
  `qfilter_pipeline` are the classes of the authors' baseline with their own searches; the
  `_scratch` variants keep their buffers between the calls. Every method is run once with the
  limit of the paper and so are the three functions of `src/`; the counts have to agree.

## The intersections over sorted arrays (`compare_ot --lists`)

The methods that need no index, on the same queries and checked against the same reference:

- `simd_avx2_pipeline`, `simd_avx512_pipeline`, `simd_scalar_pipeline`: the pairwise pipeline
  with the merge and galloping kernels of RapidMatch (`third_party/smis`), which pick merging or
  galloping from the ratio of the two lengths. The kernels read up to 12 integers past the end of
  their input, so `compare_ot` hands them a copy of the adjacency data with 64 integers of
  slack behind it. Their AVX-512 path does not build as it is in the repository (a helper that
  is not defined there and two intrinsic names that GCC does not know): `src/smis_avx512.cpp`
  supplies the helper and maps the two names; `src/smis_noavx512.cpp` is linked instead on a
  machine without AVX-512.
- `leapfrog`: Leapfrog Triejoin, one position per list and the list with the largest current
  value as the pivot that the others gallop to.
- `probe`: every element of the smallest list is looked up in the other d - 1 lists by binary
  search.
- `reduction_tree`, `reduction_tree_mt`: a balanced reduction tree; per round the lists are
  sorted by length and paired as (1, d), (2, d - 1), ..., and each pair is intersected with the
  AVX-512 kernel; `_mt` runs the pairs of a round in `--threads` threads.

With `--bitmaps` the two bitmap pipelines of the paper run as well (`roaring_pipeline`,
`qfilter_pipeline`, `qfilter_bsr_pipeline`), built from the sorted adjacency lists.

## The steps of SIB-Pipeline (`compare_ot --breakdown`)

HERO's `get_intersection_pipeline` keeps the first pairwise intersection as a run of leaf nodes
and, for every further set, merges that run with the leaf level of the set by two pointers,
without looking at the levels above. With `--breakdown` `compare_ot` runs this walk and the one
the paper describes next to each other, written down in `src/hero_iface.cpp` on the public
accessors of the forest:

- `sib_pipeline_flat`: the pipeline as implemented; `sib_pipeline_keep`: the pipeline as the
  paper describes it, the intermediate result indexed again after every step and intersected
  tree against tree; `sib_pipeline_keep_sorted`: the same with the sets taken smallest first;
  `sib_multijoin_scratch`: the walk of SIB-MultiJoin with its pointer stack and its output kept
  between the calls.
- `sib_pipeline_flat_phases` and `sib_pipeline_keep_phases`: the two forms with every step
  timed; `ot.csv` gets one row per step (`...:first_pair`, `...:merges`, `...:rebuild`,
  `...:tree`, `...:decode`) with the time of that step.
- `visits.csv`: per query mode and d, the nodes of the forest that the three forms read and the
  nodes of the intermediates they build.

## The columns

| file | columns |
|---|---|
| `tc.csv`, `mc.csv` | `graph, ordering, method, mode, count, passes, s_cold, s_min, s_med, s_mean, timed_out, failed, mismatch, load1` |
| `dm.csv` | `graph, ordering, method, mode, chunk, rep, seconds, edges, nonempty_vertices, max_d, over_chunk, bad_vertices, status, load1, min_faults` |
| `sm.csv` | `graph, ordering, query, method, mode, rep, limit, seconds, matches, bad, status, load1`, then the timed second search: `seconds_timed`, the calls of the operator by the number of their sets (`calls_2` ... `calls_5`, `s_2` ... `s_5`), the candidates |
| `ot.csv` | `graph, ordering, query_mode, d, num_queries, method, mode, us_cold, us_min, us_med, us_mean, avg_set_size, avg_result, empty_frac, mismatch, load1`, then the histogram of the answer sizes (`res_0`, `res_le10`, `res_le100`, `res_le1k`, `res_gt1k`) and `sum_first_pair` |

`mode` is PRISM's SIMD mode (`S` scalar, `C` AVX-512) and empty for the other methods; `load1`
is the one-minute load average when the pass started. Next to the CSV, `<outdir>/<graph>__<ordering>.<task>.summary`
holds the build times and the sizes of the indexes (`hero_nodes`, `hero_node_bytes`,
`prism_bytes`, `roaring_bytes`, `qfilter_bytes_bsr`, ...), which is where Table IV comes from.

## Tests

`test/run_tests.sh` builds and runs what needs neither PRISM nor a graph of the paper:

- `test/list_baselines_test.cpp`: the intersections over sorted arrays against chained
  `std::set_intersection`.
- `test/sm_engine_test.cpp`: the search of the subgraph matching against brute force on random
  query graphs and random graphs, with and without the limit.
- `test/compare_ot_stubs.cpp` and `test/compare_sm_stubs.cpp`: `compare_ot` and `compare_sm` end
  to end on a small graph with stand-ins for the interfaces of HERO and PRISM (every "indexed"
  method is the chained `std::set_intersection`); with `--lists --bitmaps --breakdown` for
  `compare_ot`. All methods have to agree on every query; a query whose last vertex has one
  neighbour, where the functions of `src/` read past the end of their join sequences, has to make
  the check report the disagreement, and a query that is not connected has to be skipped.

`test/count_alloc.cpp`, `large_d.cpp`, `dm_sequence.cpp` and `degree_profile.cpp` are the
measurements on the fixed cost of a call that the text of the paper refers to (the allocations of
a call of `get_intersection`, a call with many sets, the dominance graph with the time by the size
of d); their build scripts are next to them.

## Memory

The classes of QFilter's implementation each reserve about 28 GB of address space
(`PACK_NODE_POOL_SIZE`), and every method runs in a forked child. On a machine with little memory,
or with `vm.overcommit_memory=2`, the fork fails although almost nothing is used: let the kernel
overcommit (`sysctl -w vm.overcommit_memory=1`) or run on a machine with more memory. The
dominance graph on graph500-25 needs about 400 GB of free memory.
