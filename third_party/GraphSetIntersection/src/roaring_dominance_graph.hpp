#ifndef _RBM_DOMINANCE_GRAPH_H
#define _RBM_DOMINANCE_GRAPH_H

#include "util.hpp"
#include "./roaring/roaring.hh"

class RoaringDominanceGraph
{
public:
    int v_num;
    long long e_num;

    RoaringDominanceGraph();

    void build(const EdgeVector& _e_v);
    void create_dominance_graph();
    long long stat();
private:
    EdgeVector edge_vec;
    std::vector<Roaring> graph;

    std::vector<Roaring> dominance_adjlist;
    long long dominace_edge_num = 0;
};

#endif