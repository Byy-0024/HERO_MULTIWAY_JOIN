# The graphs

The paper uses 15 graphs (Table I of the paper): nine that SNAP serves and six from the LDBC
Graphalytics benchmark. Every graph is an undirected edge list; `|V|` and `|E|` are what
`preprocess` makes of it (self-loops and duplicates dropped, every edge counted once).

| name in the paper | label | directory | source file | \|V\| | \|E\| |
|---|---|---|---|---|---|
| sc-TSOPF | ST | `HERO/sc-TSOPF` | `sc-TSOPF.txt` | 31,820 | 32,230,648 |
| ego-twitter | TW | `HERO/ego-twitter` | `twitter_combined.txt` | 81,306 | 1,768,149 |
| ego-gplus | GP | `HERO/ego-gplus` | `gplus_combined.txt` | 107,614 | 13,673,453 |
| web-BerkStan | WB | `HERO/web-BerkStan` | `web-BerkStan.txt` | 685,230 | 7,600,595 |
| web-Google | WG | `HERO/web-Google` | `web-Google.txt` | 875,713 | 5,105,039 |
| com-youtube | CY | `HERO/com-youtube` | `com-youtube.ungraph.txt` | 1,134,890 | 2,987,624 |
| soc-pokec | SP | `HERO/soc-pokec` | `soc-pokec-relationships.txt` | 1,632,803 | 30,622,564 |
| as-skitter | AS | `HERO/as-skitter` | `as-skitter.txt` | 1,696,415 | 11,095,298 |
| com-LiveJournal | LJ | `HERO/com-LiveJournal` | `com-lj.ungraph.txt` | 3,997,962 | 34,681,189 |
| datagen-small | DS | `ldbc/datagen-7_5-fb` | `datagen-7_5-fb.e` | 633,432 | 68,371,494 |
| datagen-medium | DM | `ldbc/datagen-8_0-fb` | `datagen-8_0-fb.e` | 1,706,561 | 215,014,752 |
| datagen-large | DL | `ldbc/datagen-8_5-fb` | `datagen-8_5-fb.e` | 4,599,740 | 664,053,804 |
| graph500-small | GS | `ldbc/graph500-22` | `graph500-22.e` | 2,396,657 | 128,311,470 |
| graph500-medium | GM | `ldbc/graph500-23` | `graph500-23.e` | 4,610,222 | 258,667,354 |
| graph500-large | GL | `ldbc/graph500-25` | `graph500-25.e` | 17,062,473 | 1,047,205,662 |

## Layout

```
$HERO_DATA/HERO/<graph>/<edge list>        the graph as it comes from its source
$HERO_DATA/HERO/<graph>/origin/            made by preprocess: csr_vlist.bin, csr_elist.bin
$HERO_DATA/HERO/<graph>/<ordering>/        made by reorder, hbgp_order or ordtime: origin2new.txt
$HERO_DATA/ldbc/<graph>/...                the same for the six graphs of LDBC
$HERO_DATA/sg_queries/                     the query graphs of the subgraph matching: q3 ... q6
```

`HERO_DATA` is an environment variable (see `scripts/env.sh`). `bash experiments/prepare.sh
<class> <graph>` makes `origin/` and the Greedy ordering (`Greedy2/`) of a graph and looks for the
edge list under the name above; `bash experiments/run_orderings.sh <class> <graph>` makes the
other orderings. The LDBC files (`.e`, `.v`, `.properties`) stay in the directory of the graph:
the `.e` file is the edge list (`preprocess` ignores a third column and lines that start with
`#` or `%`), and `ordtime` writes nothing into the `.v` and `.properties` files.

## Sources

- **SNAP** (https://snap.stanford.edu/data): the eight social and web graphs are served as
  `.txt.gz`; `download.sh` fetches them into `$HERO_DATA/HERO/<graph>/`. sc-TSOPF is the
  symmetric connectivity structure of a matrix of the TSOPF group of the SuiteSparse Matrix
  Collection (https://sparse.tamu.edu), as the set-intersection papers before this one use it; it
  is not among the files that SNAP serves directly.
- **LDBC Graphalytics**: `datagen-7_5-fb`, `datagen-8_0-fb`, `datagen-8_5-fb` are the synthetic
  social networks of the LDBC SNB Datagen, and `graph500-22`, `graph500-23`, `graph500-25` the
  Kronecker graphs of the Graph500 generator, in the form of the LDBC Graphalytics benchmark
  (https://graphalytics.org): one `.e` file of edges, one `.v` file of vertices and one
  `.properties` file per graph. `download.sh` does not fetch them.

## The query graphs

`sg_queries/` holds the four query graphs of the subgraph matching as the paper used them, in the
form the programs read (`q<i>_csr_vlist.bin` and `q<i>_csr_elist.bin`: int32, the offsets and the
adjacency). `generate_subgraph_query` in `src/preprocess.cpp` writes the same q3, q5 and q6; its
q4 is another graph of six vertices (q0 to q2, which the function writes as well, are not used in
the paper). `experiments/run_all.sh prepare` copies these files into `$HERO_DATA/sg_queries/`.
