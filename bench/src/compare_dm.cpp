// compare_dm: the dominance graph construction of the HERO paper (task DM) with HERO's
// own implementations, with PRISM, and with the two bitmap pipelines of the paper
// (Roaring-Pipeline, QFilter-Pipeline) as the authors' own programs do them.
//
//   compare_dm <graphdir> <ordering> <outdir> [--graph NAME] [--methods a,b,...]
//              [--modes S,C] [--reps R] [--reps-slow R] [--timeout S]
//
// For every vertex u the task intersects the neighbour sets of all neighbours of u (for
// degree 1 the result is the neighbour set of the single neighbour), so the number of
// sets in one intersection is the degree of u.
//
// Every run happens in a forked child that starts with evicted caches: a method that
// crashes or exceeds the timeout cannot take the others down, and the result of a run
// (up to a few hundred GB) is freed when the child exits. The child passes on only the
// size and a hash of every vertex's list, which is what methods are compared with.
#include "bench_util.hpp"
#include "hero_iface.hpp"
#include "prism_iface.hpp"
#include "bitmap_iface.hpp"
#include "gsi_dm.hpp"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <poll.h>
#include <string>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {

constexpr int kChunkMax = 64;  // PRISM's k-way code indexes fixed arrays of this size

struct DmArgs {
    std::string graphdir, ordering, outdir, graph;
    std::vector<std::string> methods = {"sib_multijoin",  "prism_kway64", "prism_kway16",
                                        "prism_cascade", "sib_pipeline", "merge"};
    std::vector<std::string> modes = {"S"};
    int reps = 2, reps_slow = 1;
    double timeout = 1800;
};

struct Report {
    double seconds = 0;
    long long edges = 0;       // sum of all result sizes
    long long nonempty = 0;    // vertices with a non-empty result
    long long max_d = 0;       // largest number of sets in one intersection
    long long over_chunk = 0;  // vertices with more sets than one k-way call takes
    long long faults = 0;      // minor page faults while the method ran
};
constexpr size_t kHeaderWords = (sizeof(Report) + sizeof(u64) - 1) / sizeof(u64);

struct Outcome {
    std::string status;  // ok, timed_out, crashed
    Report report;
    std::vector<u64> sizes, hashes;
};

// The first method of the list is the reference; the others are compared with it.
bool is_prism(const std::string& method) { return method.rfind("prism_", 0) == 0; }


// The two bitmap pipelines of the paper, Roaring-Pipeline and QFilter-Pipeline: the authors'
// classes of GraphSetIntersection, compiled unmodified (gsi_dm.hpp); nothing of this program
// sits between them and the task.
bool is_authors(const std::string& method) {
    return method == "roaring_pipeline" || method == "qfilter_pipeline";
}
// The same two pipelines written in this program (bitmap_iface.hpp), under names of their own
// for the record. Until 12-07 12:50 the names above reached this branch through a wrong
// dispatch, and in fact were run as SIB-MultiJoin.
bool is_bitmap(const std::string& method) {
    return method == "roaring_pipeline_scratch" || method == "qfilter_pipeline_scratch";
}
bool is_known(const std::string& m) {
    return is_prism(m) || is_authors(m) || is_bitmap(m) || m == "sib_multijoin" ||
           m == "sib_multijoin_arrays" || m == "sib_pipeline" || m == "merge";
}
bool is_slow(const std::string& method) {
    return method == "merge" || method == "sib_pipeline" || is_authors(method) || is_bitmap(method);
}

// PRISM's methods end in nothing (the neighbour lists come from the adjacency array, a
// plain copy), in _idx (read from PRISM's index through its Iterator) or in _val (read
// through getValues()). The last two keep no adjacency array, as SIB-MultiJoin does.
int chunk_of(const std::string& method) {
    if (method.starts_with("prism_kway16")) return 16;
    if (method.starts_with("prism_kway64")) return 64;
    return 0;
}

int lists_of(const std::string& method) {
    if (method.ends_with("_idx")) return kListsByIterator;
    if (method.ends_with("_val")) return kListsByValues;
    return kListsFromArray;
}

std::uint64_t mix64(std::uint64_t x) {
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ull;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}

using Work = std::function<void(Report&, std::vector<u64>&, std::vector<u64>&)>;

// Fills the per-vertex sizes and an order-insensitive hash of every list.
template <class SizeOf, class DataOf>
void summarize(int n, SizeOf size_of, DataOf data_of, Report& rep, std::vector<u64>& sizes,
               std::vector<u64>& hashes) {
    sizes.resize(n);
    hashes.resize(n);
    rep.edges = 0;
    rep.nonempty = 0;
    for (int u = 0; u < n; ++u) {
        const int size = size_of(u);
        const int* data = data_of(u);
        std::uint64_t hash = static_cast<std::uint64_t>(size) * 0x9e3779b97f4a7c15ull;
        for (int i = 0; i < size; ++i) hash += mix64(static_cast<std::uint64_t>(data[i]));
        sizes[u] = static_cast<u64>(size);
        hashes[u] = hash;
        rep.edges += size;
        rep.nonempty += size > 0 ? 1 : 0;
    }
}

void write_all(int fd, const void* data, size_t bytes) {
    const char* p = static_cast<const char*>(data);
    while (bytes > 0) {
        const ssize_t done = write(fd, p, bytes);
        if (done < 0) {
            if (errno == EINTR) continue;
            _exit(3);
        }
        p += done;
        bytes -= static_cast<size_t>(done);
    }
}

// Runs `work` in a forked child and waits at most timeout_s seconds for it.
Outcome run_in_child(double timeout_s, int n, const Work& work) {
    int fds[2];
    if (pipe(fds) != 0) {
        std::perror("pipe");
        std::exit(1);
    }
    const auto started = Clock::now();
    const auto limit = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(timeout_s));
    const pid_t pid = fork();
    if (pid < 0) {
        std::perror("fork");
        std::exit(1);
    }
    if (pid == 0) {
        close(fds[0]);
        Report rep;
        std::vector<u64> sizes, hashes;
        work(rep, sizes, hashes);
        std::vector<u64> msg(kHeaderWords + 2 * static_cast<size_t>(n), 0);
        std::memcpy(msg.data(), &rep, sizeof rep);
        std::copy(sizes.begin(), sizes.end(), msg.begin() + kHeaderWords);
        std::copy(hashes.begin(), hashes.end(), msg.begin() + kHeaderWords + n);
        write_all(fds[1], msg.data(), msg.size() * sizeof(u64));
        std::fflush(stdout);  // not fflush(nullptr): the other streams hold copies of the parent's buffers
        _exit(0);
    }
    close(fds[1]);
    const size_t expected = kHeaderWords + 2 * static_cast<size_t>(n);
    std::vector<u64> msg;
    bool complete = false, timed_out = false;
    while (!complete) {
        const double left = std::chrono::duration<double>(limit - (Clock::now() - started)).count();
        if (left <= 0) {
            timed_out = true;
            break;
        }
        struct pollfd pfd = {};
        pfd.fd = fds[0];
        pfd.events = POLLIN;
        const int rc = poll(&pfd, 1, static_cast<int>(std::min(left, 60.0) * 1000));
        if (rc < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (rc == 0) continue;  // nothing yet: look at the deadline again
        u64 chunk[4096];
        const ssize_t got = read(fds[0], chunk, sizeof chunk);
        if (got < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (got == 0) {
            complete = true;
            break;
        }
        msg.insert(msg.end(), chunk, chunk + static_cast<size_t>(got) / sizeof(chunk[0]));
    }
    if (!complete) kill(pid, SIGKILL);
    close(fds[0]);
    int raw = 0;
    waitpid(pid, &raw, 0);

    Outcome out;
    if (timed_out) {
        out.status = "timed_out";
    } else if (complete && WIFEXITED(raw) && WEXITSTATUS(raw) == 0 && msg.size() == expected) {
        out.status = "ok";
        std::memcpy(&out.report, msg.data(), sizeof(Report));
        out.sizes.assign(msg.begin() + kHeaderWords, msg.begin() + kHeaderWords + n);
        out.hashes.assign(msg.begin() + kHeaderWords + n, msg.end());
    } else {
        out.status = "crashed";
    }
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    DmArgs a;
    if (argc < 4) {
        std::fprintf(stderr,
                     "usage: compare_dm <graphdir> <ordering> <outdir> [--graph NAME] [--methods a,b]\n"
                     "                  [--modes S,C] [--reps R] [--reps-slow R] [--timeout S]\n"
                     "methods: sib_multijoin, sib_multijoin_arrays, sib_pipeline, merge, prism_kway64, prism_kway16,\n"
                     "         prism_cascade, roaring_pipeline, qfilter_pipeline, roaring_pipeline_scratch,\n"
                     "         qfilter_pipeline_scratch; a PRISM method that ends in _idx or _val reads the neighbour lists\n"
                     "         from its own index (PRISM::Iterator or getValues()) instead of copying the adjacency array;\n"
                     "         roaring_pipeline and qfilter_pipeline are the authors' classes of GraphSetIntersection,\n"
                     "         the two _scratch methods are this program's own pipelines\n");
        return 2;
    }
    a.graphdir = argv[1];
    a.ordering = argv[2];
    a.outdir = argv[3];
    for (int i = 4; i < argc; ++i) {
        const std::string k = argv[i];
        auto value = [&]() -> const char* {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "missing value for %s\n", k.c_str());
                std::exit(2);
            }
            return argv[++i];
        };
        if (k == "--graph") a.graph = value();
        else if (k == "--methods") a.methods = split(value(), ',');
        else if (k == "--modes") a.modes = split(value(), ',');
        else if (k == "--reps") a.reps = std::atoi(value());
        else if (k == "--reps-slow") a.reps_slow = std::atoi(value());
        else if (k == "--timeout") a.timeout = std::atof(value());
        else {
            std::fprintf(stderr, "unknown option %s\n", k.c_str());
            return 2;
        }
    }
    for (const auto& m : a.methods) {
        if (!is_known(m)) {
            std::fprintf(stderr, "unknown method %s\n", m.c_str());
            return 2;
        }
    }
    if (a.graph.empty()) a.graph = base_name(a.graphdir);

    // A method of PRISM in a build without PRISM (bench/CMakeLists.txt: HERO_WITH_PRISM=OFF): stop here.
    if (!prism_available() && std::any_of(a.methods.begin(), a.methods.end(), is_prism)) {
        std::fprintf(stderr, "compare_dm: a method of PRISM was asked for, but this build was made without PRISM. "
                             "Fetch the PRISM sources as third_party/PRISM.md says and build again.\n");
        return 2;
    }
    HeroIndex* h = hero_load(a.graphdir.c_str(), a.ordering.c_str());
    if (!h) {
        std::fprintf(stderr, "cannot load graph from %s\n", a.graphdir.c_str());
        return 1;
    }
    const int n = hero_vertex_num(h);

    // Adjacency lists, as PRISM needs them: sorted.
    std::vector<const int*> nbr(n);
    std::vector<int> deg(n);
    std::vector<std::vector<int>> fixed;  // only used if some list is unsorted
    for (int u = 0; u < n; ++u) {
        deg[u] = hero_degree(h, u);
        const int* p = hero_neighbors(h, u);
        if (!std::is_sorted(p, p + deg[u])) {
            if (fixed.empty()) fixed.resize(n);
            fixed[u].assign(p, p + deg[u]);
            std::sort(fixed[u].begin(), fixed[u].end());
            p = fixed[u].data();
        }
        nbr[u] = p;
    }

    // What the task looks like on this graph.
    long long vertices_ge2 = 0, over16 = 0, over64 = 0, max_d = 0, sum_d = 0, sum_d2 = 0;
    for (int u = 0; u < n; ++u) {
        if (deg[u] < 2) continue;
        ++vertices_ge2;
        max_d = std::max(max_d, static_cast<long long>(deg[u]));
        sum_d += deg[u];
        sum_d2 += static_cast<long long>(deg[u]) * deg[u];
        over16 += deg[u] > 16 ? 1 : 0;
        over64 += deg[u] > 64 ? 1 : 0;
    }

    const double hero_build_s = hero_build(h);
    const long long hero_nodes = hero_node_count(h);
    // PRISM's index only in a build that has PRISM and when one of its methods is asked for.
    const bool need_prism = prism_available() && std::any_of(a.methods.begin(), a.methods.end(), is_prism);
    PrismIndex* p = need_prism ? prism_create() : nullptr;
    const double prism_build_s = p ? prism_build(p, n, nbr.data(), deg.data()) : 0;
    const long long prism_bytes = p ? prism_memory_bytes(p) : 0;
    // The indices of this program's own two pipelines only when one of them is asked for.
    const bool need_bitmaps = std::any_of(a.methods.begin(), a.methods.end(), is_bitmap);
    RoaringIndex* ro = need_bitmaps ? roaring_create() : nullptr;
    const double roaring_build_s = ro ? roaring_build(ro, n, nbr.data(), deg.data()) : 0;
    const long long roaring_bytes = ro ? roaring_memory_bytes(ro) : 0;
    QFilterIndex* qf = need_bitmaps ? qfilter_create() : nullptr;
    const double qfilter_build_s = qf ? qfilter_build(qf, n, nbr.data(), deg.data()) : 0;

    FILE* sum = std::fopen((a.outdir + "/" + a.graph + "__" + a.ordering + ".dm.summary").c_str(), "w");
    FILE* csv = std::fopen((a.outdir + "/dm.csv").c_str(), "a");
    if (!sum || !csv) {
        std::perror("output files");
        return 1;
    }
    emit(sum, "graph=%s ordering=%s n=%d hero_build_s=%.3f hero_nodes=%lld prism_build_s=%.3f prism_bytes=%lld\n",
         a.graph.c_str(), a.ordering.c_str(), n, hero_build_s, hero_nodes, prism_build_s, prism_bytes);
    if (need_bitmaps)
        emit(sum, "roaring_build_s=%.3f roaring_bytes=%lld qfilter_build_s=%.3f qfilter_bytes=%lld\n",
             roaring_build_s, roaring_bytes, qfilter_build_s, qf ? qfilter_memory_bytes(qf, true) : 0);
    emit(sum, "task: vertices with degree>=2 %lld, largest degree %lld, sum of degrees over them %lld, "
              "sum of squared degrees %lld, degree>16 %lld, degree>64 %lld\n",
         vertices_ge2, max_d, sum_d, sum_d2, over16, over64);
    for (const auto& m : a.modes) {
        const bool ok = prism_set_mode(m.c_str());
        emit(sum, "prism_mode[%s] set=%d read_back=%d\n", m.c_str(), ok ? 1 : 0, prism_mode_code());
    }
    std::fflush(stdout);
    std::fseek(csv, 0, SEEK_END);  // in append mode the position is not the end until sought
    if (std::ftell(csv) == 0)
        std::fprintf(csv,
                     "graph,ordering,method,mode,chunk,rep,seconds,edges,nonempty_vertices,max_d,over_chunk,"
                     "bad_vertices,status,load1,min_faults\n");
    std::fflush(csv);  // a forked child would flush a copy of this buffer into the file again

    std::vector<u64> ref_sizes, ref_hashes;
    bool have_ref = false;
    for (const auto& mode : a.modes) {
        for (const auto& method : a.methods) {
            if (!is_prism(method) && mode != a.modes.front()) continue;  // HERO's methods run once
            if (is_prism(method)) prism_set_mode(mode.c_str());          // the children inherit it
            const int chunk = chunk_of(method);
            const int lists = lists_of(method);
            if (chunk > kChunkMax) {
                std::fprintf(stderr, "chunk %d is above what PRISM's k-way code can hold\n", chunk);
                return 2;
            }
            const int reps = is_slow(method) ? a.reps_slow : a.reps;
            const double limit = is_slow(method) ? 2 * a.timeout : a.timeout;
            Work work = [&, method, chunk, lists](Report& rep, std::vector<u64>& sizes, std::vector<u64>& hashes) {
                evict_caches();
                for (int u = 0; u < n; ++u) {
                    if (deg[u] >= 2) rep.max_d = std::max(rep.max_d, static_cast<long long>(deg[u]));
                    if (chunk > 0 && deg[u] > chunk) ++rep.over_chunk;
                }
                struct rusage before{}, after;
                if (is_prism(method)) {
                    getrusage(RUSAGE_SELF, &before);
                    PrismDm* dm = prism_dm_new(n);
                    rep.seconds = chunk > 0
                                      ? prism_dm_kway(p, n, nbr.data(), deg.data(), chunk, dm, lists)
                                      : prism_dm_cascade(p, n, nbr.data(), deg.data(), dm, lists);
                    getrusage(RUSAGE_SELF, &after);
                    rep.faults = after.ru_minflt - before.ru_minflt;
                    summarize(n, [&](int u) { return prism_dm_size(dm, u); },
                              [&](int u) { return prism_dm_data(dm, u); }, rep, sizes, hashes);
                    prism_dm_free(dm);
                } else if (is_authors(method)) {
                    // The authors' class is built and run here, in the child; only the construction is timed.
                    double build_s = 0;
                    GsiDm* g = gsi_dm_new(method == "roaring_pipeline", n, nbr.data(), deg.data(), build_s);
                    getrusage(RUSAGE_SELF, &before);
                    rep.seconds = gsi_dm_run(g);
                    getrusage(RUSAGE_SELF, &after);
                    rep.faults = after.ru_minflt - before.ru_minflt;
                    std::printf("%s %s: index built in %.3f s\n", a.graph.c_str(), method.c_str(), build_s);
                    std::vector<int> tmp;
                    summarize(n, [&](int u) { return gsi_dm_size(g, u); },
                              [&](int u) {
                                  gsi_dm_copy(g, u, tmp);
                                  return tmp.data();
                              },
                              rep, sizes, hashes);
                    gsi_dm_free(g);
                } else if (is_bitmap(method)) {
                    getrusage(RUSAGE_SELF, &before);
                    std::vector<std::vector<int>> dm;
                    rep.seconds = method == "roaring_pipeline_scratch" ? roaring_dm(ro, n, dm)
                                                                       : qfilter_dm(qf, n, dm);
                    getrusage(RUSAGE_SELF, &after);
                    rep.faults = after.ru_minflt - before.ru_minflt;
                    summarize(n, [&](int u) { return static_cast<int>(dm[static_cast<size_t>(u)].size()); },
                              [&](int u) { return dm[static_cast<size_t>(u)].data(); }, rep, sizes, hashes);
                } else {
                    getrusage(RUSAGE_SELF, &before);
                    HeroDm* dm = hero_dm_new(n);
                    if (method == "merge")
                        rep.seconds = hero_dm_merge(h, dm);
                    else if (method == "sib_pipeline")
                        rep.seconds = hero_dm_sib_pipeline(h, dm);
                    else if (method == "sib_multijoin_arrays")
                        rep.seconds = hero_dm_sib_multijoin_arrays(h, dm);
                    else
                        rep.seconds = hero_dm_sib_multijoin(h, dm);
                    getrusage(RUSAGE_SELF, &after);
                    rep.faults = after.ru_minflt - before.ru_minflt;
                    summarize(n, [&](int u) { return hero_dm_size(dm, u); },
                              [&](int u) { return hero_dm_data(dm, u); }, rep, sizes, hashes);
                    hero_dm_free(dm);
                }
            };

            double best = 1e300;
            long long bad = 0, edges = -1, best_faults = -1;
            std::string worst = "ok";
            for (int r = 0; r < reps; ++r) {
                const double load1 = loadavg1();
                const Outcome out = run_in_child(limit, n, work);
                long long diff = -1;  // vertices whose result differs from the reference
                if (out.status == "ok") {
                    if (!have_ref) {
                        ref_sizes = out.sizes;
                        ref_hashes = out.hashes;
                        have_ref = true;
                    }
                    diff = 0;
                    for (int u = 0; u < n; ++u)
                        if (out.sizes[u] != ref_sizes[u] || out.hashes[u] != ref_hashes[u]) ++diff;
                    bad = std::max(bad, diff);
                        if (edges >= 0 && out.report.edges != edges) bad = std::max(bad, 1LL);
                        edges = out.report.edges;
                        if (out.report.seconds < best) best_faults = out.report.faults;
                        best = std::min(best, out.report.seconds);
                } else {
                    worst = out.status;
                }
                std::fprintf(csv, "%s,%s,%s,%s,%d,%d,%.3f,%lld,%lld,%lld,%lld,%lld,%s,%.1f,%lld\n",
                             a.graph.c_str(), a.ordering.c_str(), method.c_str(),
                             is_prism(method) ? mode.c_str() : "", chunk, r + 1, out.report.seconds,
                             out.report.edges, out.report.nonempty, out.report.max_d, out.report.over_chunk,
                             diff, out.status.c_str(), load1, out.report.faults);
                std::fflush(csv);
            }
            const std::string label = method + (is_prism(method) ? "[" + mode + "]" : "");
            if (best < 1e299)
                std::printf("%s %s: %.3f s%s, edges %lld, differing vertices %lld, minor faults %lld\n",
                            a.graph.c_str(), label.c_str(), best, reps > 1 ? " (best of reps)" : "", edges, bad,
                            best_faults);
            else
                std::printf("%s %s: %s after %.0f s\n", a.graph.c_str(), label.c_str(), worst.c_str(), limit);
            std::fflush(stdout);
        }
    }

    std::fclose(csv);
    std::fclose(sum);
    if (p) prism_destroy(p);
    if (qf) qfilter_destroy(qf);
    if (ro) roaring_destroy(ro);
    hero_destroy(h);
    return 0;
}
