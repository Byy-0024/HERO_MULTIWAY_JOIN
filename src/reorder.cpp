#include"reorder.hpp"
#include"SIBTree.hpp"

using namespace std;
// using namespace boost;

vector<float> regularizer = {0.5, 0.5, 0.5, 0.2};

bool cmp(const pair<node, int>& x, const pair<node, int>& y) {
    if (x.second == y.second) return x.first < y.first;
    return x.second > y.second;
}

bool cmp2(const pair<node, int>& x, const pair<node, int>& y) {
    if (x.second == y.second) return x.first < y.first;
    return x.second < y.second;
}

void HBGP(const Graph &g, vector<int> &new_order, int level) {
    int n = g.get_vertex_num();
    new_order.resize(n);
    int part_size = PARTITION_SIZE[level];
    int sum_size = PARTITION_SIZE[level+1];
    int num_part = 64;
    int max_iter = (n / sum_size) + ((n & (sum_size-1)) ? 1 : 0);
    int left = 0, right = 0;
    vector<pair<node, int>> degrees;
    degrees.reserve(sum_size); 
    int *part_cnt = (int*)malloc(sizeof(int) * num_part);
    ull *nbr_labels = (ull*)malloc(sizeof(ull) * n);
    degrees.reserve(sum_size);
    vector<node> neis1;
    vector<node> neis2;

    for (int iter = 0; iter < max_iter; ++iter) {
        // printf("Max iteration: %d, current iteration: %d!\n", max_iter, iter);
        left = sum_size * iter;
        if (iter == max_iter - 1 && (n & (sum_size - 1))) {
            num_part = (n - left) / part_size;
            right = left + num_part * part_size;
        }
        else {
            right = left + sum_size;
        }


        degrees.clear();
        for (int i = left; i < right; ++i) {
            degrees.push_back({i, g.get_degree(i)});
        }
        sort(degrees.begin(), degrees.end(), cmp);
        Double_Linked_List deg(n, n);
        for (auto k : degrees) {
            deg.add(k.first - left);
        }

        memset(part_cnt, 0, num_part * sizeof(int));
        memset(nbr_labels, 0, sizeof(ull) * n);

        Linked_List_Heap candidates(num_part * degrees.size());
        int key, v_idx, p_idx;

        for (int i = 0; i < degrees.size(); ++i) {
            if (i == 0) {
                key = deg.pop_head();
                v_idx = key / num_part;
                p_idx = key % num_part;
                candidates.reset();
                for (int j = 0; j < num_part; ++j) candidates.del(v_idx * num_part + j);
            }
            else {
                key = candidates.pop();
                v_idx = key / num_part;
                p_idx = key % num_part;
                deg.del(v_idx);
                for (int j = 0; j < num_part; ++j) {
                    if (j == p_idx) continue;
                    candidates.del(v_idx * num_part + j);
                }
            }

            new_order[left + v_idx] = left + p_idx * part_size + part_cnt[p_idx];
            part_cnt[p_idx]++;
            if (part_cnt[p_idx] == part_size) {
                for (int j = 0; j < right - left; ++j) {
                    if (candidates.in_heap(j * num_part + p_idx))
                        candidates.del(j * num_part + p_idx);
                }
            }

            g.get_neighbors(left + v_idx, neis1);
            if (neis1.size() == 1) continue;
            for (auto u : neis1) {
                if (nbr_labels[u] & ((ull)1 << p_idx)) continue;
                nbr_labels[u] = p_idx;
                if (neis1.size() == 1) continue; 
                g.get_neighbors(u, neis2);
                for (auto w : neis2) {
                    if (w < left || w >= right) continue;
                    w = (w - left) * num_part + p_idx;
                    if (candidates.in_heap(w)) {
                        candidates.inc(w);
                    }
                }
            }  
        }
    }  
    if (right < n) {
        for (int i = right; i < n; ++i) new_order[i] = i;
    }
    free(nbr_labels); 
    free(part_cnt);
}

// void Greedy(const Graph &g, vector<int> &origin2new, int level) {
//     const int n = g.get_vertex_num();
//     time_counter _t_update, _t_accumulate, _t_sort;
//     int partition_size = pow(64, level);
//     int partition_num =  n / partition_size;
//     vector<unordered_set<int>> inverted_labels(n);
//     vector<vector<int>> partition_vertices(n);
//     for (auto p : partition_vertices) p.reserve(partition_size);
//     vector<int> partition_cnts(partition_num, 0);
//     vector<node> rest_vertices;
//     rest_vertices.reserve(n - partition_size * partition_num);
//     int first_empty_partition_idx = 0;
//     vector<pair<int,int>> degs;
//     degs.reserve(n);
//     _t_sort.start();
//     vector<node> neis;
//     for (node u = 0; u < n; ++u) {
//         int deg_sum = 0;
//         g.get_neighbors(u, neis);
//         for (auto v : neis) {
//             deg_sum += min(g.get_degree(v), g.get_degree(u));
//         }
//         degs.push_back(make_pair(u, deg_sum));
//     }
//     sort (degs.begin(), degs.end(), [](const pair<int,int> &a, const pair<int,int> &b) {
//         return a.second > b.second;
//     });
//     _t_sort.stop();
//     _t_sort.print("sort");
//     for (auto &p : degs) {
//         node u = p.first;
//         // int d = p.second;
//         int d = g.get_degree(u);
//         vector<node> neis;
//         vector<int> scores(partition_num, 0);
//         _t_accumulate.start();
//         g.get_neighbors(u, neis);
//         for (node v : neis) {
//             for (int partition_idx : inverted_labels[v]) {
//                 scores[partition_idx]++;
//             }
//         }
//         int max_score_idx = -1;
//         int max_score = -1;
//         for (int i = 0; i < partition_num; ++i) {
//             if (partition_cnts[i] >= partition_size) continue;
//             if (scores[i] > max_score) {
//                 max_score_idx = i;
//                 max_score = scores[i];
//             }
//         }
//         _t_accumulate.stop();
//         _t_update.start();
//         if (max_score_idx == -1) rest_vertices.push_back(u);
//         else {
//             if (max_score < d / 2) {
//                 while (first_empty_partition_idx < partition_num && partition_cnts[first_empty_partition_idx] > 0) 
//                     first_empty_partition_idx++;
//                 max_score_idx = first_empty_partition_idx < partition_num ? first_empty_partition_idx : max_score_idx;
//             }
//             partition_vertices[max_score_idx].push_back(u);
//             partition_cnts[max_score_idx]++;
//             for (node v : neis) {
//                 inverted_labels[v].insert(max_score_idx);
//             }
//         }
//         _t_update.stop();
//     }
//     _t_accumulate.print("Accumulate");
//     _t_update.print("Update");
//     for (int i = 0; i < partition_num; ++i) {
//         if (partition_vertices[i].size() < partition_size) {
//             printf("Error: partition %d is too small\n", i);
//             exit(1);
//         }
//         for (int j = 0; j < partition_vertices[i].size(); ++j) {
//             origin2new[partition_vertices[i][j]] = i * partition_size + j;
//         }
//     }
//     for (int i = 0; i < rest_vertices.size(); ++i) {
//         origin2new[rest_vertices[i]] = partition_num * partition_size + i;
//     }
// }

// void Greedy(const Graph &g, vector<int> &origin2new, int max_level) {
//     const int n = g.get_vertex_num();
//     time_counter _t_update, _t_accumulate, _t_sort;
//     vector<int> partition_nums(max_level, 0); 
//     vector<int> partition_sizes(max_level, 0);
//     vector<int> tail_partition_sizes(max_level, 0);
//     for (int i = 0; i < max_level; ++i) {
//         partition_sizes[i] = pow(64, i + 1);
//         partition_nums[i] = n / partition_sizes[i] + (n % partition_sizes[i] != 0);
//         tail_partition_sizes[i] = n % partition_sizes[i];

//         printf("level %d: partition_num: %d, partition_size: %d, tail_parititon_size: %d.\n", i, partition_nums[i], partition_sizes[i], tail_partition_sizes[i]);
//     }
//     vector<vector<unordered_set<int>>> inverted_labels(n, vector<unordered_set<int>>(max_level)); 
//     vector<vector<int>> partition_vertices(partition_nums[0]);
//     for (auto p : partition_vertices) p.reserve(64);
//     vector<vector<int>> partition_cnts(max_level);
//     for (int level = 0; level < max_level; ++level) {
//         partition_cnts[level].resize(partition_nums[level]);
//     }
    
//     vector<pair<int,int>> degs;
//     degs.reserve(n);
//     _t_sort.start();
//     vector<node> neis;
//     for (node u = 0; u < n; ++u) {
//         int deg_sum = 0;
//         g.get_neighbors(u, neis);
//         for (auto v : neis) {
//             deg_sum += min(g.get_degree(v), g.get_degree(u));
//         }
//         degs.push_back(make_pair(u, deg_sum));
//         // degs.push_back(make_pair(u, g.get_degree(u)));
//     }
//     sort (degs.begin(), degs.end(), [](const pair<int,int> &a, const pair<int,int> &b) {
//         return a.second > b.second;
//     });
//     _t_sort.stop();
//     _t_sort.print("sort");
//     bool print_log = true;
//     int print_cnt = 0;
//     for (auto &p : degs) {
//         node u = p.first;
//         int d = g.get_degree(u);
//         if (print_log) printf("u = %d, d = %d\n", u, d);
//         vector<node> neis;
//         _t_accumulate.start();
//         g.get_neighbors(u, neis);
//         int partition_idx = 0;
//         for (int level = max_level - 1; level >= 0; --level) {
//             int left = partition_idx << 6, right = min((partition_idx + 1) << 6, partition_nums[level]);
//             int curr_partition_num = partition_nums[level];
//             int curr_partition_size = partition_sizes[level];
//             vector<int> scores(curr_partition_num, 0);
//             for (node v : neis) {
//                 for (int partition_idx : inverted_labels[v][level]) {
//                     scores[partition_idx]++;
//                 }
//             }
//             int max_score_idx = -1;
//             int max_score = -1;
//             vector<int> not_full_partitions;
//             vector<int> empty_partitions;
//             not_full_partitions.reserve(64);
//             empty_partitions.reserve(64);
//             for (int i = left; i < right; ++i) {
//                 // if (print_log) printf("---- curr_partition_idx = %d, curr_partition_cnt = %d\n", i, partition_cnts[level][i]);
//                 if (i == partition_nums[level] - 1 && partition_cnts[level][i] == tail_partition_sizes[level]) continue;
//                 if (partition_cnts[level][i] >= partition_sizes[level]) continue;
//                 not_full_partitions.push_back(i);
//                 if (scores[i] > max_score) {
//                     max_score_idx = i;
//                     max_score = scores[i];
//                 }
//                 if (partition_cnts[level][i] == 0) empty_partitions.push_back(i);
//             }
            
//             if (print_log) printf("-- max_score = %d\n", max_score);
//             if (max_score <= 0) {
//                 partition_idx = empty_partitions.empty() ? not_full_partitions[rand() % not_full_partitions.size()] : empty_partitions[rand() % empty_partitions.size()];
//             }
//             else {
//                 if (max_score >= d / 2) {
//                     partition_idx = max_score_idx;
//                 }
//                 else {
//                     partition_idx = empty_partitions.empty() ? max_score_idx : empty_partitions[rand() % empty_partitions.size()];
//                 }
//             }
//             if (print_log) printf("-- level = %d, partition_idx = %d\n", level, partition_idx);
//         }
//         _t_accumulate.stop();
//         _t_update.start();
//         partition_vertices[partition_idx].push_back(u);
//         int curr_partition_idx = partition_idx;
//         for (int level = 0; level < max_level; ++level) {
//             partition_cnts[level][curr_partition_idx]++;
//             curr_partition_idx = curr_partition_idx >> 6;
//         }
//         for (node v : neis) {
//             curr_partition_idx = partition_idx;
//             for (int level = 0; level < max_level; ++level) {
//                 inverted_labels[v][level].insert(curr_partition_idx);
//                 curr_partition_idx = curr_partition_idx >> 6;
//             }
//         }
//         _t_update.stop();
//         print_cnt++;
//         if (print_cnt > 5) print_log = false;
//     }
//     _t_accumulate.print("Accumulate");
//     _t_update.print("Update");
//     for (int i = 0; i < partition_nums[0]; ++i) {
//         if (i < partition_nums[0] - 1 && partition_vertices[i].size() < 64) {
//             printf("Error: partition %d is too small\n", i);
//             exit(1);
//         }
//         for (int j = 0; j < partition_vertices[i].size(); ++j) {
//             origin2new[partition_vertices[i][j]] = i * 64 + j;
//         }
//     }
// }

void dfs_helper(node u, const vector<vector<node>> &dominate, vector<bool> &has_seen, vector<int> &new2origin) {
    if (has_seen[u]) return;
    has_seen[u] = true;
    for (node v : dominate[u]) {
        if (has_seen[v]) continue;
        if (dominate[v].size() > 32)
            dfs_helper(v, dominate, has_seen, new2origin);
        else {
            has_seen[v] = true;
            new2origin.push_back(v);
            for (node w : dominate[v]) {
                if (has_seen[w]) continue;
                has_seen[w] = true;
                new2origin.push_back(w);
            }
        }
    }
    new2origin.push_back(u);
}

// void generate_heuristic_order(const Graph &g, vector<node> &order) {
//     const int n = g.get_vertex_num();
//     vector<node> candidates;
//     candidates.reserve(n);
    
//     SIB_Forest sib(g);
//     vector<vector<node>> dominated_by(n);
//     vector<vector<node>> dominate(n);
//     sib.create_dominance_graph(dominated_by);
//     for (node u = 0; u < n; ++u) {
//         for (node v : dominated_by[u]) {
//             if (u == v) continue;
//             dominate[v].push_back(u);
//         }
//     }
//     vector<int> dominate_cnt(n, 0);
//     for (node u = 0; u < n; ++u) { 
//         sort(dominated_by[u].begin(), dominated_by[u].end(), 
//         [&dominate](node u, node v) {
//             return dominate[u].size() < dominate[v].size();
//         });
//         dominate_cnt[u] = dominate[u].size();
//         if (dominate_cnt[u] == 0) candidates.push_back(u);
//     }

//     sort(candidates.begin(), candidates.end(), 
//     [&dominated_by](node u, node v) {
//         return dominated_by[u].size() > dominated_by[v].size();
//     });

//     // printf("candidates.size()= %d\n", candidates.size());
//     vector<bool> has_seen(n, false);
//     unordered_map<node, vector<node>> tmp;
//     order.reserve(n);
//     int _cnt = 0;
//     for (node u : candidates) {
//         // dfs_helper(u, dominate, has_seen, order);
//         if (has_seen[u] || dominated_by[u].empty()) continue;
//         node root = dominated_by[u][0];
//         for (node v : dominated_by[u]) {
//             if (dominate_cnt[v] > 64) break;
//             root = v;
//         }
//         if (root == u) continue;
//         has_seen[root] = true;
//         for (node w : dominated_by[root]) dominate_cnt[w]--;
//         tmp[root] = {};
//         for (node v : dominate[root]) {
//             if (has_seen[v]) continue;
//             has_seen[v] = true;
//             tmp[root].push_back(v);
//             for (node w : dominated_by[v]) {
//                 dominate_cnt[w]--;
//                 if (dominate_cnt[w] == 0) candidates.push_back(w);
//             }
//         }
//     }

//     candidates.clear();
//     for (node u = 0; u < n; ++u) {
//         if (has_seen[u]) continue;
//         candidates.push_back(u);
//     }
//     for (auto &[u, _u] : tmp) candidates.push_back(u);
//     sort(candidates.begin(), candidates.end(), [&g](node u, node v) {
//         return g.get_degree(u) > g.get_degree(v);
//     });
//     for (node u : candidates) {
//         order.push_back(u);
//         if (tmp.count(u)) {
//             for (node v : tmp[u]) 
//                 order.push_back(v);
//         }
//     }
//     printf("heuristic order size: %lu\n", order.size());
// }

// alpha is the weight of the second term of the score, the paper's Eq. (score): the
// fraction of the neighbours of u that a partition already has neighbours of, plus
// alpha over one more than the number of vertices it holds. The 0.1 in the first term
// keeps a partition from scoring zero; the paper's formula has no such term.
void Greedy(const Graph &g, vector<int> &origin2new, float alpha) {
    const int n = g.get_vertex_num();
    time_counter _t_update, _t_accumulate, _t_sort;
    int max_level = 1;
    while (pow(64, max_level) < n) max_level++;
    vector<int> partition_nums(max_level, 0); 
    vector<int> partition_sizes(max_level, 0);
    vector<int> tail_partition_sizes(max_level, 0);
    for (int i = 0; i < max_level; ++i) {
        partition_sizes[i] = pow(64, i + 1);
        partition_nums[i] = n / partition_sizes[i] + (n % partition_sizes[i] != 0);
        tail_partition_sizes[i] = n % partition_sizes[i];

        printf("level %d: partition_num: %d, partition_size: %d, tail_parititon_size: %d.\n", i, partition_nums[i], partition_sizes[i], tail_partition_sizes[i]);
    }
    vector<SIB_Tree> inverted_indices;
    inverted_indices.reserve(n);
    for (node u = 0; u < n; ++u) {
        inverted_indices.emplace_back(SIB_Tree(max_level - 1));
    }
    vector<vector<int>> partition_vertices(partition_nums[0]);
    for (auto p : partition_vertices) p.reserve(64);
    vector<vector<int>> partition_cnts(max_level);
    for (int level = 0; level < max_level; ++level) {
        partition_cnts[level].resize(partition_nums[level]);
        partition_cnts[level][partition_nums[level]-1] = partition_sizes[level] - tail_partition_sizes[level];
    }
    
    _t_sort.start();
    vector<node> candidates;
    for (node u = 0; u < n; ++u) {
        candidates.push_back(u);
    }
    // generate_heuristic_order(g, candidates);
    // vector<int> core_numbers;
    // g.core_decomposition(core_numbers);
    // sort(candidates.begin(), candidates.end(), [&core_numbers](node u, node v) {
    //     return core_numbers[u] > core_numbers[v];
    // });
    sort(candidates.begin(), candidates.end(), [&](node u, node v) {
        return g.get_degree(u) > g.get_degree(v);
    });

    _t_sort.stop();
    _t_sort.print("sort");

    int init_cnt = 0;

    bool print_log = false;
    for (auto &u : candidates) {
        int d = g.get_degree(u);
        if (print_log) printf("u = %d, d = %d\n", u, d);
        vector<node> neis;
        int partition_idx = 0;
        _t_accumulate.start();
        if (init_cnt < 0) {
            partition_idx = init_cnt++;
        }
        else {
            g.get_neighbors(u, neis);
            for (int level = max_level - 2; level >= 0; --level) {
                int left = partition_idx << 6, right = min((partition_idx + 1) << 6, partition_nums[level]);
                int curr_partition_num = partition_nums[level];
                int curr_partition_size = partition_sizes[level];
                vector<float> scores(curr_partition_num, 0.0);
                if (print_log) printf("---- Search partition_idx = %d at level %d \n", partition_idx, level + 1);
                for (node v : neis) {
                    SIB_Tree_Node* _v = inverted_indices[v].get_SIB_Tree_Node(partition_idx, level + 1);
                    if (_v == nullptr) continue;
                    int _v_base = _v->base;
                    ull _v_val = _v->val;
                    while (_v_val) {
                        int _v_offset = __builtin_ctzll(_v_val);
                        _v_val &= (_v_val - 1);
                        scores[(_v_base << 6) + _v_offset]++;
                    }
                }
                int max_score_idx = -1;
                float max_score = 0.0;
                for (int i = left; i < right; ++i) {
                    // if (print_log) printf("---- curr_partition_idx = %d, curr_partition_cnt = %d\n", i, partition_cnts[level][i]);
                    if (partition_cnts[level][i] >= partition_sizes[level]) continue;
                    float score = (0.1+scores[i])/(d+0.1) + alpha/(1+partition_cnts[level][i]);
                    if (score > max_score) {
                        max_score_idx = i;
                        max_score = score;
                    }
                }
                if (max_score <= 0) {
                    partition_idx = min_element(partition_cnts[level].begin() + left, partition_cnts[level].begin() + right) - partition_cnts[level].begin();
                }
                else {
                    partition_idx = max_score_idx;
                }
                // for (int i = left; i < right; ++i) {
                //     if (partition_cnts[level][i] >= partition_sizes[level]) {
                //         scores[i] = 0.0;
                //         continue;
                //     }
                //     scores[i] = (0.1 + scores[i]) /sqrt(0.1+partition_cnts[level][i]);
                // }
                // discrete_distribution<> dist(scores.begin() + left, scores.begin() + right);
                // partition_idx = left + dist(rand);
                if (print_log) printf("-- level = %d, partition_idx = %d\n", level, partition_idx);
            }
        }
        _t_accumulate.stop();
        _t_update.start();
        partition_vertices[partition_idx].push_back(u);
        int curr_partition_idx = partition_idx;
        for (int level = 0; level < max_level; ++level) {
            partition_cnts[level][curr_partition_idx]++;
            curr_partition_idx = curr_partition_idx >> 6;
        }
        for (node v : neis) {
            inverted_indices[v].insert_leaf(partition_idx);
        }
        _t_update.stop();
    }
    _t_accumulate.print("Accumulate");
    _t_update.print("Update");
    for (int i = 0; i < partition_nums[0]; ++i) {
        if (i < partition_nums[0] - 1 && partition_vertices[i].size() < 64) {
            printf("Error: partition %d is too small\n", i);
            exit(1);
        }
        for (int j = 0; j < partition_vertices[i].size(); ++j) {
            origin2new[partition_vertices[i][j]] = i * 64 + j;
        }
    }
}

// void Greedy(const Graph &g, vector<int> &origin2new) {
//     const int n = g.get_vertex_num();
//     mt19937 rand(0);
//     time_counter _t_update, _t_accumulate, _t_sort;
//     int max_level = 1;
//     while (pow(64, max_level) < n) max_level++;
//     vector<int> partition_nums(max_level, 0); 
//     vector<int> partition_sizes(max_level, 0);
//     vector<int> tail_partition_sizes(max_level, 0);
//     for (int i = 0; i < max_level; ++i) {
//         partition_sizes[i] = pow(64, i + 1);
//         partition_nums[i] = n / partition_sizes[i] + (n % partition_sizes[i] != 0);
//         tail_partition_sizes[i] = n % partition_sizes[i];

//         printf("level %d: partition_num: %d, partition_size: %d, tail_parititon_size: %d.\n", i, partition_nums[i], partition_sizes[i], tail_partition_sizes[i]);
//     }
//     vector<SIB_Tree> inverted_indices;
//     inverted_indices.reserve(n);
//     for (node u = 0; u < n; ++u) {
//         inverted_indices.emplace_back(SIB_Tree(max_level - 1));
//     }
//     vector<vector<int>> partition_vertices(partition_nums[0]);
//     for (auto p : partition_vertices) p.reserve(64);
//     vector<vector<int>> partition_cnts(max_level);
//     for (int level = 0; level < max_level; ++level) {
//         partition_cnts[level].resize(partition_nums[level]);
//     }
    
//     _t_sort.start();
//     vector<node> candidates;
//     // generate_heuristic_order(g, candidates);
//     vector<int> core_numbers;
//     g.core_decomposition(core_numbers);
//     for (node u = 0; u < n; ++u) {
//         candidates.push_back(u);
//     }
//     sort(candidates.begin(), candidates.end(), [&core_numbers](node u, node v) {
//         return core_numbers[u] > core_numbers[v];
//     });

//     _t_sort.stop();
//     _t_sort.print("sort");

//     int init_cnt = 0;

//     bool print_log = false;
//     for (auto &u : candidates) {
//         int d = g.get_degree(u);
//         if (print_log) printf("u = %d, d = %d\n", u, d);
//         vector<node> neis;
//         int partition_idx = 0;
//         _t_accumulate.start();
//         if (init_cnt < 0) {
//             partition_idx = init_cnt++;
//         }
//         else {
//             g.get_neighbors(u, neis);
//             for (int level = max_level - 2; level >= 0; --level) {
//                 int left = partition_idx << 6, right = min((partition_idx + 1) << 6, partition_nums[level]);
//                 int curr_partition_num = partition_nums[level];
//                 int curr_partition_size = partition_sizes[level];
//                 vector<float> scores(curr_partition_num, 0.0);
//                 if (print_log) printf("---- Search partition_idx = %d at level %d \n", partition_idx, level + 1);
//                 for (node v : neis) {
//                     SIB_Tree_Node* _v = inverted_indices[v].get_SIB_Tree_Node(partition_idx, level + 1);
//                     if (_v == nullptr) continue;
//                     int _v_base = _v->base;
//                     ull _v_val = _v->val;
//                     while (_v_val) {
//                         int _v_offset = __builtin_ctzll(_v_val);
//                         _v_val &= (_v_val - 1);
//                         scores[(_v_base << 6) + _v_offset] += 1.0;
//                     }
//                 }
//                 // if (print_cnt < 5) print_log = true;
//                 int max_score_idx = -1;
//                 float max_score = -1;
//                 vector<int> not_full_partitions;
//                 vector<int> empty_partitions;
//                 not_full_partitions.reserve(64);
//                 empty_partitions.reserve(64);
//                 for (int i = left; i < right; ++i) {
//                     // if (print_log) printf("---- curr_partition_idx = %d, curr_partition_cnt = %d\n", i, partition_cnts[level][i]);
//                     if (i == partition_nums[level] - 1 && partition_cnts[level][i] == tail_partition_sizes[level]) continue;
//                     if (partition_cnts[level][i] >= partition_sizes[level]) continue;
//                     not_full_partitions.push_back(i);
//                     float score = (0.1+scores[i])/(d+0.1) + 0.5/(1+partition_cnts[level][i]);
//                     if (score > max_score) {
//                         max_score_idx = i;
//                         max_score = score;
//                     }
//                     if (partition_cnts[level][i] == 0) empty_partitions.push_back(i);
//                 }
                
//                 if (scores[max_score_idx] <= 0) {
//                     partition_idx = empty_partitions.empty() ? not_full_partitions[rand() % not_full_partitions.size()] : empty_partitions[rand() % empty_partitions.size()];
//                     // partition_idx = min_element(partition_cnts[level].begin() + left, partition_cnts[level].begin() + right) - partition_cnts[level].begin();
//                 }
//                 else {
//                     partition_idx = max_score_idx;
//                 }
//                 // for (int i = left; i < right; ++i) {
//                 //     if (i == partition_nums[level] - 1 && partition_cnts[level][i] == tail_partition_sizes[level]) {
//                 //         scores [i] = 0;
//                 //         continue;
//                 //     }
//                 //     if (partition_cnts[level][i] >= partition_sizes[level]) {
//                 //         scores[i] = 0;
//                 //         continue;
//                 //     }
//                 //     scores[i] = (0.1 + scores[i]) /sqrt(1+partition_cnts[level][i]);
//                 // }
//                 // discrete_distribution<> dist(scores.begin() + left, scores.begin() + right);
//                 // partition_idx = left + dist(rand);
//             }
//         }
//         _t_accumulate.stop();
//         _t_update.start();
//         partition_vertices[partition_idx].push_back(u);
//         int curr_partition_idx = partition_idx;
//         for (int level = 0; level < max_level; ++level) {
//             partition_cnts[level][curr_partition_idx]++;
//             curr_partition_idx = curr_partition_idx >> 6;
//         }
//         for (node v : neis) {
//             inverted_indices[v].insert_leaf(partition_idx);
//         }
//         _t_update.stop();
//     }
//     _t_accumulate.print("Accumulate");
//     _t_update.print("Update");
//     for (int i = 0; i < partition_nums[0]; ++i) {
//         if (i < partition_nums[0] - 1 && partition_vertices[i].size() < 64) {
//             printf("Error: partition %d is too small\n", i);
//             exit(1);
//         }
//         for (int j = 0; j < partition_vertices[i].size(); ++j) {
//             origin2new[partition_vertices[i][j]] = i * 64 + j;
//         }
//     }
// }

void dominance_greedy(const Graph &g, vector<int> &origin2new) {
    const int n = g.get_vertex_num();
    const int partition_size = 64;
    const int partition_num = n / partition_size + (n % partition_size != 0);
    vector<int> vertex_in_partition(n, -1);
    vector<vector<node>> partition_vertices(partition_num);

    vector<vector<node>> dominated_by(n);
    vector<vector<node>> dominate(n);
    vector<int> dominated_by_cnt(n, 0);
    vector<int> dominate_cnt(n, 0);
    vector<node> candidates;
    candidates.reserve(n);
    SIB_Forest sib(g);
    sib.create_dominance_graph(dominated_by);
    int _cnt = 0;
    for (node u = 0; u < n; u++) {
        for (node v : dominated_by[u]) {
            dominate[v].push_back(u);
        }
        if (dominated_by[u].size() <= 1) _cnt++;
        dominated_by_cnt[u] = dominated_by[u].size();
    }
    printf("nei_skyline_cnt = %d\n", _cnt);
    for (node u = 0; u < n; u++) {
        dominate_cnt[u] = dominate[u].size();
        // if (dominate_cnt[u] >= partition_size) 
        candidates.push_back(u);
    }
    printf("candidate_roots_cnt = %lu\n", candidates.size());

    sort(candidates.begin(), candidates.end(), [&g](node u, node v) {
        return g.get_degree(u) > g.get_degree(v);
    });

    int curr_partition = 0;
    while (!candidates.empty()) {
        node u = candidates.back();
        candidates.pop_back();
        if (vertex_in_partition[u] != -1) continue;
        if (dominate_cnt[u] <= 1) continue;
        sort(dominate[u].begin(), dominate[u].end(), 
            [&dominate_cnt](node a, node b) {
                return dominate_cnt[a] < dominate_cnt[b];
            }
            // [&g](node a, node b) {
            //     return g.get_degree(a) > g.get_degree(b);
            // }
        );
        vertex_in_partition[u] = curr_partition;
        partition_vertices[curr_partition].push_back(u);
        for (node w : dominated_by[u]) dominate_cnt[w]--;
        for (node w : dominate[u]) dominated_by_cnt[w]--;
        for (node v : dominate[u]) {
            if (vertex_in_partition[v] != -1) continue;
            vertex_in_partition[v] = curr_partition;
            partition_vertices[curr_partition].push_back(v);
            for (node w : dominated_by[v]) dominate_cnt[w]--;
            for (node w : dominate[v]) dominated_by_cnt[w]--;
            if (partition_vertices[curr_partition].size() == partition_size) break;
        }
        curr_partition++;
    }

    printf("Constructed %d/%d partitions.\n", curr_partition, partition_num);
}

void save_vector(string path, const vector<int> &V) {
    ofstream f(path);
    for (auto v : V) {
        f << v << endl;
    }
    f.close();
}

int main(int argc, char **argv) {
    if (argc < 3) {
        printf("usage: reorder <graphdir> <output origin2new file> [alpha: the weight of the second term of the score, 0.5 by default]\n");
        return 1;
    }
    string graphpath = argv[1];
    string outputpath = argv[2];
    // Without a third argument the program behaves as it did when 0.5 was written in Greedy.
    float alpha = argc > 3 ? stof(argv[3]) : 0.5f;
    Graph g(graphpath + "/origin/csr_vlist.bin", graphpath + "/origin/csr_elist.bin");
    vector<int> origin2new(g.get_vertex_num());
    time_counter _t;

    SIB_Forest g_sib_origin(g);
    _t.start();
    // dominance_greedy(g, origin2new);
    printf("Greedy reordering: alpha = %g\n", alpha);
    Greedy(g, origin2new, alpha);
    _t.stop();
    _t.print("Greedy Reordering");
    save_vector(outputpath, origin2new);
    g.reorder(origin2new);

    // _t.start();
    // vector<int> new_id;
    // vector<int> final_id;
    // vector<int> tmp;
    // for (int i = 2; i >= 0; --i) {
    //     if (g.get_vertex_num() < PARTITION_SIZE[i]) continue;
    //     new_id.resize(g.get_vertex_num());
    //     HBGP(g, new_id, i);
    //     g.reorder(new_id);
    //     if (final_id.empty()) final_id = new_id;
    //     else {
    //         tmp.resize(new_id.size());
    //         for (int j = 0; j < new_id.size(); ++j) {
    //             tmp[j] = new_id[final_id[j]];
    //         }
    //         swap(tmp, final_id);
    //     }
    // }
    // _t.stop();
    // _t.print("HBGP Reordering");
    // save_vector(outputpath,final_id);
    // g.reorder(final_id);
    
    SIB_Forest g_sib_greedy(g);
    return 0;
}