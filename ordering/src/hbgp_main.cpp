// HBGP ordering of the SIGMOD version, produced with the authors' own code: the loop that
// main() of reorder.cpp keeps commented out.
//   hbgp_order <graphdir> <output origin2new file> [top level, 2 by default]
// The forest constructors print the number of SIB-tree nodes, so the log holds the number
// before and after the reordering; every level prints its time, which leaves a trace when a
// run is stopped by a timeout.
#include "reorder.hpp"
#include "SIBTree.hpp"

#include <chrono>

using namespace std;

void save_vector(string path, const vector<int> &V);

int main(int argc, char **argv) {
    if (argc < 3) {
        printf("usage: hbgp_order <graphdir> <output origin2new file> [top level, 2 by default]\n");
        return 1;
    }
    string graphpath = argv[1], outputpath = argv[2];
    int top = argc > 3 ? atoi(argv[3]) : 2;
    Graph g(graphpath + "/origin/csr_vlist.bin", graphpath + "/origin/csr_elist.bin");
    printf("graph %s: %zu vertices, %zu edges\n", graphpath.c_str(), g.get_vertex_num(), g.get_edge_num());
    fflush(stdout);
    SIB_Forest g_sib_origin(g);
    auto t0 = chrono::steady_clock::now();
    vector<int> new_id, final_id, tmp;
    for (int i = top; i >= 0; --i) {
        if ((int)g.get_vertex_num() < PARTITION_SIZE[i]) continue;
        new_id.resize(g.get_vertex_num());
        HBGP(g, new_id, i);
        g.reorder(new_id);
        if (final_id.empty()) final_id = new_id;
        else {
            tmp.resize(new_id.size());
            for (size_t j = 0; j < new_id.size(); ++j) tmp[j] = new_id[final_id[j]];
            swap(tmp, final_id);
        }
        double s = chrono::duration<double>(chrono::steady_clock::now() - t0).count();
        printf("HBGP level %d done, %.1f s since the start\n", i, s);
        fflush(stdout);
    }
    double s = chrono::duration<double>(chrono::steady_clock::now() - t0).count();
    printf("HBGP Reordering: %.1f s\n", s);
    fflush(stdout);
    save_vector(outputpath, final_id);
    // The levels have permuted g one after the other: it is in the HBGP order already.
    SIB_Forest g_sib_hbgp(g);
    return 0;
}
