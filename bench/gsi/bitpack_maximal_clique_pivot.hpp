// A copy of bitpack_maximal_clique.hpp of GraphSetIntersection under another name: the pivot follows
// the member pivot_rule, one of the three heuristics of the repository (the experiment mc_pivot3 of
// 12-08). The original is fixed to heuristic 2 and is not touched.
#ifndef _BITPACK_MAXIMAL_CLIQUE_PIVOT_H
#define _BITPACK_MAXIMAL_CLIQUE_PIVOT_H

#include "util.hpp"
#include "set_operation.hpp"

class BPMaximalCliquePivot
{
public:
    int v_num, p_num;
    long long e_num;
    // The one change of this copy: 1, 2 or 3, the heuristic of OrgMaximalClique::Tomita that the pivot
    // follows. The original always takes heuristic 2.
    int pivot_rule = 2;

    BPMaximalCliquePivot();
    ~BPMaximalCliquePivot();
    void build(const EdgeVector& _e_v);
    std::vector<int> degeneracy_order();

    int maximal_clique_degen();

    void save_answers(const char* file_path);

private:
    EdgeVector edge_vec;
    std::vector<UVertex> graph;
    std::vector<int> org_deg;
    int *pool_base = NULL;
    PackState *pool_state = NULL;

    int *sets_base = NULL;
    PackState *sets_state = NULL;

    int *pool_mc = NULL, pool_mc_idx = 0, mc_num = 0;
   
    int max_pool_sets_idx = 0, maximum_clique_size = 0;
    int intersect_call_time = 0, big_intersect_call_time = 0;

    void Tomita(std::vector<int>& R, UVertex P, UVertex X);
};

#endif