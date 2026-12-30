# env.sh: where the programs, the graphs and the logs are. Sourced by the other scripts of scripts/.
#   HERO_BIN   the programs of build/bin (default: build/bin of this repository, after bash build.sh)
#   HERO_DATA  a directory with one subdirectory per graph: HERO/<graph> for the nine graphs of SNAP,
#              ldbc/<graph> for the six graphs of LDBC, and sg_queries/ with the query graphs of the
#              subgraph matching (data/sg_queries: the files of the paper)
#   HERO_OUT   where the logs go (default: out/ of this repository)
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export HERO_BIN="${HERO_BIN:-$HERE/../build/bin}"
export HERO_DATA="${HERO_DATA:-}"
export HERO_OUT="${HERO_OUT:-$HERE/../out}"
need_program() {
    [ -x "$HERO_BIN/$1" ] || { echo "no $1 in $HERO_BIN: build first (bash build.sh) or set HERO_BIN" >&2; exit 1; }
}
need_data() {
    [ -n "$HERO_DATA" ] && [ -d "$HERO_DATA/$1/$2/origin" ] || { echo "no graph $2 in ${HERO_DATA:-HERO_DATA}/$1: set HERO_DATA and run scripts/preprocess.sh" >&2; exit 1; }
}
# graph_dir <HERO|ldbc> <graph>: the directory of a graph
graph_dir() { need_data "$1" "$2"; echo "$HERO_DATA/$1/$2"; }
