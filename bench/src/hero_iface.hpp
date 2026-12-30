#pragma once
#include <memory>
#include <vector>

#include "mc_engine.hpp"
#include "sm_engine.hpp"

// Wraps the HERO code base (HERO/src) behind plain types. It lives in its
// own translation unit because HERO's headers do `using namespace std;` and define
// the global typedefs `node` and `ull`, which must not leak into the PRISM wrapper.
struct HeroIndex;
struct HeroQuery;  // a prepared query: the list of vertex ids

// Loads <graphdir>/origin/csr_{vlist,elist}.bin and applies <ordering>/origin2new.txt,
// exactly as HERO/src/main.cpp does. Returns nullptr if the graph is not there.
HeroIndex* hero_load(const char* graphdir, const char* ordering);
void hero_destroy(HeroIndex*);

int hero_vertex_num(const HeroIndex*);
int hero_degree(const HeroIndex*, int u);
const int* hero_neighbors(const HeroIndex*, int u);  // sorted adjacency list

// The adjacency array as a whole (the lists of all vertices one behind the other), so
// that a caller can make a copy with slack behind it for kernels that read past the end.
const int* hero_adjacency_data(const HeroIndex*);
long long hero_adjacency_entries(const HeroIndex*);

double hero_build(HeroIndex*);                  // builds the SIB forest; returns seconds
long long hero_node_count(const HeroIndex*);    // SIB_Forest_Node entries, 16 bytes each

HeroQuery* hero_make_query(const int* q, int d);
void hero_free_query(HeroQuery*);

// Each evaluates the query, writes the intersection to `out` and returns its size.
long long hero_merge_pipeline(HeroIndex*, const HeroQuery*, std::vector<int>& out);
long long hero_sib_pipeline(HeroIndex*, const HeroQuery*, std::vector<int>& out);
long long hero_sib_multijoin(HeroIndex*, const HeroQuery*, std::vector<int>& out);

// Dominance graph construction, the paper's task DM. For every vertex u the result is
// the intersection of the neighbour sets of all neighbours of u (the neighbour set of the
// single neighbour if the degree is 1), so one intersection involves deg(u) sets.
struct HeroDm;
HeroDm* hero_dm_new(int n);
void hero_dm_free(HeroDm*);
int hero_dm_size(const HeroDm*, int u);
const int* hero_dm_data(const HeroDm*, int u);

double hero_dm_merge(HeroIndex*, HeroDm*);          // Graph::create_dominance_graph
double hero_dm_sib_pipeline(HeroIndex*, HeroDm*);   // SIB_Forest::create_dominance_graph_pipeline
double hero_dm_sib_multijoin(HeroIndex*, HeroDm*);  // SIB_Forest::create_dominance_graph
// The same task and the same intersection, with the neighbour list of a vertex taken from
// the adjacency array instead of being decoded from the SIB forest: the query of a vertex
// of degree 2 or more is a copy of its list, and the result of a vertex of degree 1 (which
// is the whole list of its one neighbour) is a copy too. PRISM's methods in compare_dm do
// the same, so this is the row to compare them with.
double hero_dm_sib_multijoin_arrays(HeroIndex*, HeroDm*);
// The same task with the walk of SIB-MultiJoin that keeps its buffers (as
// hero_sib_multijoin_scratch): HERO's loop with only the call of the
// intersection replaced. deg is the degree array of the graph.
// With result_as_in_heromultijoin, the result vector gets room for the first set and is
// shrunk to the answer's size afterwards, as HERO does; otherwise it gets room
// for the smallest set and keeps it.
double hero_dm_sib_multijoin_scratch(HeroIndex*, HeroDm*, const int* deg,
                                      bool result_as_in_heromultijoin);

// Subgraph matching, the paper's task SM: count the matches of a query graph. The query
// is read from <querydir>csr_vlist.bin and <querydir>csr_elist.bin, as in main.cpp.
struct HeroQueryGraph;
HeroQueryGraph* hero_load_query(const char* querydir);
void hero_free_query_graph(HeroQueryGraph*);
int hero_query_vertex_num(const HeroQueryGraph*);

// The three above stop at the limit that HERO compiles with (SM_RES_SIZE, 10 in
// the header of the checkout; the paper ran with 1e7) and print to stdout. They serve as
// the reference for a cross-check of the engine below at that limit.
double hero_sm_merge(HeroIndex*, HeroQueryGraph*, long long* matches);          // Graph::subgraph_matching
double hero_sm_sib_pipeline(HeroIndex*, HeroQueryGraph*, long long* matches);   // SIB_Forest::subgraph_matching_pipeline
double hero_sm_sib_multijoin(HeroIndex*, HeroQueryGraph*, long long* matches);  // SIB_Forest::subgraph_matching
long long hero_sm_limit();  // SM_RES_SIZE, as a count

// The same search through the operator interface of sm_engine.hpp: the plan of a query
// graph, as the three functions above derive it, and an operator around one of the three
// implementations. The limit is then the caller's.
SmPlan hero_sm_plan(const HeroQueryGraph*);
enum HeroSmKind { kHeroSmMerge, kHeroSmSibPipeline, kHeroSmSibMultijoin };
std::unique_ptr<SmOperator> hero_sm_operator(HeroIndex*, HeroSmKind);

// What HERO's helpers do on the SIB forest, written down once more in this
// harness with counters and clocks; the search is the same each time. deg is the degree
// array of the graph. For the breakdown of SIB-Pipeline and for the fixed cost of a call.
struct SibPhases {
    double first_pair_s = 0;  // the first pairwise intersection, tree against tree
    double merge_s = 0;       // as implemented: the intermediate, a run of leaf nodes, against
                              // the leaf level of the next set
    double rebuild_s = 0;     // as described in the paper: the levels above a new intermediate
    double tree_s = 0;        // as described in the paper: tree against tree
    double decode_s = 0;      // the last intermediate as a list of vertices
    long long intermediate_nodes = 0;  // nodes of the intermediates over the steps; in the
                                        // tree form with the levels above them
};
struct HeroSibWalk;
HeroSibWalk* hero_sib_walk_new(HeroIndex*, const int* deg);
void hero_sib_walk_free(HeroSibWalk*);
// The nodes of the forest read since the last call, then back to zero.
long long hero_sib_walk_take_visited(HeroSibWalk*);

// SIB-Pipeline as HERO has it. phases = nullptr: not timed.
long long hero_sib_pipeline_flat(HeroSibWalk*, const HeroQuery*, std::vector<int>& out, SibPhases* phases);
// SIB-Pipeline as the paper describes it: the intermediate is an SIB-tree again after every
// step, and the next set meets it tree against tree.
long long hero_sib_pipeline_keep(HeroSibWalk*, const HeroQuery*, std::vector<int>& out, SibPhases* phases,
                                 bool smallest_first);
// SIB-MultiJoin with its pointer stack and its output kept between the calls, where the
// functions of HERO allocate a pool, a stack and the exact size of the result
// afresh for every call.
long long hero_sib_multijoin_scratch(HeroSibWalk*, const HeroQuery*, std::vector<int>& out);

// The same walk of SIB-MultiJoin as an operator for the search of sm_engine.hpp.
std::unique_ptr<SmOperator> hero_sm_operator_scratch(HeroIndex*, const int* deg);

// ---- triangle counting (the paper's task TC) and maximal clique enumeration (task MC) ------
// Both for the two implementations of HERO and, for MC, for the search of
// mc_engine.hpp over their candidate sets; the other operators are in bitmap_iface.hpp and
// prism_iface.hpp.

// Graph::cnt_tri_merge: over all directed edges (u, v), the sum of |N(u) ∩ N(v)| (six times
// the number of triangles).
long long hero_tc_merge(HeroIndex*);
// The forest that main.cpp builds for TC, SIB_Forest(g, true): it leaves out the neighbours
// of degree 1, which cannot be in a triangle. Returns seconds.
double hero_build_tc(HeroIndex*);
long long hero_tc_sib(HeroIndex*);  // SIB_Forest::cnt_tri, as it is
// The same loop without the vertex that SIB_Forest_Iterator hands out for a first node
// that holds no bit (see the definition): the count is then the one of Merge.
long long hero_tc_sib_fixed(HeroIndex*);

// HERO's own enumerations, timed as main.cpp times them. The Merge one computes the
// degeneracy order itself (Graph::maximal_cliques); the SIB one gets it from
// Graph::degenracy_order and needs the forest of hero_build.
double hero_mc_merge(HeroIndex*, long long* cliques);
double hero_mc_sib(HeroIndex*, long long* cliques);
// The scratch experiment mc_merge_p2 (12-09): Graph::maximal_cliques and Graph::Tomita of
// HERO as they are, with the choice of the pivot as a parameter. kMcPivotHero is
// their own rule (the control: the copy has to agree with hero_mc_merge in count and in
// time), kMcPivotQf2 is the rule that the four other columns of Fig. 8 (b) follow.
double hero_mc_native_copy(HeroIndex*, long long* cliques, McPivot rule);
// Graph::degenracy_order, for the search of mc_engine.hpp.
void hero_mc_degeneracy_order(HeroIndex*, std::vector<int>& order);

// The same search through mc_engine.hpp: Merge over the adjacency array, with P and X as
// sorted lists (as Graph::Tomita keeps them), or SIB over the forest of hero_build, with
// S = P ∪ X as (base, val_s, val_p) nodes (as SIB_Forest::Tomita keeps it).
enum HeroMcKind { kHeroMcMerge, kHeroMcSib };
std::unique_ptr<McOperator> hero_mc_operator(const HeroIndex*, int n, HeroMcKind);
