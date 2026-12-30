# Third-party code

Everything under this directory and the baselines under `bench/` come from other repositories and
keep their licences. The code of HERO itself (`src/`, `ordering/`, `experiments/`, `analysis/`)
is under the licence of this repository (`LICENSE`).

| directory | what | from | licence |
|---|---|---|---|
| `GraphSetIntersection/` | the code of QFilter: the intersection kernels, CRoaring as it uses it, the set-operation kernels, and the reordering code (`porder.cpp`) with which the orderings of the paper were made | https://github.com/pkumod/GraphSetIntersection (commit 05262ba) | MIT (`GraphSetIntersection/LICENSE`) |
| `smis/` | the SIMD merge and galloping kernels of RapidMatch (`computesetintersection.cpp`) | https://github.com/RapidsAtHKUST/SubgraphMatching (commit bcaa935) | MIT (`smis/LICENSE`) |
| `fmt/` | the formatting library, the headers: PRISM needs it | https://github.com/fmtlib/fmt 12.0.0 | MIT (`fmt/LICENSE`) |
| `simde/` | SIMD-everywhere, the headers: PRISM needs it | https://github.com/simd-everywhere/simde | BSD (`simde/COPYING`) |
| `PRISM/` | PRISM itself: not in this repository, see [PRISM.md](PRISM.md) | https://gitlab.db.in.tum.de/AdrianRiedl/intersection-vldb27 | none given yet |

## GraphSetIntersection

Only `src/` is here, without the experiments and the built files. It is the state of the
repository that the authors' baseline was built from: the upstream commit 05262ba with the changes
of the authors of this paper on top. `GraphSetIntersection/MODIFICATIONS.patch` is the difference
between the two: the classes of the tasks (triangle counting, maximal cliques, the dominance
graph, subgraph matching) got the Roaring and the bit-packed variants that the paper compares
with. The comparison programs of `bench/` use these classes (`bench/src/bitmap_iface.*` and
`bench/gsi/`, the classes of QFilter under a pivot rule) and the kernels
(`intersection_algos.cpp`, `set_operation.cpp`), and `ordering/ordtime` uses the reordering code.

## smis

The kernels of `computesetintersection.cpp` of RapidMatch with their headers, as PRISM needs
them (`third_party/smis` in the build of PRISM). `bench/src/smis_iface.cpp` selects the AVX2,
the AVX-512 and the scalar variant at run time.

## PRISM

See [PRISM.md](PRISM.md). The repository of PRISM is public, but its licence file is empty, so it
is not redistributed here.
