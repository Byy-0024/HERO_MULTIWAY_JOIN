#include"graph.hpp"

struct SIB_Tree_Node {
	int base;
	ull val;
	vector<SIB_Tree_Node*> children;
	SIB_Tree_Node(int b, ull v) : base(b), val(v) {}
};

class SIB_Tree{
public:
	SIB_Tree(int max_level) : max_level(max_level), root(new SIB_Tree_Node(0, 0)){};
	bool empty();
	SIB_Tree_Node* get_SIB_Tree_Node(int base, int level);
	void insert_leaf(int base);
	void print_tree_bfs();
private:
	SIB_Tree_Node* root;
	int max_level;
};

struct SIB_Forest_Node {
	int base;
	int next_ptr;
	ull val;
	SIB_Forest_Node(int b, int n, ull v) : base(b), next_ptr(n), val(v) {}
};

struct Temp_Tree_Node{
	int base;
	ull val_s;
	ull val_p;
	Temp_Tree_Node(int b, ull s, ull p) : base(b), val_s(s), val_p(p) {}
};

// The node pointers of one multi-way intersection: one row per level of the forest, with
// room for `capacity` sets in every row. The rows only grow. A call from several threads
// gives every thread its own SIB_Scratch; the overloads without one use a scratch per
// thread. `bound` is the room the helper takes for the result when it writes the first
// element of it: the size of the smallest of the sets.
struct SIB_Scratch {
	int levels = 0, capacity = 32;
	int bound = 0;
	vector<int> ptrs;

	void fit(int _levels, int d) {
		if (_levels != levels || d > capacity) {
			// The first time the rows are laid out there is nothing to double.
			capacity = _levels == levels ? max(2 * capacity, d) : max(capacity, d);
			levels = _levels;
			ptrs.assign((size_t)levels * capacity, 0);
		}
	}
	int *row(int level) { return ptrs.data() + (size_t)level * capacity; }
};

class SIB_Forest {
public:
	SIB_Forest(const Graph &g);
	SIB_Forest(const Graph &g, bool reduct_one);
	~SIB_Forest();
	bool is_edge(node u, node v);
	const int* get_inds() const;
	const SIB_Forest_Node *get_vals() const;
	ull count_intersection(node u, node v);
	ull count_intersection(node u, const vector<Temp_Tree_Node> &S);
	ull count_intersection(node u, const vector<SIB_Forest_Node> &tmp_vals);
	ull count_intersection(const vector<node> &nodes, SIB_Scratch &scratch) const;
	ull count_intersection(const vector<node> &nodes) const;
	ull count_intersection_mix(node u, const vector<Temp_Tree_Node> &tmp_vals);
	ull count_intersection_pipeline(const vector<node> &nodes);
	ull conditional_cuont_intersection(node u, node v, int mu);
	ull helper(node u, node v, int u_ptr, int v_ptr, int current_level);
	ull helper(node u, node v, int u_ptr, int v_ptr, int current_level, int mu);
	ull helper(node u, node v, int u_ptr, int v_ptr, int current_level, vector<node> &res) const;
	ull helper(node u, node v, int u_ptr, int v_ptr, int current_level, vector<SIB_Forest_Node> &res);
	ull helper(node u, const vector<SIB_Forest_Node> &tmp_vals, int u_ptr, int v_ptr, int current_level, vector<SIB_Forest_Node> &res);
	ull helper(int d, SIB_Scratch &scratch, int current_level) const;
	ull helper(int d, SIB_Scratch &scratch, int current_level, vector<node> &res) const;
	ull get_intersection(node u, node v, vector<node> &res) const;
	ull get_intersection(node u, node v, vector<SIB_Forest_Node> &res);
	ull get_intersection(node u, const vector<SIB_Forest_Node> &tmp_vals, vector<SIB_Forest_Node> &res);
	ull get_intersection(const vector<node> &nodes, vector<node> &res, SIB_Scratch &scratch) const;
	ull get_intersection(const vector<node> &nodes, vector<node> &res) const;
	ull get_intersection_pipeline(const vector<node> &nodes, vector<node> &res);
	ull get_intersection_mix(node u, const vector<Temp_Tree_Node> &tmp_vals, vector<Temp_Tree_Node> &res);
	void create_tmp_index(int &num_forest_nodes, SIB_Forest_Node* new_vals);
	void print_cnt();
	void cnt_leaves();

	// Algorithms.
	ull cnt_tri();
	ull create_dominance_graph_pipeline(vector<vector<node>> &res);
	ull create_dominance_graph(vector<vector<node>> &res);
	ull four_cycle_listing();
	ull four_dimond_listing();
	ull four_clique_listing();
	// ull maximal_clique(vector<int> &DegenOrder, vector<node> &origin2new);
	ull maximal_clique(vector<int> &DegenOrder);
	ull subgraph_matching(const Graph &q);
	ull subgraph_matching_pipeline(const Graph &q);
	void bfs(node source, vector<node> &parents);
	void subgraph_matching_helper(const Graph &q, vector<node> &partial_matching, vector<bool> &partial_matching_flag, vector<vector<node>> &join_idx_sequences, ull &res);
	void subgraph_matching_pipeline_helper(const Graph &q, vector<node> &partial_matching, vector<vector<node>> &join_idx_sequences, ull &res);
	void Tomita(vector<Temp_Tree_Node> &tmp_vals, ull &p_cnt, ull &res);
	// void Tomita(vector<SIB_Forest_Node> &P, vector<SIB_Forest_Node> &X, ull &res);

private:
	int n, m, max_level, max_degree;
	vector<int> inds;
	vector<int> degrees;
	vector<SIB_Forest_Node> multi_level_vals;
	vector<ull> cnt;
};


struct SIB_Forest_Iterator {
	const SIB_Forest_Node *multi_level_vals;
	int curr_base;
	int curr_ptr;
	ull curr_val;
	bool is_valid;
	SIB_Forest_Iterator(const SIB_Forest &G, node u);
	SIB_Forest_Iterator& operator++();
	node get_node() const;
};

struct SIB_Forest_Node_Vector_Iterator {
    vector<SIB_Forest_Node> SIB_Forest_nodes;
    int curr_ptr;
	int curr_base;
	ull curr_val;
	bool is_valid;
	SIB_Forest_Node_Vector_Iterator(const vector<SIB_Forest_Node> &_SIB_Forest_nodes);
	SIB_Forest_Node_Vector_Iterator& operator++();
	node get_node() const;
};