#include "graph.hpp"
#include "SIBTree.hpp"

template <typename T>
void load_vector_binary(string binaryfile, vector<T> &vec) {
    ifstream fin(binaryfile, ios::binary);
    fin.seekg(0, ios::end);
    streamsize size = fin.tellg();
    fin.seekg(0, ios::beg);
    vec.resize(size / sizeof(T));
    fin.read((char *)vec.data(), size);
    fin.close();
}

void load_vector(string file, vector<int> &vec) {
    ifstream fin(file);
    string line;
    while (getline(fin, line)) {
        vec.push_back(stoi(line));
    }
    fin.close();
}

discrete_distribution<> create_sampler(const Graph &g) {
    const int n = g.get_vertex_num();
    vector<node> candidates;
    vector<int> scores;
    scores.resize(n);
    for (int i = 0; i < n; i++) {
        // candidates.push_back(i);
        scores[i] = g.get_degree(i);
    }
    // sort(candidates.begin(), candidates.end(), [&](node a, node b) { return scores[a] > scores[b]; });
    // for (int i = 1000; i < n; i++) {
    //     scores[candidates[i]] = 0;
    // }
    return discrete_distribution<>(scores.begin(), scores.end());
}

// The operator test. With method "all" the three methods run one after the other in this
// process, each timed once, as before; note that the second and the third then start with
// the caches that the ones before them have left. With one of "merge", "sib_pipeline",
// "sib_multijoin" only that method runs, in `reps` passes over the query set, and the time
// of every pass is printed; the first pass starts right after the index was built.
void operator_test(const Graph &g, const int num_queries, const int query_len, const int random_seed,
                   const string &method = "all", const int reps = 1) {
    vector<vector<node>> queries(num_queries, vector<node>(query_len));
    std::mt19937 gen(random_seed);

    const int n = g.get_vertex_num();
    const int m = g.get_edge_num();
    // const node * csr_elist = g.get_csr_elist();
    // for (int i = 0; i < num_queries; i++) {
    //     for (int j = 0; j < query_len; j++) {
    //         queries[i][j] = csr_elist[gen() % m];
    //     }
    // }
    discrete_distribution<> dist = create_sampler(g);
    for (int i = 0; i < num_queries; i++) {
        for (int j = 0; j < query_len; j++) {
            queries[i][j] = dist(gen);
        }
    }

    vector<vector<node>> res(num_queries);
    time_counter _t;
    ull res_cnt = 0;
    auto run_merge = [&]() {
        for (int i = 0; i < num_queries; i++) {
            g.get_common_neighbors(queries[i], res[i]);
        }
    };
    auto run_sib_pipeline = [&](SIB_Forest &sib) {
        for (int i = 0; i < num_queries; i++) {
            res_cnt += sib.get_intersection_pipeline(queries[i], res[i]);
        }
    };
    auto run_sib_multijoin = [&](SIB_Forest &sib) {
        for (int i = 0; i < num_queries; i++) {
            res_cnt += sib.get_intersection(queries[i], res[i]);
        }
    };

    if (method == "all") {
        _t.start();
        run_merge();
        _t.stop();
        _t.print("Multiset Intersection (Merge)");

        SIB_Forest sib(g);
        _t.clean();
        _t.start();
        run_sib_pipeline(sib);
        _t.stop();
        _t.print("Multiset Intersection (SIB-Pipeline)");

        res_cnt = 0;
        _t.clean();
        _t.start();
        run_sib_multijoin(sib);
        _t.stop();
        _t.print("Multiset Intersection (SIB-Multijoin)");
        printf("res_cnt = %llu\n", res_cnt);
        return;
    }

    if (method == "merge") {
        for (int r = 0; r < reps; r++) {
            _t.clean();
            _t.start();
            run_merge();
            _t.stop();
            _t.print("Multiset Intersection (Merge), pass " + to_string(r));
        }
        return;
    }

    if (method == "sib_pipeline" || method == "sib_multijoin") {
        _t.start();
        SIB_Forest sib(g);
        _t.stop();
        _t.print("SIB forest construction");
        const string label = method == "sib_pipeline" ? "Multiset Intersection (SIB-Pipeline), pass "
                                                       : "Multiset Intersection (SIB-Multijoin), pass ";
        for (int r = 0; r < reps; r++) {
            _t.clean();
            _t.start();
            if (method == "sib_pipeline") run_sib_pipeline(sib);
            else run_sib_multijoin(sib);
            _t.stop();
            _t.print(label + to_string(r));
        }
        printf("res_cnt = %llu\n", res_cnt);
        return;
    }

    printf("unknown method %s: merge, sib_pipeline, sib_multijoin or all\n", method.c_str());
}

void dominance_graph_construction(const Graph &g) {
    time_counter _t;
    vector<vector<node>> res_csr, res_sib_pipeline, res_sib_multijoin;
    _t.start();
    ull res = g.create_dominance_graph(res_csr);
    // ull res = g.create_dominance_graph_cnt(res_csr);
    _t.stop();
    _t.print("dominance graph construction");
    printf("dominance graph construction finished. %llu edges.\n", res);

    SIB_Forest sib(g);
    _t.clean();
    _t.start();
    res = sib.create_dominance_graph_pipeline(res_sib_pipeline);
    _t.stop();
    _t.print("dominance graph construction (SIB-Tree-Pipeline)");
    printf("dominance graph construction finished. %llu edges.\n", res);

    for (int i = 0; i < res_csr.size(); i++) {
        if (res_csr[i].size() != res_sib_pipeline[i].size()) {
            printf("Error: %d\n", i);
            printf("res_csr[%d]: ", i);
            for (auto &x : res_csr[i]) printf("%d ", x);
            printf("\n");
            printf("res_sib_pipeline[%d]: ", i);
            for (auto &x : res_sib_pipeline[i]) printf("%d ", x);
            printf("\n");
            return;
        }
    }
    printf("Quick check passed.\n");


    _t.clean();
    _t.start();
    res = sib.create_dominance_graph(res_sib_multijoin);
    _t.stop();
    _t.print("dominance graph construction (SIB-Tree-MultiJoin)");
    printf("dominance graph construction finished. %llu edges.\n", res);

    for (int i = 0; i < res_csr.size(); i++) {
        if (res_csr[i].size() != res_sib_multijoin[i].size()) {
            printf("Error: %d\n", i);
            return;
        }
    }
    printf("Quick check passed.\n");
}

void quick_dominance_graph_construction(const Graph &g) {
    time_counter _t;
    vector<vector<node>> res_sib_multijoin;

    SIB_Forest sib(g);
    _t.start();
    ull res = sib.create_dominance_graph(res_sib_multijoin);
    _t.stop();
    _t.print("dominance graph construction (SIB-Tree-MultiJoin)");
    printf("dominance graph construction finished. %llu edges.\n", res);
}

void maximal_clique(const Graph &g, vector<node> &origin2new) {
    time_counter _t;
    _t.start();
    ull res = g.maximal_cliques();
    _t.stop();
    _t.print("maximal clique counting");
    printf("Maximal clique counting finished. %llu cliques.\n", res);

    SIB_Forest sib(g);
    _t.clean();
    _t.start();
    vector<int> DegenOrder;
    g.degenracy_order(DegenOrder);
    // res = sib.maximal_clique(DegenOrder, origin2new);
    res = sib.maximal_clique(DegenOrder);
    _t.stop();
    _t.print("maximal clique counting (SIB-Tree)");
    printf("Maximal clique counting finished. %llu cliques.\n", res);
}

void quick_maximal_clique(const Graph &g, vector<node> &origin2new) {
    time_counter _t;

    SIB_Forest sib(g);
    _t.start();
    vector<int> DegenOrder;
    g.degenracy_order(DegenOrder);
    // ull res = sib.maximal_clique(DegenOrder, origin2new);
    ull res = sib.maximal_clique(DegenOrder);
    _t.stop();
    _t.print("maximal clique counting (SIB-Tree)");
    printf("Maximal clique counting finished. %llu cliques.\n", res);
}

void triangle_counting(const Graph &g) {
    time_counter _t;
    _t.start();
    ull res = g.cnt_tri_merge();
    _t.stop();
    _t.print("triangle counting");
    printf("triangle counting finished. %llu edges.\n", res);

    SIB_Forest sib(g, true);
    _t.clean();
    _t.start();
    res = sib.cnt_tri();
    _t.stop();
    _t.print("triangle counting (SIB-Tree)");
    printf("triangle counting finished. %llu edges.\n", res);
}

void quick_triangle_counting(const Graph &g) {
    time_counter _t;

    SIB_Forest sib(g, true);
    _t.start();
    ull res = sib.cnt_tri();
    _t.stop();
    _t.print("triangle counting (SIB-Tree)");
    printf("triangle counting finished. %llu edges.\n", res);
}

void bfs(const Graph &g) {
    time_counter _t;
    vector<node> parents_csr, parent_sib;
    node source = rand() % g.get_vertex_num();
    _t.start();
    g.bfs(source, parents_csr);
    _t.stop();
    _t.print("BFS (CSR)");

    SIB_Forest sib(g);
    _t.clean();
    _t.start();
    sib.bfs(source, parent_sib);
    _t.stop();
    _t.print("BFS (SIB-Tree)");
}

void subgraph_matching(const Graph &g, const Graph &q) {
    time_counter _t;
    ull res;
    _t.start();
    res = g.subgraph_matching(q);
    _t.stop();
    _t.print("subgraph matching");
    printf("subgraph matching finished. %llu matches.\n", res);
    
    SIB_Forest sib(g);
    _t.clean();
    _t.start();
    res = sib.subgraph_matching_pipeline(q);
    _t.stop();
    _t.print("subgraph matching (SIB-Tree-Pipeline)");
    printf("subgraph matching finished. %llu matches.\n", res);

    _t.clean();
    _t.start();
    res = sib.subgraph_matching(q);
    _t.stop();
    _t.print("subgraph matching (SIB-Tree-MultiJoin)");
    printf("subgraph matching finished. %llu matches.\n", res);
}

void quick_subgraph_matching(const Graph &g, const Graph &q) {
    time_counter _t;
    ull res;
    
    SIB_Forest sib(g);

    _t.start();
    res = sib.subgraph_matching(q);
    _t.stop();
    _t.print("subgraph matching (SIB-Tree-MultiJoin)");
    printf("subgraph matching finished. %llu matches.\n", res);
}

int main(int argc, char **argv) {
    string task = argv[1];
    string graphdir = argv[2];
    string ordering = argv[3];
    Graph g(graphdir + "/origin/csr_vlist.bin", graphdir + "/origin/csr_elist.bin");
    vector<node> origin2new;
    if (ordering != "native") {
        load_vector(graphdir + "/" + ordering + "/origin2new.txt", origin2new);
        g.reorder(origin2new);
    }
    if (task == "bfs") {
        bfs(g);
    }
    if (task == "dominance") {
        
        if (ordering != "native") {
            quick_dominance_graph_construction(g);
        }
        else {
            dominance_graph_construction(g);
        }
    }
    if (task == "mc") {
        if (ordering != "native") {
            quick_maximal_clique(g, origin2new);
        }
        else {
            maximal_clique(g, origin2new);
        }
    }
    if (task == "ot") {
        int query_len = stoi(argv[4]);
        int query_num = stoi(argv[5]);
        int random_seed = stoi(argv[6]);
        // [method] [reps]: one method per process (merge, sib_pipeline, sib_multijoin), or all
        // three of them in process order when the method is not given.
        string method = argc > 7 ? argv[7] : "all";
        int reps = argc > 8 ? stoi(argv[8]) : 1;
        operator_test(g, query_num, query_len, random_seed, method, reps);
    }
    if (task == "tc") {
        if (ordering != "native") {
            quick_triangle_counting(g);
        }
        else {
            triangle_counting(g);
        }
    }
    if (task == "sm") {
        string querydir = argv[4];
        Graph q(querydir + "csr_vlist.bin", querydir + "csr_elist.bin");
        printf("Query graph has read.\n");
        if (ordering != "native") {
            quick_subgraph_matching(g, q);
        }
        else {
            subgraph_matching(g, q);
        }
    }
}