#include "bitpack_subgraph_match.hpp"

BPSubGraphMatch::BPSubGraphMatch() {
    v_num = 0;
    e_num = 0; 
    match_num = 0;
    align_malloc((void**)&pool_base, 32, sizeof(int) * PACK_NODE_POOL_SIZE);
    align_malloc((void**)&pool_state, 32, sizeof(PackState) * PACK_NODE_POOL_SIZE);
    align_malloc((void**)&candidate_pool_base, 32, sizeof(int) * PACK_NODE_POOL_SIZE);
    align_malloc((void**)&candidate_pool_state, 32, sizeof(PackState) * PACK_NODE_POOL_SIZE);
    align_malloc((void**)&set_pool_base, 32, sizeof(int) * PACK_NODE_POOL_SIZE);
    align_malloc((void**)&set_pool_state, 32, sizeof(PackState) * PACK_NODE_POOL_SIZE);
}

BPSubGraphMatch::~BPSubGraphMatch() {
    free(pool_base);
    free(pool_state);
    free(candidate_pool_base);
    free(candidate_pool_state);
    free(set_pool_base);
    free(set_pool_state);
}

void BPSubGraphMatch::build(const EdgeVector& _e_v)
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
    degs.resize(v_num, 0);

    int cur_packnode_idx = -1;
    int prev_u = -1;
    for (auto& e : edge_vec) {
        degs[e.first]++;
        int v_base = (e.second >> PACK_SHIFT);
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

void BPSubGraphMatch::gen_join_order(int u, std::vector<std::vector<int>>& q_edge_list, std::vector<int>& visited, std::vector<int>& join_order)
{
    visited[u] = 1;
    join_order.push_back(u);
    auto& nbrs = q_edge_list[u];
    for (auto v : nbrs)
        if (visited[v] == 0)
            gen_join_order(v, q_edge_list, visited, join_order);           
}

void BPSubGraphMatch::match_helper(std::vector<std::vector<int>>& q_edge_list, std::vector<int> &partial_matching, std::vector<bool> &partial_matching_flag, std::vector<std::vector<int>> &join_idx_sequences) 
{
    std::vector<int> neis;
    std::vector<int> join_idx_sequence = join_idx_sequences[partial_matching.size()];
    if (join_idx_sequence.empty()) return;

	for (auto join_idx : join_idx_sequence) {
		neis.emplace_back(partial_matching[join_idx]);
	}
    

    UVertex curr_candidates;
    if (join_idx_sequence.size() == 1) {
        UVertex uu = graph[neis[0]];
        curr_candidates.start = candidates.back().start + candidates.back().deg;
        curr_candidates.deg = uu.deg;
        memcpy(candidate_pool_base + curr_candidates.start, pool_base + uu.start, uu.deg * sizeof(int));
        memcpy(candidate_pool_state + curr_candidates.start, pool_state + uu.start, uu.deg * sizeof(PackState));
    }
    else {
        if (partial_matching.size() == q_edge_list.size() - 1) {
            UVertex curr_set, next_set;
            for (int u : neis) {
                UVertex uu = graph[u];
                if (u == neis[0]) {
                    memcpy(set_pool_base, pool_base + uu.start, uu.deg * sizeof(int));
                    memcpy(set_pool_state, pool_state + uu.start, uu.deg * sizeof(PackState));
                    next_set = UVertex(0, uu.deg);
                }
                else {
                    next_set.start = curr_set.start + curr_set.deg;
                    next_set.deg = bp_intersect_filter_simd4x(set_pool_base + curr_set.start, set_pool_state + curr_set.start, curr_set.deg,
                                                pool_base + uu.start, pool_state + uu.start, uu.deg,
                                                set_pool_base + next_set.start, set_pool_state + next_set.start);
                }
                std::swap(curr_set, next_set);
            }
			for (int i = 0; i < curr_set.deg; i++) {
                int v_high = set_pool_base[curr_set.start + i] << PACK_SHIFT;
                PackState v_state = set_pool_state[curr_set.start + i];
                match_num += __builtin_popcount(v_state);
                while (v_state) {
                    int v = v_high | __builtin_ctz(v_state);
                    v_state &= (v_state - 1);
                    if (partial_matching_flag[v]) match_num --;
                }
            }
			return;
        }
        else {
            UVertex curr_set, next_set;
            for (int u : neis) {
                UVertex uu = graph[u];
                if (u == neis[0]) {
                    memcpy(set_pool_base, pool_base + uu.start, uu.deg * sizeof(int));
                    memcpy(set_pool_state, pool_state + uu.start, uu.deg * sizeof(PackState));
                    next_set = UVertex(0, uu.deg);
                }
                else {
                    next_set.start = curr_set.start + curr_set.deg;
                    next_set.deg = bp_intersect_filter_simd4x(set_pool_base + curr_set.start, set_pool_state + curr_set.start, curr_set.deg,
                                                pool_base + uu.start, pool_state + uu.start, uu.deg,
                                                set_pool_base + next_set.start, set_pool_state + next_set.start);
                }
                std::swap(curr_set, next_set);
            }
            curr_candidates.deg = curr_set.deg;
            curr_candidates.start = candidates.back().start + candidates.back().deg;
            memcpy(candidate_pool_base + curr_candidates.start, set_pool_base + curr_set.start, curr_set.deg * sizeof(int));
            memcpy(candidate_pool_state + curr_candidates.start, set_pool_state + curr_set.start, curr_set.deg * sizeof(PackState));
        }
    }

    candidates.emplace_back(curr_candidates);
    for (int i = 0; i < curr_candidates.deg; i++) {
        int u_high = candidate_pool_base[curr_candidates.start + i] << PACK_SHIFT;
        PackState u_state = candidate_pool_state[curr_candidates.start + i];
        while (u_state) {
            if (match_num > SM_RES_SIZE) return;
            int u = u_high | __builtin_ctz(u_state);
            u_state &= (u_state - 1);
            if (partial_matching_flag[u]) continue; 
            partial_matching.push_back(u);
            partial_matching_flag[u] = true;
            match_helper(q_edge_list, partial_matching, partial_matching_flag, join_idx_sequences);
            partial_matching_flag[u] = false;
            partial_matching.pop_back();
        }
    }
    candidates.pop_back();
    return;
}

long long BPSubGraphMatch::match(std::vector<std::vector<int>> &q_edge_list) {
    std::vector<int> join_order;
    size_t n = q_edge_list.size();
    join_order.reserve(n);
    int first_join_node = 0;
    int q_max_deg = q_edge_list[0].size();
    for (int i = 1; i < n; i++) {
        if (q_edge_list[i].size() < q_max_deg) {
            q_max_deg = q_edge_list[i].size();
            first_join_node = i;
        }
    }

    std::vector<int> visited(n, 0);
    gen_join_order(first_join_node, q_edge_list, visited, join_order);
    if (join_order.size() < n) {
        printf("query graph is not connected!\n");
        return match_num;
    }
	std::vector<int> inverted_join_order(join_order.size());
	for (int i = 0; i < n; i++) {
		inverted_join_order[join_order[i]] = i;
	}

	std::vector<std::vector<int>> join_idx_sequences(n);
	for (int i = 1; i < n; i++) {
		int curr_join_idx = join_order[i];
		join_idx_sequences[i].reserve(q_edge_list[curr_join_idx].size());
		for (int v : q_edge_list[curr_join_idx]) {
			if (inverted_join_order[v] < inverted_join_order[curr_join_idx]) join_idx_sequences[i].emplace_back(inverted_join_order[v]);
		}
		join_idx_sequences[i].shrink_to_fit();
	}

	printf("Join length: ");
	for (int i = 1; i < n; i++) {
		printf("%lu ", join_idx_sequences[i].size());
	}
	printf("\n");


    std::vector<int> partial_matching;
    partial_matching.reserve(n);
	std::vector<bool> partial_matching_flag(v_num, false);
    for (int u = 0; u < v_num; u++) {
		if (match_num > SM_RES_SIZE) break;
        // if (degs[u] < q_max_deg) continue;
        partial_matching.push_back(u);
		partial_matching_flag[u] = true;
        candidates.push_back(UVertex(0, 0));
        match_helper(q_edge_list, partial_matching, partial_matching_flag, join_idx_sequences);
        candidates.pop_back();
		partial_matching_flag[u] = false;
        partial_matching.pop_back();
        partial_matching.clear();
    }
    return match_num;
}