// compare_sm: subgraph matching, the paper's task SM, with HERO's own three operators and
// with PRISM in place of the operator.
//
//   compare_sm <graphdir> <ordering> <queryroot> <outdir> [--graph NAME] [--queries 3,4,5,6]
//              [--methods a,b,...] [--modes S] [--limit N] [--reps R] [--timeout S]
//              [--no-check] [--no-breakdown]
//
// The query graphs are <queryroot>/q<i>_csr_vlist.bin and <queryroot>/q<i>_csr_elist.bin,
// as in HERO's sm driver. The search is the one of HERO
// (src/sm_engine.cpp); the methods differ only in the operator behind it:
//
//   merge, sib_pipeline, sib_multijoin   HERO's three, around the same code
//   prism_kway                           PRISM's k-way intersection, the result tree read
//                                        with PRISM's Iterator
//   prism_cascade                        PRISM, pairwise, read the same way
//   roaring_pipeline, qfilter_pipeline    the two bitmap pipelines of the paper, as the
//                                        programs of the authors' baseline run them: the
//                                        classes BPSubGraphMatch and RoaringSubgraphMatch of
//                                        GraphSetIntersection, compiled unmodified, with their
//                                        own search (gsi_sm.hpp)
//   roaring_pipeline_scratch,
//   qfilter_pipeline_scratch              the same two operators written down in this harness
//                                        for the operator test of the paper (bitmap_iface.hpp),
//                                        behind the search of sm_engine; not methods of the paper
//   The next four are not default methods; they differ in how the elements come out, all
//   through PRISM's own API:
//   prism_kway_values                    two sets through PRISM's two-way intersection that
//                                        writes a list, into a new vector per call with
//                                        room for the smaller set; three or more through the
//                                        k-way intersection, the tree read with getValues()
//   prism_cascade_values                 as prism_cascade, the tree read with getValues()
//   prism_kway_list                      as prism_kway_values, but the list vector is kept
//                                        between the calls, and a tree is read with the
//                                        Iterator
//   sib_multijoin_scratch                the search of sib_multijoin written down once more
//                                        with a buffer that is reused between the calls, to
//                                        show the fixed cost of a call
//
// The paper counts the matches of a query up to a limit of 1e7, which is --limit. Two
// checks are made on every query. First, every method is run once with the limit that
// HERO's own functions are compiled with, and so are those functions themselves
// (they print, hence the output of a child goes to /dev/null); the counts have to agree.
// Second, the measured runs have to agree on their count: with the limit reached that says
// that every method enumerated the same prefix of the matches, and without it that they
// counted them all.
//
// Every run is a forked child that starts with evicted caches, as in compare_dm, so that a
// crash or a timeout cannot take the other runs down. After the measured search a second
// one follows that times every call of the operator, which is where the breakdown in the
// CSV comes from.
#include "bench_util.hpp"
#include "gsi_sm.hpp"
#include "hero_iface.hpp"
#include "prism_iface.hpp"
#include "bitmap_iface.hpp"
#include "sm_engine.hpp"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <memory>
#include <poll.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {

struct SmArgs {
    std::string graphdir, ordering, queryroot, outdir, graph;
    std::vector<std::string> methods = {"sib_multijoin", "sib_pipeline", "merge",
                                        "prism_kway",     "prism_cascade"};
    std::vector<std::string> modes = {"S"};
    std::vector<int> queries = {3, 4, 5, 6};
    long long limit = 10000000;
    int reps = 2;
    double timeout = 3600;
    bool check = true, breakdown = true;
};

// What a child passes back: plain numbers only, so that it can go through a pipe as it is
// (Report{} is all zero).
struct Report {
    double seconds;         // the measured search
    long long matches;
    double seconds_timed;   // the same search again, with every operator call timed
    double neighbours_s, intersect_s;
    long long neighbour_calls, intersect_calls, sets_fed, candidates;
    long long calls_by_join[8];  // calls of intersect(), by their number of sets
    double seconds_by_join[8];
};
constexpr size_t kWords = (sizeof(Report) + sizeof(u64) - 1) / sizeof(u64);

struct Outcome {
    std::string status;  // ok, timed_out, crashed
    Report report{};     // all zero when the run did not finish
};

using Work = std::function<void(Report&)>;

bool is_prism(const std::string& method) { return method.rfind("prism_", 0) == 0; }
// The paper's two bitmap pipelines: the classes of the authors' baseline.
bool is_authors(const std::string& method) {
    return method == "roaring_pipeline" || method == "qfilter_pipeline";
}
// The same two operators as this harness has them for the operator test.
bool is_bitmap(const std::string& method) {
    return method == "roaring_pipeline_scratch" || method == "qfilter_pipeline_scratch";
}

bool known_method(const std::string& m) {
    return m == "merge" || m == "sib_pipeline" || m == "sib_multijoin" || m == "sib_multijoin_scratch" ||
           m == "prism_kway" || m == "prism_cascade" || m == "prism_kway_list" ||
           m == "prism_kway_values" || m == "prism_cascade_values" || is_authors(m) || is_bitmap(m);
}

std::unique_ptr<SmOperator> make_operator(const std::string& m, HeroIndex* h, const PrismIndex* p,
                                          const int* deg, RoaringIndex* ro, QFilterIndex* qf) {
    if (m == "roaring_pipeline_scratch") return roaring_sm_operator(ro);
    if (m == "qfilter_pipeline_scratch") return qfilter_sm_operator(qf);
    if (m == "merge") return hero_sm_operator(h, kHeroSmMerge);
    if (m == "sib_pipeline") return hero_sm_operator(h, kHeroSmSibPipeline);
    if (m == "sib_multijoin") return hero_sm_operator(h, kHeroSmSibMultijoin);
    if (m == "sib_multijoin_scratch") return hero_sm_operator_scratch(h, deg);
    if (m == "prism_kway") return prism_sm_operator(p, deg, false);
    if (m == "prism_kway_list") return prism_sm_operator(p, deg, false, true);
    if (m == "prism_kway_values") return prism_sm_operator(p, deg, false, true, true, true);
    if (m == "prism_cascade_values") return prism_sm_operator(p, deg, true, false, false, true);
    return prism_sm_operator(p, deg, true);
}

// HERO's own function, at the limit it is compiled with.
double run_original(const std::string& m, HeroIndex* h, HeroQueryGraph* q, long long* matches) {
    if (m == "merge") return hero_sm_merge(h, q, matches);
    if (m == "sib_pipeline") return hero_sm_sib_pipeline(h, q, matches);
    return hero_sm_sib_multijoin(h, q, matches);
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
Outcome run_in_child(double timeout_s, const Work& work) {
    int fds[2];
    if (pipe(fds) != 0) {
        std::perror("pipe");
        std::exit(1);
    }
    const auto started = Clock::now();
    const auto limit = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(timeout_s));
    // A child reopens stdout, which would flush the copy of this buffer into the log again.
    std::fflush(stdout);
    const pid_t pid = fork();
    if (pid < 0) {
        std::perror("fork");
        std::exit(1);
    }
    Outcome out;
    if (pid == 0) {
        close(fds[0]);
        std::freopen("/dev/null", "w", stdout);
        Report rep{};
        work(rep);
        std::vector<u64> msg(kWords, 0);
        std::memcpy(msg.data(), &rep, sizeof rep);
        write_all(fds[1], msg.data(), msg.size() * sizeof(u64));
        _exit(0);
    }
    close(fds[1]);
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
        u64 chunk[256];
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

    if (timed_out) {
        out.status = "timed_out";
    } else if (complete && WIFEXITED(raw) && WEXITSTATUS(raw) == 0 && msg.size() == kWords) {
        out.status = "ok";
        std::memcpy(&out.report, msg.data(), sizeof(Report));
    } else {
        out.status = "crashed";
    }
    return out;
}

std::string joined(const std::vector<int>& v) {
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += " ";
        s += std::to_string(v[i]);
    }
    return s;
}

// The integers of a file of int, as the query files are.
std::vector<int> read_ints(const std::string& path) {
    std::vector<int> v;
    std::ifstream f(path, std::ios::binary);
    if (!f) return v;
    f.seekg(0, std::ios::end);
    v.resize(static_cast<size_t>(f.tellg()) / sizeof(int));
    f.seekg(0, std::ios::beg);
    f.read(reinterpret_cast<char*>(v.data()), static_cast<std::streamsize>(v.size() * sizeof(int)));
    return v;
}

// The query graph of <prefix>csr_vlist.bin and <prefix>csr_elist.bin as the classes of the
// authors' baseline take it: qe[u] is the list of the neighbours of u.
std::vector<std::vector<int>> query_adjacency(const std::string& prefix) {
    const std::vector<int> vl = read_ints(prefix + "csr_vlist.bin"), el = read_ints(prefix + "csr_elist.bin");
    std::vector<std::vector<int>> qe(vl.size() > 0 ? vl.size() - 1 : 0);
    for (size_t u = 0; u < qe.size(); ++u) qe[u].assign(el.begin() + vl[u], el.begin() + vl[u + 1]);
    return qe;
}

}  // namespace

int main(int argc, char** argv) {
    SmArgs a;
    if (argc < 5) {
        std::fprintf(stderr,
                     "usage: compare_sm <graphdir> <ordering> <queryroot> <outdir> [--graph NAME]\n"
                     "                  [--queries 3,4,5,6] [--methods a,b] [--modes S] [--limit N]\n"
                     "                  [--reps R] [--timeout S] [--no-check] [--no-breakdown]\n"
                     "methods: sib_multijoin, sib_pipeline, merge, prism_kway, prism_cascade,\n"
                     "         prism_kway_list, prism_kway_values, prism_cascade_values,\n"
                     "         sib_multijoin_scratch, roaring_pipeline, qfilter_pipeline,\n"
                     "         roaring_pipeline_scratch, qfilter_pipeline_scratch\n");
        return 2;
    }
    a.graphdir = argv[1];
    a.ordering = argv[2];
    a.queryroot = argv[3];
    a.outdir = argv[4];
    for (int i = 5; i < argc; ++i) {
        const std::string k = argv[i];
        auto value = [&]() -> const char* {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "missing value for %s\n", k.c_str());
                std::exit(2);
            }
            return argv[++i];
        };
        if (k == "--graph") a.graph = value();
        else if (k == "--queries") {
            a.queries.clear();
            for (const auto& x : split(value(), ',')) a.queries.push_back(std::atoi(x.c_str()));
        } else if (k == "--methods") a.methods = split(value(), ',');
        else if (k == "--modes") a.modes = split(value(), ',');
        else if (k == "--limit") a.limit = std::atoll(value());
        else if (k == "--reps") a.reps = std::atoi(value());
        else if (k == "--timeout") a.timeout = std::atof(value());
        else if (k == "--no-check") a.check = false;
        else if (k == "--no-breakdown") a.breakdown = false;
        else {
            std::fprintf(stderr, "unknown option %s\n", k.c_str());
            return 2;
        }
    }
    if (a.graph.empty()) a.graph = base_name(a.graphdir);
    for (const auto& m : a.methods) {
        if (!known_method(m)) {
            std::fprintf(stderr, "unknown method %s\n", m.c_str());
            return 2;
        }
    }
    if (a.methods.empty() || a.reps < 1) {
        std::fprintf(stderr, "no method or no repetition\n");
        return 2;
    }

    // A method of PRISM in a build without PRISM (bench/CMakeLists.txt: HERO_WITH_PRISM=OFF): stop here.
    if (!prism_available() && std::any_of(a.methods.begin(), a.methods.end(), is_prism)) {
        std::fprintf(stderr, "compare_sm: a method of PRISM was asked for, but this build was made without PRISM. "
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
    std::vector<const int*> nbr(static_cast<size_t>(n));
    std::vector<int> deg(static_cast<size_t>(n));
    std::vector<std::vector<int>> fixed;  // only used if some list is unsorted
    for (int u = 0; u < n; ++u) {
        deg[static_cast<size_t>(u)] = hero_degree(h, u);
        const int* p = hero_neighbors(h, u);
        if (!std::is_sorted(p, p + deg[static_cast<size_t>(u)])) {
            if (fixed.empty()) fixed.resize(static_cast<size_t>(n));
            fixed[static_cast<size_t>(u)].assign(p, p + deg[static_cast<size_t>(u)]);
            std::sort(fixed[static_cast<size_t>(u)].begin(), fixed[static_cast<size_t>(u)].end());
            p = fixed[static_cast<size_t>(u)].data();
        }
        nbr[static_cast<size_t>(u)] = p;
    }

    const double hero_build_s = hero_build(h);
    const long long hero_nodes = hero_node_count(h);
    // PRISM's index only in a build that has PRISM and when one of its methods is asked for.
    const bool need_prism = prism_available() && std::any_of(a.methods.begin(), a.methods.end(), is_prism);
    PrismIndex* p = need_prism ? prism_create() : nullptr;
    const double prism_build_s = p ? prism_build(p, n, nbr.data(), deg.data()) : 0;
    const long long prism_bytes = p ? prism_memory_bytes(p) : 0;
    // The bitmap indices only when one of the methods that read them is asked for; the two
    // classes of the authors' baseline likewise, built here so that no build is timed.
    const bool need_bitmaps = std::any_of(a.methods.begin(), a.methods.end(), is_bitmap);
    RoaringIndex* ro = need_bitmaps ? roaring_create() : nullptr;
    const double roaring_build_s = ro ? roaring_build(ro, n, nbr.data(), deg.data()) : 0;
    const long long roaring_bytes = ro ? roaring_memory_bytes(ro) : 0;
    QFilterIndex* qf = need_bitmaps ? qfilter_create() : nullptr;
    const double qfilter_build_s = qf ? qfilter_build(qf, n, nbr.data(), deg.data()) : 0;
    const bool asked_roaring =
        std::find(a.methods.begin(), a.methods.end(), "roaring_pipeline") != a.methods.end();
    const bool asked_qfilter =
        std::find(a.methods.begin(), a.methods.end(), "qfilter_pipeline") != a.methods.end();
    double authors_roaring_build_s = 0, authors_qfilter_build_s = 0;
    GsiSm* gs_ro =
        asked_roaring ? gsi_sm_new(true, n, nbr.data(), deg.data(), authors_roaring_build_s) : nullptr;
    GsiSm* gs_qf =
        asked_qfilter ? gsi_sm_new(false, n, nbr.data(), deg.data(), authors_qfilter_build_s) : nullptr;
    // The query graph as the classes of the authors take it, set for every query below.
    std::vector<std::vector<int>> query;
    // A run of one of those classes: match() once, timed as the authors' program times it.
    auto run_authors = [&](const std::string& m, Report& rep) {
        rep.seconds = gsi_sm_run(m == "roaring_pipeline" ? gs_ro : gs_qf, query, rep.matches);
    };
    for (const auto& mode : a.modes) prism_set_mode(mode.c_str());
    prism_set_mode(a.modes.front().c_str());  // in force when a child is forked

    FILE* sum = std::fopen((a.outdir + "/" + a.graph + "__" + a.ordering + ".sm.summary").c_str(), "w");
    FILE* csv = std::fopen((a.outdir + "/sm.csv").c_str(), "a");
    if (!sum || !csv) {
        std::perror("output files");
        return 1;
    }
    emit(sum, "graph=%s ordering=%s n=%d hero_build_s=%.3f hero_nodes=%lld prism_build_s=%.3f "
              "prism_bytes=%lld limit=%lld own_limit=%lld\n",
         a.graph.c_str(), a.ordering.c_str(), n, hero_build_s, hero_nodes, prism_build_s, prism_bytes,
         a.limit, hero_sm_limit());
    if (need_bitmaps)
        emit(sum, "roaring_build_s=%.3f roaring_bytes=%lld qfilter_build_s=%.3f qfilter_bytes=%lld\n",
             roaring_build_s, roaring_bytes, qfilter_build_s, qf ? qfilter_memory_bytes(qf, true) : 0);
    if (gs_ro || gs_qf)
        emit(sum, "authors_build_s roaring=%.3f qfilter=%.3f\n", authors_roaring_build_s,
             authors_qfilter_build_s);
    for (size_t i = 0; i < a.modes.size(); ++i)
        emit(sum, "prism_mode[%s] read_back=%d\n", a.modes[i].c_str(), prism_mode_code());
    std::fseek(csv, 0, SEEK_END);  // in append mode the position is not the end until sought
    if (std::ftell(csv) == 0)
        std::fprintf(csv,
                     "graph,ordering,query,method,mode,rep,limit,seconds,matches,bad,status,load1,"
                     "seconds_timed,neighbours_s,intersect_s,neighbour_calls,intersect_calls,sets_fed,"
                     "candidates,calls_2,calls_3,calls_4,calls_5,s_2,s_3,s_4,s_5\n");

    for (int qid : a.queries) {
        const std::string dir = a.queryroot + "/q" + std::to_string(qid) + "_";
        HeroQueryGraph* qg = nullptr;
        if (std::ifstream(dir + "csr_vlist.bin").good()) qg = hero_load_query(dir.c_str());
        if (!qg) {
            emit(sum, "q%d: not in %s, skipped\n", qid, a.queryroot.c_str());
            continue;
        }
        const SmPlan plan = hero_sm_plan(qg);
        query = query_adjacency(dir);
        std::vector<int> lengths;
        for (const auto& s : plan.join_idx_sequences) lengths.push_back(static_cast<int>(s.size()));
        emit(sum, "q%d: k=%d, min_degree=%d, join_order=%s, join lengths=%s\n", qid, plan.k,
             plan.min_degree, joined(plan.join_order).c_str(), joined(lengths).c_str());
        if (!plan.connected) {
            emit(sum, "q%d: the query graph is not connected, skipped\n", qid);
            hero_free_query_graph(qg);
            continue;
        }

        // The cross-check at HERO's own limit: the engine with every method, and
        // the three original functions.
        if (a.check) {
            std::vector<std::string> names;
            std::vector<long long> counts;
            std::vector<std::string> states;
            for (const auto& m : a.methods) {
                Work work = [&, m](Report& rep) {
                    // The classes of the authors stop at SM_RES_SIZE, the limit their header
                    // is compiled with; it is the same as hero_sm_limit().
                    if (is_authors(m)) {
                        run_authors(m, rep);
                        return;
                    }
                    const std::unique_ptr<SmOperator> op = make_operator(m, h, p, deg.data(), ro, qf);
                    rep.matches = sm_run<false>(plan, n, deg.data(), *op, hero_sm_limit()).matches;
                };
                const Outcome out = run_in_child(a.timeout, work);
                names.push_back(m);
                counts.push_back(out.report.matches);
                states.push_back(out.status);
            }
            for (const char* m : {"merge", "sib_pipeline", "sib_multijoin"}) {
                Work work = [&, m](Report& rep) { run_original(m, h, qg, &rep.matches); };
                const Outcome out = run_in_child(a.timeout, work);
                names.push_back(std::string("original_") + m);
                counts.push_back(out.report.matches);
                states.push_back(out.status);
            }
            bool agree = states.front() == "ok";
            for (size_t i = 0; i < names.size(); ++i)
                agree = agree && states[i] == "ok" && counts[i] == counts.front();
            std::string line;
            for (size_t i = 0; i < names.size(); ++i)
                line += " " + names[i] + "=" + (states[i] == "ok" ? std::to_string(counts[i]) : states[i]);
            emit(sum, "q%d check at limit %lld:%s -> %s\n", qid, hero_sm_limit(), line.c_str(),
                 agree ? "agree" : "DISAGREE");
            std::fflush(sum);
        }

        long long reference = -1;  // the count of the first method
        for (const auto& mode : a.modes) {
            for (const auto& m : a.methods) {
                if (!is_prism(m) && mode != a.modes.front()) continue;  // HERO's methods run once
                if (is_prism(m)) prism_set_mode(mode.c_str());          // the children inherit it
                const bool first = m == a.methods.front() && mode == a.modes.front();
                Work work = [&, m](Report& rep) {
                    evict_caches();
                    // No breakdown for the classes of the authors: they are not built from
                    // the operator interface it is taken through.
                    if (is_authors(m)) {
                        run_authors(m, rep);
                        return;
                    }
                    const std::unique_ptr<SmOperator> op = make_operator(m, h, p, deg.data(), ro, qf);
                    const SmStats s = sm_run<false>(plan, n, deg.data(), *op, a.limit);
                    rep.seconds = s.seconds;
                    rep.matches = s.matches;
                    if (!a.breakdown) return;
                    const SmStats t = sm_run<true>(plan, n, deg.data(), *op, a.limit);
                    rep.seconds_timed = t.seconds;
                    rep.neighbours_s = t.neighbours_s;
                    rep.intersect_s = t.intersect_s;
                    rep.neighbour_calls = t.neighbour_calls;
                    rep.intersect_calls = t.intersect_calls;
                    rep.sets_fed = t.sets_fed;
                    rep.candidates = t.candidates;
                    for (int j = 0; j < 8; ++j) {
                        rep.calls_by_join[j] = t.calls_by_join[j];
                        rep.seconds_by_join[j] = t.seconds_by_join[j];
                    }
                };

                double best = 1e300;
                long long matches = -1, bad = 0;
                std::string worst = "ok";
                for (int r = 0; r < a.reps; ++r) {
                    const double load1 = loadavg1();
                    const Outcome out = run_in_child(a.timeout, work);
                    long long differs = 0;
                    if (out.status == "ok") {
                        if (first && reference < 0) reference = out.report.matches;
                        if (matches < 0) matches = out.report.matches;
                        differs = (out.report.matches != matches) || (reference >= 0 && out.report.matches != reference);
                        bad = std::max(bad, differs);
                        best = std::min(best, out.report.seconds);
                    } else {
                        worst = out.status;
                    }
                    const Report& f = out.report;
                    std::fprintf(csv,
                                 "%s,%s,%d,%s,%s,%d,%lld,%.3f,%lld,%lld,%s,%.1f,%.3f,%.3f,%.3f,%lld,%lld,"
                                 "%lld,%lld,%lld,%lld,%lld,%lld,%.3f,%.3f,%.3f,%.3f\n",
                                 a.graph.c_str(), a.ordering.c_str(), qid, m.c_str(),
                                 is_prism(m) ? mode.c_str() : "", r + 1, a.limit, f.seconds, f.matches, differs,
                                 out.status.c_str(), load1, f.seconds_timed, f.neighbours_s, f.intersect_s,
                                 f.neighbour_calls, f.intersect_calls, f.sets_fed, f.candidates,
                                 f.calls_by_join[2], f.calls_by_join[3], f.calls_by_join[4], f.calls_by_join[5],
                                 f.seconds_by_join[2], f.seconds_by_join[3], f.seconds_by_join[4],
                                 f.seconds_by_join[5]);
                    std::fflush(csv);
                }
                const std::string label = m + (is_prism(m) ? "[" + mode + "]" : "");
                if (matches >= 0)
                    std::printf("%s q%d %s: %.3f s%s, matches %lld%s\n", a.graph.c_str(), qid, label.c_str(), best,
                                a.reps > 1 ? " (best of reps)" : "", matches,
                                bad ? ", DIFFERENT COUNT" : "");
                else
                    std::printf("%s q%d %s: %s after %.0f s\n", a.graph.c_str(), qid, label.c_str(),
                                worst.c_str(), a.timeout);
                std::fflush(stdout);
            }
        }
        hero_free_query_graph(qg);
    }

    std::fclose(csv);
    std::fclose(sum);
    if (p) prism_destroy(p);
    if (qf) qfilter_destroy(qf);
    if (ro) roaring_destroy(ro);
    if (gs_qf) gsi_sm_free(gs_qf);
    if (gs_ro) gsi_sm_free(gs_ro);
    hero_destroy(h);
    return 0;
}
