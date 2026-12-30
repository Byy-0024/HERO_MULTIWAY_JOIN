#ifndef _BITPACK_DOMINANCE_GRAPH_H
#define _BITPACK_DOMINANCE_GRAPH_H

#include "util.hpp"
#include "set_operation.hpp"

struct PackSet{
    int *set_base;
    PackState *set_state;
    int set_deg;

    PackSet() : set_base(NULL), set_state(NULL), set_deg(0) {};
    void init(int *__set_base, PackState *__set_state, UVertex uu) {
        set_deg = uu.deg;
        
        align_malloc((void**)&set_base, 32, sizeof(int) * set_deg);
        align_malloc((void**)&set_state, 32, sizeof(PackState) * set_deg);

        memcpy(set_base, __set_base + uu.start, sizeof(int) * set_deg);
        memcpy(set_state, __set_state + uu.start, sizeof(PackState) * set_deg);
    };
};

class BPDominanceGraph
{
public:
    int v_num;
    long long e_num;   

    BPDominanceGraph();
    ~BPDominanceGraph();
    void build(const EdgeVector& _e_v);
    void create_dominance_graph();
    long long stat();

// private:
    EdgeVector edge_vec;
    std::vector<UVertex> graph;
    
    int *pool_base = NULL;
    PackState *pool_state = NULL;

    std::vector<std::vector<int>> dominance_graph;

    int *set_pool_base = NULL;
    PackState *set_pool_state = NULL;
};

#endif