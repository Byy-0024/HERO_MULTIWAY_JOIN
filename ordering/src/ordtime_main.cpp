// ordtime_main.cpp — measures the time of the general-purpose graph orderings with the code of the
// reorder program of the QFilter repository (third_party/GraphSetIntersection/src: porder.cpp and
// util.cpp). That program saves its result into the directory of the graph; this driver calls the
// same functions and, given an output file, writes the ordering there in the format of reorder of
// src/ (one new id per line), so that the programs of bench/ can run under it.
// The time printed as order_s covers what the program of the repository prints as reorder_time:
// the call of the ordering, which ends with the new ids of the vertices and of the edges.
// same_as_file says whether the result is the ordering file that lies in the data directory
// (1 the same, 0 not the same with the number of different positions, -1 no such file).
//   ordtime <graph directory> <bfsr|dfs|hybrid|slashburn|mloggapa> [output origin2new file]
#include "porder.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/resource.h>
#include <sys/time.h>

POrder porder;

static double seconds(const timeval& a, const timeval& b) {
    return (b.tv_sec - a.tv_sec) + (b.tv_usec - a.tv_usec) / 1000000.0;
}

static double cpu_seconds() {
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    return r.ru_utime.tv_sec + r.ru_utime.tv_usec / 1000000.0 + r.ru_stime.tv_sec + r.ru_stime.tv_usec / 1000000.0;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        printf("usage: ordtime <graph directory> <bfsr|dfs|hybrid|slashburn|mloggapa> [output origin2new file]\n");
        return 1;
    }
    std::string dir = argv[1], order = argv[2];
    struct timeval t0, t1;
    struct timezone tz;
    gettimeofday(&t0, &tz);
    EdgeVector edge_vec = load_graph_from_csr_binfile(dir + "/origin/csr_vlist.bin", dir + "/origin/csr_elist.bin");
    gettimeofday(&t1, &tz);
    const double read_s = seconds(t0, t1);

    gettimeofday(&t0, &tz);
    porder.load_org_graph(edge_vec);
    gettimeofday(&t1, &tz);
    const double build_s = seconds(t0, t1);

    const double cpu0 = cpu_seconds();
    gettimeofday(&t0, &tz);
    if (order == "bfsr") porder.bfsr_order();
    else if (order == "dfs") porder.dfs_order();
    else if (order == "hybrid") porder.hybrid_bfsdeg();
    else if (order == "slashburn") porder.slashburn_order();
    else if (order == "mloggapa") porder.mloggapa_order();
    else { printf("unknown order %s\n", order.c_str()); return 1; }
    gettimeofday(&t1, &tz);
    const double order_s = seconds(t0, t1), order_cpu_s = cpu_seconds() - cpu0;

    int same = -1;
    long long diff = -1;
    std::ifstream f(dir + "/" + order + "/origin2new.txt");
    if (f) {
        same = 1; diff = 0;
        long long n = 0;
        std::string line;
        for (int v = 0; v < porder.v_num && std::getline(f, line); ++v) {
            ++n;
            if (atoll(line.c_str()) != porder.org2newid[v]) { same = 0; ++diff; }
        }
        if (n != porder.v_num) same = -2;     // the file has another length than the graph
    }
    printf("ordtime graph=%s order=%s vertices=%d edges=%lld read_s=%.3f build_s=%.3f order_s=%.3f "
           "order_cpu_s=%.3f same_as_file=%d diff=%lld\n", dir.substr(dir.rfind('/') + 1).c_str(), order.c_str(),
           porder.v_num, porder.e_num, read_s, build_s, order_s, order_cpu_s, same, diff);

    if (argc > 3) {
        // written after the comparison above, so that the file can be the one that was compared
        const std::string out = argv[3];
        const std::filesystem::path parent = std::filesystem::path(out).parent_path();
        if (!parent.empty() && !std::filesystem::exists(parent)) std::filesystem::create_directories(parent);
        std::ofstream g(out);
        if (!g) { printf("cannot write %s\n", out.c_str()); return 1; }
        for (int v = 0; v < porder.v_num; ++v) g << porder.org2newid[v] << "\n";
        g.close();
        if (!g) { printf("writing %s failed\n", out.c_str()); return 1; }
        printf("wrote %s\n", out.c_str());
    }
    return 0;
}
