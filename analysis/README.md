# The numbers of the figures and tables

`paper_numbers.py` reads the CSV files that the programs write, in the layout of `experiments/`
(which is also the layout of `results/`), and makes the table behind every figure and table of
the experimental section of the paper: the speedups, the seconds, the sizes, the times.

```bash
python3 analysis/paper_numbers.py                 # results/ of this repository -> analysis/out/
python3 analysis/paper_numbers.py out             # a run of your own (HERO_OUT of experiments/)
python3 analysis/check_paper.py                   # analysis/out/ against results/paper/cells
python3 analysis/plot_figures.py                  # drafts of the figures from analysis/out/
```

It needs Python 3 and nothing else (matplotlib for `plot_figures.py`). Nothing is written outside
the output directory.

## What is computed, and how

| the paper | file | the rule |
|---|---|---|
| Fig. 7 | `fig7_ot_geo.csv`, `fig7_ot_per_graph.csv` | `ot.csv` under the native ordering: the speedup of a method over Merge-Pipeline per graph, query mode and d, and its geometric mean over the 15 graphs; the time of a method is its best pass (`us_min`) |
| Table II, Table S2 | `table2_speedups_d12_d20.csv` | the same at d = 12 and d = 20 |
| Fig. S1 | `figS1_native_geo.csv` | the same for the ten methods of the supplementary material |
| Table S3, Table S4 | `tableS3_native_cells.csv`, `tableS4_faster_than_sib_multijoin.csv` | per graph at d = 12 and d = 20; the number of graphs on which SIB-MultiJoin is faster than a method |
| Fig. 8 (a) | `fig8a_tc_cells.csv`, `fig8a_tc_seconds.csv` | `tc.csv`: the best pass (`s_min`) per method, mode `S`; the SIB-tree is the row `sib` (the row `sib_fixed` on graph500-25) |
| Fig. 8 (b) | `fig8b_mc_cells.csv`, `fig8b_mc_seconds.csv` | `mc.csv`: the best pass per method |
| Fig. 9 (a) | `fig9a_dm_cells.csv` | `dm.csv`: the best repetition per method, the speedup over `merge`; PRISM is the row `prism_kway64_idx` |
| Fig. 9 (b) | `fig9b_sm_cells.csv` | `sm.csv`: the best repetition per query and method, the speedup over `merge`, and the geometric mean over the queries |
| Fig. 10 | `fig10a_ord_tc_cells.csv`, `fig10b_ord_dm_cells.csv` | `ord/tc` (the row `sib_fixed`) and `ord/dm` (the row `sib_multijoin`): the latest pass that ended well under an ordering, over the native ordering (`ord/native_*`, or `tc/` and `dm/`); an ordering whose reordering took more than two hours has no cell |
| Table III, Table S1 | `table3_reorder_time.csv` | `orderings/results.txt`; TO where the time is missing or above two hours |
| Fig. 11 | `fig11_size_cells.csv` | `size/nodes.tsv`: the nodes under an ordering over those of the native ordering; the same rule of two hours |
| Table IV | `table4_space.csv` | the memory of the indexes from the summaries of `compare_ot` (`space/`, or `ot/` for a run of your own) |
| Section S2-A | `sectionS2A_breakdown.txt` | `breakdown/*/ot.csv` and `visits.csv`: the shares of the steps of SIB-Pipeline at d = 12 (medians over the graphs), the three forms against SIB-MultiJoin, and the nodes read |
| Section S2-D | `sectionS2D_alpha.csv` | `alpha/nodes.txt`: the size of the index under the five values of alpha (geometric mean over the graphs); `alpha_time/`: TC and DM under them (geometric mean over the four graphs) |
| the facts on the tasks | `profile_tasks.csv` | `profile/*.calls.tsv`: the calls of every task on a graph, their mean d, the share with d >= 3 and d >= 7, and the first pairwise result over the final answer |

The counts of the methods are compared on every task, and what differs is printed: the flags of a
row for `tc` and `mc`, the matches of every query for `sm`, the vertices whose list differs for
`dm`. The classes of QFilter and Roaring count one maximal clique less than the others on a graph
with an isolated vertex, as their search skips that vertex; the paper notes it. The lists of
QFilter-Pipeline in the dominance graph differ from those of SIB-MultiJoin on most vertices
because of a decoding error in the code of QFilter ([bench/README.md](../bench/README.md)); its
number of edges and its time are right, and the figure shows the time.

## Against the paper

`check_paper.py` compares the tables of `analysis/out/` with `results/paper/cells`, the cells that
the figures and tables of the paper were drawn from, at the decimals of the paper. On `results/`
of this repository every cell is the same. For a run of your own the comparison shows how close
the run is: the seconds depend on the machine, and so do the speedups of the methods that use
instructions a machine does not have.

## The drafts of the figures

`plot_figures.py` draws one PNG per (sub)figure from the tables: grouped bars per graph on a
logarithmic axis for the tasks and the orderings, lines over the query length for the operator
benchmark (`fig7_operator_benchmark.png`, `fig8a_tc.png`, `fig8b_mc.png`, `fig9a_dm.png`,
`fig9b_sm.png`, `fig10a_ord_tc.png`, `fig10b_ord_dm.png`, `fig11_size.png`,
`figS1_native_methods.png`). They are drafts: the figures of the paper were drawn by the authors
from the same cells.
