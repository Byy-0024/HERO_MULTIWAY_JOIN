// gsi_mc_pivot.hpp — the scratch experiment mc_pivot3 (12-08): the two maximal clique classes of
// GraphSetIntersection (BPMaximalClique = the paper's QFilter, RoaringMaximalClique = the paper's
// Roaring) in copies (gsi/*_pivot.*) with one change each: the pivot follows the member pivot_rule,
// one of the three heuristics that OrgMaximalClique::Tomita of the repository lists. The originals
// are fixed to one each (QFilter: heuristic 2, Roaring: heuristic 3) and are not touched.
// This translation unit must not meet the headers of HERO or of PRISM.
#pragma once

struct GsiMcP;

// roaring = false: the copy of the QFilter class; true: the copy of the Roaring class. rule is 1,
// 2 or 3, the heuristic the pivot follows. The adjacency lists adj[u] (deg[u] elements, sorted)
// go in as the edge list of the graph; build_s receives the seconds of build().
GsiMcP* gsi_mc_pivot_new(bool roaring, int rule, int n, const int* const* adj, const int* deg, double& build_s);
// maximal_clique_degen(); count receives mc_num. Returns the seconds of the call. The Roaring
// class keeps every clique it reports; they are dropped before each call.
double gsi_mc_pivot_run(GsiMcP* g, int& count);
void gsi_mc_pivot_free(GsiMcP* g);
