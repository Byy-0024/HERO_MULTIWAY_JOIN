#!/usr/bin/env bash
# data/download.sh [HERO_DATA]
# Fetches the eight graphs of SNAP that are served as text into $HERO_DATA/HERO/<graph>/ and
# uncompresses them (about 900 MB compressed). The six graphs of LDBC and sc-TSOPF are not
# fetched: see data/README.md for where they come from. gunzip keeps the .gz file when the graph
# is there already.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DATA="${1:-${HERO_DATA:-$HERE/../data/graphs}}"
S=https://snap.stanford.edu/data
FILES=(
  "ego-twitter twitter_combined.txt.gz $S/twitter_combined.txt.gz"
  "ego-gplus gplus_combined.txt.gz $S/gplus_combined.txt.gz"
  "web-BerkStan web-BerkStan.txt.gz $S/web-BerkStan.txt.gz"
  "web-Google web-Google.txt.gz $S/web-Google.txt.gz"
  "com-youtube com-youtube.ungraph.txt.gz $S/bigdata/communities/com-youtube.ungraph.txt.gz"
  "soc-pokec soc-pokec-relationships.txt.gz $S/soc-pokec-relationships.txt.gz"
  "as-skitter as-skitter.txt.gz $S/as-skitter.txt.gz"
  "com-LiveJournal com-lj.ungraph.txt.gz $S/bigdata/communities/com-lj.ungraph.txt.gz"
)
for line in "${FILES[@]}"; do
    read -r graph file url <<< "$line"
    dir="$DATA/HERO/$graph"
    mkdir -p "$dir"
    if [ ! -s "$dir/${file%.gz}" ]; then
        [ -s "$dir/$file" ] || curl -fL --retry 3 -o "$dir/$file" "$url"
        gunzip -kf "$dir/$file"
    fi
    echo "$graph: $(wc -l < "$dir/${file%.gz}") lines"
done
# the query graphs of the subgraph matching
mkdir -p "$DATA/sg_queries"
cp "$HERE/sg_queries/"*.bin "$DATA/sg_queries/"
echo "the graphs are in $DATA/HERO; the query graphs in $DATA/sg_queries"
