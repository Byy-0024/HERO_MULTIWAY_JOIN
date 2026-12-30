#include "sm_engine.hpp"

#include <algorithm>
#include <chrono>

namespace {

using Clock = std::chrono::steady_clock;

// The search of HERO's subgraph_matching_helper, with the two places that read
// the data graph behind `op`. What is the same for every operator is kept as it is there:
// the copy of the join sequence and the two vectors that every call allocates, and the
// flag array by which a candidate is told to be in the partial matching (the form of
// Graph::subgraph_matching and SIB_Forest::subgraph_matching). One case is added: a last
// query vertex with a single neighbour, where HERO reads one entry past the end
// of the join sequences.
template <bool kTime>
struct Search {
    const SmPlan& plan;
    const int* deg;
    SmOperator& op;
    long long limit;
    SmStats st;
    std::vector<int> partial;  // the data vertices matched so far, by position
    std::vector<char> flag;    // is this data vertex in the partial matching

    Search(const SmPlan& p, int n, const int* d, SmOperator& o, long long l)
        : plan(p), deg(d), op(o), limit(l), flag(static_cast<size_t>(n), 0) {
        partial.reserve(static_cast<size_t>(p.k));
    }

    void enter(int pos) {
        const std::vector<int> sequence = plan.join_idx_sequences[static_cast<size_t>(pos)];
        if (sequence.empty()) return;
        std::vector<int> neis, candidates;
        int smallest = deg[partial[static_cast<size_t>(sequence[0])]];
        for (int j : sequence) {
            neis.push_back(partial[static_cast<size_t>(j)]);
            smallest = std::min(smallest, deg[partial[static_cast<size_t>(j)]]);
        }
        candidates.reserve(static_cast<size_t>(smallest));
        Clock::time_point t0{};
        if (sequence.size() == 1) {
            if constexpr (kTime) t0 = Clock::now();
            op.neighbours(neis[0], candidates);
            if constexpr (kTime) {
                st.neighbours_s += std::chrono::duration<double>(Clock::now() - t0).count();
                ++st.neighbour_calls;
                st.candidates += static_cast<long long>(candidates.size());
            }
            if (pos == plan.k - 1) {
                // The last query vertex has one neighbour, which is matched already: every
                // other neighbour of that vertex completes a match.
                for (int v : candidates)
                    if (!flag[static_cast<size_t>(v)]) ++st.matches;
                return;
            }
        } else {
            if constexpr (kTime) t0 = Clock::now();
            op.intersect(neis, candidates);
            if constexpr (kTime) {
                const double dt = std::chrono::duration<double>(Clock::now() - t0).count();
                const size_t joins = std::min(neis.size(), size_t{7});
                st.intersect_s += dt;
                ++st.intersect_calls;
                st.sets_fed += static_cast<long long>(neis.size());
                st.candidates += static_cast<long long>(candidates.size());
                ++st.calls_by_join[joins];
                st.seconds_by_join[joins] += dt;
            }
            if (pos == plan.k - 1) {
                // The last query vertex: every candidate completes a match, except the
                // vertices that are already in the partial matching.
                st.matches += static_cast<long long>(candidates.size());
                for (int v : candidates)
                    if (flag[static_cast<size_t>(v)]) --st.matches;
                return;
            }
        }
        for (int v : candidates) {
            if (st.matches > limit) return;
            if (flag[static_cast<size_t>(v)]) continue;
            partial.push_back(v);
            flag[static_cast<size_t>(v)] = 1;
            enter(pos + 1);
            flag[static_cast<size_t>(v)] = 0;
            partial.pop_back();
        }
    }
};

}  // namespace

template <bool kTime>
SmStats sm_run(const SmPlan& plan, int n, const int* deg, SmOperator& op, long long limit) {
    Search<kTime> s(plan, n, deg, op, limit);
    if (!plan.connected) return s.st;
    const auto t0 = Clock::now();
    for (int u = 0; u < n; ++u) {
        if (s.st.matches > limit) break;
        if (deg[u] < plan.min_degree) continue;
        s.partial.push_back(u);
        s.flag[static_cast<size_t>(u)] = 1;
        s.enter(1);
        s.flag[static_cast<size_t>(u)] = 0;
        s.partial.pop_back();
    }
    s.st.seconds = std::chrono::duration<double>(Clock::now() - t0).count();
    return s.st;
}

template SmStats sm_run<false>(const SmPlan&, int, const int*, SmOperator&, long long);
template SmStats sm_run<true>(const SmPlan&, int, const int*, SmOperator&, long long);
