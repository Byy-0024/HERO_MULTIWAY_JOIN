#include "roaring_dominance_graph.hpp"

RoaringDominanceGraph::RoaringDominanceGraph()
{
    v_num = 0;
    e_num = 0;
    dominace_edge_num = 0;
}

void RoaringDominanceGraph::build(const EdgeVector& _e_v)
{
    edge_vec.reserve(_e_v.size());
    for (auto& e : _e_v) if (e.first != e.second) edge_vec.push_back(e);

    std::sort(edge_vec.begin(), edge_vec.end(), edge_idpair_cmp);
    edge_vec.erase(std::unique(edge_vec.begin(), edge_vec.end()), edge_vec.end());

    for (auto& e : edge_vec) {
        v_num = std::max(v_num, e.first);
        v_num = std::max(v_num, e.second);
    }
    v_num++;
    e_num = (long long)edge_vec.size();

    graph.resize(v_num);

    for (auto& e : edge_vec) graph[e.first].add(e.second);

    printf("v_num=%d e_num=%lld\n", v_num, e_num);
}

void RoaringDominanceGraph::create_dominance_graph() {
    dominance_adjlist.resize(v_num);
    for (auto u = 0; u < v_num; u++) {
        for (auto iter = graph[u].begin(); iter != graph[u].end(); iter++) {
            int v = *iter;
            if (iter == graph[u].begin()) dominance_adjlist[u] = graph[v];
            else {
                dominance_adjlist[u] = dominance_adjlist[u] & graph[v];
            }
        }
    }
}

long long RoaringDominanceGraph::stat() {
    long long res = 0;
    for (int u = 0; u < v_num; u++) {
        res += dominance_adjlist[u].cardinality();
    }
    return res;
}