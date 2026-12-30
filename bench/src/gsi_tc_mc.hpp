// Triangle counting and maximal clique enumeration (the paper's tasks TC and MC) as the
// programs of the authors' baseline run them: classes of GraphSetIntersection/src, compiled
// unmodified, behind plain types.
//   TC  BPTriangleCount (bitpack_triangle_count.cpp) is the paper's QFilter: over every
//       directed edge (u, v) one bp_intersect_filter_simd4x_count, the sum of |N(u) ∩ N(v)|.
//       RoaringTriangleCount (roaring_triangle_count.cpp) is the paper's Roaring: over every
//       directed edge one and_cardinality; the bitmaps are built with add only.
//   MC  BPMaximalClique (bitpack_maximal_clique.cpp) is the paper's QFilter and
//       RoaringMaximalClique (roaring_maximal_clique.cpp) the paper's Roaring: each with its
//       own degeneracy order and its own pivot rule, maximal_clique_degen() timed as mc.cpp
//       times it.
// Nothing of the comparison program sits between a class and its task. Each task is a
// translation unit of its own: these class headers must not meet those of HERO or PRISM.
#pragma once

struct GsiTc;
struct GsiMc;

// roaring = false: the QFilter class; true: the Roaring class. The adjacency lists adj[u]
// (deg[u] elements, sorted) go in as the edge list of the graph; build_s receives the
// seconds of build(), which prints one line to stdout as in the authors' programs.
GsiTc* gsi_tc_new(bool roaring, int n, const int* const* adj, const int* deg, double& build_s);
// triangle_count(): six times the number of triangles. Returns the seconds of the call.
double gsi_tc_run(GsiTc* g, unsigned long long& count);
void gsi_tc_free(GsiTc* g);

GsiMc* gsi_mc_new(bool roaring, int n, const int* const* adj, const int* deg, double& build_s);
// maximal_clique_degen(); count receives mc_num. Returns the seconds of the call. The
// Roaring class keeps every clique it reports; they are dropped before each call, as the
// program of the authors reports them once and ends.
double gsi_mc_run(GsiMc* g, int& count);
void gsi_mc_free(GsiMc* g);
