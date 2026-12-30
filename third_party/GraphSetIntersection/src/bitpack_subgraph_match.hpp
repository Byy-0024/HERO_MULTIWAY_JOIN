#ifndef _BITPACK_SUBGRAPH_MATCH_H
#define _BITPACK_SUBGRAPH_MATCH_H

#include "util.hpp"
#include "set_operation.hpp"
#include "org_subgraph_match.hpp"

class BPSubGraphMatch
{
public:
    int v_num;
    long long e_num;

    BPSubGraphMatch();
    ~BPSubGraphMatch();

    // void build(const EdgeVector& _e_v, const std::vector<int> _v_l);
    // std::vector<std::vector<int>> subgraph_matching(const LabelSubgraph& q);
    void build(const EdgeVector& _e_v);
    long long match(std::vector<std::vector<int>> &q_edge_list);
    void match_helper(std::vector<std::vector<int>>& q_edge_list, std::vector<int> &partial_matching, std::vector<bool> &partial_matching_flag, std::vector<std::vector<int>> &join_idx_sequences);
    void gen_join_order(int u, std::vector<std::vector<int>>& q_edge_list, std::vector<int>& visited, std::vector<int>& join_order);

private:
    long long match_num;
    EdgeVector edge_vec;
    std::vector<UVertex> graph;
    std::vector<int> degs;
    int *pool_base = NULL;
    PackState *pool_state = NULL;

    std::vector<UVertex> candidates;
    int *candidate_pool_base = NULL;
    PackState *candidate_pool_state = NULL;

    int *set_pool_base = NULL;
    PackState *set_pool_state = NULL;
};

#endif