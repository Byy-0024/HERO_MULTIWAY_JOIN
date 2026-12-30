#pragma once
// Shared helpers of the comparison driver: command line, query sampling, timing.
#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>

#include <malloc.h>
#include <sched.h>
#include <sys/mman.h>

using Clock = std::chrono::steady_clock;
using u64 = std::uint64_t;  // the element type of PRISM's lists

struct Args {
    std::string graphdir, ordering = "native", outdir, graph, query_mode = "global";
    std::vector<std::string> modes = {"C", "S"};
    std::vector<int> ds;
    int num = 10000, seed = 0, reps = 5;
    bool cascade = true;
    bool lists = false;       // also run the intersections over sorted arrays (compare_ot)
    bool bitmaps = false;     // also run Roaring and QFilter (compare_ot)
    bool breakdown = false;   // compare_ot: the forms and the phases of SIB-Pipeline
    int threads = 16;         // threads of the methods that use OpenMP
    std::string cores;        // "first-last": the logical CPUs the process may run on
    int timeout_s = 0;        // compare_tc, compare_mc: the limit per pass; 0: none
    std::vector<std::string> only;  // compare_tc, compare_mc: the methods to run (--only); empty: all
    std::string pivot;        // compare_mc of mc_pivot3: the pivot rule of the search (--pivot)
};

inline std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= s.size()) {
        size_t stop = s.find(sep, start);
        if (stop == std::string::npos) stop = s.size();
        if (stop > start) out.push_back(s.substr(start, stop - start));
        start = stop + 1;
    }
    return out;
}

inline std::string base_name(std::string path) {
    while (!path.empty() && path.back() == '/') path.pop_back();
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// Positional arguments: <graphdir> <ordering> <outdir>, then options. Returns false
// only if the positional arguments are missing; a malformed option exits the program.
inline bool parse_args(int argc, char** argv, Args& a) {
    if (argc < 4) return false;
    a.graphdir = argv[1];
    a.ordering = argv[2];
    a.outdir = argv[3];
    int dmin = 2, dmax = 20, dstep = 2;
    for (int i = 4; i < argc; ++i) {
        const std::string k = argv[i];
        auto value = [&]() -> std::string {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "missing value for %s\n", k.c_str());
                std::exit(2);
            }
            return argv[++i];
        };
        if (k == "--graph") a.graph = value();
        else if (k == "--num") a.num = std::atoi(value().c_str());
        else if (k == "--seed") a.seed = std::atoi(value().c_str());
        else if (k == "--reps") a.reps = std::atoi(value().c_str());
        else if (k == "--dmin") dmin = std::atoi(value().c_str());
        else if (k == "--dmax") dmax = std::atoi(value().c_str());
        else if (k == "--dstep") dstep = std::atoi(value().c_str());
        else if (k == "--ds")
            for (const auto& x : split(value(), ',')) a.ds.push_back(std::atoi(x.c_str()));
        else if (k == "--modes") a.modes = split(value(), ',');
        else if (k == "--query") {
            a.query_mode = value();  // "global", "local", or both as "global,local"
            for (const auto& q : split(a.query_mode, ',')) {
                if (q != "global" && q != "local") {
                    std::fprintf(stderr, "--query must be global and/or local\n");
                    std::exit(2);
                }
            }
        } else if (k == "--lists")
            a.lists = true;
        else if (k == "--breakdown")
            a.breakdown = true;
        else if (k == "--threads")
            a.threads = std::atoi(value().c_str());
        else if (k == "--cores")
            a.cores = value();
        else if (k == "--bitmaps")
            a.bitmaps = true;
        else if (k == "--pivot")
            a.pivot = value();
        else if (k == "--timeout")
            a.timeout_s = std::atoi(value().c_str());
        else if (k == "--only") {
            a.only = split(value(), ',');
            if (a.only.empty()) {
                std::fprintf(stderr, "--only needs a list of methods\n");
                std::exit(2);
            }
        }
        else if (k == "--no-cascade") a.cascade = false;
        else {
            std::fprintf(stderr, "unknown option %s\n", k.c_str());
            std::exit(2);
        }
    }
    if (a.ds.empty())
        for (int d = dmin; d <= dmax; d += dstep) a.ds.push_back(d);
    if (a.graph.empty()) a.graph = base_name(a.graphdir);
    return true;
}

inline double rss_mb() {
    FILE* f = std::fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long long kb = -1;
    while (std::fgets(line, sizeof line, f)) {
        if (std::strncmp(line, "VmRSS:", 6) == 0) {
            std::sscanf(line + 6, "%lld", &kb);
            break;
        }
    }
    std::fclose(f);
    return kb < 0 ? -1 : kb / 1024.0;
}

// Evicts the CPU caches and the TLB by streaming through a buffer much larger than
// both, and hands the freed memory of the previous pass back to the system. Only
// user-space means are available here, so page-table walk caches stay warm.
inline void evict_caches() {
    constexpr size_t kSweepBytes = static_cast<size_t>(2) << 30;
    // Huge pages would let the sweep pass through the TLB without evicting anything,
    // hence an anonymous mapping with huge pages switched off before the first touch.
    static char* buf = [] {
        void* p = mmap(nullptr, kSweepBytes, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (p == MAP_FAILED) return static_cast<char*>(nullptr);
        madvise(p, kSweepBytes, MADV_NOHUGEPAGE);
        return static_cast<char*>(p);
    }();
    if (buf) std::memset(buf, 1, kSweepBytes);
    malloc_trim(0);
}

// The one-minute load average, logged with every measurement so that rows taken while
// the machine was busy can be told apart afterwards.
inline double loadavg1() {
    FILE* f = std::fopen("/proc/loadavg", "r");
    if (!f) return -1;
    double load = -1;
    if (std::fscanf(f, "%lf", &load) != 1) load = -1;
    std::fclose(f);
    return load;
}

// Restricts the calling thread to the logical CPUs that `spec` names, "48" or "48-79".
// OpenMP threads inherit the mask that is in force when they are created, so a program
// that wants workers on a range and its own thread on one core creates the team while the
// range is set, and narrows the mask afterwards.
inline void pin_to_cpus(const std::string& spec) {
    const size_t dash = spec.find('-');
    const int first = std::atoi(spec.c_str());
    const int last = dash == std::string::npos ? first : std::atoi(spec.c_str() + dash + 1);
    cpu_set_t set;
    CPU_ZERO(&set);
    for (int cpu = first; cpu <= last; ++cpu) CPU_SET(cpu, &set);
    if (sched_setaffinity(0, sizeof set, &set) != 0) std::perror("sched_setaffinity");
}

// The paper's queries: d vertices sampled with replacement, proportionally to degree
// (HERO/src/main.cpp, operator_test). A fresh generator per value of d, as the
// paper runs one process per d.
inline std::vector<std::vector<int>> sample_global(const std::vector<int>& deg, int d, int num,
                                                   int seed) {
    std::vector<std::vector<int>> qs(num, std::vector<int>(d));
    std::mt19937 gen(seed);
    std::discrete_distribution<> dist(deg.begin(), deg.end());
    for (auto& q : qs)
        for (auto& v : q) v = dist(gen);
    return qs;
}

// Extra workload that is not in the paper: d distinct neighbours of one vertex, so that
// every query has a non-empty answer. The center is sampled proportionally to degree too.
// Returns nothing if the graph has no vertex of degree d.
inline std::vector<std::vector<int>> sample_local(const std::vector<const int*>& nbr,
                                                  const std::vector<int>& deg, int d, int num,
                                                  int seed) {
    if (std::none_of(deg.begin(), deg.end(), [d](int degree) { return degree >= d; })) return {};
    std::vector<std::vector<int>> qs(num, std::vector<int>(d));
    std::mt19937 gen(seed);
    std::discrete_distribution<> dist(deg.begin(), deg.end());
    std::vector<int> buf;
    for (auto& q : qs) {
        int x = 0;
        do {
            x = dist(gen);
        } while (deg[x] < d);
        buf.assign(nbr[x], nbr[x] + deg[x]);
        for (int j = 0; j < d; ++j) {  // partial Fisher-Yates: d distinct neighbours
            std::uniform_int_distribution<int> pick(j, deg[x] - 1);
            std::swap(buf[j], buf[pick(gen)]);
            q[j] = buf[j];
        }
    }
    return qs;
}

struct Method {
    std::string name, mode;
    std::function<void()> prep;    // switches PRISM's global SIMD mode
    std::function<void()> reset;   // between repetitions, outside the timed region
    std::function<void(int)> run;  // runs query i
    long long mismatch = 0;
    std::vector<double> totals_us;
};

struct Summary {
    double min_us = 0, med_us = 0, mean_us = 0;
};

inline Summary summarize(std::vector<double> v) {
    Summary s;
    std::sort(v.begin(), v.end());
    s.min_us = v.front();
    s.med_us = v.size() % 2 ? v[v.size() / 2] : (v[v.size() / 2 - 1] + v[v.size() / 2]) / 2;
    for (double x : v) s.mean_us += x;
    s.mean_us /= static_cast<double>(v.size());
    return s;
}

// Compares two answers as sorted sets.
template <class T, class U>
inline bool same(std::vector<T> a, std::vector<U> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (static_cast<long long>(a[i]) != static_cast<long long>(b[i])) return false;
    return true;
}

inline u64 g_sink = 0;  // keeps the compiler from discarding the measured calls

// Writes one line to a summary file and to stdout.
inline void emit(FILE* sum, const char* fmt, ...) {
    va_list to_file;
    va_start(to_file, fmt);
    std::vfprintf(sum, fmt, to_file);
    va_end(to_file);
    va_list to_stdout;
    va_start(to_stdout, fmt);
    std::vprintf(fmt, to_stdout);
    va_end(to_stdout);
}
