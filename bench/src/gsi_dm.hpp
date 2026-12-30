// The two bitmap pipelines of the paper in the dominance graph construction (task DM), as the
// authors' own programs do it: BPDominanceGraph of GraphSetIntersection/src/
// bitpack_dominance_graph.cpp is the paper's QFilter-Pipeline (the first neighbour's list, then
// one bp_intersect_filter_simd4x with every further neighbour, in the order of the adjacency
// list), RoaringDominanceGraph of roaring_dominance_graph.cpp is the paper's Roaring-Pipeline
// (bitmaps built with add only; x = x & y for every neighbour). Both classes are compiled
// unmodified from GraphSetIntersection; nothing of the comparison program sits between them
// and the task.
#pragma once
#include <vector>

struct GsiDm;

// roaring = false: BPDominanceGraph; true: RoaringDominanceGraph. build_s receives the time of
// build(). The adjacency lists adj[u] (deg[u] elements, sorted) are the task's input.
GsiDm* gsi_dm_new(bool roaring, int n, const int* const* adj, const int* deg, double& build_s);
double gsi_dm_run(GsiDm* g);              // create_dominance_graph(); returns its seconds
long long gsi_dm_edges(const GsiDm* g);   // stat()
int gsi_dm_size(const GsiDm* g, int u);   // the size of the result of u (0 for a vertex the class does not hold)
// Copies the result of u into out (the class keeps bitmaps for Roaring).
void gsi_dm_copy(const GsiDm* g, int u, std::vector<int>& out);
void gsi_dm_free(GsiDm* g);
