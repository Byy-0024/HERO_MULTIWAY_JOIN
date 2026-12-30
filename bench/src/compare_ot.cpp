// compare_ot: the multi-way set-intersection operator benchmark of the HERO paper
// (Section VI-B), run with HERO's own implementations and with PRISM on the same queries;
// with --lists also with intersections over sorted arrays that need no index; with
// --bitmaps also with the two bitmap baselines of the paper, Roaring and QFilter; with
// --breakdown also SIB-Pipeline as HERO has it and as the paper describes it,
// with every step timed, and SIB-MultiJoin without its allocations (src/hero_iface.cpp).
//
//   compare_ot <graphdir> <ordering> <outdir> [options]
//
// For every query length d it samples `--num` queries, checks that all methods agree
// on every query, and then times each method over the whole query set `--reps` times.
// Rows are appended to <outdir>/ot.csv as soon as a value of d is finished, so partial
// results survive a long run being interrupted.
#include "bench_util.hpp"
#include "bitmap_iface.hpp"
#include "hero_iface.hpp"
#include "list_baselines.hpp"
#include "prism_iface.hpp"

#include <cstdarg>
#include <cstring>
#include <map>
#include <omp.h>

namespace {

struct IndexStats {
    double hero_build_s = 0, prism_build_s = 0;
    double rss_graph = 0, rss_hero = 0, rss_prism = 0, rss_bitmaps = 0;
    long long hero_nodes = 0, prism_bytes = 0;
};

// One signature for all the intersections over sorted arrays: (lists, lengths, d, out,
// scratch, pairwise kernel, threads).
using ListFn = long long (*)(const int* const*, const long long*, int, std::int32_t*, std::int32_t*,
                             Simd, int);

long long run_pipeline(const int* const* l, const long long* n, int d, std::int32_t* out,
                       std::int32_t* scratch, Simd kernel, int) {
    return list_pipeline(l, n, d, out, scratch, kernel);
}
long long run_tree(const int* const* l, const long long* n, int d, std::int32_t* out,
                   std::int32_t* scratch, Simd kernel, int threads) {
    return list_reduction_tree(l, n, d, out, scratch, kernel, threads);
}
long long run_leapfrog(const int* const* l, const long long* n, int d, std::int32_t* out,
                       std::int32_t*, Simd, int) {
    return list_leapfrog(l, n, d, out);
}
long long run_probe(const int* const* l, const long long* n, int d, std::int32_t* out,
                    std::int32_t*, Simd, int) {
    return list_probe(l, n, d, out);
}

struct ListMethod {
    const char* name;
    ListFn fn;
    Simd kernel;
    int threads;
};

constexpr ListMethod kListMethods[] = {
    {"simd_avx2_pipeline", run_pipeline, Simd::kAvx2, 1},
    {"simd_avx512_pipeline", run_pipeline, Simd::kAvx512, 1},
    {"simd_scalar_pipeline", run_pipeline, Simd::kScalar, 1},
    {"leapfrog", run_leapfrog, Simd::kScalar, 1},
    {"probe", run_probe, Simd::kScalar, 1},
    // The reduction tree takes the strongest pairwise kernel of the set.
    {"reduction_tree", run_tree, Simd::kAvx512, 1},
    {"reduction_tree_mt", run_tree, Simd::kAvx512, 0},  // 0: --threads
};
constexpr int kNumListMethods = static_cast<int>(sizeof(kListMethods) / sizeof(kListMethods[0]));

#ifdef NO_AVX512  // a machine without AVX-512: the stub build of the unit test
constexpr bool kHaveAvx512 = false;
#else
constexpr bool kHaveAvx512 = true;
#endif

}  // namespace

int main(int argc, char** argv) {
    Args a;
    if (!parse_args(argc, argv, a)) {
        std::fprintf(stderr,
                     "usage: compare_ot <graphdir> <ordering> <outdir> [--graph NAME] [--num Q]\n"
                     "                  [--seed S] [--reps R] [--dmin A] [--dmax B] [--dstep K]\n"
                     "                  [--ds 2,4,6] [--modes C,S] [--query global,local] [--no-cascade]\n"
                     "                  [--lists] [--bitmaps] [--threads T] [--cores FIRST-LAST] [--breakdown]\n");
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
    long long entries = 0;
    long long max_degree = 0;
    for (int u = 0; u < n; ++u) {
        deg[u] = hero_degree(h, u);
        max_degree = std::max(max_degree, static_cast<long long>(deg[u]));
        const int* p = hero_neighbors(h, u);
        if (!std::is_sorted(p, p + deg[u])) {
            if (fixed.empty()) fixed.resize(n);
            fixed[u].assign(p, p + deg[u]);
            std::sort(fixed[u].begin(), fixed[u].end());
            p = fixed[u].data();
        }
        nbr[u] = p;
        entries += deg[u];
    }

    // The SIMD merge kernels of RapidsAtHKUST/SubgraphMatching load 8 or 16 integers while
    // checking only that 4 are left, so they read up to 12 integers past the end of their
    // input. The lists live in one array, so only the last one of the graph is affected;
    // the array-based methods get a copy of the adjacency data with slack behind it.
    std::vector<int> adjacency_copy;
    if (a.lists) {
        const int* base = hero_adjacency_data(h);
        const long long count = hero_adjacency_entries(h);
        adjacency_copy.assign(base, base + count);
        adjacency_copy.resize(static_cast<size_t>(count) + 64);
        for (int u = 0; u < n; ++u)
            if (deg[u] > 0) nbr[u] = adjacency_copy.data() + (nbr[u] - base);
    }

    // ----- build both indices ---------------------------------------------------------
    IndexStats st;
    st.rss_graph = rss_mb();
    st.hero_build_s = hero_build(h);
    st.hero_nodes = hero_node_count(h);
    st.rss_hero = rss_mb();
    // A build without PRISM (bench/CMakeLists.txt: HERO_WITH_PRISM=OFF) leaves its methods out.
    PrismIndex* p = prism_available() ? prism_create() : nullptr;
    st.prism_build_s = p ? prism_build(p, n, nbr.data(), deg.data()) : 0;
    st.prism_bytes = p ? prism_memory_bytes(p) : 0;
    st.rss_prism = rss_mb();
    // The forms of --breakdown walk the same forest through a copy of HERO's
    // helpers; this is their view of it.
    HeroSibWalk* walk = hero_sib_walk_new(h, deg.data());

    // --bitmaps: the two bitmap baselines of the paper, built from the same sorted lists.
    RoaringIndex* ro = nullptr;
    QFilterIndex* qf = nullptr;
    double roaring_build_s = 0, qfilter_build_s = 0;
    long long roaring_bytes = 0, qfilter_bytes_uint = 0, qfilter_bytes_bsr = 0;
    if (a.bitmaps) {
        const double rss_before = rss_mb();
        ro = roaring_create();
        roaring_build_s = roaring_build(ro, n, nbr.data(), deg.data());
        roaring_bytes = roaring_memory_bytes(ro);
        qf = qfilter_create();
        qfilter_build_s = qfilter_build(qf, n, nbr.data(), deg.data());
        qfilter_bytes_uint = qfilter_memory_bytes(qf, false);
        qfilter_bytes_bsr = qfilter_memory_bytes(qf, true);
        st.rss_bitmaps = rss_mb() - rss_before;
    }

    const std::vector<std::string> query_modes = split(a.query_mode, ',');
    const std::string tag = a.graph + "__" + a.ordering;
    FILE* sum = std::fopen((a.outdir + "/" + tag + ".summary").c_str(), "w");
    FILE* csv = std::fopen((a.outdir + "/ot.csv").c_str(), "a");
    if (!sum || !csv) {
        std::perror("output files");
        return 1;
    }
    // --breakdown: the nodes that the forms of SIB-Pipeline and of SIB-MultiJoin read.
    FILE* visits = a.breakdown ? std::fopen((a.outdir + "/visits.csv").c_str(), "a") : nullptr;
    if (a.breakdown && !visits) {
        std::perror("output files");
        return 1;
    }
    if (visits) std::fseek(visits, 0, SEEK_END);
    if (visits && std::ftell(visits) == 0)
        std::fprintf(visits, "graph,ordering,query_mode,d,nodes_read_multijoin,nodes_read_flat,"
                             "nodes_read_keep,intermediate_flat,intermediate_keep\n");
    emit(sum, "graph=%s ordering=%s n=%d adjacency_entries=%lld\n", a.graph.c_str(),
         a.ordering.c_str(), n, entries);
    emit(sum, "hero_build_s=%.3f hero_nodes=%lld hero_node_bytes=%lld rss_mb graph=%.0f after_hero=%.0f\n",
         st.hero_build_s, st.hero_nodes, st.hero_nodes * 16LL, st.rss_graph, st.rss_hero);
    emit(sum, "prism_build_s=%.3f prism_bytes=%lld rss_mb after_prism=%.0f\n", st.prism_build_s,
         st.prism_bytes, st.rss_prism);
    if (a.bitmaps)
        emit(sum, "roaring_build_s=%.3f roaring_bytes=%lld qfilter_build_s=%.3f "
                  "qfilter_bytes_uint=%lld qfilter_bytes_bsr=%lld rss_mb after_bitmaps=%.0f\n",
             roaring_build_s, roaring_bytes, qfilter_build_s, qfilter_bytes_uint,
             qfilter_bytes_bsr, st.rss_bitmaps);
    for (const auto& m : a.modes) {
        const bool ok = prism_set_mode(m.c_str());
        emit(sum, "prism_mode[%s] set=%d read_back=%d\n", m.c_str(), ok ? 1 : 0, prism_mode_code());
    }
    emit(sum, "mode codes: 0=Scalar 1=SSE 2=AVX2 3=AVX512 4=Dynamic512 5=Dynamic256\n");
    if (a.lists)
        emit(sum, "list methods: on, threads=%d cpus=%s\n", a.threads,
             a.cores.empty() ? "not pinned" : a.cores.c_str());
    std::fflush(stdout);
    std::fseek(csv, 0, SEEK_END);  // in append mode the position is not the end until sought
    if (std::ftell(csv) == 0)
        std::fprintf(csv,
                     "graph,ordering,query_mode,d,num_queries,method,mode,us_cold,us_min,us_med,us_mean,"
                     "avg_set_size,avg_result,empty_frac,mismatch,load1,"
                     "res_0,res_le10,res_le100,res_le1k,res_gt1k,sum_first_pair\n");

    // The OpenMP pool is created while the whole range of CPUs is allowed, and every one
    // of its threads sets its own mask to that range, so that the workers keep it after
    // the thread of the serial methods has been put on the first CPU. (An empty parallel
    // region does not create the threads; they then appeared later, inherited the mask of
    // that one CPU, and sixteen of them crowded onto it.)
    const std::string first_cpu = a.cores.substr(0, a.cores.find('-'));
    if (a.lists) {
        omp_set_num_threads(a.threads);
#pragma omp parallel
        {
            if (!a.cores.empty()) pin_to_cpus(a.cores);
        }
    }
    if (!a.cores.empty()) pin_to_cpus(first_cpu);

    struct Job {
        std::string qmode;
        int d;
    };
    std::vector<Job> jobs;
    for (const auto& qmode : query_modes)
        for (int d : a.ds) jobs.push_back({qmode, d});

    for (const Job& job : jobs) {
        const std::string& qmode = job.qmode;
        const int d = job.d;
        const double load1 = loadavg1();  // before the checks and timings of this job
        if (!a.cores.empty()) pin_to_cpus(first_cpu);  // the serial methods on one CPU
        const auto qs = qmode == "local" ? sample_local(nbr, deg, d, a.num, a.seed)
                                         : sample_global(deg, d, a.num, a.seed);
        if (qs.empty()) {
            std::printf("%s %s d=%2d skipped: no vertex of degree %d\n", a.graph.c_str(),
                        qmode.c_str(), d, d);
            std::fflush(stdout);
            continue;
        }
        std::vector<HeroQuery*> hq(a.num);
        std::vector<PrismQuery*> pq(a.num);
        double avg_set = 0;
        for (int i = 0; i < a.num; ++i) {
            hq[i] = hero_make_query(qs[i].data(), d);
            pq[i] = p ? prism_make_query(p, qs[i].data(), d) : nullptr;
            for (int v : qs[i]) avg_set += deg[v];
        }
        avg_set /= static_cast<double>(a.num) * d;

        // ----- correctness: every method is compared with the merge pipeline ----------
        std::vector<std::vector<int>> ref(a.num);
        long long total_result = 0, empty = 0, first_pair = 0;
        long long hist[5] = {0, 0, 0, 0, 0};  // 0; 1-10; 11-100; 101-1000; more
        std::vector<int> got_i;
        for (int i = 0; i < a.num; ++i) {
            hero_merge_pipeline(h, hq[i], ref[i]);
            const size_t size = ref[i].size();
            total_result += static_cast<long long>(size);
            empty += size == 0 ? 1 : 0;
            ++hist[size == 0 ? 0 : size <= 10 ? 1 : size <= 100 ? 2 : size <= 1000 ? 3 : 4];
            HeroQuery* pair = hero_make_query(qs[i].data(), 2);  // what a pipeline starts from
            hero_merge_pipeline(h, pair, got_i);
            first_pair += static_cast<long long>(got_i.size());
            hero_free_query(pair);
        }
        long long bad_pipe = 0, bad_join = 0;
        for (int i = 0; i < a.num; ++i) {
            hero_sib_pipeline(h, hq[i], got_i);
            if (!same(ref[i], got_i)) ++bad_pipe;
            hero_sib_multijoin(h, hq[i], got_i);
            if (!same(ref[i], got_i)) ++bad_join;
        }

        // ----- the forms of SIB-Pipeline and SIB-MultiJoin without its allocations ----------
        // (--breakdown). Their answers, the nodes of the forest that they read, and the
        // nodes of the intermediates they build, per query.
        long long bad_walk[4] = {0, 0, 0, 0};
        long long read[3] = {0, 0, 0}, built[2] = {0, 0};  // flat, keep, multijoin; flat, keep
        static const char* const kWalkNames[4] = {"sib_pipeline_flat", "sib_pipeline_keep",
                                                  "sib_pipeline_keep_sorted", "sib_multijoin_scratch"};
        if (a.breakdown) {
            SibPhases ph;
            for (int i = 0; i < a.num; ++i) {
                got_i.clear();  // this walk appends to what it is given
                hero_sib_walk_take_visited(walk);
                hero_sib_multijoin_scratch(walk, hq[i], got_i);
                read[2] += hero_sib_walk_take_visited(walk);
                if (!same(ref[i], got_i)) ++bad_walk[3];
                hero_sib_walk_take_visited(walk);
                hero_sib_pipeline_flat(walk, hq[i], got_i, &ph);
                read[0] += hero_sib_walk_take_visited(walk);
                built[0] += ph.intermediate_nodes;
                if (!same(ref[i], got_i)) ++bad_walk[0];
                hero_sib_walk_take_visited(walk);
                hero_sib_pipeline_keep(walk, hq[i], got_i, &ph, false);
                read[1] += hero_sib_walk_take_visited(walk);
                built[1] += ph.intermediate_nodes;
                if (!same(ref[i], got_i)) ++bad_walk[1];
                hero_sib_pipeline_keep(walk, hq[i], got_i, nullptr, true);
                if (!same(ref[i], got_i)) ++bad_walk[2];
            }
            for (int k = 0; k < 4; ++k)
                if (bad_walk[k])
                    std::fprintf(stderr, "MISMATCH %s %s d=%d: %lld of %d queries differ from the merge pipeline\n",
                                 a.graph.c_str(), kWalkNames[k], d, bad_walk[k], a.num);
        }

        PrismSlots* slots = p ? prism_make_slots(a.num) : nullptr;
        std::map<std::string, long long> bad_kway, bad_cascade, bad_pair;
        std::vector<u64> got;
        if (p) {
            auto read_slot0 = [&]() {
                const long long sz = prism_list_size(slots, 0);
                got.resize(static_cast<size_t>(sz));
                if (sz > 0)
                    std::memcpy(got.data(), prism_list_data(slots, 0), static_cast<size_t>(sz) * sizeof(u64));
                return sz;
            };
            for (const auto& m : a.modes) {
                prism_set_mode(m.c_str());
                for (int i = 0; i < a.num; ++i) {
                    prism_kway_list(p, pq[i], slots, 0);
                    const long long size_kway = read_slot0();
                    if (!same(ref[i], got) && ++bad_kway[m] <= 3)
                        std::fprintf(stderr, "MISMATCH %s kway[%s] d=%d query=%d: merge %zu, prism %lld\n",
                                     a.graph.c_str(), m.c_str(), d, i, ref[i].size(), size_kway);
                    prism_kway_pairlist(p, pq[i], slots, 0);
                    const long long size_pair = read_slot0();
                    if (!same(ref[i], got) && ++bad_pair[m] <= 3)
                        std::fprintf(stderr, "MISMATCH %s pairlist[%s] d=%d query=%d: merge %zu, prism %lld\n",
                                     a.graph.c_str(), m.c_str(), d, i, ref[i].size(), size_pair);
                    if (a.cascade) {
                        prism_cascade_list(p, pq[i], slots, 0);
                        const long long size_cascade = read_slot0();
                        if (!same(ref[i], got) && ++bad_cascade[m] <= 3)
                            std::fprintf(stderr,
                                         "MISMATCH %s cascade[%s] d=%d query=%d: merge %zu, prism %lld\n",
                                         a.graph.c_str(), m.c_str(), d, i, ref[i].size(), size_cascade);
                    }
                }
            }
            prism_slots_clear(slots);
        }

        // ----- the same for Roaring and QFilter (--bitmaps) --------------------------------
        long long bad_roaring = 0, bad_qfilter = 0, bad_qfilter_bsr = 0;
        if (a.bitmaps) {
            for (int i = 0; i < a.num; ++i) {
                roaring_pipeline(ro, qs[i].data(), d, got_i);
                if (!same(ref[i], got_i)) ++bad_roaring;
                qfilter_pipeline(qf, qs[i].data(), d, got_i);
                if (!same(ref[i], got_i)) ++bad_qfilter;
                qfilter_bsr_pipeline(qf, qs[i].data(), d, got_i);
                if (!same(ref[i], got_i)) ++bad_qfilter_bsr;
            }
            if (bad_roaring || bad_qfilter || bad_qfilter_bsr)
                std::fprintf(stderr,
                             "MISMATCH %s %s d=%d: roaring %lld, qfilter %lld, qfilter_bsr %lld "
                             "of %d queries differ from the merge pipeline\n",
                             a.graph.c_str(), qmode.c_str(), d, bad_roaring, bad_qfilter,
                             bad_qfilter_bsr, a.num);
        }

        // ----- the same for the intersections over sorted arrays ------------------------
        std::vector<const int*> qlists;  // query i uses qlists[i * d .. i * d + d)
        std::vector<long long> qlens;
        std::vector<int> tmp;  // one result before it goes into its vector
        std::int32_t* scratch = nullptr;
        size_t scratch_bytes = 0;
        std::map<std::string, long long> bad_lists;
        std::vector<std::vector<int>> outs[kNumListMethods];  // results of those methods
        if (a.lists) {
            qlists.reserve(static_cast<size_t>(a.num) * d);
            qlens.reserve(static_cast<size_t>(a.num) * d);
            for (int i = 0; i < a.num; ++i)
                for (int v : qs[i]) {
                    qlists.push_back(nbr[v]);
                    qlens.push_back(deg[v]);
                }
            tmp.resize(static_cast<size_t>(max_degree) + 1);
            const std::vector<long long> widest(d, max_degree);
            scratch_bytes = static_cast<size_t>(list_scratch_elems(widest.data(), d)) * sizeof(std::int32_t);
            scratch = static_cast<std::int32_t*>(mmap(nullptr, scratch_bytes, PROT_READ | PROT_WRITE,
                                                      MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0));
            if (scratch == MAP_FAILED) {
                std::perror("mmap scratch");
                return 1;
            }
            std::memset(scratch, 0, scratch_bytes);  // its pages exist before anything is timed

            for (const ListMethod& f : kListMethods) {
                if (f.kernel == Simd::kAvx512 && !kHaveAvx512) continue;
                const int threads = f.threads == 0 ? a.threads : f.threads;
                for (int i = 0; i < a.num; ++i) {
                    const size_t at = static_cast<size_t>(i) * d;
                    const long long size = f.fn(qlists.data() + at, qlens.data() + at, d, tmp.data(),
                                                scratch, f.kernel, threads);
                    const std::vector<int> got_list(tmp.data(), tmp.data() + size);
                    if (!same(ref[i], got_list) && ++bad_lists[f.name] <= 3)
                        std::fprintf(stderr, "MISMATCH %s d=%d query=%d: merge %zu, %s %lld\n",
                                     a.graph.c_str(), d, i, ref[i].size(), f.name, size);
                }
            }
        }

        // ----- timing ----------------------------------------------------------------------
        std::vector<Method> ms;
        auto add = [&](std::string name, std::string mode, std::function<void()> prep,
                       std::function<void()> reset, std::function<void(int)> run) {
            Method m;
            m.name = std::move(name);
            m.mode = std::move(mode);
            m.prep = std::move(prep);
            m.reset = std::move(reset);
            m.run = std::move(run);
            ms.push_back(std::move(m));
        };
        std::vector<std::vector<int>> o1(a.num), o2(a.num), o3(a.num);
        std::vector<std::vector<int>> o4(a.num), o5(a.num), o6(a.num), o7(a.num), o8(a.num), o9(a.num);
        std::vector<std::vector<int>> oR(a.num), oQ(a.num), oQB(a.num);
        auto fresh = [&](std::vector<std::vector<int>>& o) {
            for (auto& v : o) v = std::vector<int>();
        };
        // A fresh result vector per query and nothing freed inside the loop: the same
        // conditions as in HERO's own driver.
        add("merge_pipeline", "", nullptr, [&] { fresh(o1); }, [&](int i) {
            g_sink += static_cast<u64>(hero_merge_pipeline(h, hq[i], o1[i]));
        });
        add("sib_pipeline", "", nullptr, [&] { fresh(o2); }, [&](int i) {
            g_sink += static_cast<u64>(hero_sib_pipeline(h, hq[i], o2[i]));
        });
        add("sib_multijoin", "", nullptr, [&] { fresh(o3); }, [&](int i) {
            g_sink += static_cast<u64>(hero_sib_multijoin(h, hq[i], o3[i]));
        });
        ms[1].mismatch = bad_pipe;
        ms[2].mismatch = bad_join;
        // The forms of --breakdown: SIB-Pipeline as implemented and as described, and
        // SIB-MultiJoin without its allocations. The last two run with every step timed;
        // the shares of the steps are those of their last repetition.
        size_t at_flat_phases = 0, at_keep_phases = 0;
        SibPhases phases_flat, phases_keep;
        if (a.breakdown) {
            add("sib_multijoin_scratch", "", nullptr, [&] { fresh(o4); }, [&](int i) {
                g_sink += static_cast<u64>(hero_sib_multijoin_scratch(walk, hq[i], o4[i]));
            });
            ms.back().mismatch = bad_walk[3];
            add("sib_pipeline_flat", "", nullptr, [&] { fresh(o5); }, [&](int i) {
                g_sink += static_cast<u64>(hero_sib_pipeline_flat(walk, hq[i], o5[i], nullptr));
            });
            ms.back().mismatch = bad_walk[0];
            add("sib_pipeline_keep", "", nullptr, [&] { fresh(o6); }, [&](int i) {
                g_sink += static_cast<u64>(hero_sib_pipeline_keep(walk, hq[i], o6[i], nullptr, false));
            });
            ms.back().mismatch = bad_walk[1];
            add("sib_pipeline_keep_sorted", "", nullptr, [&] { fresh(o7); }, [&](int i) {
                g_sink += static_cast<u64>(hero_sib_pipeline_keep(walk, hq[i], o7[i], nullptr, true));
            });
            ms.back().mismatch = bad_walk[2];
            add("sib_pipeline_flat_phases", "", nullptr, [&] { fresh(o8); phases_flat = SibPhases(); },
                [&](int i) {
                    g_sink += static_cast<u64>(hero_sib_pipeline_flat(walk, hq[i], o8[i], &phases_flat));
                });
            at_flat_phases = ms.size() - 1;
            ms.back().mismatch = bad_walk[0];
            add("sib_pipeline_keep_phases", "", nullptr, [&] { fresh(o9); phases_keep = SibPhases(); },
                [&](int i) {
                    g_sink += static_cast<u64>(hero_sib_pipeline_keep(walk, hq[i], o9[i], &phases_keep, false));
                });
            at_keep_phases = ms.size() - 1;
            ms.back().mismatch = bad_walk[1];
        }
        if (p) {
            for (const auto& mode : a.modes) {
                const std::string md = mode;
                auto prep = [md] { prism_set_mode(md.c_str()); };
                auto clear = [&] { prism_slots_clear(slots); };
                add("prism_kway_tree", md, prep, clear, [&](int i) {
                    g_sink += static_cast<u64>(prism_kway_tree(p, pq[i]));
                });
                add("prism_kway_list", md, prep, clear, [&](int i) {
                    g_sink += static_cast<u64>(prism_kway_list(p, pq[i], slots, i));
                });
                ms.back().mismatch = bad_kway[md];
                add("prism_kway_pairlist", md, prep, clear, [&](int i) {
                    g_sink += static_cast<u64>(prism_kway_pairlist(p, pq[i], slots, i));
                });
                ms.back().mismatch = bad_pair[md];
                if (a.cascade) {
                    add("prism_cascade_list", md, prep, clear, [&](int i) {
                        g_sink += static_cast<u64>(prism_cascade_list(p, pq[i], slots, i));
                    });
                    ms.back().mismatch = bad_cascade[md];
                }
            }
        }
        if (a.bitmaps) {
            add("roaring_pipeline", "", nullptr, [&] { fresh(oR); }, [&](int i) {
                g_sink += static_cast<u64>(roaring_pipeline(ro, qs[i].data(), d, oR[i]));
            });
            ms.back().mismatch = bad_roaring;
            add("qfilter_pipeline", "", nullptr, [&] { fresh(oQ); }, [&](int i) {
                g_sink += static_cast<u64>(qfilter_pipeline(qf, qs[i].data(), d, oQ[i]));
            });
            ms.back().mismatch = bad_qfilter;
            add("qfilter_bsr_pipeline", "", nullptr, [&] { fresh(oQB); }, [&](int i) {
                g_sink += static_cast<u64>(qfilter_bsr_pipeline(qf, qs[i].data(), d, oQB[i]));
            });
            ms.back().mismatch = bad_qfilter_bsr;
        }
        if (a.lists) {
            for (auto& o : outs) o.resize(a.num);
            int slot = 0;
            for (const ListMethod& f : kListMethods) {
                if (f.kernel == Simd::kAvx512 && !kHaveAvx512) continue;
                // The result goes from the scratch list into a vector of its exact size, as
                // PRISM's does; the thread of the parallel variant may use the whole range.
                std::function<void()> prep =
                    f.threads == 0 && !a.cores.empty() ? std::function<void()>([&] { pin_to_cpus(a.cores); })
                                                       : nullptr;
                const int threads = f.threads == 0 ? a.threads : f.threads;
                add(f.name, "", std::move(prep), [&, slot] { fresh(outs[slot]); },
                    [&, f, threads, slot](int i) {
                        const size_t at = static_cast<size_t>(i) * d;
                        const long long size = f.fn(qlists.data() + at, qlens.data() + at, d, tmp.data(),
                                                    scratch, f.kernel, threads);
                        outs[slot][i].assign(tmp.data(), tmp.data() + size);
                        g_sink += static_cast<u64>(size);
                    });
                ms.back().mismatch = bad_lists[f.name];
                ++slot;
            }
        }

        // Every method is measured on its own: one pass that starts right after the
        // caches and the TLB are evicted ("cold", the state of the first method in a
        // single-pass driver such as HERO's own), immediately followed by passes
        // without eviction ("warm"). In a single pass in process order, a method that
        // runs after another one with the same access pattern inherits warm caches,
        // which is why HERO's driver reports SIB-MultiJoin as three times faster
        // than SIB-Pipeline at d = 2 although both then execute the same code.
        std::vector<double> cold_us(ms.size(), 0.0);
        for (size_t k = 0; k < ms.size(); ++k) {
            Method& m = ms[k];
            if (m.prep) m.prep();
            for (int r = 0; r < a.reps; ++r) {
                m.reset();
                if (r == 0) evict_caches();
                const auto t0 = Clock::now();
                for (int i = 0; i < a.num; ++i) m.run(i);
                const double us =
                    std::chrono::duration<double, std::micro>(Clock::now() - t0).count();
                if (r == 0)
                    cold_us[k] = us;
                else
                    m.totals_us.push_back(us);
            }
            if (m.totals_us.empty()) m.totals_us.push_back(cold_us[k]);  // --reps 1
        }

        // ----- output ----------------------------------------------------------------------
        const double avg_result = static_cast<double>(total_result) / a.num;
        const double empty_frac = static_cast<double>(empty) / a.num;
        std::printf("%s %s d=%2d | set %8.1f res %9.3f empty %5.1f%% |", a.graph.c_str(),
                    qmode.c_str(), d, avg_set, avg_result, 100.0 * empty_frac);
        for (size_t k = 0; k < ms.size(); ++k) {
            const Summary s = summarize(ms[k].totals_us);
            const std::string label = ms[k].mode.empty() ? ms[k].name : ms[k].name + "[" + ms[k].mode + "]";
            std::printf(" %s %.3f/%.3f", label.c_str(), cold_us[k] / a.num, s.min_us / a.num);
        }
        std::printf("\n");
        std::fflush(stdout);
        auto write_row = [&](const std::string& method, const std::string& mode, double cold,
                             const Summary& s, long long mismatch) {
            std::fprintf(csv,
                         "%s,%s,%s,%d,%d,%s,%s,%.4f,%.4f,%.4f,%.4f,%.1f,%.4f,%.4f,%lld,%.1f,"
                         "%lld,%lld,%lld,%lld,%lld,%lld\n",
                         a.graph.c_str(), a.ordering.c_str(), qmode.c_str(), d, a.num, method.c_str(),
                         mode.c_str(), cold / a.num, s.min_us / a.num, s.med_us / a.num,
                         s.mean_us / a.num, avg_set, avg_result, empty_frac, mismatch, load1, hist[0],
                         hist[1], hist[2], hist[3], hist[4], first_pair);
        };
        for (size_t k = 0; k < ms.size(); ++k)
            write_row(ms[k].name, ms[k].mode, cold_us[k], summarize(ms[k].totals_us), ms[k].mismatch);
        if (a.breakdown) {
            // The steps of the two timed forms in their last repetition, one row per step,
            // so that a stacked bar can be read straight from the CSV.
            const double total_flat = ms[at_flat_phases].totals_us.back();
            const double total_keep = ms[at_keep_phases].totals_us.back();
            auto step_row = [&](const char* form, const char* step, double seconds) {
                Summary s;
                s.min_us = s.med_us = s.mean_us = seconds * 1e6;
                write_row(std::string(form) + ":" + step, "", seconds * 1e6, s, 0);
            };
            step_row("sib_pipeline_flat_phases", "first_pair", phases_flat.first_pair_s);
            step_row("sib_pipeline_flat_phases", "merges", phases_flat.merge_s);
            step_row("sib_pipeline_flat_phases", "decode", phases_flat.decode_s);
            step_row("sib_pipeline_keep_phases", "first_pair", phases_keep.first_pair_s);
            step_row("sib_pipeline_keep_phases", "rebuild", phases_keep.rebuild_s);
            step_row("sib_pipeline_keep_phases", "tree", phases_keep.tree_s);
            step_row("sib_pipeline_keep_phases", "decode", phases_keep.decode_s);
            const auto share = [](double part, double whole) {
                return whole > 0 ? 100.0 * part / whole : 0.0;
            };
            emit(sum, "steps queries=%s d=%d flat_us_per_query=%.3f first_pair=%.1f merges=%.1f decode=%.1f "
                      "keep_us_per_query=%.3f first_pair=%.1f rebuild=%.1f tree=%.1f decode=%.1f\n",
                 qmode.c_str(), d, total_flat / a.num, share(phases_flat.first_pair_s * 1e6, total_flat),
                 share(phases_flat.merge_s * 1e6, total_flat), share(phases_flat.decode_s * 1e6, total_flat),
                 total_keep / a.num, share(phases_keep.first_pair_s * 1e6, total_keep),
                 share(phases_keep.rebuild_s * 1e6, total_keep), share(phases_keep.tree_s * 1e6, total_keep),
                 share(phases_keep.decode_s * 1e6, total_keep));
            emit(sum, "nodes queries=%s d=%d read_multijoin=%.0f read_flat=%.0f read_keep=%.0f "
                      "intermediate_flat=%.0f intermediate_keep=%.0f\n",
                 qmode.c_str(), d, static_cast<double>(read[2]) / a.num,
                 static_cast<double>(read[0]) / a.num, static_cast<double>(read[1]) / a.num,
                 static_cast<double>(built[0]) / a.num, static_cast<double>(built[1]) / a.num);
            std::fprintf(visits, "%s,%s,%s,%d,%.1f,%.1f,%.1f,%.1f,%.1f\n", a.graph.c_str(),
                         a.ordering.c_str(), qmode.c_str(), d, static_cast<double>(read[2]) / a.num,
                         static_cast<double>(read[0]) / a.num, static_cast<double>(read[1]) / a.num,
                         static_cast<double>(built[0]) / a.num, static_cast<double>(built[1]) / a.num);
            std::fflush(visits);
        }
        std::fflush(csv);
        std::fprintf(sum,
                     "queries=%s d=%d avg_set_size=%.1f total_result=%lld empty=%lld "
                     "first_pair=%lld sizes=%lld/%lld/%lld/%lld/%lld load=%.1f\n",
                     qmode.c_str(), d, avg_set, total_result, empty, first_pair, hist[0], hist[1],
                     hist[2], hist[3], hist[4], load1);
        std::fflush(sum);

        for (int i = 0; i < a.num; ++i) {
            hero_free_query(hq[i]);
            if (p) prism_free_query(pq[i]);
        }
        if (slots) prism_free_slots(slots);
        if (scratch) munmap(scratch, scratch_bytes);
    }

    std::fclose(csv);
    std::fclose(sum);
    if (visits) std::fclose(visits);
    if (ro) roaring_destroy(ro);
    if (qf) qfilter_destroy(qf);
    if (p) prism_destroy(p);
    hero_destroy(h);
    hero_sib_walk_free(walk);
    std::printf("sink=%llu\n", static_cast<unsigned long long>(g_sink));
    return 0;
}
