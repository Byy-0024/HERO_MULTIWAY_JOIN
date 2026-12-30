#include "roaring_subgraph_match.hpp"

RoaringSubgraphMatch::RoaringSubgraphMatch()
{
    v_num = 0;
    e_num = 0;
    match_num = 0;
}

void RoaringSubgraphMatch::build(const EdgeVector& _e_v)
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

void RoaringSubgraphMatch::gen_join_order(int u, std::vector<std::vector<int>>& q_edge_list,
            std::vector<int>& visited, std::vector<int>& join_order)
{
    visited[u] = 1;
    join_order.push_back(u);
    auto& nbrs = q_edge_list[u];
    for (auto v : nbrs)
        if (visited[v] == 0)
            gen_join_order(v, q_edge_list, visited, join_order);           
}

void RoaringSubgraphMatch::match_helper(std::vector<std::vector<int>>& q_edge_list, std::vector<int> &partial_matching, std::vector<std::vector<int>> &join_idx_sequences)
{
    std::vector<int> neis;
    std::vector<int> join_idx_sequence = join_idx_sequences[partial_matching.size()];
    if (join_idx_sequence.empty()) return;

	neis.clear();
	for (auto join_idx : join_idx_sequence) {
		neis.emplace_back(partial_matching[join_idx]);
	}
	Roaring candidates;

    if (join_idx_sequence.size() == 1) {
        candidates = graph[neis[0]];
    }
    else {
        if (partial_matching.size() == q_edge_list.size() - 1) {
            for (int u : neis) {
                if (u == neis[0]) candidates = graph[u];
                else candidates = candidates & graph[u];
            }
			match_num += candidates.cardinality();
			for (auto v : partial_matching) {
                if (candidates.contains(v)) match_num--;
            }
			return;
        }
        else {
            for (int u : neis) {
                if (u == neis[0]) candidates = graph[u];
                else candidates = candidates & graph[u];
            }
        }
    }

    for (auto v : candidates) {
		if (match_num > SM_RES_SIZE) return;
		bool is_duplicate = false;
		for (auto u : partial_matching) {
			if (u == v) {
				is_duplicate = true;
				break;
			}
		}
		if (is_duplicate) continue;
        // if (get_degree(v) < q.get_degree(curr_join_idx)) continue;
        partial_matching.push_back(v);
        match_helper(q_edge_list, partial_matching, join_idx_sequences);
        partial_matching.pop_back();
    }
    return;
}

long long RoaringSubgraphMatch::match(std::vector<std::vector<int>> &q_edge_list) {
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


    // vector<vector<node>> inter_res(n);
    // unordered_set<node> partial_matching;
    std::vector<int> partial_matching;
    partial_matching.reserve(n);
	std::vector<bool> partial_matching_flag(v_num, false);
    // int _per_cnt = (vertex_num - 1) / 100 + 1, _cnt = 0;
    for (int u = 0; u < v_num; u++) {
		if (match_num > SM_RES_SIZE) break;
        // if (u % _per_cnt == 0){
        //     printf("\rMatching Process: [%d/100].", ++_cnt);
        //     fflush(stdout);
        // }
        if (graph[u].cardinality() < q_max_deg) continue;
        partial_matching.push_back(u);
		partial_matching_flag[u] = true;
        match_helper(q_edge_list, partial_matching, join_idx_sequences);
		partial_matching_flag[u] = false;
        partial_matching.pop_back();
        partial_matching.clear();
    }
    // printf("\rMatching Process: [100/100].\n");
    return match_num;
}