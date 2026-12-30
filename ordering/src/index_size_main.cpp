// index_size_main.cpp — the size of the SIB-tree index under an ordering on disk (Fig. 11 of the
// paper): builds the forest on the graph in that ordering and nothing more. The constructor prints
// "SIB-Tree node num", the number that the figure shows relative to the native ordering.
//   index_size <graphdir> <ordering>
// The ordering is <graphdir>/<ordering>/origin2new.txt; "native" is the graph as it is.
#include "graph.hpp"
#include "SIBTree.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

using namespace std;

static void load_vector(string file, vector<int> &vec) {
    ifstream fin(file);
    if (!fin) {
        printf("cannot open %s\n", file.c_str());
        exit(1);
    }
    string line;
    while (getline(fin, line)) vec.push_back(stoi(line));
}

int main(int argc, char **argv) {
    if (argc < 3) {
        printf("usage: index_size <graphdir> <ordering>\n");
        return 1;
    }
    string graphpath = argv[1], ordering = argv[2];
    Graph g(graphpath + "/origin/csr_vlist.bin", graphpath + "/origin/csr_elist.bin");
    printf("graph %s: %zu vertices, %zu edges, ordering %s\n", graphpath.c_str(), g.get_vertex_num(),
           g.get_edge_num(), ordering.c_str());
    fflush(stdout);
    if (ordering != "native") {
        vector<node> origin2new;
        load_vector(graphpath + "/" + ordering + "/origin2new.txt", origin2new);
        if (origin2new.size() != g.get_vertex_num()) {
            printf("the ordering file has %zu ids, the graph has %zu vertices\n", origin2new.size(),
                   g.get_vertex_num());
            return 1;
        }
        g.reorder(origin2new);
    }
    SIB_Forest forest(g);
    printf("index_size ordering=%s done\n", ordering.c_str());
    return 0;
}
