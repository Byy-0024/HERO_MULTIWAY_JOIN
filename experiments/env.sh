# experiments/env.sh: the settings shared by the scripts that reproduce the experiments of the paper
# (the figures and tables of Section VI and of the supplementary material). Sourced by all of them.
#   HERO_DATA    as in scripts/env.sh: HERO/<graph>, ldbc/<graph>, sg_queries/
#   HERO_BIN     the programs (default: build/bin of this repository, after bash build.sh)
#   HERO_OUT     where the results go (default: out/ of this repository), one directory per experiment
#   HERO_CPUS    the logical CPUs that a run of one thread may use (default: 0)
#   HERO_OT_CPUS the CPUs of compare_ot (default: 0-15: the methods on 16 threads want 16 of them)
#   HERO_NUMA    optional: a NUMA node; every run is then bound to the CPUs and the memory of that
#                node (numactl), as the runs of the paper were
#   HERO_PIN     optional: a command put before every program (taskset, numactl, chrt …); it replaces
#                the binding of HERO_NUMA
# The runs of the paper were made one at a time on a machine that was otherwise idle.
EXP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$EXP/../scripts/env.sh"            # HERO_BIN, HERO_DATA, HERO_OUT, need_program, need_data, graph_dir
HERE="$EXP"                            # scripts/env.sh sets HERE to its own directory
export HERO_OUT="${HERO_OUT:-$HERE/../out}"
export HERO_CPUS="${HERO_CPUS:-0}"
export HERO_OT_CPUS="${HERO_OT_CPUS:-0-15}"
export HERO_NUMA="${HERO_NUMA:-}"
export HERO_PIN="${HERO_PIN:-}"

# raw_of <graph>: the file with the edges of a graph as it comes from its source (data/README.md),
# looked for in the directory of the graph
raw_of() {
    case "$1" in
        sc-TSOPF) echo sc-TSOPF.txt ;;
        ego-twitter) echo twitter_combined.txt ;;
        ego-gplus) echo gplus_combined.txt ;;
        web-BerkStan) echo web-BerkStan.txt ;;
        web-Google) echo web-Google.txt ;;
        com-youtube) echo com-youtube.ungraph.txt ;;
        soc-pokec) echo soc-pokec-relationships.txt ;;
        as-skitter) echo as-skitter.txt ;;
        com-LiveJournal) echo com-lj.ungraph.txt ;;
        datagen-*|graph500-*) echo "$1.e" ;;
        *) echo "" ;;
    esac
}

# reps_of <graph>: the passes of a task on a graph in the paper (three where a pass is short, two or
# one where it is long); mc_reps_of <graph>: the same for maximal clique enumeration; timeout_of
# <graph>: the limit of one pass in seconds
reps_of() {
    case "$1" in
        datagen-8_0-fb|datagen-8_5-fb) echo 2 ;;
        graph500-22|graph500-23|graph500-25) echo 1 ;;
        *) echo 3 ;;
    esac
}
mc_reps_of() {
    case "$1" in
        sc-TSOPF|ego-twitter|web-BerkStan|web-Google|com-youtube|soc-pokec) echo 3 ;;
        *) echo 1 ;;
    esac
}
timeout_of() {
    case "$1" in
        graph500-25) echo 43200 ;;
        *) echo 7200 ;;
    esac
}

# pinned <program and its arguments>: the program of HERO_BIN through the binding, in the foreground
pinned() {
    if [ -n "$HERO_PIN" ]; then "$HERO_PIN" "$HERO_BIN/$1" "${@:2}"
    elif [ -n "$HERO_NUMA" ]; then numactl --cpunodebind="$HERO_NUMA" --membind="$HERO_NUMA" "$HERO_BIN/$1" "${@:2}"
    else "$HERO_BIN/$1" "${@:2}"; fi
}

# run <log file> <program and its arguments>: the program through the binding, its output appended to
# the log; prints the line of the start and the end with the return code, and stops the caller when
# the program fails
run() {
    local log="$1"; shift
    mkdir -p "$(dirname "$log")"
    echo "$(date '+%F %T') start: $*" | tee -a "$log"
    pinned "$@" >> "$log" 2>&1
    local rc=$?
    echo "$(date '+%F %T') end (rc=$rc): $*" | tee -a "$log"
    [ "$rc" = 0 ] || { echo "the end of $log:"; tail -n 5 "$log"; exit 1; }
}

# need_ordering <class> <graph> <ordering>: the ordering file of a graph
need_ordering() {
    local dir; dir="$(graph_dir "$1" "$2")"
    [ -s "$dir/$3/origin2new.txt" ] || { echo "no ordering $3 for $2 ($dir/$3/origin2new.txt): experiments/run_orderings.sh $1 $2" >&2; exit 1; }
}
