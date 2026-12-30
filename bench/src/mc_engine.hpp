#pragma once
// The maximal clique enumeration of HERO (task MC), written once for the candidate
// sets of different intersection operators; the operators are in hero_iface.hpp (Merge over
// the adjacency array, SIB over the SIB forest), bitmap_iface.hpp (Roaring, QFilter) and
// prism_iface.hpp (PRISM).
//
// The search is the one of Graph::Tomita and SIB_Forest::Tomita. For every vertex u in
// degeneracy order, the candidates are S = N(u), split into P = N(u) \ visited and
// X = N(u) ∩ visited, where `visited` holds the vertices that the degeneracy order has
// passed already. In a call, the pivot is the vertex of P with the most neighbours in P (the
// smallest id wins a tie); for every v of P \ N(pivot), in ascending order, the search goes
// down one level with S ∩ N(v) (and P ∩ N(v), X ∩ N(v)), and v moves from P to X afterwards.
// R is a maximal clique exactly when P and X are both empty.
//
// The pivot rule (the experiment mc_pivot3 of 12-08). The search of HERO is
// kMcPivotHero, choose_pivot() below. The three others are the heuristics 1, 2 and 3 that
// OrgMaximalClique::Tomita of GraphSetIntersection, the authors' baseline, lists; the two
// classes the baseline runs are fixed to one each: BPMaximalClique to 2, RoaringMaximalClique
// to 3.
//   kMcPivotQf1  the vertex of P or X with the most neighbours in P;
//   kMcPivotQf2  the vertex of P or X with the largest degree in the graph;
//   kMcPivotQf3  the first vertex of X, or of P when X is empty.
// P comes before X and both are ascending; the comparison is strict, so the first one wins
// a tie, as the loops of that code do. Under these rules the pivot may lie in X, so
// next_branch() has to take any vertex of the graph.

#include <cstdint>
#include <string>
#include <vector>

enum McPivot { kMcPivotHero, kMcPivotQf1, kMcPivotQf2, kMcPivotQf3 };

// The names of --pivot of compare_mc.
inline const char* mc_pivot_name(McPivot rule) {
    switch (rule) {
        case kMcPivotHero: return "hero";
        case kMcPivotQf1: return "qf1";
        case kMcPivotQf2: return "qf2";
        case kMcPivotQf3: return "qf3";
    }
    return "";
}
inline bool mc_pivot_parse(const std::string& name, McPivot& rule) {
    if (name == "hero") rule = kMcPivotHero;
    else if (name == "qf1") rule = kMcPivotQf1;
    else if (name == "qf2") rule = kMcPivotQf2;
    else if (name == "qf3") rule = kMcPivotQf3;
    else return false;
    return true;
}

// The candidate sets of one call. An operator keeps them in its own representation, in a
// class derived from this one.
struct McSets {
    virtual ~McSets() = default;
};

// Where the branch loop of one level is; three words for the operator to use as it likes.
struct McCursor {
    long long a = 0, b = 0, c = 0;
};

struct McOperator {
    virtual ~McOperator() = default;

    // S = N(u) of a root vertex, split by `visited` (1: in X, 0: in P). `visited` has one
    // byte per vertex. u has at least one neighbour. destroy() frees what root() returned.
    virtual McSets* root(int u, const std::vector<char>& visited) = 0;
    virtual void destroy(McSets*) = 0;

    virtual long long size_p(const McSets*) = 0;  // |P|
    virtual bool empty_s(const McSets*) = 0;      // P and X are both empty

    // The pivot: the vertex of P with the most neighbours in P, the smallest id on a tie
    // (as the strict comparison in HERO's loops picks it). Returns false if P is
    // empty. Called before any vertex of the level has been moved to X.
    virtual bool choose_pivot(const McSets*, int* pivot) = 0;

    // For the three rules of QFilter's implementation: the vertices of P and of X, ascending,
    // appended to `out` (scratch of the caller), and |P and N(u)| for any vertex u of the graph.
    // Called before any vertex of the level has been moved to X.
    virtual void list_p(const McSets*, std::vector<int>& out) = 0;
    virtual void list_x(const McSets*, std::vector<int>& out) = 0;
    virtual long long count_p(const McSets*, int u) = 0;

    // The vertices of P \ N(pivot), ascending, one per call; a loop starts from a cursor
    // with a = -1. move_to_x() changes P between the calls; the vertices handed out already
    // do not come again. Also called before anything is moved to X, except by the loop itself.
    virtual bool next_branch(const McSets*, int pivot, McCursor* cursor, int* v) = 0;

    // The candidates of the next level for the branch vertex v of P: S ∩ N(v). The search is
    // depth-first, so at most one set of a depth is in use: an operator may keep one set per
    // depth and return the same one again. The engine does not call destroy() on it.
    virtual McSets* restrict(int v, const McSets*, int depth) = 0;

    // After the branch of v: v belongs to X instead of P.
    virtual void move_to_x(int v, McSets*) = 0;
};

// The degeneracy order of Graph::degenracy_order. adj[u] is the sorted list of vertex u.
void mc_degeneracy_order(int n, const int* const* adj, const int* deg, std::vector<int>& order);

// The enumeration over the candidate sets of `op`, in the given order (from
// mc_degeneracy_order). deg is the degree array of the graph: a vertex without neighbours is
// a maximal clique of one vertex, as in HERO. `visited` is scratch, one byte per
// vertex. `pivot` is the rule the search follows; deg is also what kMcPivotQf2 compares.
// Returns the number of maximal cliques.
long long mc_enumerate(McOperator& op, int n, const int* deg, const std::vector<int>& order,
                       std::vector<char>& visited, McPivot pivot = kMcPivotHero);
