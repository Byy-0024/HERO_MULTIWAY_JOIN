# The results of the paper

The runs behind every figure and table of the experimental section of the paper, as the programs
of `bench/` and `ordering/` wrote them, in the layout that `experiments/` writes. With these files,
`analysis/paper_numbers.py` gives the numbers of the paper (and `analysis/check_paper.py` checks
it against the cells the figures were drawn from: 3,895 cells, none differs).

The runs were made in December 2026 on the server of the paper (two AMD EPYC 9654, GCC 14.3,
`-O3 -march=native`), one run at a time on an otherwise idle machine, every single-threaded run
bound to one CPU and to one NUMA node. Where a run was repeated because another user had loaded
the machine meanwhile, only the run on the quiet machine is here; where a method has several
passes or repetitions, every pass is in the file and the analysis takes the best one.

```
ot/<graph>_<ordering>/          compare_ot: ot.csv and the summary; the operator benchmark
                                (Fig. 7, Table II, Fig. S1, Tables S3, S4) on the native and the
                                Greedy ordering: 15 graphs, 10 lengths, 2 query modes, 17 methods
space/<graph>__<ordering>.summary
                                the summaries of the run that Table IV was made from (the memory
                                of the indexes)
breakdown/<graph>/              compare_ot --breakdown: ot.csv with the rows of the breakdown
                                methods and visits.csv with the nodes the steps read (Section S2-A)
tc/<graph>/<method>/            compare_tc, one method per directory (Fig. 8 (a))
mc/<graph>/<method>/            compare_mc under pivot rule 2 (Fig. 8 (b)), ten graphs
dm/<graph>/dm.csv               compare_dm (Fig. 9 (a))
sm/<graph>/sm.csv               compare_sm on q3 to q6 (Fig. 9 (b))
ord/tc/<graph>_<ordering>/      compare_tc with the SIB-tree under the orderings (Fig. 10 (a))
ord/dm/<graph>_<ordering>/      compare_dm with SIB-MultiJoin under the orderings (Fig. 10 (b))
ord/native_tc/, ord/native_dm/  the runs with the native ordering that Fig. 10 is relative to
orderings/results.txt           the time of every reordering (Table III, Table S1): one line per
                                graph and ordering; "-" where it did not finish in two hours
size/nodes.tsv                  the nodes of the index under every ordering (Fig. 11)
alpha/nodes.txt                 the index under Greedy for five values of alpha (Section S2-D)
alpha_time/tc, alpha_time/dm    TC and DM under those orderings (Section S2-D)
profile/<graph>.*.tsv           profile_tasks: the calls of the four tasks and the length of
                                their intersections
paper/cells/*.csv               the cells the figures and tables of the paper were drawn from
paper/tables/*.txt              the tables of numbers that the text of the paper quotes
```

The columns of the CSV files are those of [bench/README.md](../bench/README.md). The files of
`paper/` are the reference for `analysis/check_paper.py`; they are also the place to look when a
figure of the paper is to be read off.
