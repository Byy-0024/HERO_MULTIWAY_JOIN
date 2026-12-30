#include "bitpack_dominance_graph.hpp"

BPDominanceGraph::BPDominanceGraph()
{
    v_num = 0;
    e_num = 0;
    align_malloc((void**)&pool_base, 32, sizeof(int) * PACK_NODE_POOL_SIZE);
    align_malloc((void**)&pool_state, 32, sizeof(PackState) * PACK_NODE_POOL_SIZE);
    align_malloc((void**)&set_pool_base, 32, sizeof(int) * PACK_NODE_POOL_SIZE);
    align_malloc((void**)&set_pool_state, 32, sizeof(PackState) * PACK_NODE_POOL_SIZE);
}

BPDominanceGraph::~BPDominanceGraph()
{
    free(pool_state);
    free(pool_base);
    free(set_pool_state);
    free(set_pool_base);
}

void BPDominanceGraph::build(const EdgeVector& _e_v)
{
    EdgeVector rev_edge_vec;
    rev_edge_vec.reserve(_e_v.size() / 2);
    edge_vec.reserve(_e_v.size() / 2);

    for (const auto& e : _e_v) {
        if (e.first < e.second) {
            v_num = std::max(v_num, e.second);
            edge_vec.push_back(e);
            rev_edge_vec.push_back(e);        
        } else if (e.first > e.second) {
            v_num = std::max(v_num, e.first);
            edge_vec.push_back(e);
            rev_edge_vec.push_back(e);
        }
    }
    v_num++;

    std::sort(edge_vec.begin(), edge_vec.end(), edge_idpair_cmp);
    edge_vec.erase(std::unique(edge_vec.begin(), edge_vec.end()), edge_vec.end());
    std::sort(rev_edge_vec.begin(), rev_edge_vec.end(), edge_idpair_cmp);
    rev_edge_vec.erase(std::unique(rev_edge_vec.begin(), rev_edge_vec.end()), rev_edge_vec.end());
    
    e_num = (long long)edge_vec.size();

    graph.resize(v_num);
     
    int cur_packnode_idx = -1;
    int prev_u = -1;
    for (auto& e : rev_edge_vec) {
        PackBase v_base = (e.second >> PACK_SHIFT);
        PackState v_bit = ((PackState)1 << (e.second & PACK_MASK));
        if (e.first != prev_u) {
            prev_u = e.first;            
            graph[e.first].start = ++cur_packnode_idx;
            graph[e.first].deg++;
            pool_base[cur_packnode_idx] = v_base;
            pool_state[cur_packnode_idx] = v_bit;
        } else {            
            if (pool_base[cur_packnode_idx] == v_base) {
                pool_state[cur_packnode_idx] |= v_bit;
            } else {
                graph[e.first].deg++;
                pool_base[++cur_packnode_idx] = v_base;
                pool_state[cur_packnode_idx] = v_bit;
            }
        }
    }
    cur_packnode_idx++;

    double comp_ratio = (double)cur_packnode_idx / e_num;
    printf("comp_ratio=%d/%lld, %.4f\n", cur_packnode_idx, e_num, comp_ratio);
}

void BPDominanceGraph::create_dominance_graph()
{
    dominance_graph.resize(v_num);
    int uid = 0;
    for (UVertex &u : graph) {
        bool is_first_nei = true;
        UVertex curr_set, next_set;
        for (int ptr = u.start; ptr < u.start + u.deg; ptr++) {
            int base = pool_base[ptr];
            PackState state = pool_state[ptr];
            int _v_high = base << PACK_SHIFT;
            while (state) {
                int _v = _v_high | __builtin_ctz(state);
                state &= (state - 1);
                auto v = graph[_v];
                if (is_first_nei) {
                    memcpy(set_pool_base, pool_base + v.start, sizeof(int) * v.deg);
                    memcpy(set_pool_state, pool_state + v.start, sizeof(PackState) * v.deg);
                    is_first_nei = false;
                    curr_set = UVertex(0, v.deg);
                    next_set = UVertex(v.deg, 0);
                    continue;
                }
                else {
#if SIMD_STATE == 2
                    next_set.deg = bp_intersect_scalar2x(pool_base + v.start, pool_state + v.start, v.deg,
                            set_pool_base + curr_set.start, set_pool_state + curr_set.start, curr_set.deg, set_pool_base + next_set.start, set_pool_state + next_set.start);        
#elif SIMD_STATE == 4
#if SIMD_MODE == 0
                    next_set.deg = bp_intersect_simd4x(pool_base + v.start, pool_state + v.start, v.deg,
                            set_pool_base + curr_set.start, set_pool_state + curr_set.start, curr_set.deg, set_pool_base + next_set.start, set_pool_state + next_set.start);
#else
                    next_set.deg = bp_intersect_filter_simd4x(pool_base + v.start, pool_state + v.start, v.deg,
                            set_pool_base + curr_set.start, set_pool_state + curr_set.start, curr_set.deg, set_pool_base + next_set.start, set_pool_state + next_set.start);
#endif
#else
                    next_set.deg = bp_intersect(pool_base + v.start, pool_state + v.start, v.deg,
                            set_pool_base + curr_set.start, set_pool_state + curr_set.start, curr_set.deg, set_pool_base + next_set.start, set_pool_state + next_set.start);        
#endif
                    curr_set.start = next_set.start;
                    curr_set.deg = next_set.deg;
                    next_set.start = curr_set.start + curr_set.deg;
                }

            }
        }
        dominance_graph[uid].reserve(32 * curr_set.deg);
        // memcpy(dg_pool_base + curr.start, set_pool_base + curr_set.start, curr_set.deg * sizeof(int));
        // memcpy(dg_pool_state + curr.start, set_pool_state + curr_set.start, curr_set.deg * sizeof(PackState));
        for (int i = 0; i < curr_set.deg; i++) {
            int v_high = set_pool_base[curr_set.start + i] << PACK_SHIFT;
            PackState v_state = set_pool_state[curr_set.start + i];
            while (v_state) {
                int v = v_high | __builtin_popcount(v_state);
                v_state &= (v_state - 1);
                dominance_graph[uid].emplace_back(v);
            }
        }
        dominance_graph[uid].shrink_to_fit();
        uid++;
    }
}

long long BPDominanceGraph::stat() {
    long long res = 0;
    for (auto u : dominance_graph) {
        res += u.size();
    }
    return res;
}