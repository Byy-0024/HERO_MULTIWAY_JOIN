// Subgraph matching (the paper's task SM) as the programs of the authors' baseline run it:
// BPSubGraphMatch of GraphSetIntersection/src/bitpack_subgraph_match.cpp is the paper's
// QFilter-Pipeline (the first neighbour's list, then one bp_intersect_filter_simd4x with
// every further neighbour, in the order of the join sequence), RoaringSubgraphMatch of
// roaring_subgraph_match.cpp the paper's Roaring-Pipeline (candidates = candidates & graph[u];
// bitmaps built with add only). Both search as they are: the first query vertex is the one of
// the smallest degree, the order is a DFS from it, every data vertex is tried as the root
// (RoaringSubgraphMatch leaves out the vertices of smaller degree than the query's smallest),
// and the count stops at SM_RES_SIZE. Compiled unmodified; nothing of the comparison program
// sits between a class and the task.
#pragma once
#include <vector>

struct GsiSm;

// roaring = false: BPSubGraphMatch; true: RoaringSubgraphMatch. The adjacency lists adj[u]
// (deg[u] elements, sorted) go in as the edge list of the graph; build_s receives the seconds
// of build(), which prints one line to stdout as in the authors' programs.
GsiSm* gsi_sm_new(bool roaring, int n, const int* const* adj, const int* deg, double& build_s);
// match() on the query graph qe (qe[u] = the neighbours of the query vertex u). The classes
// add the matches of every call to one counter, so it is set back to zero before the call;
// matches receives it afterwards. Returns the seconds of match().
double gsi_sm_run(GsiSm* g, const std::vector<std::vector<int>>& qe, long long& matches);
void gsi_sm_free(GsiSm* g);
