#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "mc_engine.hpp"
#include "sm_engine.hpp"

// Wraps PRISM (sets::PRISM, the adaptive Node4/Node16/Node64 variant) behind plain types.

struct PrismIndex;
struct PrismQuery;   // a prepared query: pointers to the PRISM sets of its vertices
struct PrismSlots;   // result storage, reused across repetitions

PrismIndex* prism_create();
void prism_destroy(PrismIndex*);
// Whether PRISM is in this build (bench/CMakeLists.txt: HERO_WITH_PRISM). Without it the programs
// run every method that does not need it.
bool prism_available();

// PRISM's SIMD mode: "S" scalar, "A" SSE, "B" AVX2, "C" AVX-512, "D"/"E" dynamic.
// The mode is a global setting inside PRISM and has to be (re)set right before a
// method runs, because PRISM reads it whenever it default-constructs a set.
bool prism_set_mode(const char* mode);
int prism_mode_code();  // reads the setting back, for logging

// One PRISM set per vertex, built from the sorted adjacency lists. Returns seconds.
double prism_build(PrismIndex*, int n, const int* const* adj, const int* deg);
long long prism_memory_bytes(const PrismIndex*);  // sum of PRISM::getMemoryUsage()

PrismQuery* prism_make_query(PrismIndex*, const int* q, int d);
void prism_free_query(PrismQuery*);

PrismSlots* prism_make_slots(int num);
void prism_free_slots(PrismSlots*);
// Frees what the slots hold. Call between repetitions, outside the timed region, so
// that no result is destroyed inside a measurement.
void prism_slots_clear(PrismSlots*);
const std::uint64_t* prism_list_data(const PrismSlots*, int i);
long long prism_list_size(const PrismSlots*, int i);

// [PRISM's own benchmark semantics] k-way intersection into a result tree, which is
// destroyed again before returning. Only an empty/non-empty flag is consumed.
long long prism_kway_tree(PrismIndex*, const PrismQuery*);
// k-way intersection whose elements are written to list slot i. The result tree is
// kept in the slot instead of being freed, so nothing is destroyed inside the call.
long long prism_kway_list(PrismIndex*, const PrismQuery*, PrismSlots*, int i);
// As prism_kway_list, but two sets go through PRISM's two-way intersection that writes a
// list, its other API for two sets; the result tree is not built then.
long long prism_kway_pairlist(PrismIndex*, const PrismQuery*, PrismSlots*, int i);
// Pairwise cascade, ((S1 ∩ S2) ∩ S3) ∩ ..., written to list slot i. The intermediate
// trees are consumed by the next step and therefore freed inside the call.
long long prism_cascade_list(PrismIndex*, const PrismQuery*, PrismSlots*, int i);

// Dominance graph construction, the paper's task DM, with PRISM as the operator. For
// every vertex u it intersects the neighbour sets of all neighbours of u, so one
// intersection involves deg(u) sets. adj[u] is the sorted neighbour list of u.
struct PrismDm;
PrismDm* prism_dm_new(int n);
void prism_dm_free(PrismDm*);
int prism_dm_size(const PrismDm*, int u);
const int* prism_dm_data(const PrismDm*, int u);

// How a method gets hold of the neighbours of a vertex, and of the whole neighbour set
// that is the result of a vertex of degree 1:
//   kListsFromArray     from the adjacency array adj, a plain copy;
//   kListsByIterator    from PRISM's own index, one element at a time through PRISM::Iterator;
//   kListsByValues      from PRISM's own index, through getValues().
// HERO's create_dominance_graph keeps no adjacency array: it reads everything
// from the SIB forest. So the last two compare like with like; with the first, PRISM
// copies what SIB-MultiJoin has to decode.
enum PrismLists { kListsFromArray = 0, kListsByIterator = 1, kListsByValues = 2 };

// Native k-way intersection. At most `chunk` sets go into one k-way call; a larger
// number of sets is handled in blocks, with the running result as one of the inputs of
// the next block. chunk must be at most 64: PRISM's k-way code indexes fixed arrays of
// that size. Returns seconds.
double prism_dm_kway(PrismIndex*, int n, const int* const* adj, const int* deg, int chunk, PrismDm*,
                     int lists_from = kListsFromArray);
// Pairwise cascade, the way any two-way structure is used for a multi-way intersection.
double prism_dm_cascade(PrismIndex*, int n, const int* const* adj, const int* deg, PrismDm*,
                        int lists_from = kListsFromArray);

// An operator for the search of sm_engine.hpp: PRISM's k-way intersection (cascade =
// false) or a pairwise cascade, with the elements read out of the result tree. The calls
// of a search have at most as many sets as a query vertex has neighbours, so the k-way
// code is never asked for more than its KLimit. The last three switches are the ways of
// getting the elements out, all PRISM's own API:
//   lists_for_two  an intersection of two sets goes through PRISM's two-way intersection
//                  that writes a list, instead of through a result tree;
//   fresh_lists    ... into a new vector per call with room for the smaller set, instead
//                  of one that is kept between the calls;
//   read_values    a result tree is read through getValues() instead of the Iterator.
// deg is the degree array of the graph.
std::unique_ptr<SmOperator> prism_sm_operator(const PrismIndex*, const int* deg, bool cascade,
                                              bool lists_for_two = false, bool fresh_lists = false,
                                              bool read_values = false);

// ---- triangle counting (task TC) and maximal clique enumeration (task MC) ------------------

// Triangle counting over all directed edges (u, v): the sum of |N(u) ∩ N(v)|, one of PRISM's
// two-way intersections per edge (the one that writes a list). adj and deg are the adjacency
// array of the graph; it only tells which edges there are.
long long prism_tc(PrismIndex*, int n, const int* const* adj, const int* deg);

// The enumeration of mc_engine.hpp with P and X as PRISM sets. PRISM intersects trees only,
// so the candidates of every level are built as trees before the next intersection (that is
// what the operator costs on sets that change during the search), and a vertex that moves
// from P to X is kept in a list: it is left out of, or put into, the sets of the next level.
std::unique_ptr<McOperator> prism_mc_operator(const PrismIndex*, int n);
