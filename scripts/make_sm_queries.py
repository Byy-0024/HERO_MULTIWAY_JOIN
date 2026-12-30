#!/usr/bin/env python3
"""Writes the query graphs of the subgraph matching into a directory: q<i>_csr_vlist.bin and
q<i>_csr_elist.bin for i = 0 ... 6, the same files that generate_subgraph_query of src/preprocess.cpp
writes. The experiments of the paper used q3 to q6; their files are in data/sg_queries. q3, q5 and
q6 are the same there; q4 is not: the file of the paper is K3,3 (6 vertices, 18 edges) and the
function here writes a graph of 6 vertices and 12 edges. experiments/ copies data/sg_queries.

    python3 scripts/make_sm_queries.py <directory>
"""
import os
import struct
import sys

# The adjacency of the query graphs in CSR: where the neighbours of vertex k start in the edge array,
# and the edge array itself (the same tables as generate_subgraph_query).
QUERIES = [
    ([0, 2, 4, 6], [1, 2, 0, 2, 0, 1]),
    ([0, 2, 4, 6, 8], [1, 3, 0, 2, 1, 3, 0, 2]),
    ([0, 3, 5, 8, 10], [1, 2, 3, 0, 2, 0, 1, 3, 0, 2]),
    ([0, 3, 6, 8, 10, 12], [2, 3, 4, 2, 3, 4, 0, 1, 0, 1, 0, 1]),
    ([0, 4, 8, 10, 12, 14, 16], [2, 3, 4, 5, 2, 3, 4, 5, 0, 1, 0, 1, 0, 1, 0, 1]),
    ([0, 4, 8, 12, 16, 20], [1, 2, 3, 4, 0, 2, 3, 4, 0, 1, 3, 4, 0, 1, 2, 4, 0, 1, 2, 3]),
    ([0, 5, 10, 15, 20, 25, 30], [1, 2, 3, 4, 5, 0, 2, 3, 4, 5, 0, 1, 3, 4, 5, 0, 1, 2, 4, 5, 0, 1, 2, 3, 5, 0, 1, 2, 3, 4]),
]


def write(path, values):
    """integers as the programs read them: 4 bytes each, in the byte order of the machine"""
    with open(path, "wb") as f:
        f.write(struct.pack("<%di" % len(values), *values))


def main(out):
    os.makedirs(out, exist_ok=True)
    for i, (vlist, elist) in enumerate(QUERIES):
        write(os.path.join(out, "q%d_csr_vlist.bin" % i), vlist)
        write(os.path.join(out, "q%d_csr_elist.bin" % i), elist)
    print("wrote q0 ... q%d into %s" % (len(QUERIES) - 1, out))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
