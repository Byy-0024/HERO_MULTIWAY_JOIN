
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
