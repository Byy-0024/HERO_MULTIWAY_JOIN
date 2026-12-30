#ifndef _ROARING_SUBGRAPH_MATCH_H
#define _ROARING_SUBGRAPH_MATCH_H

#include "util.hpp"
#include "./roaring/roaring.hh"

class RoaringSubgraphMatch {
public: 
    int v_num;
    long long e_num;
    
    RoaringSubgraphMatch();

    void build(const EdgeVector& _e_v);

    long long match(std::vector<std::vector<int>> &q_edge_list);
    void match_helper(std::vector<std::vector<int>>& q_edge_list, std::vector<int> &partial_matching, std::vector<std::vector<int>> &join_idx_sequences);


private:
    long long match_num;
    EdgeVector edge_vec;
    std::vector<Roaring> graph;

   void gen_join_order(int u, std::vector<std::vector<int>>& q_edge_list,
            std::vector<int>& visited, std::vector<int>& join_order);
};

#endif
