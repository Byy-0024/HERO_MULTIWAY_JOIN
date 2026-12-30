#include"SIBTree.hpp"

bool SIB_Tree::empty() {
	return root->val == 0;
}

SIB_Tree_Node* SIB_Tree::get_SIB_Tree_Node(int base, int level) {
	if (level == max_level) {
		return root;
	}
	vector<int> bases(max_level, 0);
	for (int i = level; i < max_level; i++) {
		bases[i] = base >> (6 * (i - level));
	}
	SIB_Tree_Node* res = root;
	for (int i = max_level - 1; i >= level; i--) {
		int curr_base = bases[i];
		int target_bit = curr_base % 64;
		if (res->val & (1ll << target_bit)) {
			int curr_offset = target_bit == 0 ? 0 : __builtin_popcountll(res->val << (64 - target_bit));
			res = res->children[curr_offset];
		}
		else {
			return nullptr;
		}
	}
	return res;
}

void SIB_Tree::insert_leaf(int base) {
	vector<int> bases(max_level, 0);
	for (int i = 0; i < max_level; i++) {
		bases[i] = base >> (6 * i);
	}
	SIB_Tree_Node* curr_tree_node = root;
	for (int i = max_level - 1; i >= 0; i--) {
		int curr_base = bases[i];
		int target_bit = curr_base % 64;
		int curr_offset = target_bit == 0 ? 0 : __builtin_popcountll(curr_tree_node->val << (64 - target_bit));
		if (curr_tree_node->val & (1Ull << target_bit)) {
			curr_tree_node = curr_tree_node->children[curr_offset];
		}
		else {
			curr_tree_node->val |= (1Ull << target_bit);
			curr_tree_node->children.insert(curr_tree_node->children.begin() + curr_offset, new SIB_Tree_Node(curr_base, 0));
			curr_tree_node = curr_tree_node->children[curr_offset];
		}
	}
}

void SIB_Tree::print_tree_bfs() {
	queue<SIB_Tree_Node*> frontiers1, frontiers2;
	frontiers1.push(root);
	int level = max_level;
	while (level > 0) {
		printf("### LEVEL %d: \n", level);
		printf("### ");
		while (!frontiers1.empty()) {
			SIB_Tree_Node* curr_tree_node = frontiers1.front();
			frontiers1.pop();
			printf(" %d ", curr_tree_node->base);
			for (auto &child : curr_tree_node->children) {
				frontiers2.push(child);
			}
		}
		printf("\n");
		level--;
		swap(frontiers1, frontiers2);
		queue<SIB_Tree_Node*>().swap(frontiers2);
	}
}

SIB_Forest::SIB_Forest(const Graph &g) {
    n = g.get_vertex_num();
	int tmp = n;
	max_level = 0;
	while (tmp) {
		max_level++;
		tmp >>= 6; // 64 bits
	}
	inds.resize(n+1);
	multi_level_vals.reserve(g.get_edge_num());
	degrees.resize(n);
	vector<node> curr_neis;
	vector<int> level_cnts(max_level, 0);
	for (node u = 0; u < n; ++u) {
		inds[u] = multi_level_vals.size();
		g.get_neighbors(u, curr_neis);
		degrees[u] = (int) curr_neis.size();
		if (curr_neis.empty()) continue;
		int base = curr_neis[0] >> 6;
		int next_ptr = -1;
		ull val = 0;
		node right_boundary = (base << 6) + 63;
		for (node v : curr_neis) {
			if (v > right_boundary) {
				multi_level_vals.push_back(SIB_Forest_Node(base, next_ptr, val));
				base = v >> 6;
				val = 0;
				right_boundary = (base << 6) + 63;
				level_cnts[0]++;
			}
			val |= static_cast<ull>(1) << (v & 63);
		}
		if (val) {
			multi_level_vals.push_back(SIB_Forest_Node(base, next_ptr, val));
			level_cnts[0]++;
		} 

		int level = 1;
		int left_ptr = inds[u], right_ptr = multi_level_vals.size();
		while (level < max_level) {
		    base = multi_level_vals[left_ptr].base >> 6;
			val = 0;
			right_boundary = (base << 6) + 63;
			next_ptr = left_ptr;
			for (int i = left_ptr; i < right_ptr; ++i) {
				if (multi_level_vals[i].base > right_boundary) {
					multi_level_vals.push_back(SIB_Forest_Node(base, next_ptr, val));
					base = multi_level_vals[i].base >> 6;
					val = 0;
					right_boundary = (base << 6) + 63;
					next_ptr = i;
					level_cnts[level]++;
				}
				val |= static_cast<ull>(1) << (multi_level_vals[i].base & 63);
			}
			if (val) {
				multi_level_vals.push_back(SIB_Forest_Node(base, next_ptr, val));
				level_cnts[level]++;
			}
			left_ptr = right_ptr;
			right_ptr = multi_level_vals.size();
			++level;
		}
	}
	m = multi_level_vals.size();
	inds[n] = m;
	printf("SIB Tree created. vertex num: %d, SIB-Tree node num: %d, max level: %d.\n", n, m, max_level);
	for (int i = 0; i < max_level; ++i) {
		printf("Level %d has %d tree nodes.\n", i, level_cnts[i]);
	}
}

SIB_Forest::SIB_Forest(const Graph &g, bool reduct_one) {
    n = g.get_vertex_num();
	int tmp = n;
	max_level = 0;
	while (tmp) {
		max_level++;
		tmp >>= 6; // 64 bits
	}
	inds.resize(n+1);
	multi_level_vals.reserve(g.get_edge_num());
	degrees.resize(n);
	vector<node> curr_neis;
	vector<int> level_cnts(max_level, 0);
	for (node u = 0; u < n; ++u) {
		inds[u] = multi_level_vals.size();
		g.get_neighbors(u, curr_neis);
		degrees[u] = (int) curr_neis.size();
		if (curr_neis.empty()) continue;
		int base = curr_neis[0] >> 6;
		int next_ptr = -1;
		ull val = 0;
		node right_boundary = (base << 6) + 63;
		for (node v : curr_neis) {
			if (g.get_degree(v)== 1 && reduct_one) continue;
			if (v > right_boundary) {
				// an empty block is not stored: all its neighbours may have been skipped above
				if (val) {
					multi_level_vals.push_back(SIB_Forest_Node(base, next_ptr, val));
					level_cnts[0]++;
				}
				base = v >> 6;
				val = 0;
				right_boundary = (base << 6) + 63;
			}
			val |= static_cast<ull>(1) << (v & 63);
		}
		if (val) {
			multi_level_vals.push_back(SIB_Forest_Node(base, next_ptr, val));
			level_cnts[0]++;
		} 

		int level = 1;
		int left_ptr = inds[u], right_ptr = multi_level_vals.size();
		while (level < max_level) {
		    base = multi_level_vals[left_ptr].base >> 6;
			val = 0;
			right_boundary = (base << 6) + 63;
			next_ptr = left_ptr;
			for (int i = left_ptr; i < right_ptr; ++i) {
				if (multi_level_vals[i].base > right_boundary) {
					multi_level_vals.push_back(SIB_Forest_Node(base, next_ptr, val));
					base = multi_level_vals[i].base >> 6;
					val = 0;
					right_boundary = (base << 6) + 63;
					next_ptr = i;
					level_cnts[level]++;
				}
				val |= static_cast<ull>(1) << (multi_level_vals[i].base & 63);
			}
			if (val) {
				multi_level_vals.push_back(SIB_Forest_Node(base, next_ptr, val));
				level_cnts[level]++;
			}
			left_ptr = right_ptr;
			right_ptr = multi_level_vals.size();
			++level;
		}
	}
	m = multi_level_vals.size();
	inds[n] = m;
	printf("SIB Tree created. vertex num: %d, SIB-Tree node num: %d, max level: %d.\n", n, m, max_level);
	for (int i = 0; i < max_level; ++i) {
		printf("Level %d has %d tree nodes.\n", i, level_cnts[i]);
	}
}

SIB_Forest::~SIB_Forest() {
	vector<int>().swap(inds);
	vector<SIB_Forest_Node>().swap(multi_level_vals);
	vector<int>().swap(degrees);
}

void SIB_Forest::create_tmp_index(int &num_forest_nodes, SIB_Forest_Node* new_vals) 
{
	if (num_forest_nodes == 0) return;
	auto start = steady_clock::now();
	int cnt_val = 0;
	int tmp_right = 0;

	for(int i = 0; i < max_level; ++i) {
		if (i == 0) {
			cnt_val = num_forest_nodes;
		}
		else {
			int left = tmp_right;
			tmp_right = cnt_val;
			int ptr = left;
			int k = new_vals[ptr].base >> 6;
			int right = ((k + 1) << 6) - 1;
			ull val = 0;
			while (ptr < tmp_right) {
				if (new_vals[ptr].base > right) {
					new_vals[cnt_val++] = { k, left, val};
					k = new_vals[ptr].base >> 6;
					val = 0;
					left = ptr;
					right = ((k + 1) << 6) - 1;
				}
				int tmp = new_vals[ptr].base % 64;
				val |= static_cast <ull> (1) << tmp;
				ptr++;
			}
			new_vals[cnt_val++] = { k, left, val};
		}
	}
	num_forest_nodes = cnt_val;
	auto end = steady_clock::now();
}

bool SIB_Forest::is_edge(node u, node v){
	int ptr = inds[u+1]-1;
	ull val = multi_level_vals[ptr].val;
	for (int i = max_level-1; i > 0; --i) {
		int k = (v >> (6 * i)) & 63;
		if (val & (1 << k)) {
			ptr = multi_level_vals[ptr].next_ptr + __builtin_popcountll(val << (64-k));
			val = multi_level_vals[ptr].val;
		}
		else return false;
	}
	return val & (v & 63);
}

const int* SIB_Forest::get_inds() const {
	return inds.data();
}

const SIB_Forest_Node* SIB_Forest::get_vals() const {
	return multi_level_vals.data();
}

ull SIB_Forest::helper(node u, node v, int u_ptr, int v_ptr, int level) {
	// cnt[level]++;
	ull u_int = multi_level_vals[u_ptr].val, v_int = multi_level_vals[v_ptr].val;
	ull ans_int = u_int & v_int;
	if (ans_int == 0) return 0;
	ull ans = 0;
	if (level > 0) {
		if (ans_int == 1) {
			ans += helper(u ,v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level - 1);
		}
		else while (ans_int) {
			int tmp = __builtin_clzll(ans_int) + 1;
			ans_int = ans_int << tmp;
			u_int = u_int << tmp;
			v_int = v_int << tmp;
			ans += helper(u, v, 
						multi_level_vals[u_ptr].next_ptr + __builtin_popcountll(u_int), 
						multi_level_vals[v_ptr].next_ptr + __builtin_popcountll(v_int), level - 1);
		}
	}
	else {
		ans += __builtin_popcountll(ans_int);
	}	
	return ans;
}

ull SIB_Forest::helper(node u, node v, int u_ptr, int v_ptr, int level, int mu) {
	// cnt[level]++;
	int base = multi_level_vals[u_ptr].base;
	// if (base < mu >> (6*(level+1))) return 0;
	ull u_int = multi_level_vals[u_ptr].val, v_int = multi_level_vals[v_ptr].val;
	ull ans_int = u_int & v_int;
	if (ans_int == 0) return 0;
	ull ans = 0;
	if (level > 0) {
		if (ans_int == 1) {
			ans += helper(u ,v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level - 1, mu);
		}
		else while (ans_int) {
			int tmp = __builtin_clzll(ans_int) + 1;
			ans_int = ans_int << tmp;
			u_int = u_int << tmp;
			v_int = v_int << tmp;
			ans += helper(u, v, 
						multi_level_vals[u_ptr].next_ptr + __builtin_popcountll(u_int), 
						multi_level_vals[v_ptr].next_ptr + __builtin_popcountll(v_int), level - 1, mu);
		}
	}
	else {
		// if (base > (mu >> 6)) return 0;
		// else if (base < (mu >> 6)) ans += __builtin_popcountll(ans_int);
		// else ans += __builtin_popcountll(ans_int << (63 - (mu & 63)));
		if (base < (mu >> 6)) return 0;
		else if (base > (mu >> 6)) ans += __builtin_popcountll(ans_int);
		else ans += __builtin_popcountll(ans_int >> (mu & 63));
	}	
	return ans;
}

// ull SIB_Forest::helper(const vector<node> &nodes, vector<int> &ptrs, int current_level) {
// 	vector<ull> vals;
// 	vals.reserve(ptrs.size());
// 	ull ans_int = multi_level_vals[ptrs[0]].val;
// 	for (auto ptr : ptrs) {
// 		vals.push_back(multi_level_vals[ptr].val);
// 		ans_int &= multi_level_vals[ptr].val;
// 		if (ans_int == 0) return 0;
// 	}
// 	if (ans_int == 0) return 0;
// 	ull ans = 0;
// 	vector<int> next_ptrs(ptrs.size(), -1);
// 	if (current_level > 0) {
// 	    if (ans_int == 1) {
// 			for (int i = 0; i < ptrs.size(); i++) {
// 				next_ptrs[i] = multi_level_vals[ptrs[i]].next_ptr;
// 			}
// 			ans += helper(nodes, next_ptrs, current_level - 1);
// 		}
// 		else while (ans_int) {
// 			int tmp = __builtin_clzll(ans_int) + 1;
// 			ans_int = ans_int << tmp;
// 			for (int i = 0; i < ptrs.size(); i++) {
// 				vals[i] = vals[i] << tmp;
// 				next_ptrs[i] = multi_level_vals[ptrs[i]].next_ptr + __builtin_popcountll(vals[i]);
// 			}
// 			ans += helper(nodes, next_ptrs, current_level - 1);
// 		}
//  	}
// 	else {
// 		ans += __builtin_popcountll(ans_int);
// 	}
// 	vector<int>().swap(next_ptrs);
// 	vector<ull>().swap(vals);
// 	return ans;
// }

ull SIB_Forest::helper(int d, SIB_Scratch &scratch, int current_level) const {
	int *ptrs = scratch.row(current_level);
	ull ans_int = multi_level_vals[ptrs[0]].val;
	for (int i = 0; i < d; i++) {
		ans_int &= multi_level_vals[ptrs[i]].val;
		if (ans_int == 0) return 0;
	}
	ull ans = 0;
	if (current_level > 0) {
		int *next_ptrs = scratch.row(current_level - 1);
	    if (ans_int == 1) {
			for (int i = 0; i < d; i++) {
				next_ptrs[i] = multi_level_vals[ptrs[i]].next_ptr;
			}
			ans += helper(d, scratch, current_level - 1);
		}
		else while (ans_int) {
			int tmp = 64 - __builtin_ctzll(ans_int);
			ans_int &= ans_int - 1;
			if (tmp == 64) for (int i = 0; i < d; i++) {
				next_ptrs[i] = multi_level_vals[ptrs[i]].next_ptr;
			}
			else for (int i = 0; i < d; i++) {
				next_ptrs[i] = multi_level_vals[ptrs[i]].next_ptr + __builtin_popcountll(multi_level_vals[ptrs[i]].val<<tmp);
			}
			ans += helper(d, scratch, current_level - 1);
		}
 	}
	else {
		ans += __builtin_popcountll(ans_int);
	}
	return ans;
}

ull SIB_Forest::helper(int d, SIB_Scratch &scratch, int current_level, vector<node> &res) const {
	int *ptrs = scratch.row(current_level);
	ull ans_int = multi_level_vals[ptrs[0]].val;
	for (int i = 0; i < d; i++) {
		ans_int &= multi_level_vals[ptrs[i]].val;
	}
	if (ans_int == 0) return 0;
	ull ans = 0;
	if (current_level > 0) {
		int *next_ptrs = scratch.row(current_level - 1);
	    if (ans_int == 1) {
			for (int i = 0; i < d; i++) {
				next_ptrs[i] = multi_level_vals[ptrs[i]].next_ptr;
			}
			ans += helper(d, scratch, current_level - 1, res);
		}
		else while (ans_int) {
			int tmp = 64 - __builtin_ctzll(ans_int);
			ans_int &= ans_int - 1;
			if (tmp == 64) for (int i = 0; i < d; i++) {
				next_ptrs[i] = multi_level_vals[ptrs[i]].next_ptr;
			}
			else for (int i = 0; i < d; i++) {
				next_ptrs[i] = multi_level_vals[ptrs[i]].next_ptr + __builtin_popcountll(multi_level_vals[ptrs[i]].val<<tmp);
			}
			ans += helper(d, scratch, current_level - 1, res);
		}
 	}
	else {
		ans += __builtin_popcountll(ans_int);
		// Room for the whole answer is taken once, when the first element is written, so an
		// empty answer allocates nothing. Then one resize and plain stores: the compiler did
		// not inline the push_back of this loop (one call per element), it inlines these.
		if (res.capacity() == 0) res.reserve(scratch.bound);
		int k = multi_level_vals[ptrs[0]].base << 6;
		const size_t at = res.size();
		res.resize(at + __builtin_popcountll(ans_int));
		int *out = res.data() + at;
		while (ans_int) {
			*out++ = k | __builtin_ctzll(ans_int);
			ans_int &=  (ans_int - 1);
		}
	}
	return ans;
}


// ull SIB_Forest::helper(node u, node v, int u_ptr, int v_ptr, int level, node* res, ull &cnt_res) {
// 	ull u_int = multi_level_vals[u_ptr].val, v_int = multi_level_vals[v_ptr].val;
// 	ull ans_int = u_int & v_int;
// 	if (ans_int == 0) return 0;
// 	if (level > 0) {
// 		if (ans_int == 1) {
// 			helper(u ,v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level - 1, res, cnt_res);
// 		}
// 		else while (ans_int) {
// 			int tmp = __builtin_ctzll(ans_int);
// 			ans_int &= ans_int - 1;
// 			if (tmp == 0) helper(u, v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level - 1, res, cnt_res);
// 			else helper(u, v, multi_level_vals[u_ptr].next_ptr + __builtin_popcountll(u_int << (64 - tmp)),
// 					multi_level_vals[v_ptr].next_ptr + __builtin_popcountll(v_int << (64 - tmp)), level - 1, res, cnt_res);
// 		}
// 	}
// 	else {
// 		int k = multi_level_vals[u_ptr].base << 6;
// 		while (ans_int) {
// 			res[cnt_res++] = k + __builtin_ctzll(ans_int);
// 			ans_int &= (ans_int - 1);
// 		}
// 	}	
// 	return cnt_res;
// }

ull SIB_Forest::helper(node u, node v, int u_ptr, int v_ptr, int level, vector<node> &res) const {
	ull u_int = multi_level_vals[u_ptr].val, v_int = multi_level_vals[v_ptr].val;
	ull ans_int = u_int & v_int;
	if (ans_int == 0) return 0;
	if (level > 0) {
		if (ans_int == 1) {
			helper(u ,v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level - 1, res);
		}
		else while (ans_int) {
			int tmp = __builtin_ctzll(ans_int);
			ans_int &= ans_int - 1;
			if (tmp == 0) helper(u, v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level - 1, res);
			else helper(u, v, multi_level_vals[u_ptr].next_ptr + __builtin_popcountll(u_int << (64 - tmp)),
					multi_level_vals[v_ptr].next_ptr + __builtin_popcountll(v_int << (64 - tmp)), level - 1, res);
		}
	}
	else {
		// Room for the whole answer is taken once, when the first element is written.
		if (res.capacity() == 0) res.reserve(min(degrees[u], degrees[v]));
		int k = multi_level_vals[u_ptr].base << 6;
		while (ans_int) {
			res.push_back(k + __builtin_ctzll(ans_int));
			ans_int &= (ans_int - 1);
		}
	}	
	return res.size();
}

// ull SIB_Forest::helper(node u,  node v, int u_ptr, int v_ptr, int level, SIB_Forest_Node* res, int& num_forest_nodes)
// {
// 	ull u_int = multi_level_vals[u_ptr].val, v_int = multi_level_vals[v_ptr].val;
// 	ull ans_int = u_int & v_int, ans_cnt = 0;
// 	if (ans_int == 0) return 0;
// 	if (level > 0) {
// 		if (ans_int == 1) {
// 			ans_cnt += helper(u , v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level - 1, res, num_forest_nodes);
// 		}
// 		else while (ans_int) {
// 			int tmp = 64 - __builtin_ctzll(ans_int);
// 			ans_int &= ans_int-1;
// 			if (tmp == 64) 
// 				ans_cnt += helper(u, v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level-1, res, num_forest_nodes);
// 			else ans_cnt += helper(u, v, multi_level_vals[u_ptr].next_ptr + __builtin_popcountll(u_int<<tmp), 
// 					multi_level_vals[v_ptr].next_ptr + __builtin_popcountll(v_int<<tmp), level - 1, res, num_forest_nodes);
// 		}
// 	}
// 	else {
// 		int k = multi_level_vals[u_ptr].base;
// 		res[num_forest_nodes++] = {k, -1, ans_int};
// 		ans_cnt += __builtin_popcountll(ans_int);
// 	}
// 	return ans_cnt;
// }

ull SIB_Forest::helper(node u,  node v, int u_ptr, int v_ptr, int level, vector<SIB_Forest_Node> &res)
{
	ull u_int = multi_level_vals[u_ptr].val, v_int = multi_level_vals[v_ptr].val;
	ull ans_int = u_int & v_int, ans_cnt = 0;
	if (ans_int == 0) return 0;
	if (level > 0) {
		if (ans_int == 1) {
			ans_cnt += helper(u , v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level - 1, res);
		}
		else while (ans_int) {
			int tmp = 64 - __builtin_ctzll(ans_int);
			ans_int &= ans_int-1;
			if (tmp == 64) 
				ans_cnt += helper(u, v, multi_level_vals[u_ptr].next_ptr, multi_level_vals[v_ptr].next_ptr, level-1, res);
			else ans_cnt += helper(u, v, multi_level_vals[u_ptr].next_ptr + __builtin_popcountll(u_int<<tmp), 
					multi_level_vals[v_ptr].next_ptr + __builtin_popcountll(v_int<<tmp), level - 1, res);
		}
	}
	else {
		int k = multi_level_vals[u_ptr].base;
		res.push_back({k, -1, ans_int});
		ans_cnt += __builtin_popcountll(ans_int);
	}
	return ans_cnt;
}

// ull SIB_Forest::helper(node u,  const SIB_Forest_Node* tmp_vals, 
// 				int u_ptr, int v_ptr, int level, SIB_Forest_Node* res, int& start)
// {
// 	ull u_int = multi_level_vals[u_ptr].val, v_int = tmp_vals[v_ptr].val;
// 	ull ans_int = u_int & v_int, ans_cnt = 0;
// 	if (ans_int == 0) return 0;
// 	if (level > 0) {
// 		if (ans_int == 1) {
// 			ans_cnt += helper(u , tmp_vals, multi_level_vals[u_ptr].next_ptr, tmp_vals[v_ptr].next_ptr, level - 1, res, start);
// 		}
// 		else while (ans_int) {
// 			int tmp = 64 - __builtin_ctzll(ans_int);
// 			ans_int &= ans_int-1;
// 			if (tmp == 64) 
// 				ans_cnt += helper(u, tmp_vals, multi_level_vals[u_ptr].next_ptr, tmp_vals[v_ptr].next_ptr, level-1, res, start);
// 			else ans_cnt += helper(u, tmp_vals, multi_level_vals[u_ptr].next_ptr + __builtin_popcountll(u_int<<tmp), 
// 					tmp_vals[v_ptr].next_ptr + __builtin_popcountll(v_int<<tmp), level - 1, res, start);
// 		}
// 	}
// 	else {
// 		int k = multi_level_vals[u_ptr].base;
// 		res[start++] = {k, -1, ans_int};
// 		ans_cnt += __builtin_popcountll(ans_int);
// 	}
// 	return ans_cnt;
// }

ull SIB_Forest::helper(node u,  const vector<SIB_Forest_Node> &tmp_vals, int u_ptr, int v_ptr, int level, vector<SIB_Forest_Node> &res)
{
	ull u_int = multi_level_vals[u_ptr].val, v_int = tmp_vals[v_ptr].val;
	ull ans_int = u_int & v_int, ans_cnt = 0;
	if (ans_int == 0) return 0;
	if (level > 0) {
		if (ans_int == 1) {
			ans_cnt += helper(u , tmp_vals, multi_level_vals[u_ptr].next_ptr, tmp_vals[v_ptr].next_ptr, level - 1, res);
		}
		else while (ans_int) {
			int tmp = 64 - __builtin_ctzll(ans_int);
			ans_int &= ans_int-1;
			if (tmp == 64) 
				ans_cnt += helper(u, tmp_vals, multi_level_vals[u_ptr].next_ptr, tmp_vals[v_ptr].next_ptr, level-1, res);
			else ans_cnt += helper(u, tmp_vals, multi_level_vals[u_ptr].next_ptr + __builtin_popcountll(u_int<<tmp), 
					tmp_vals[v_ptr].next_ptr + __builtin_popcountll(v_int<<tmp), level - 1, res);
		}
	}
	else {
		int k = multi_level_vals[u_ptr].base;
		res.push_back({k, -1, ans_int});
		ans_cnt += __builtin_popcountll(ans_int);
	}
	return ans_cnt;
}

ull SIB_Forest::count_intersection(node u, node v) {
	if (inds[u] == inds[1+u] || inds[v] == inds[1+v]) return 0;
	return helper(u, v, inds[u+1]-1, inds[v+1]-1, max_level - 1);
}

// ull SIB_Forest::count_intersection(node u, const int num_forest_nodes, const SIB_Forest_Node* tmp_vals)
// {
// 	int u_ind = inds[u], v_ind = 0;
// 	ull res = 0;
// 	while (u_ind < inds[u+1] && v_ind < num_forest_nodes) {
// 		if (multi_level_vals[u_ind].next_ptr >= 0) break;
// 		if (multi_level_vals[u_ind].base == tmp_vals[v_ind].base) {
// 			ull val = multi_level_vals[u_ind].val & tmp_vals[v_ind].val;
// 			if (val) {
// 				res += __builtin_popcountll(val);
// 			}
// 			u_ind++;
// 			v_ind++;
// 		}
// 		else if (multi_level_vals[u_ind].base < tmp_vals[v_ind].base) u_ind++;
// 		else v_ind++;
// 	}
// 	return res;
// }

ull SIB_Forest::count_intersection(node u, const vector<SIB_Forest_Node> &tmp_vals)
{
	int u_ind = inds[u], v_ind = 0;
	ull res = 0;
	while (u_ind < inds[u+1] && v_ind < tmp_vals.size()) {
		if (multi_level_vals[u_ind].next_ptr >= 0) break;
		if (multi_level_vals[u_ind].base == tmp_vals[v_ind].base) {
			ull val = multi_level_vals[u_ind].val & tmp_vals[v_ind].val;
			if (val) {
				res += __builtin_popcountll(val);
			}
			u_ind++;
			v_ind++;
		}
		else if (multi_level_vals[u_ind].base < tmp_vals[v_ind].base) u_ind++;
		else v_ind++;
	}
	return res;
}

ull SIB_Forest::count_intersection(const vector<node> &nodes, SIB_Scratch &scratch) const {
	if (nodes.size() == 0) return 0;
	const int d = nodes.size();
	for (node u : nodes) {
		if (degrees[u] == 0) return 0;
	}
	scratch.fit(max_level, d);
	int *ptrs = scratch.row(max_level - 1);
	for (int i = 0; i < d; i++) {
		ptrs[i] = inds[nodes[i] + 1] - 1;
	}
	return helper(d, scratch, max_level - 1);
}

ull SIB_Forest::count_intersection(const vector<node> &nodes) const {
	static thread_local SIB_Scratch scratch;
	return count_intersection(nodes, scratch);
}

ull SIB_Forest::count_intersection_mix(node u, const vector<Temp_Tree_Node> &tmp_vals) {
	int u_ind = inds[u], v_ind = 0;
	ull cnt_p = 0;
	while (u_ind < inds[u+1] && v_ind < tmp_vals.size()) {
		if (multi_level_vals[u_ind].next_ptr >= 0) break;
		if (multi_level_vals[u_ind].base == tmp_vals[v_ind].base) {
			ull val_p = multi_level_vals[u_ind].val & tmp_vals[v_ind].val_p;
			if (val_p) {
				cnt_p += __builtin_popcountll(val_p);
			}
			u_ind++;
			v_ind++;
		}
		else if (multi_level_vals[u_ind].base < tmp_vals[v_ind].base) u_ind++;
		else v_ind++;
	}
	return cnt_p;
}

ull SIB_Forest::count_intersection_pipeline(const vector<node> &nodes) {
	if (nodes.size() == 0) return 0;
	vector<SIB_Forest_Node> last_res;
	vector<SIB_Forest_Node> next_res;
	node first = nodes[0];
	node curr = nodes[1];
	ull ans = 0;
	get_intersection(first, curr, last_res);
	for (int i = 2; i < nodes.size(); i++) {
		curr = nodes[i];
		if (i == nodes.size() - 1) {
			ans = count_intersection(curr, last_res);
		}
		else{
			get_intersection(curr, last_res, next_res);
			swap(last_res, next_res);
		}
	}
	return ans;
}

ull SIB_Forest::conditional_cuont_intersection(node u, node v, int mu){
	if (inds[u] == inds[1 + u] || inds[v] == inds[1 + v]) return 0; 
	return helper(u, v, inds[u+1] - 1, inds[v+1] - 1, max_level - 1, mu);
}

// ull SIB_Forest::get_intersection(node u, node v, node* res) {
// 	if (inds[u] == inds[1 + u] || inds[v] == inds[1 + v]) return 0; 
// 	ull ans = 0;
// 	helper(u, v, inds[u+1] - 1, inds[v+1] - 1, max_level - 1, res, ans);
// 	return ans;
// }

ull SIB_Forest::get_intersection(node u, node v, vector<node> &res) const {
	if (inds[u] == inds[u+1] || inds[v] == inds[v+1]) return 0;
	// The helper takes room for the answer, the size of the smaller set, when it writes
	// the first element of it.
	helper(u, v, inds[u+1] - 1, inds[v+1]-1, max_level - 1, res);
	return res.size();
}

// ull SIB_Forest::get_intersection(node u, node v, SIB_Forest_Node* res, int &num_forest_nodes) {
// 	num_forest_nodes = 0;
// 	if (inds[u] == inds[u+1] || inds[v] == inds[v+1]) return 0;
// 	ull ans = helper(u, v, inds[u+1]-1, inds[v+1]-1, max_level-1, res, num_forest_nodes);
// 	return ans;
// }

ull SIB_Forest::get_intersection(node u, node v, vector<SIB_Forest_Node> &res) {
	if (inds[u] == inds[u+1] || inds[v] == inds[v+1]) return 0;
	res.reserve(inds[u+1] - inds[u]);
	ull ans = helper(u, v, inds[u+1]-1, inds[v+1]-1, max_level-1, res);
	res.shrink_to_fit();
	return ans;
}

// ull SIB_Forest::get_intersection(node u, const int ptr, const SIB_Forest_Node* tmp_vals, SIB_Forest_Node* res, int& num_forest_nodes)
// {
// 	if (inds[u] == inds[1 + u] || ptr == 0) return 0; 
// 	ull ans = helper(u, tmp_vals, inds[u+1] - 1, ptr - 1, max_level - 1, res, num_forest_nodes);
// 	return ans;
// }

// ull SIB_Forest::get_intersection(node u, const vector<SIB_Forest_Node> &tmp_vals, vector<SIB_Forest_Node> &res)
// {
// 	if (inds[u] == inds[1 + u] || tmp_vals.empty()) return 0;
// 	res.reserve(inds[u+1] - inds[u]);
// 	ull ans = helper(u, tmp_vals, inds[u+1] - 1, tmp_vals.size() - 1, max_level - 1, res);
// 	res.shrink_to_fit();
// 	return ans;
// }

ull SIB_Forest::get_intersection(node u, const vector<SIB_Forest_Node> &tmp_vals, vector<SIB_Forest_Node> &res)
{
	int u_ind = inds[u], v_ind = 0;
	ull cnt = 0;
	res.clear();
	res.reserve(tmp_vals.size());
	while (u_ind < inds[u+1] && v_ind < tmp_vals.size()) {
		if (multi_level_vals[u_ind].next_ptr >= 0) break;
		if (multi_level_vals[u_ind].base == tmp_vals[v_ind].base) {
			int base_p = multi_level_vals[u_ind].base;
			ull val_p = multi_level_vals[u_ind].val & tmp_vals[v_ind].val;
			if (val_p) {
				cnt += __builtin_popcountll(val_p);
				res.push_back({base_p, -1, val_p});
			}
			u_ind++;
			v_ind++;
		}
		else if (multi_level_vals[u_ind].base < tmp_vals[v_ind].base) u_ind++;
		else v_ind++;
	}
	res.shrink_to_fit();
	return cnt;
}

ull SIB_Forest::count_intersection(node u, const vector<Temp_Tree_Node> &tmp_vals) {
	int u_ind = inds[u], v_ind = 0;
	ull cnt_p = 0;
	while (u_ind < inds[u+1] && v_ind < tmp_vals.size()) {
		if (multi_level_vals[u_ind].next_ptr >= 0) break;
		if (multi_level_vals[u_ind].base == tmp_vals[v_ind].base) {
			ull val_p = multi_level_vals[u_ind].val & tmp_vals[v_ind].val_p;
			cnt_p += __builtin_popcountll(val_p);
			u_ind++;
			v_ind++;
		}
		else if (multi_level_vals[u_ind].base < tmp_vals[v_ind].base) u_ind++;
		else v_ind++;
	}
	return cnt_p;
}

ull SIB_Forest::get_intersection(const vector<node> &nodes, vector<node> &res, SIB_Scratch &scratch) const {
	res.clear();
	const int d = nodes.size();
	if (d == 0) return 0;
	if (d == 2) {
		get_intersection(nodes[0], nodes[1], res);
		return res.size();
	}

	int smallest = degrees[nodes[0]];
	for (node u : nodes) {
		if (degrees[u] == 0) return 0;
		smallest = min(smallest, degrees[u]);
	}
	scratch.fit(max_level, d);
	int *ptrs = scratch.row(max_level - 1);
	for (int i = 0; i < d; i++) {
		ptrs[i] = inds[nodes[i] + 1] - 1;
	}
	// The answer cannot be larger than the smallest of the sets: the helper reserves that
	// much room when it writes the first element of it.
	scratch.bound = smallest;
	return helper(d, scratch, max_level - 1, res);
}

ull SIB_Forest::get_intersection(const vector<node> &nodes, vector<node> &res) const {
	static thread_local SIB_Scratch scratch;
	return get_intersection(nodes, res, scratch);
}

ull SIB_Forest::get_intersection_pipeline(const vector<node> &nodes, vector<node> &res) {
	res.clear();
	if (nodes.size() == 0) return 0;
	if (nodes.size() == 2) {
		get_intersection(nodes[0], nodes[1], res);
		return res.size();
	}
	vector<SIB_Forest_Node> last_res;
	vector<SIB_Forest_Node> next_res;
	node first = nodes[0];
	node curr = nodes[1];
	ull ans = get_intersection(first, curr, last_res);
	if (nodes.size() > 2) {
		for (int i = 2; i < nodes.size(); i++) {
			curr = nodes[i];
			get_intersection(curr, last_res, next_res);
			swap(last_res, next_res);
		}
	}
	if (last_res.empty()) return 0;
	SIB_Forest_Node_Vector_Iterator iter2(last_res);
	res.reserve(ans);
	while (iter2.is_valid) {
		res.push_back(iter2.get_node());
		++iter2;
	}
	res.shrink_to_fit();
	return res.size();
}

ull SIB_Forest::get_intersection_mix(node u, const vector<Temp_Tree_Node> &tmp_vals, vector<Temp_Tree_Node> &res) {
	int u_ind = inds[u], v_ind = 0;
	ull cnt_p = 0;
	while (u_ind < inds[u+1] && v_ind < tmp_vals.size()) {
		if (multi_level_vals[u_ind].next_ptr >= 0) break;
		if (multi_level_vals[u_ind].base == tmp_vals[v_ind].base) {
			ull val_s = multi_level_vals[u_ind].val & tmp_vals[v_ind].val_s;
			if (val_s) {
				ull val_p = val_s & tmp_vals[v_ind].val_p;
				cnt_p += __builtin_popcountll(val_p);
				res.push_back({tmp_vals[v_ind].base, val_s, val_p});
			}
			u_ind++;
			v_ind++;
		}
		else if (multi_level_vals[u_ind].base < tmp_vals[v_ind].base) u_ind++;
		else v_ind++;
	}
	return cnt_p;
}

void SIB_Forest::print_cnt(){
	// cout << "Total number of vec operation in each level: " << cnt[0] << ", " << cnt[1] << ", " << cnt[2] << "!" << endl;
	ull sum = accumulate(cnt.begin(), cnt.end(), 0); 
	printf("Times of comparisons in SIB tree intersection: %lld !\n", sum);
}

void SIB_Forest::cnt_leaves(){
	ull cnt = 0;
	for (int i = 0; i < n; ++i) {
		for (int j = inds[i]; j < inds[i+1]; ++j) {
			if (multi_level_vals[j].next_ptr >= 0) break;
			cnt++;
		}
	}
	printf("Number of Leaves: %lld, cost of memory: %lld MB!\n", cnt, cnt >> 16);
}

// Algorithms. 
// ull SIB_Forest::cnt_tri(){
// 	ull res = 0;
// 	for (int i = 0; i < n; i++) {
// 		if (degrees[i] == 0) continue;
// 		for (int j = inds[i]; j < inds[i+1]; ++j) {
// 			if (multi_level_vals[j].next_ptr >= 0) break;
// 			int k = multi_level_vals[j].base << 6;
// 			ull val = multi_level_vals[j].val;
// 			while (val > 0) {
// 				res += count_intersection(i, k + __builtin_ctzll(val));
// 				val &= (val-1);
// 			}	
// 		}
// 	}
// 	return res;	
// }

ull SIB_Forest::cnt_tri(){
	ull res = 0;
	for (node u = 0; u < n; u++) {
		if (degrees[u] < 2) continue;
		SIB_Forest_Iterator iter(*this, u);
		while (iter.is_valid) {
			node v = iter.get_node();
			res += count_intersection(u, v);
			++iter;
		}
	}
	return res;	
}

ull SIB_Forest::create_dominance_graph_pipeline(vector<vector<node>> &res) {
    ull ans = 0;
	res.resize(n);
	for (node u = 0; u < n; u++) {
		if (degrees[u] == 0) {
			continue;
		}
		SIB_Forest_Iterator iter(*this, u);
		if (degrees[u] == 1) {
			node v = iter.get_node();
			ans += degrees[v];
			res[u].reserve(degrees[v]);
			SIB_Forest_Iterator iterv(*this, v);
			while (iterv.is_valid) {
			    res[u].push_back(iterv.get_node());
				++iterv;
			}
			continue;
		}
		vector<node> nodes;
		nodes.reserve(degrees[u]);
		while (iter.is_valid) {
			node v = iter.get_node();
			nodes.push_back(v);
			++iter;
		}
		ans += get_intersection_pipeline(nodes, res[u]);
	}
	return ans;
}

ull SIB_Forest::create_dominance_graph(vector<vector<node>> &res) {
	ull ans = 0;
	res.resize(n);
	SIB_Scratch scratch;
	for (node u = 0; u < n; u++) {
		if (degrees[u] == 0) {
			continue;
		}
		SIB_Forest_Iterator iter(*this, u);
		if (degrees[u] == 1) {
			node v = iter.get_node();
			ans += degrees[v];
			res[u].reserve(degrees[v]);
			SIB_Forest_Iterator iterv(*this, v);
			while (iterv.is_valid) {
			    res[u].push_back(iterv.get_node());
				++iterv;
			}
			continue;
		}
		vector<node> nodes;
		nodes.reserve(degrees[u]);
		while (iter.is_valid) {
			node v = iter.get_node();
			nodes.push_back(v);
			++iter;
		}
		// ans += count_intersection(nodes);
		ans += get_intersection(nodes, res[u], scratch);
		res[u].shrink_to_fit();  // every result is kept: no more room in it than the answer takes
	}
	return ans;
}

ull SIB_Forest::four_cycle_listing() {
	ull res = 0;
	// node* common_neis = (node*)malloc(n * sizeof(node));
	for (int i = 0; i < n; ++i) {
		for (int j = inds[i]; j < inds[i+1]; ++j) {
			if (multi_level_vals[j].next_ptr >= 0) break;
			int j_base = multi_level_vals[j].base << 6;
			ull j_val = multi_level_vals[j].val;
			while (j_val > 0) {
				int j_id = j_base + __builtin_ctzll(j_val);
				j_val &= j_val - 1;
				// if (j_id < i) continue;
				for (int k = inds[i]; k <= j; ++k) {
				// for (int k = j; k <= inds[i+1]; ++k) {	
					if (multi_level_vals[k].next_ptr >= 0) break;
					int k_base = multi_level_vals[k].base << 6;
					ull k_val = multi_level_vals[k].val;
					if (j_base == k_base) k_val ^= j_val;
					while(k_val > 0) {
						int k_id = k_base + __builtin_ctzll(k_val);
						k_val &= k_val - 1;
						if (k_id >= j_id) continue;
						ull tmp = count_intersection(j_id, k_id);
						// ull tmp = conditional_cuont_intersection(j_id, k_id, i);
						if (tmp > 1) res += tmp-1;
					}
				}
			}
		}
	}
	return res;
}

ull SIB_Forest::four_dimond_listing() {
	ull res = 0;
	for (int i = 0; i < n; ++i) {
		for (int j = inds[i]; j < inds[i+1]; ++j) {
			if (multi_level_vals[j].next_ptr >= 0) break;
			int j_base = multi_level_vals[j].base << 6;
			ull j_val = multi_level_vals[j].val;
			while (j_val > 0) {
				int j_id = j_base + __builtin_ctzll(j_val);
				j_val &= j_val - 1;
				if (j_id < i) continue;
				ull tmp = count_intersection(i, j_id);
				res += (tmp-1)*tmp/2;
			}
		}
	}
	return res;
}

ull SIB_Forest::four_clique_listing() {
	ull res = 0;
	// SIB_Forest_Node* tmp = (SIB_Forest_Node*)malloc((max_degree) * sizeof(SIB_Forest_Node));
	vector<SIB_Forest_Node> tmp;
	int num_forest_nodes;
	for (int i = 0; i < n; ++i) {
		for(int j = inds[i]; j < inds[i+1]; ++j) {
			if (multi_level_vals[j].next_ptr >= 0) break;
			int j_base = multi_level_vals[j].base << 6;
			ull j_val = multi_level_vals[j].val;
			while (j_val > 0) {
				int j_id = j_base + __builtin_ctzll(j_val);
				j_val &= j_val - 1;
				get_intersection(i, j_id, tmp);
				for (int k = 0; k < num_forest_nodes; ++k) {
					int k_base = tmp[k].base << 6;
					ull k_val = tmp[k].val;
					while (k_val > 0) {
						int k_id = k_base + __builtin_ctzll(k_val);
						k_val &= k_val - 1;
						res += count_intersection(k_id, tmp);
					}
				}
			}
		}
	}
	return res;
}

// ull SIB_Forest::maximal_clique(vector<int> &DegenOrder, vector<node> &origin2new) {
// 	ull result = 0;
// 	for (int i = 0; i < n; i++) {
// 		int u = origin2new.empty() ? i : origin2new[i];
// 		if (u >= n ) {
// 			// result++;
// 			continue;
// 		}
// 		vector<Temp_Tree_Node> S;
// 		S.reserve(inds[u+1] - inds[u]);
// 		ull p_cnt = 0;
// 		for (int j = inds[u]; j < inds[u+1]; ++j) {
// 			if (multi_level_vals[j].next_ptr >= 0) break;
// 			int base = multi_level_vals[j].base;
// 			ull val = multi_level_vals[j].val;
// 			ull val_p = 0, val_s = 0;
// 			while (val) {
// 				if (DegenOrder[(base << 6) + __builtin_ctzll(val)] < DegenOrder[u]) {
// 						val_p |= (static_cast<ull>(1) << __builtin_ctzll(val));
// 						val_s |= (static_cast<ull>(1) << __builtin_ctzll(val));
// 						p_cnt++;
// 				}
// 				else val_s |= (static_cast<ull>(1) << __builtin_ctzll(val));
// 				val &= val-1;
// 			}
// 			S.push_back({base, val_s, val_p});
// 		}
// 		Tomita(S, p_cnt, result);
// 	}
// 	return result;
// }

ull SIB_Forest::maximal_clique(vector<int> &DegenOrder) {
	ull result = 0;
	int p_num = n / 64;
	if (n % 64 != 0) p_num++;
	vector<ull> visited(p_num, 0);
	for (auto u : DegenOrder) {
		vector<Temp_Tree_Node> S;
		S.reserve(inds[u+1] - inds[u]);
		ull p_cnt = 0;
		for (int i = inds[u]; i < inds[u+1]; i++) {
			if (multi_level_vals[i].next_ptr >= 0) break;
			int base = multi_level_vals[i].base;
			ull s_state = multi_level_vals[i].val;
			ull p_state = s_state & (~visited[base]);
			p_cnt += __builtin_popcountll(p_state);
			S.push_back(Temp_Tree_Node(base, s_state, p_state));
		}
		Tomita(S, p_cnt, result);
		int u_base = u >> 6;
		visited[u_base] |= ((ull)1 << (u & 63));
	}
	return result;
}

// ull SIB_Forest::maximal_clique(vector<int> &DegenOrder, vector<node> &origin2new) {
// 	ull result = 0;
// 	int p_num = n / 64;
// 	if (n % 64 != 0) p_num++;
// 	vector<ull> visited(p_num, 0);
// 	for (auto v : DegenOrder) {
// 		printf("v = %d\n", v);
// 		vector<SIB_Forest_Node> P, X;
// 		P.reserve(degrees[v]);
// 		X.reserve(degrees[v]);
// 		for (int i = inds[v]; i < inds[v+1]; i++) {
// 			if (multi_level_vals[i].next_ptr >= 0) break;
// 			int base = multi_level_vals[i].base;
// 			int p_state = multi_level_vals[i].val & (~visited[base]);
// 			if (p_state) P.push_back(SIB_Forest_Node(base, -1, p_state));
//  			int x_state = multi_level_vals[i].val & visited[base];
// 			if (x_state) X.push_back(SIB_Forest_Node(base, -1, x_state));
// 		}
// 		P.shrink_to_fit();
// 		X.shrink_to_fit();
// 		printf("P.size = %lu, X.size = %lu, res = %llu.\n", P.size(), X.size(), result);
// 		Tomita(P, X, result);
// 		int v_base = v >> 6;
// 		visited[v_base] |= ((ull)1 << (v & 63));
// 	}
// 	return result;
// }

ull SIB_Forest::subgraph_matching(const Graph &q) {
    ull res = 0;
    vector<node> join_order;
    size_t k = q.get_vertex_num();
    join_order.reserve(k);
    node first_join_node = 0;
    int q_max_deg = q.get_degree(0);
    for (node i = 1; i < k; i++) {
        if (q.get_degree(i) < q_max_deg) {
            q_max_deg = q.get_degree(i);
            first_join_node = i;
        }
    }

    q.get_dfs_order(first_join_node, join_order);
    if (join_order.size() < k) {
        printf("query graph is not connected!\n");
        return res;
    }

	vector<node> inverted_join_order(join_order.size());
	for (int i = 0; i < k; i++) {
		inverted_join_order[join_order[i]] = i;
	}

	vector<vector<node>> join_idx_sequences(k);
	vector<node> neis;
	for (int i = 1; i < k; i++) {
		node curr_join_idx = join_order[i];
		q.get_neighbors(curr_join_idx, neis);
		join_idx_sequences[i].reserve(neis.size());
		for (node v : neis) {
			if (inverted_join_order[v] < inverted_join_order[curr_join_idx]) join_idx_sequences[i].emplace_back(inverted_join_order[v]);
		}
		join_idx_sequences[i].shrink_to_fit();
	}

	vector<bool> partial_matching_flag(n, false);
    vector<node> partial_matching;
    partial_matching.reserve(k);
    // int _per_cnt = (n - 1) / 100 + 1, _cnt = 0;
    for (node u = 0; u < n; u++) {
		if (res > SM_RES_SIZE) break;
        // if (u % _per_cnt == 0){
        //     printf("\rMatching Process: [%d/100].", ++_cnt);
        //     fflush(stdout);
        // }
        if (degrees[u] < q_max_deg) continue;
        partial_matching.push_back(u);
        partial_matching_flag[u] = true;
        subgraph_matching_helper(q, partial_matching, partial_matching_flag, join_idx_sequences, res);
        partial_matching_flag[u] = false;
        partial_matching.pop_back();
    }
    // printf("\rMatching Process: [100/100].\n");
    return res;
}

ull SIB_Forest::subgraph_matching_pipeline(const Graph &q) {
    ull res = 0;
    vector<node> join_order;
    size_t k = q.get_vertex_num();
    join_order.reserve(k);
    node first_join_node = 0;
    int q_max_deg = q.get_degree(0);
    for (node i = 1; i < k; i++) {
        if (q.get_degree(i) < q_max_deg) {
            q_max_deg = q.get_degree(i);
            first_join_node = i;
        }
    }

    q.get_dfs_order(first_join_node, join_order);
    if (join_order.size() < k) {
        printf("query graph is not connected!\n");
        return res;
    }
	vector<node> inverted_join_order(join_order.size());
	for (int i = 0; i < k; i++) {
		inverted_join_order[join_order[i]] = i;
	}

	vector<vector<node>> join_idx_sequences(k);
	vector<node> neis;
	for (int i = 1; i < k; i++) {
		node curr_join_idx = join_order[i];
		q.get_neighbors(curr_join_idx, neis);
		join_idx_sequences[i].reserve(neis.size());
		for (node v : neis) {
			if (inverted_join_order[v] < inverted_join_order[curr_join_idx]) join_idx_sequences[i].emplace_back(inverted_join_order[v]);
		}
		join_idx_sequences[i].shrink_to_fit();
	}

    vector<node> partial_matching;
    partial_matching.reserve(k);
    // int _per_cnt = (n - 1) / 100 + 1, _cnt = 0;
    for (node u = 0; u < n; u++) {
		if (res > SM_RES_SIZE) break;
        // if (u % _per_cnt == 0){
        //     printf("\rMatching Process: [%d/100].", ++_cnt);
        //     fflush(stdout);
        // }
        if (degrees[u] < q_max_deg) continue;
        // inter_res[0].push_back(u);
        partial_matching.push_back(u);
        // partial_matching.insert(u);
        subgraph_matching_pipeline_helper(q, partial_matching, join_idx_sequences, res);
        // inter_res[0].pop_back();
        partial_matching.pop_back();
        partial_matching.clear();
    }
    // printf("\rMatching Process: [100/100].\n");
    return res;
}

void SIB_Forest::bfs(node source, vector<node> &parents) {
	vector<node> curr_frontier, next_frontier;
	curr_frontier.reserve(n);
	next_frontier.reserve(n);
	parents.clear();
	parents.resize(n, -1);
	next_frontier.push_back(source);
	while(!next_frontier.empty()) {
		curr_frontier.swap(next_frontier);
		next_frontier.clear();
		for (node u : curr_frontier) {
			for (SIB_Forest_Iterator iter(*this, u); iter.is_valid; ++iter) {
				node v = iter.get_node();
				if (parents[v] == -1) {
					parents[v] = u;
					next_frontier.push_back(v);
				}
			}
		}
	}
}

void SIB_Forest::subgraph_matching_helper(const Graph &q, vector<node> &partial_matching, vector<bool> &partial_matching_flag, vector<vector<node>> &join_idx_sequences, ull &res) {
    vector<node> neis;
    vector<node> join_idx_sequence = join_idx_sequences[partial_matching.size()];
    if (join_idx_sequence.empty()) return;
    
	neis.clear();
	for (auto join_idx : join_idx_sequence) {
		neis.emplace_back(partial_matching[join_idx]);
    }
    vector<node> candidates;
	node min_degree_join_vertex = neis[0];
	int min_degree_join = degrees[min_degree_join_vertex];
    candidates.reserve(min_degree_join);
	
    if (join_idx_sequence.size() == 1) {
        SIB_Forest_Iterator iter(*this, min_degree_join_vertex);
		while (iter.is_valid) {
			candidates.emplace_back(iter.get_node());
			++iter;
		}
    }
    else {
        if (partial_matching.size() == q.get_vertex_num() - 1) {
			get_intersection(neis, candidates);
			res += candidates.size();
			// for (auto v : partial_matching) {
			// 	if (find(candidates.begin(), candidates.end(), v) != candidates.end()) res--;
			// }
			for (auto v : candidates) 
				if (partial_matching_flag[v]) res--;
			return;
        }
        else {
            get_intersection(neis, candidates);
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
        // if (degrees[v] < q.get_degree(curr_join_idx)) continue;
		// if (find(partial_matching.begin(), partial_matching.end(), v) != partial_matching.end()) continue;
        partial_matching.push_back(v);
		partial_matching_flag[v] = true;
        subgraph_matching_helper(q, partial_matching, partial_matching_flag, join_idx_sequences, res);
		partial_matching_flag[v] = false;
        partial_matching.pop_back();
    }
    return;
}

void SIB_Forest::subgraph_matching_pipeline_helper(const Graph &q, vector<node> &partial_matching, vector<vector<node>> &join_idx_sequences, ull &res) {
    vector<node> neis;
    vector<node> join_idx_sequence = join_idx_sequences[partial_matching.size()];
    if (join_idx_sequence.empty()) return;
    
	neis.clear();
	for (auto join_idx : join_idx_sequence) {
		neis.emplace_back(partial_matching[join_idx]);
    }
	node min_degree_join_vertex = neis[0];
    int min_degree_join = degrees[min_degree_join_vertex];
    vector<node> candidates;
    candidates.reserve(min_degree_join);
	
    if (join_idx_sequence.size() == 1) {
        SIB_Forest_Iterator iter(*this, min_degree_join_vertex);
		while (iter.is_valid) {
			candidates.emplace_back(iter.get_node());
			++iter;
		}
    }
    else {
        if (partial_matching.size() == q.get_vertex_num() - 1) {
			get_intersection_pipeline(neis, candidates);
			res += candidates.size();
			for (auto v : partial_matching) {
				if (find(candidates.begin(), candidates.end(), v) != candidates.end()) res--;
			}
			return;
        }
        else {
            get_intersection_pipeline(neis, candidates);
        }
    }

    for (auto v : candidates) {
		if (res > SM_RES_SIZE) return;
		bool is_duplicate = false;
		for (auto u : partial_matching) {
			if (u == v) {
				is_duplicate = true;
				break;
			}
		}
		if (is_duplicate) continue;
        // if (degrees[v] < q.get_degree(curr_join_idx)) continue;
        partial_matching.push_back(v);
        subgraph_matching_pipeline_helper(q, partial_matching, join_idx_sequences, res);
        partial_matching.pop_back();
    }
    return;
}

void SIB_Forest::Tomita(vector<Temp_Tree_Node> &tmp_vals, ull &p_cnt, ull &res) {
    if (p_cnt == 0) {
		if (tmp_vals.empty()) res++;
		return;
	}
	// Select Pivot
	node k;
	ull p_val;
	int vit1 = 0;
    while (tmp_vals[vit1].val_p == 0) vit1++;
    k = static_cast<node>(tmp_vals[vit1].base) << 6;
    p_val = tmp_vals[vit1].val_p;
    node u = k + __builtin_ctzll(p_val);
	int max_intersect = 0;
	for (auto s : tmp_vals) {
		if (s.val_p == 0) continue;
		k = static_cast<node>(s.base) << 6;
		p_val = s.val_p;
		while(p_val) {
			node curr = k | __builtin_ctzll(p_val);
			p_val &= (p_val - 1);
			int intersect = count_intersection_mix(curr, tmp_vals);
			if (intersect > max_intersect) {
				max_intersect = intersect;
				u = curr;
			}
		}
	}  
	
	
	int u_ind = inds[u];
	vector<Temp_Tree_Node> NS;
	NS.reserve(tmp_vals.size());

	while (vit1 < tmp_vals.size()) {
		if (multi_level_vals[u_ind].next_ptr >= 0 ||
			tmp_vals[vit1].base < multi_level_vals[u_ind].base) {
			p_val = tmp_vals[vit1].val_p;
			k = tmp_vals[vit1].base << 6;
			while (p_val) {
				node v = k + __builtin_ctzll(p_val);
				// printf("v: %d!\n", v);
				NS.clear();
				p_cnt = get_intersection_mix(v, tmp_vals, NS);
				Tomita(NS, p_cnt, res);
				tmp_vals[vit1].val_p &= ~((ull)1 << __builtin_ctzll(p_val));
				p_val &= p_val-1;
			}
			vit1++;
		}
		else if (tmp_vals[vit1].base == multi_level_vals[u_ind].base) {
			p_val = tmp_vals[vit1].val_p & (~multi_level_vals[u_ind].val);
			k = tmp_vals[vit1].base << 6;
			while (p_val) {
				node v = k + __builtin_ctzll(p_val);
				// printf("v: %d!\n", v);
				NS.clear();
				p_cnt = get_intersection_mix(v, tmp_vals, NS);
				Tomita(NS, p_cnt, res);
				tmp_vals[vit1].val_p &= ~((ull)1 << __builtin_ctzll(p_val));
				p_val &= p_val-1;
			}
			vit1++;
			u_ind++;
		}
		else u_ind++;
	}
}

// void SIB_Forest::Tomita(vector<SIB_Forest_Node> &P, vector<SIB_Forest_Node> &X, ull &res) {
//     if (P.empty()) {
// 		if (X.empty()) res++;
// 		return;
// 	}

// 	node pivot = (P[0].base << 6) | __builtin_ctzll(P[0].val); 
// 	int pivot_ptr = inds[pivot];
// 	vector<SIB_Forest_Node> NP, NX;

// 	for (int i = 0; i < P.size(); i++) {
// 		int p_base = P[i].base;
// 		ull p_state = P[i].val;
// 		int p_high = p_base << 6;
// 		while (multi_level_vals[pivot_ptr].next_ptr < 0 &&
// 			multi_level_vals[pivot_ptr].base < p_base) pivot_ptr++;
		
// 		// Skip neighbors of the pivot vertex.
// 		if (multi_level_vals[pivot_ptr].next_ptr < 0 && 
// 				multi_level_vals[pivot_ptr].base == p_base) {
// 			p_state &= (~multi_level_vals[pivot_ptr].val);
// 			pivot_ptr++;
// 		} 

// 		while (p_state) {
// 			int p = (p_high | __builtin_ctzll(p_state));
// 			p_state &= (p_state - 1);

// 			get_intersection(p, P, NP);
// 			get_intersection(p, X, NX);
// 			Tomita(NP, NX, res);

// 			// Remove p from P.
// 			P[i].val &= ~((ull) 1 << (p & 63)); 
// 			// Insert p to X.
// 			ull x_state = (ull) 1 << (p & 63);
// 			SIB_Forest_Node x_sib(p_base, -1, x_state);
// 			int x_ptr = lower_bound(X.begin(), X.end(), x_sib, 
// 				[&](const SIB_Forest_Node &x, const SIB_Forest_Node &y) {
// 					return x.base < y.base;
// 				}) - X.begin();
// 			if (X[x_ptr].base == p_base) X[x_ptr].val |= x_state;
// 			else X.insert(X.begin() + x_ptr, x_sib);
//  		}
// 	}
// }


SIB_Forest_Iterator::SIB_Forest_Iterator(const SIB_Forest &G, node u) {
	multi_level_vals = G.get_vals();
	const int* inds = G.get_inds();
	curr_ptr = inds[u];
	curr_base = multi_level_vals[curr_ptr].base;
	curr_val = multi_level_vals[curr_ptr].val;
	is_valid = (inds[u+1] == curr_ptr) ? false : true;
}

SIB_Forest_Iterator& SIB_Forest_Iterator::operator++() {
	curr_val &= (curr_val -1);
	if (curr_val == 0) {
		while (curr_val == 0) {
			curr_ptr++;
			curr_val = multi_level_vals[curr_ptr].val;
			if (multi_level_vals[curr_ptr].next_ptr >= 0) {
				is_valid = false;
				return *this;
			}
		}
		curr_base = multi_level_vals[curr_ptr].base;
	}
	return *this;
}

node SIB_Forest_Iterator::get_node() const {
	return (curr_base << 6) | __builtin_ctzll(curr_val);
}

SIB_Forest_Node_Vector_Iterator::SIB_Forest_Node_Vector_Iterator(const vector<SIB_Forest_Node> &_SIB_Forest_nodes) {
	SIB_Forest_nodes = _SIB_Forest_nodes;
	curr_ptr = 0;
	curr_base = SIB_Forest_nodes[curr_ptr].base;
	curr_val = SIB_Forest_nodes[curr_ptr].val;
	is_valid = SIB_Forest_nodes.empty() ? false : true;
}

SIB_Forest_Node_Vector_Iterator& SIB_Forest_Node_Vector_Iterator::operator++() {
	curr_val &= (curr_val -1);
	if (curr_val == 0) {
		while (curr_val == 0) {
			curr_ptr++;
			curr_val = SIB_Forest_nodes[curr_ptr].val;
			if (curr_ptr >= SIB_Forest_nodes.size()) {
				is_valid = false;
				return *this;
			}
		}
		curr_base = SIB_Forest_nodes[curr_ptr].base;
	}
	return *this;
}

node SIB_Forest_Node_Vector_Iterator::get_node() const {
	return (curr_base << 6) + __builtin_ctzll(curr_val);
}