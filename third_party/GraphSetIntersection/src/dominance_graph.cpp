// ####### Developed by Boyu Yang, for supplymentary experiment of dominance graph construction.

#include "util.hpp"
#include "bitpack_dominance_graph.hpp"
// #include "org_triangle_count.hpp"
#include "roaring_dominance_graph.hpp"
using namespace std;


struct timeval time_start;
struct timeval time_end;

string graph_file_path = "../data/youtube_cont_GRO.txt";

BPDominanceGraph dg;
// RoaringDominanceGraph dg;
// OrgTriangleCount tc;

int main(int argc, char* argv[])
{
    if (argc > 1) graph_file_path = std::string(argv[1]);

    auto edge_vec = load_graph_from_csr_binfile(graph_file_path + "/origin/csr_vlist.bin", graph_file_path + "/origin/csr_elist.bin");
    printf("load_graph done.\n");

    gettimeofday(&time_start, NULL);
    dg.build(edge_vec);
    gettimeofday(&time_end, NULL);
    double build_time = (time_end.tv_sec - time_start.tv_sec) * 1000.0 + (time_end.tv_usec - time_start.tv_usec) / 1000.0;
    printf("build_time=%.3fms\n", build_time);
    
    gettimeofday(&time_start, NULL);
    dg.create_dominance_graph();
    gettimeofday(&time_end, NULL);
    printf("dominance graph constructed!\n");
    double dominance_graph_construction_time = (time_end.tv_sec - time_start.tv_sec) * 1000.0 + (time_end.tv_usec - time_start.tv_usec) / 1000.0;
    // triangle_count_time /= 10;
    // printf("DG on %s:\n", graph_file_path.c_str());
    long long dominance_edge_num = dg.stat();
    printf("dominance_edge_num=%lld time=%.3fms\n", dominance_edge_num, dominance_graph_construction_time);

    return 0;
}