// A copy of roaring_maximal_clique.hpp of GraphSetIntersection under another name: the pivot follows
// the member pivot_rule, one of the three heuristics of the repository (the experiment mc_pivot3 of
// 12-08). The original is fixed to heuristic 3 and is not touched.
#ifndef _RBM_MAXIMAL_CLIQUE_PIVOT_H
#define _RBM_MAXIMAL_CLIQUE_PIVOT_H

#include "util.hpp"
#include "roaring/roaring.hh"

class RoaringMaximalCliquePivot
{
public:
    int v_num;
    long long e_num;
    // The one change of this copy: 1, 2 or 3, the heuristic of OrgMaximalClique::Tomita that the pivot
    // follows. The original always takes heuristic 3.
    int pivot_rule = 3;

    RoaringMaximalCliquePivot();

    void build(const EdgeVector& _e_v);
    std::vector<int> degeneracy_order();
    int maximal_clique_degen();

    void save_answers(const char* file_path);
private:
    EdgeVector edge_vec;
    std::vector<Roaring> graph;
    std::vector<int> org_deg;   // added by this copy: the degrees in the graph, for heuristic 2

    std::vector<Roaring> maximal_cliques;
    int mc_num = 0, maximum_clique_size = 0;

    void Tomita(Roaring& R, Roaring& P, Roaring& X);
};

#endif