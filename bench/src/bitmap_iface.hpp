#pragma once
// Wraps the two bitmap baselines of the paper behind plain types: CRoaring 0.2.37, used as
// the authors' programs use it (RoaringGraph in the programs of the
// authors, roaring_* in GraphSetIntersection), and the kernels of GraphSetIntersection (Han, Zou and Yu,
// SIGMOD 2018). QFilter comes in two forms here: over sorted arrays (intersect_qfilter_uint_b4,
// intersect_filter_simd4x_count; the functions whose name has no "bsr") and over arrays of
// (base, 32-bit state) pairs (offline_uint_trans_bsr, intersect_qfilter_bsr_b4, bp_intersect_*;
// the functions with "bsr" in their name). The stock programs of GraphSetIntersection compile
// the second form (SIMD_STATE 4, SIMD_MODE 1 in util.hpp), so that is "QFilter" and
// "QFilter-Pipeline" in the paper.
// The implementation is a translation unit of its own: these headers must not meet the
// headers of HERO, which do `using namespace std`, or those of PRISM.
#include <cstdint>
#include <memory>
#include <vector>

#include "mc_engine.hpp"
#include "sm_engine.hpp"

struct RoaringIndex;
struct QFilterIndex;

RoaringIndex* roaring_create();
void roaring_destroy(RoaringIndex*);
// One bitmap per vertex, its neighbours added one by one with add and nothing else (no
// addMany, no runOptimize): the index the programs of the authors' baseline build. Returns
// seconds.
double roaring_build(RoaringIndex*, int n, const int* const* adj, const int* deg);
long long roaring_memory_bytes(const RoaringIndex*);  // sum of getSizeInBytes()

// The pipeline of the paper, R <- A(q0) ∩ A(q1) and then R <- R ∩ A(qi), every step making a
// new bitmap as the authors' classes write it (x = x & y); the result is decoded into `out`.
// Returns the size of the intersection.
long long roaring_pipeline(RoaringIndex*, const int* q, int d, std::vector<int>& out);

// Triangle counting as the authors' RoaringTriangleCount does it: over all directed edges
// (u, v), the sum of |N(u) ∩ N(v)|, one and_cardinality per edge.
long long roaring_tc(RoaringIndex*);

// The maximal clique enumeration of mc_engine.hpp with P and X as Roaring bitmaps: the
// neighbours of a vertex with and_cardinality, the next level with two ANDs.
std::unique_ptr<McOperator> roaring_mc_operator(RoaringIndex*);

QFilterIndex* qfilter_create();
void qfilter_destroy(QFilterIndex*);
// The adjacency twice, as the two kernels of QFilter take it: sorted arrays, and (base,
// state) pairs with one 32-bit state per 32 ids. Returns seconds.
double qfilter_build(QFilterIndex*, int n, const int* const* adj, const int* deg);
long long qfilter_memory_bytes(const QFilterIndex*, bool bsr);  // one of the two forms

// The same pipeline with QFilter over sorted arrays and with QFilter over (base, state) pairs.
// Every step but the first intersects the array written by the step before.
long long qfilter_pipeline(QFilterIndex*, const int* q, int d, std::vector<int>& out);
long long qfilter_bsr_pipeline(QFilterIndex*, const int* q, int d, std::vector<int>& out);

// Triangle counting over sorted arrays and over (base, state) pairs, as the authors'
// OrgTriangleCount and BPTriangleCount do it: the count-only kernels.
long long qfilter_tc(QFilterIndex*);
long long qfilter_bsr_tc(QFilterIndex*);

// The maximal clique enumeration of mc_engine.hpp with P and X as (base, state) pairs, as
// the authors' BPMaximalClique keeps them.
std::unique_ptr<McOperator> qfilter_mc_operator(QFilterIndex*);

// Dominance relation mining, the paper's task DM, with the pipeline above: for every vertex
// u the common neighbours of the neighbours of u, the neighbour sets read from the index; for
// degree 1 the result is the neighbour set of the one neighbour. Returns seconds; res[u] is
// the result of u.
double roaring_dm(RoaringIndex*, int n, std::vector<std::vector<int>>& res);
double qfilter_dm(QFilterIndex*, int n, std::vector<std::vector<int>>& res);

// Subgraph matching, the paper's task SM: the search of sm_engine.hpp over the pipeline
// above; the neighbour list of a vertex is read from the index.
std::unique_ptr<SmOperator> roaring_sm_operator(RoaringIndex*);
std::unique_ptr<SmOperator> qfilter_sm_operator(QFilterIndex*);
