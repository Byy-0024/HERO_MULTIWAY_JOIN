#include "util.hpp"
#include "bitpack_subgraph_match.hpp"
// #include "org_triangle_count.hpp"
#include "roaring_subgraph_match.hpp"
// #include "tbb/task_scheduler_init.h"
using namespace std;


struct timeval time_start;
struct timeval time_end;

string graph_file_path = "../data/youtube_cont_GRO.txt";

BPSubGraphMatch sm;
// RoaringSubgraphMatch sm;
// OrgSubgraphMatch sm;

int main(int argc, char* argv[])
{
    if (argc > 1) graph_file_path = std::string(argv[1]);
    string query_graph_file_path = std::string(argv[2]);
    
    auto edge_vec = load_graph_from_csr_binfile(graph_file_path + "/origin/csr_vlist.bin", graph_file_path + "/origin/csr_elist.bin");
    auto q_edge_vec = load_graph_from_csr_binfile(query_graph_file_path + "_csr_vlist.bin", query_graph_file_path + "_csr_elist.bin");
    printf("load_graph done.\n");

    std::vector<std::vector<int>> q_edge_list;
    int q_v_num = 0;
    for (auto& e : q_edge_vec) {
        q_v_num = std::max(q_v_num, e.first);
        q_v_num = std::max(q_v_num, e.second);
    }
    q_v_num++;

    q_edge_list.resize(q_v_num);

    for (auto& e : q_edge_vec) q_edge_list[e.first].push_back(e.second);

    gettimeofday(&time_start, NULL);
    sm.build(edge_vec);
    gettimeofday(&time_end, NULL);
    double build_time = (time_end.tv_sec - time_start.tv_sec) * 1000.0 + (time_end.tv_usec - time_start.tv_usec) / 1000.0;
    printf("build_time=%.3fms\n", build_time);
    
    gettimeofday(&time_start, NULL);
    int match_num = 0;
    match_num = sm.match(q_edge_list);
    gettimeofday(&time_end, NULL);
    double subgraph_match_time = (time_end.tv_sec - time_start.tv_sec) * 1000.0 + (time_end.tv_usec - time_start.tv_usec) / 1000.0;
    printf("SM on %s:\n", graph_file_path.c_str());
    printf("match_num=%d time=%.3fms\n", match_num, subgraph_match_time);

    return 0;
}