#include"graph.hpp"

void time_counter::start() {
    // t_start = chrono::steady_clock::now();
    t_start = chrono::high_resolution_clock::now();
}

void time_counter::stop() {
    // t_end = chrono::steady_clock::now();
    t_end = chrono::high_resolution_clock::now();
    t_cnt += chrono::duration_cast<chrono::nanoseconds>(t_end - t_start).count();
}

void time_counter::print(string s) {
    if (t_cnt < 1000) printf("Time used for %s: %llu ns.\n", s.c_str(), t_cnt);
    else if (t_cnt < 1000000) printf("Time used for %s: %.3f us.\n", s.c_str(), (float) t_cnt / 1000);
	else printf("Time used for %s: %.3f ms.\n", s.c_str(), (float) t_cnt / 1000000);
    // else if (t_cnt < (ull) 1000000000) printf("Time used for %s: %.3f ms.\n", s.c_str(), (float) t_cnt / 1000000);
    // else printf("Time used for %s: %.3f s.\n", s.c_str(), (float) t_cnt / (float) 1000000000);
}

void time_counter::clean() {
    t_cnt = 0;
}

Graph::Graph(const string graphfile, bool vertex_rehash) {
    bool has_zero = vertex_rehash ? true : false;
	vertex_num = 0;
	edge_num = 0;
	FILE *fp = fopen(graphfile.c_str(), "r");
	if (fp == NULL) {
        std::cout << "fail to open " << graphfile << std::endl;
    }
	vector<pair<node, node>> edge_list;
	unordered_map<ull, int> vertex_hash_map;

    char line[512];
    while (fgets(line, 512, fp) != NULL) {
        if (line[0] == '#' || line[0] == '%') continue;
        ull u = 0, v = 0;
        const char *c = line;
        while (isdigit(*c))
            u = (u << 1) + (u << 3) + (*c++ - 48);
        c++;
        while (isdigit(*c))
            v = (v << 1) + (v << 3) + (*c++ - 48);

		if (u == v) continue;
		if (vertex_rehash) {
			if (vertex_hash_map.count(u) == 0)
				vertex_hash_map[u] = vertex_num++;
			if (vertex_hash_map.count(v) == 0)
				vertex_hash_map[v] = vertex_num++;
			u = vertex_hash_map[u];
			v = vertex_hash_map[v];
		}
		else {
			if (u == 0 || v == 0) {
				has_zero = true;
			}
			if (u > vertex_num) vertex_num = u;
			if (v > vertex_num) vertex_num = v;
		}
        edge_list.push_back({(node) u, (node) v});
    }    
    fclose(fp);

	if (has_zero) vertex_num++;
    printf("Vertex num: %lu.\n", vertex_num);
    vector<vector<node>> adj_list(vertex_num);  
	for (auto e : edge_list) {
		if (has_zero) {
			adj_list[e.first].push_back(e.second);
			adj_list[e.second].push_back(e.first);
		}
		else {
			adj_list[e.first-1].push_back(e.second-1);
			adj_list[e.second-1].push_back(e.first-1);
		}
	}
    vector<pair<node, node>>().swap(edge_list);
	for (int i = 0; i < vertex_num; ++i){
		if (!adj_list[i].empty()) {
			sort(adj_list[i].begin(), adj_list[i].end());
			vector<node> tmp_neis(adj_list[i]);
			adj_list[i].clear();
			node prev = -1;
			for (auto j : tmp_neis) {
				if (j == prev) continue;
				prev = j;
				adj_list[i].push_back(j);
			}
			edge_num += adj_list[i].size();
		} 
	}
	
    csr_vlist.reserve(vertex_num + 1);
    csr_elist.reserve(edge_num);
    for (size_t i = 0; i < vertex_num; i++) {
        csr_vlist.push_back(csr_elist.size());
        csr_elist.insert(csr_elist.end(), adj_list[i].begin(), adj_list[i].end());
    }
    csr_vlist.push_back(edge_num);
    vector<vector<node>>().swap(adj_list);

	printf("Number of nodes: %lu, number of edges: %lu, size of adj-list: %.3f MB!\n", 
			vertex_num, edge_num, (float)(edge_num + vertex_num) * sizeof(node) / (1<<20));
}

Graph::Graph(const string csr_vlist_binfile, const string csr_elist_binfile) {
    ifstream input_csr_vlist(csr_vlist_binfile, ios::binary);
    if (!input_csr_vlist.is_open()) {
        cerr << "Unable to open csr vlist binfile from " << csr_vlist_binfile << endl;
        return;
    }
    input_csr_vlist.seekg(0, ios::end);
    streamsize size = input_csr_vlist.tellg();
    input_csr_vlist.seekg(0, ios::beg);
    csr_vlist.resize(size / sizeof(int));
    input_csr_vlist.read(reinterpret_cast<char*>(csr_vlist.data()), size);
    input_csr_vlist.close();
    vertex_num = csr_vlist.size() - 1;

    ifstream input_csr_elist(csr_elist_binfile, ios::binary);
    if (!input_csr_elist.is_open()) {
        cerr << "Unable to open csr elist binfile from " << csr_elist_binfile << endl;
        return;
    }
    input_csr_elist.seekg(0, ios::end);
    size = input_csr_elist.tellg();
    input_csr_elist.seekg(0, ios::beg);
    csr_elist.resize(size / sizeof(node));
    input_csr_elist.read(reinterpret_cast<char*>(csr_elist.data()), size);
    input_csr_elist.close();
    edge_num = csr_elist.size();
    printf("Has read graph! #Vertices: %lu, #Edges: %lu.\n", vertex_num, edge_num);
}

bool Graph::has_directed_edge(node u, node v) const {
    size_t ptr = lower_bound(csr_elist.begin() + csr_vlist[u], csr_elist.begin() + csr_vlist[u+1], v) - csr_elist.begin();
    return ptr < csr_vlist[u+1] && csr_elist[ptr] == v;
}

ull Graph::cnt_common_neighbors(node u, node v) const {
	int u_ind = csr_vlist[u], v_ind = csr_vlist[v];
	ull ans = 0;
	while(u_ind < csr_vlist[u+1] && v_ind < csr_vlist[v+1]) {
		// __cnt++;
		if (csr_elist[u_ind] == csr_elist[v_ind]) {
			ans++;
			u_ind++;
			v_ind++;
		}
		else if (csr_elist[u_ind] < csr_elist[v_ind]) u_ind++;
		else v_ind++;
	}
	return ans;
}

ull Graph::conditional_cnt_common_neighbor(node u, node v, node mu) const {
	int u_ind = csr_vlist[u], v_ind = csr_vlist[v];
	ull ans = 0;
	while(u_ind < csr_vlist[u+1] && v_ind < csr_vlist[v+1]) {
		// __cnt++;
		if (csr_elist[u_ind] < mu) u_ind++;
		else if (csr_elist[v_ind] < mu) v_ind++;
		else if (csr_elist[u_ind] == csr_elist[v_ind]) {
			ans++;
			u_ind++;
			v_ind++;
		}
		else if (csr_elist[u_ind] < csr_elist[v_ind]) u_ind++;
		else v_ind++;
	}
	return ans;
}

void Graph::get_common_neighbors(node u, node v, vector<node>& res) const {
	res.clear();
	int u_ind = csr_vlist[u], v_ind = csr_elist[v];
	while(u_ind < csr_vlist[u+1] && v_ind < csr_vlist[v+1]) {
		if (csr_elist[u_ind] == csr_elist[v_ind]) {
			res.emplace_back(csr_elist[u_ind]);
			u_ind++;
			v_ind++;
		}
		else if (csr_elist[u_ind] < csr_elist[v_ind]) u_ind++;
		else v_ind++;
	}
}

void Graph::create_dag(){
	vector<vector<node>> adj_list(vertex_num);
	for(int i = 0; i < vertex_num; ++i) {
		for (int j = csr_vlist[i]; j < csr_vlist[i+1]; ++j) {
			if (i > csr_elist[j]) adj_list[i].push_back(csr_elist[j]);
		}	
		if (!adj_list[i].empty()) sort(adj_list[i].begin(), adj_list[i].end());
	}
	int cnt_edge = 0;
	for (int i = 0; i < vertex_num; ++i) {
		csr_vlist[i] = cnt_edge;
		for (auto u : adj_list[i]) {
			csr_elist[cnt_edge++] = u;
		}
	}
	csr_vlist[vertex_num] = cnt_edge;
}

void Graph::get_common_neighbors(node u, const vector<node> &P, vector<node> &res) const {
	int u_ind = csr_vlist[u], v_ind = 0;
	while(u_ind < csr_vlist[u+1] && v_ind < P.size()) {
		if (csr_elist[u_ind] == P[v_ind]) {
			res.emplace_back(csr_elist[u_ind]);
			u_ind++;
			v_ind++;
		}
		else if (csr_elist[u_ind] < P[v_ind]) u_ind++;
		else v_ind++;
	}	
}

void Graph::get_common_neighbors(const vector<node> &nodes, vector<node> &res) const {
	res.clear();
	vector<node> tmp_res;
	tmp_res.reserve(get_degree(nodes[0]));
	get_neighbors(nodes[0], tmp_res);
	for (auto u : nodes) {
		if (u == nodes[0]) continue;
		get_common_neighbors(u, tmp_res, res);
		swap(tmp_res, res);
		res.clear();
	}
	swap(tmp_res, res);
	vector<node>().swap(tmp_res);
}

ull Graph::cnt_common_neighbors(node u, const node* nodes, int size_node) const {
	int u_ind = csr_vlist[u], v_ind = 0;
	ull ans = 0;
	while (u_ind < csr_vlist[u+1] && v_ind < size_node) {
		if (csr_elist[u_ind] == nodes[v_ind]) {
			ans++;
			u_ind++;
			v_ind++;
		}
		else if (csr_elist[u_ind] < nodes[v_ind]) u_ind++;
		else v_ind++;
	}
	return ans;
} 

ull Graph::get_common_neighbors(node u, const node* nodes, int size_node, node* res) const {
	int u_ind = csr_vlist[u], v_ind = 0;
	ull cnt = 0;
	while (u_ind < csr_vlist[u+1] && v_ind < size_node) {
		if (csr_elist[u_ind] == nodes[v_ind]) {
			res[cnt++] = nodes[v_ind];
			u_ind++;
			v_ind++;
		}
		else if (csr_elist[u_ind] < nodes[v_ind]) u_ind++;
		else v_ind++;
	}
	return cnt;
}

ull Graph::get_common_neighbors(node u, const vector<pair<node, bool>> &P, vector<pair<node, bool>> &res) const{
	int u_ind = csr_vlist[u], v_ind = 0;
	ull cnt = 0;
	while (u_ind < csr_vlist[u+1] && v_ind < P.size()) {
		if (csr_elist[u_ind] == P[v_ind].first) {
			res.push_back(P[v_ind]);
			if (P[v_ind].second) cnt++;
			u_ind++;
			v_ind++;
		}
		else if (csr_elist[u_ind] < P[v_ind].first) u_ind++;
		else v_ind++;
	}
	return cnt;
}

ull Graph::cnt_common_neighbors(node u, const vector<node> &nodes) const {
	int u_ind = csr_vlist[u], v_ind = 0;
	ull ans = 0;
	while (u_ind < csr_vlist[u+1] && v_ind < nodes.size()) {
		if (csr_elist[u_ind] == nodes[v_ind]) {
			ans++;
			u_ind++;
			v_ind++;
		}
		else if (csr_elist[u_ind] < nodes[v_ind]) u_ind++;
		else v_ind++;
	}
	return ans;	
}

void Graph::get_neighbors(node u, vector<node>& neis) const {
	if (!neis.empty()) neis.clear();
	if (csr_vlist[u+1] == csr_vlist[u]) return;
	neis.insert(neis.begin(), csr_elist.begin() + csr_vlist[u], csr_elist.begin() + csr_vlist[u+1]);
}

const node* Graph::get_neighbors(node u, int &nbr_cnt) const {
	nbr_cnt = csr_vlist[u+1] - csr_vlist[u];
	return csr_elist.data() + csr_vlist[u];
}

const node* Graph::get_csr_elist() const {
	return csr_elist.data();
}

node Graph::get_one_neighbor(node u, int k) const {
	return csr_elist[csr_vlist[u] + k];
}

int Graph::get_degree(node u) const {
	return csr_vlist[u+1] - csr_vlist[u];
}

size_t Graph::get_edge_num() const{
	return edge_num;
}

size_t Graph::get_vertex_num() const{
	return vertex_num;
}

int Graph::summary_degree() {
	unordered_map<int, int> degree_cnt;
	int max_degree = 0;
	for (node v = 0; v < vertex_num; ++v) {
		int degree = get_degree(v);
		degree_cnt[degree]++;
		max_degree = max(max_degree, degree);
	}
	for (int i = 0; i < max_degree; ++i) {
		if (degree_cnt.count(i)) 
			printf("Degree %d: %d!\n", i, degree_cnt[i]);
	}
	return max_degree;
}

void Graph::reorder(vector<int> &labels){
	vector<bool> tmp(vertex_num, false);
	vector<vector<node>> adj_list(vertex_num);
	for(int i = 0; i < vertex_num; ++i) {
		if (tmp[labels[i]]) printf("Error on node %d! Already has node with label %d!\n", i, labels[i]);
		else tmp[labels[i]] = true;
		for (int j = csr_vlist[i]; j < csr_vlist[i+1]; ++j) {
			adj_list[labels[i]].push_back(labels[csr_elist[j]]);
		}	
		if (!adj_list[labels[i]].empty()) sort(adj_list[labels[i]].begin(), adj_list[labels[i]].end());
	}
	int cnt_edge = 0;
	for (int i = 0; i < vertex_num; ++i) {
		csr_vlist[i] = cnt_edge;
		for (auto u : adj_list[i]) {
			csr_elist[cnt_edge++] = u;
		}
	}
	csr_vlist[vertex_num] = cnt_edge;
	edge_num = cnt_edge;
	for (int i = 0; i < vertex_num; ++i) {
	    vector<node>().swap(adj_list[i]);
	}
	vector<vector<node>>().swap(adj_list);
}

void Graph::save(string path) {
	ofstream out(path);
	for (int i = 0; i < vertex_num; i++) {
		for (int j = csr_vlist[i]; j < csr_vlist[i+1]; j++) {
			if (i < csr_elist[j]) out << i  << " " << csr_elist[j]  << endl;
		}
	}
	out.close();
}

void Graph::save_as_binfile(string csr_vlist_binfile, string csr_elist_binfile) {
	ofstream out_vlist(csr_vlist_binfile, ios::binary);
	out_vlist.write((char*)csr_vlist.data(), sizeof(int) * (vertex_num + 1));
	out_vlist.close();

	ofstream out_elist(csr_elist_binfile, ios::binary);
	out_elist.write((char*)csr_elist.data(), sizeof(int) * edge_num);
	out_elist.close();
}

// Algorithms.

ull Graph::cnt_tri_merge() const {
	ull res = 0;
	for (int i = 0; i < vertex_num; ++i) {
		if (csr_vlist[i+1] == csr_vlist[i]) continue;
		for (size_t j = csr_vlist[i]; j < csr_vlist[i+1]; ++j) {
			res += cnt_common_neighbors(i, csr_elist[j]);
		}
	}
	return res;
}

ull Graph::create_dominance_graph(vector<vector<node>> &res) const {
	ull ans = 0;
	vector<node> curr_res;
	vector<node> next_res;
	res.resize(vertex_num);
	for (node u = 0; u < vertex_num; u++) {
		int deg_u = csr_vlist[u+1] - csr_vlist[u];
		if (deg_u == 0) {
			continue;
		}
		else if (deg_u == 1) {
			node v = csr_elist[csr_vlist[u]];
			ans += csr_vlist[v+1] - csr_vlist[v];
			res[u].insert(res[u].end(), csr_elist.begin() + csr_vlist[v], csr_elist.begin() + csr_vlist[v+1]);
			continue;
		}
		else {
			curr_res.clear();
			next_res.clear();
			for (int j = csr_vlist[u]; j < csr_vlist[u+1]; j++) {
				node v = csr_elist[j];
				if (j == csr_vlist[u]) {
					curr_res.reserve(csr_vlist[v+1] - csr_vlist[v]);
					next_res.reserve(csr_vlist[v+1] - csr_vlist[v]);
					curr_res.insert(curr_res.end(), csr_elist.begin() + csr_vlist[v], csr_elist.begin() + csr_vlist[v+1]);
				}
				else {
					get_common_neighbors(v, curr_res, next_res);
					curr_res.swap(next_res);
					next_res.clear();
				}
			}
			ans += curr_res.size();
			res[u].insert(res[u].end(), curr_res.begin(), curr_res.end());
		}	
	}
	return ans;
}

ull Graph::create_dominance_graph_cnt(vector<vector<node>> &res) const {
	ull ans = 0;
	res.resize(vertex_num);
	vector<int> cnts(vertex_num, 0);
	vector<node> active;
	for (node u = 0; u < vertex_num; ++u) {
		int deg = csr_vlist[u+1] - csr_vlist[u];
		active.clear();
		fill(cnts.begin(), cnts.end(), 0);
		for (int i = csr_vlist[u]; i < csr_vlist[u+1]; i++) {
		    node v = csr_elist[i];
			for (int j = csr_vlist[v]; j < csr_vlist[v+1]; j++) {
				node w = csr_elist[j];
				if (cnts[w] == 0) active.push_back(w);
				cnts[w]++;
			}
		}
		for (auto v : active) {
			if (cnts[v] >= deg) {
				ans++;
				res[u].push_back(v);
			}
		}
	}
	return ans;
}

ull Graph::combo(ull a, ull b) {
	ull  ans = 1;
	for (ull i = 0; i < b; ++i) {
		ans *= (a-i);
	}
	for (ull i = 1; i <= b; ++i) {
		ans /= i;
	}
	return ans;
}

ull Graph::four_cycle_listing() {
	ull res = 0;
	for (int i = 0; i < vertex_num; ++i) {
		for (int j = csr_vlist[i]; j < csr_vlist[i+1]; ++j) {
			if (csr_elist[j] < i) continue;
			for (int k = csr_vlist[i]; k < csr_vlist[i+1]; ++k) {
				if (csr_elist[k] <= csr_elist[j]) continue;
				ull tmp = conditional_cnt_common_neighbor(csr_elist[j], csr_elist[k], i);
				// ull tmp = cnt_common_neighbors(adj_list[i][j], adj_list[i][k]);
				if (tmp > 1) res += tmp-1;
			}
		}
	}
	return res;
}

ull Graph::four_dimond_listing() {
	ull res = 0;
	for (int i = 0; i < vertex_num; ++i) {
		for (size_t j = csr_vlist[i]; j < csr_vlist[i+1]; ++j) {
			if (csr_elist[j] <= i) continue;
			ull tmp = cnt_common_neighbors(i, csr_elist[j]);
			res += (tmp - 1) * tmp / 2;
		}
	}
	return res;
}

ull Graph::four_clique_listing() {
	ull res = 0;
	vector<node> tmp;
	for (int i = 0; i < vertex_num; ++i) {
		for (size_t j = csr_vlist[i]; j < csr_vlist[i+1]; ++j) {
			get_common_neighbors(i, csr_elist[j], tmp);
			for (auto k : tmp) {
				res += cnt_common_neighbors(k, tmp);
			}
		}
	}
	return res;
}

// ull Graph::maximal_cliques() const {
// 	ull result = 0;
// 	vector<int> origin2deg;
// 	degenracy_order(origin2deg);
// 	printf("degenracy order done\n");
// 	for (int n = 0; n < vertex_num; n++) {
//         vector<node> neis;
//         get_neighbors(n, neis);
// 		vector<node> P;
// 		P.reserve(neis.size());
// 		vector<node> X;
// 		X.reserve(neis.size());
// 		for (auto j : neis) {
// 			if (origin2deg[j] > origin2deg[n]) {
//                     P.push_back(j);
//             }
// 			else X.push_back(j);
// 		}
//         Tomita(P, X, result);
// 	}
// 	return result;
// }

ull Graph::maximal_cliques() const {
	ull result = 0;
	vector<int> DegenOrder;
	degenracy_order(DegenOrder);
	printf("degenracy order done\n");
	vector<bool> visited(vertex_num, false);
	for (auto u : DegenOrder) {
        vector<node> neis;
        get_neighbors(u, neis);
		vector<node> P;
		P.reserve(neis.size());
		vector<node> X;
		X.reserve(neis.size());
		for (auto j : neis) {
			if (visited[j]) {
                    X.push_back(j);
            }
			else P.push_back(j);
		}
		P.shrink_to_fit();
		X.shrink_to_fit();
        Tomita(P, X, result);
		visited[u] = true;
	}
	return result;
}

ull Graph::subgraph_matching(const Graph &q) const {
    ull res = 0;
    vector<node> join_order;
    size_t n = q.get_vertex_num();
    join_order.reserve(n);
    node first_join_node = 0;
    int q_max_deg = q.get_degree(0);
    for (node i = 1; i < n; i++) {
        if (q.get_degree(i) < q_max_deg) {
            q_max_deg = q.get_degree(i);
            first_join_node = i;
        }
    }

    q.get_dfs_order(first_join_node, join_order);
    if (join_order.size() < n) {
        printf("query graph is not connected!\n");
        return res;
    }
	vector<node> inverted_join_order(join_order.size());
	for (int i = 0; i < n; i++) {
		inverted_join_order[join_order[i]] = i;
	}

	vector<vector<node>> join_idx_sequences(n);
	vector<node> neis;
	for (int i = 1; i < n; i++) {
		node curr_join_idx = join_order[i];
		q.get_neighbors(curr_join_idx, neis);
		join_idx_sequences[i].reserve(neis.size());
		for (node v : neis) {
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
    vector<node> partial_matching;
    partial_matching.reserve(n);
	vector<bool> partial_matching_flag(vertex_num, false);
    // int _per_cnt = (vertex_num - 1) / 100 + 1, _cnt = 0;
    for (node u = 0; u < vertex_num; u++) {
		if (res > SM_RES_SIZE) break;
        // if (u % _per_cnt == 0){
        //     printf("\rMatching Process: [%d/100].", ++_cnt);
        //     fflush(stdout);
        // }
        if (get_degree(u) < q_max_deg) continue;
        partial_matching.push_back(u);
		partial_matching_flag[u] = true;
        subgraph_matching_helper(q, partial_matching, partial_matching_flag, join_idx_sequences, res);
		partial_matching_flag[u] = false;
        partial_matching.pop_back();
        partial_matching.clear();
    }
    // printf("\rMatching Process: [100/100].\n");
    return res;
}

void Graph::bfs(node source, vector<node> &parents) const {
	vector<node> curr_frontier, next_frontier;
	curr_frontier.reserve(vertex_num);
	next_frontier.reserve(vertex_num);
	parents.clear();
	parents.resize(vertex_num, -1);
	next_frontier.push_back(source);
	while(!next_frontier.empty()) {
		curr_frontier.swap(next_frontier);
		next_frontier.clear();
		for (node u : curr_frontier) {
			for (int i = csr_vlist[u]; i < csr_vlist[u+1]; i++) {
				node v = csr_elist[i];
				if (parents[v] == -1) {
					parents[v] = u;
					next_frontier.push_back(v);
				}
			}
		}
	}
}

void Graph::core_decomposition(vector<int> &core_numbers) const {
	core_numbers.clear();
    core_numbers.resize(vertex_num);
    vector<pair<node, int>> degs;
    degs.reserve(edge_num);
    for (node u = 0; u < vertex_num; u++) {
        core_numbers[u] = csr_vlist[u+1] - csr_vlist[u];
        degs.push_back({u, core_numbers[u]});
    }

    make_heap(degs.begin(), degs.end(), [](const pair<node, int>& a, const pair<node, int>& b)
    	{ return a.second > b.second; });

    while (!degs.empty()) {
        pop_heap(degs.begin(), degs.end(), [](const pair<node, int>& a, const pair<node, int>& b)
    		{ return a.second > b.second; });
        node u = degs.back().first;
        int _core_number = degs.back().second;
        degs.pop_back();
        if (core_numbers[u] < _core_number) continue;
        for (int i = csr_vlist[u]; i < csr_vlist[u+1]; i++) {
            node v = csr_elist[i];
            if (core_numbers[v] <= core_numbers[u]) continue;
            core_numbers[v]--;
            degs.push_back({v, core_numbers[v]});
            push_heap(degs.begin(), degs.end(), [](const pair<node, int>& a, const pair<node, int>& b)
    			{ return a.second > b.second; });
        }
    }
}

void Graph::degenracy_order(vector<int> &degen_order) const {
	vector<int> deg(vertex_num);
    int md = 0;
    for (int i = 0; i < vertex_num; ++i) {
        deg[i] = csr_vlist[i+1] - csr_vlist[i];
        md = std::max(md, deg[i]);
    }

    vector<int> bin(md + 1);
    for (int i = 0; i <= md; ++i) bin[i] = 0;
    for (int i = 0; i < vertex_num; ++i) bin[deg[i]]++;

    int start = 0;
    for (int i = 0; i <= md; ++i) {
        int num = bin[i];
        bin[i] = start;
        start += num;
    }

    vector<int> vert(vertex_num), pos(vertex_num);
    for (int i = 0; i < vertex_num; ++i) {
        pos[i] = bin[deg[i]];
        vert[pos[i]] = i;
        bin[deg[i]]++;
    }
    for (int i = md; i > 0; --i) bin[i] = bin[i - 1];
    bin[0] = 0;

    degen_order.reserve(vertex_num);
    int degeneracy = 0;
    for (int i = 0; i < vertex_num; ++i) {
        int v = vert[i];
        degen_order.push_back(v);
        degeneracy = std::max(degeneracy, deg[v]);
        for(auto iter = csr_vlist[v]; iter < csr_vlist[v+1]; iter++) {
            int u = csr_elist[iter];
            if (deg[u] > deg[v]) {
                int du = deg[u], pu = pos[u];
                int pw = bin[du], w = vert[pw];
                if (u != w) {
                    pos[u] = pw; vert[pu] = w;
                    pos[w] = pu; vert[pw] = u;
                }
                bin[du]++;
                deg[u]--;
            }
        }
    }
    
    printf("degeneracy=%d\n", degeneracy);
}

void Graph::dfs_helper(node u, vector<bool> &visited, vector<int> &new2origin) const {
    visited[u] = true;
    new2origin.emplace_back(u);
    for (size_t i = csr_vlist[u]; i < csr_vlist[u+1]; i++) {
        node v = csr_elist[i];
        if (visited[v] == false) dfs_helper(v, visited, new2origin);
    }
}

void Graph::get_dfs_order(node u, vector<int> &new2origin) const {
    vector<bool> visited(vertex_num, false);
    new2origin.reserve(vertex_num);
    dfs_helper(u, visited, new2origin);
}

void Graph::subgraph_matching_helper(const Graph &q, vector<node> &partial_matching, vector<bool> &partial_matching_flag, vector<vector<node>> &join_idx_sqeuences, ull &res) const {
    vector<node> neis;
    vector<node> join_idx_sequence = join_idx_sqeuences[partial_matching.size()];
    if (join_idx_sequence.empty()) return;

	neis.clear();
	for (auto join_idx : join_idx_sequence) {
		neis.emplace_back(partial_matching[join_idx]);
	}
	vector<node> candidates;
	node min_degree_join_vertex = neis[0];
	int min_degree_join = get_degree(min_degree_join_vertex);
	for (auto v : neis) {
		int degree = get_degree(v);
		if (degree < min_degree_join) {
			min_degree_join = degree;
			min_degree_join_vertex = v;
		}
	}
	candidates.reserve(min_degree_join);

    if (join_idx_sequence.size() == 1) {
		get_neighbors(min_degree_join_vertex, candidates);
    }
    else {
        if (partial_matching.size() == q.get_vertex_num() - 1) {
			get_common_neighbors(neis, candidates);
			res += candidates.size();
			// for (auto v : partial_matching) {
            //     if (find(candidates.begin(), candidates.end(), v) != candidates.end()) res--;
            // }
			for (auto v : candidates) 
				if (partial_matching_flag[v]) res--;
			return;
        }
        else {
			get_common_neighbors(neis, candidates);
        }
    }

    for (auto v : candidates) {
		if (res > SM_RES_SIZE) return;
		// bool is_duplicate = false;
		// for (auto u : partial_matching) {
		// 	if (u == v) {
		// 		is_duplicate = true;
		// 		break;
		// 	}
		// }
		// if (is_duplicate) continue;
		if (partial_matching_flag[v]) continue;
        // if (get_degree(v) < q.get_degree(curr_join_idx)) continue;
        partial_matching.push_back(v);
		partial_matching_flag[v] = true;
        subgraph_matching_helper(q, partial_matching, partial_matching_flag, join_idx_sqeuences, res);
		partial_matching_flag[v] = false;
        partial_matching.pop_back();
    }
    return;
}

void Graph::Tomita(vector<node> &P, vector<node> &X, ull &res) const {
    if (P.empty()) {
		if (X.empty()) res++;
		return;
	}
    // node u = SelectPivot(g, P);
	node u = P[0];
	int max_intersect = 0;
	for (auto v : P) {
		int intersect = cnt_common_neighbors(v, P);
		if (intersect > max_intersect) {
			max_intersect = intersect;
			u = v;
		}
	}

	int iter_p = 0;
	int iter_u = csr_vlist[u];
	int ps = P.size();
	int xs = X.size();

	while (iter_p != ps) {
		if (iter_u == csr_vlist[u+1] || P[iter_p] < csr_elist[iter_u]) {
			int v = P[iter_p];
			int gvs = get_degree(v);
			vector<node> NP;
			NP.reserve(min(ps, gvs));
			vector<node> NX;
			NX.reserve(min(xs, gvs));
			get_common_neighbors(v, X, NX);
			get_common_neighbors(v, P, NP);
            // printf("v: %d!\n",v);
			Tomita(NP, NX, res);
			P.erase(P.begin()+iter_p);
			X.insert(lower_bound(X.begin(), X.end(), v), v);
			xs++;
			ps--;
		}
		else if (P[iter_p] == csr_elist[iter_u]) {
            iter_p++;
            iter_u++;
        }
        else iter_u++;
	}
}