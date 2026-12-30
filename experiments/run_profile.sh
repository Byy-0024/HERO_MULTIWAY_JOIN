#!/usr/bin/env bash
# experiments/run_profile.sh <HERO|ldbc> <graph> [sample]
# The profile of the four tasks on a graph: for every call of the set intersection that triangle
# counting, maximal clique enumeration, the dominance graph and subgraph matching (q3 to q6) issue,
# the number of its sets (its length d) is counted, a sample of the calls being looked at when
# there are many (--sample: one call in K; the paper used 1 on the small graphs, 4 on datagen-8_5-fb
# and graph500-22, 8 on graph500-23 and 50 on graph500-25). The files are
# $HERO_OUT/profile/<graph>.{calls,hist}.tsv with the histogram of d per task; analysis/profile.py
# summarizes them. The query graphs are looked for in $HERO_DATA/sg_queries.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_profile.sh <HERO|ldbc> <graph> [sample=1]" >&2; exit 2; }
class="$1" graph="$2"
case "$graph" in
    graph500-25) sample="${3:-50}" ;;
    graph500-23) sample="${3:-8}" ;;
    datagen-8_5-fb|graph500-22) sample="${3:-4}" ;;
    *) sample="${3:-1}" ;;
esac
tasks="dm,sm,tc,mc"
case "$graph" in
    datagen-8_0-fb|datagen-8_5-fb|graph500-*) tasks="dm,sm,tc" ;;     # maximal cliques take too long there
esac
need_program profile_tasks
dir="$(graph_dir "$class" "$graph")"
queries_dir="$HERO_DATA/sg_queries"
[ -s "$queries_dir/q3_csr_vlist.bin" ] || { echo "no query graphs in $queries_dir: cp data/sg_queries/*.bin $queries_dir" >&2; exit 1; }
out="$HERO_OUT/profile"
mkdir -p "$out"
run "$out/run.log" profile_tasks "$dir" native "$queries_dir" "$out/$graph" --graph "$graph" \
    --queries 3,4,5,6 --tasks "$tasks" --sample "$sample"
ls "$out" | grep "^$graph" | sed 's/^/   /'
