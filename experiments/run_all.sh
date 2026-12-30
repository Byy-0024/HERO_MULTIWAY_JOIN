#!/usr/bin/env bash
# experiments/run_all.sh [name of an experiment]
# Every experiment of the paper, one after another, on the graphs of the paper, into $HERO_OUT:
#   prepare       the adjacency files and the Greedy ordering of the 15 graphs, and the query graphs
#   ot            Fig. 7, Table II, Fig. S1, Tables S2-S4: the operator benchmark, native and Greedy
#   breakdown     Section S2-A: where SIB-Pipeline spends its time
#   tc            Fig. 8 (a): triangle counting
#   mc            Fig. 8 (b): maximal clique enumeration on its ten graphs
#   dm            Fig. 9 (a): the dominance graph
#   sm            Fig. 9 (b): subgraph matching
#   orderings     Table III and Table S1: the seven orderings and their times, then Fig. 11 (the
#                 size of the index under them) and Fig. 10 (TC and DM under them)
#   alpha         Section S2-D: the sensitivity to alpha
#   profile       the profile of the tasks
# A run stops at the first failure. The whole takes weeks of machine time on a machine like the one
# of the paper (the three largest graphs dominate); every experiment can be run on its own with its
# name, and every script takes the graphs it should run on. analysis/ needs nothing but the CSV
# files that results/ holds.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
SNAP="sc-TSOPF ego-twitter ego-gplus web-BerkStan web-Google com-youtube soc-pokec as-skitter com-LiveJournal"
LDBC="datagen-7_5-fb datagen-8_0-fb datagen-8_5-fb graph500-22 graph500-23 graph500-25"
MC_GRAPHS="sc-TSOPF ego-twitter web-BerkStan web-Google com-youtube soc-pokec as-skitter datagen-7_5-fb datagen-8_0-fb datagen-8_5-fb"
ALPHA_TIME_GRAPHS="sc-TSOPF ego-gplus web-Google as-skitter"
which="${1:-}"
wants() { [ -z "$which" ] || [ "$which" = "$1" ]; }
step() { echo; echo "=== $(date '+%F %T') $1"; }
each() {     # each <script> <graphs, separated by blanks> [more arguments of the script]
    local script="$1" graphs="$2"; shift 2
    local g class
    for g in $graphs; do
        case "$g" in datagen-*|graph500-*) class=ldbc ;; *) class=HERO ;; esac
        echo "--- $g $*"
        bash "$HERE/$script" "$class" "$g" "$@" || exit $?
    done
}

step "prepare"
if wants prepare; then
    each prepare.sh "$SNAP $LDBC"
    # the query graphs of the subgraph matching as the paper used them
    mkdir -p "$HERO_DATA/sg_queries"
    cp "$HERE/../data/sg_queries/"*.bin "$HERO_DATA/sg_queries/"
fi

step "operator benchmark (Fig. 7, Table II, Fig. S1, Tables S2-S4)"
if wants ot; then
    for o in native Greedy2; do each run_ot.sh "$SNAP $LDBC" "$o"; done
fi
step "breakdown of SIB-Pipeline (Section S2-A)"
wants breakdown && each run_breakdown.sh "$SNAP $LDBC"
step "triangle counting (Fig. 8 (a))"
wants tc && each run_tc.sh "$SNAP $LDBC"
step "dominance graph (Fig. 9 (a))"
wants dm && each run_dm.sh "$SNAP $LDBC"
step "subgraph matching (Fig. 9 (b))"
wants sm && each run_sm.sh "$SNAP $LDBC"
step "maximal clique enumeration (Fig. 8 (b))"
wants mc && each run_mc.sh "$MC_GRAPHS"
step "orderings (Table III, Table S1, Fig. 10, Fig. 11)"
if wants orderings; then
    each run_orderings.sh "$SNAP $LDBC"
    each run_size.sh "$SNAP $LDBC"
    each run_ord.sh "$SNAP $LDBC"
fi
step "sensitivity to alpha (Section S2-D)"
if wants alpha; then
    each run_alpha.sh "$SNAP $LDBC"
    each run_alpha_time.sh "$ALPHA_TIME_GRAPHS"
fi
step "profile of the tasks"
wants profile && each run_profile.sh "$SNAP $LDBC"
step "done: the results are in $HERO_OUT; analysis/ makes the numbers of the figures and tables from CSV files of this form"
