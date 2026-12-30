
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
// Graph::degenracy_order, for the search of mc_engine.hpp.
void hero_mc_degeneracy_order(HeroIndex*, std::vector<int>& order);

// The same search through mc_engine.hpp: Merge over the adjacency array, with P and X as
// sorted lists (as Graph::Tomita keeps them), or SIB over the forest of hero_build, with
// S = P ∪ X as (base, val_s, val_p) nodes (as SIB_Forest::Tomita keeps it).
enum HeroMcKind { kHeroMcMerge, kHeroMcSib };
std::unique_ptr<McOperator> hero_mc_operator(const HeroIndex*, int n, HeroMcKind);
