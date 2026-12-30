#ifndef GRAPH_HPP
#define GRAPH_HPP

#define SM_RES_SIZE 1e7

#pragma once
#include<algorithm>
#include<chrono>
#include<cmath>	
#include<fstream>
#include<iostream>
#include<map>
#include<memory>
#include<memory_resource>
#include<numeric>
#include<queue>
#include<random>
#include<sstream>
#include<stdio.h>
#include<string>
#include<string.h>
#include<unordered_map>
#include<unordered_set>
#include<vector>


using namespace std;
using namespace chrono;

typedef int node;
typedef long weight;
typedef unsigned long long ull;

struct time_counter {
    // std::chrono::_V2::steady_clock::time_point t_start, t_end;
    std::chrono::time_point<std::chrono::high_resolution_clock> t_start, t_end;
    ull t_cnt = 0;
    void start();
    void stop();
    void print(std::string s);
    void clean();
};

class Graph {
public:
	Graph(const string path, bool vertex_rehash);
	Graph(const string csr_vlist_binfile, const string csr_elist_binfile);
	bool has_directed_edge(node u, node v) const;
	const node* get_neighbors(node u, int &nbr_cnt) const;
	const node* get_csr_elist() const;
	node get_one_neighbor(node u, int k) const;
	int get_degree(node u) const;
	int summary_degree();
	size_t get_edge_num() const;
	size_t get_vertex_num() const;
	ull cnt_common_neighbors(node u, node v) const;
	ull cnt_common_neighbors(node u, const node* nodes, int size_node) const;
	ull cnt_common_neighbors(node u, const vector<node> &nodes) const;
	ull conditional_cnt_common_neighbor(node u, node v, node mu) const;
	ull get_common_neighbors(node u, const node* nodes, int size_node, node* res) const;
	ull get_common_neighbors(node u, const vector<pair<node, bool>> &P, vector<pair<node, bool>> &res) const;
	
	void create_dag();
	void get_neighbors(node u, vector<node>& neis) const;
	void get_common_neighbors(node u, node v, vector<node>& res) const;
	void get_common_neighbors(node u, const vector<node> &P, vector<node> &res) const;
	void get_common_neighbors(const vector<node> &nodes, vector<node> &res) const;
	void reorder(vector<int> &labels);
	void save(string path);
	void save_as_binfile(string csr_vlist_binfile, string csr_elist_binfile);

	// Algorithms.
	ull cnt_tri_merge() const;
	ull create_dominance_graph(vector<vector<node>> &res) const;
	ull create_dominance_graph_cnt(vector<vector<node>> &res) const;
	ull combo(ull a, ull b);
	ull four_cycle_listing(); 
	ull four_dimond_listing();
	ull four_clique_listing();
	ull maximal_cliques() const;
	ull subgraph_matching(const Graph &q) const;
	void bfs(node source, vector<node> &parents) const;
	void core_decomposition(vector<int> &core_numbers) const;
	void degenracy_order(vector<node> &origin2new) const;
	void dfs_helper(node u, vector<bool> &visited, vector<int> &new2origin) const;
	void get_dfs_order(node u, vector<int> &new2origin) const;
	// void subgraph_matching_helper(const Graph &q, unordered_set<node> &partial_matching, vector<int> &join_order, vector<std::vector<node>> &inter_res, ull &res) const; 
	void subgraph_matching_helper(const Graph &q, vector<node> &partial_matching, vector<bool> &partial_matching_flag, vector<vector<node>> &join_idx_sequences, ull &res) const;
	void Tomita(vector<node> &P, vector<node> &X, ull &res) const;

private:
	vector<int> csr_vlist;
	vector<node> csr_elist;
	size_t vertex_num, edge_num;
};

#endif // GRAPH_HPP