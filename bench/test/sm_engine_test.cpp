// Checks the search of src/sm_engine.cpp against brute force. On small random graphs,
// every injective mapping of the query vertices is tested for the edges of the query, and
// the count has to be the one of the search. With a limit, the search stops the way
// HERO does, so the expected count is taken from the matches in lexicographic
// order: whole groups that share their first k-1 vertices, until the running total is
// above the limit. Two operators that keep their sets differently have to agree as well.
//   g++ -std=c++17 -O2 -Wall -Wextra -I src test/sm_engine_test.cpp src/sm_engine.cpp
//   ./a.out
#include "sm_engine.hpp"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <numeric>
#include <random>
#include <set>
#include <vector>

using Graph = std::vector<std::vector<int>>;

namespace {

Graph random_graph(std::mt19937& rng, int n, double density) {
    Graph g(static_cast<size_t>(n));
    std::uniform_real_distribution<> coin(0.0, 1.0);
    for (int u = 0; u < n; ++u)
        for (int v = u + 1; v < n; ++v)
            if (coin(rng) < density) {
                g[static_cast<size_t>(u)].push_back(v);
                g[static_cast<size_t>(v)].push_back(u);
            }
    return g;
}

// A connected query: either a random connected graph or a clique.
Graph random_query(std::mt19937& rng, int k, bool clique) {
    Graph q(static_cast<size_t>(k));
    if (clique) {
        for (int u = 0; u < k; ++u)
            for (int v = 0; v < k; ++v)
                if (u != v) q[static_cast<size_t>(u)].push_back(v);
        return q;
    }
    std::uniform_int_distribution<int> pick(0, k - 1);
    for (int i = 1; i < k; ++i) {  // a random tree
        const int j = static_cast<int>(rng() % static_cast<unsigned>(i));
        q[static_cast<size_t>(i)].push_back(j);
        q[static_cast<size_t>(j)].push_back(i);
    }
    const int extra = static_cast<int>(rng() % static_cast<unsigned>(k * (k - 1) / 2));
    for (int e = 0; e < extra; ++e) {
        const int a = pick(rng), b = pick(rng);
        if (a == b || std::find(q[static_cast<size_t>(a)].begin(), q[static_cast<size_t>(a)].end(), b) !=
                           q[static_cast<size_t>(a)].end())
            continue;
        q[static_cast<size_t>(a)].push_back(b);
        q[static_cast<size_t>(b)].push_back(a);
    }
    for (auto& list : q) std::sort(list.begin(), list.end());
    return q;
}

// What hero_sm_plan derives from a query graph.
SmPlan make_plan(const Graph& q) {
    const int k = static_cast<int>(q.size());
    SmPlan plan;
    plan.k = k;
    plan.min_degree = static_cast<int>(q[0].size());
    int first = 0;
    for (int i = 1; i < k; ++i)
        if (q[static_cast<size_t>(i)].size() < static_cast<size_t>(plan.min_degree)) {
            plan.min_degree = static_cast<int>(q[static_cast<size_t>(i)].size());
            first = i;
        }
    std::vector<char> visited(static_cast<size_t>(k), 0);
    std::function<void(int)> dfs = [&](int u) {
        visited[static_cast<size_t>(u)] = 1;
        plan.join_order.push_back(u);
        for (int v : q[static_cast<size_t>(u)])
            if (!visited[static_cast<size_t>(v)]) dfs(v);
    };
    dfs(first);
    plan.connected = static_cast<int>(plan.join_order.size()) == k;
    std::vector<int> inverted(static_cast<size_t>(k), -1);
    for (int i = 0; i < k; ++i) inverted[static_cast<size_t>(plan.join_order[static_cast<size_t>(i)])] = i;
    plan.join_idx_sequences.assign(static_cast<size_t>(k), {});
    for (int i = 1; i < k; ++i) {
        const int curr = plan.join_order[static_cast<size_t>(i)];
        for (int v : q[static_cast<size_t>(curr)])
            if (inverted[static_cast<size_t>(v)] < inverted[static_cast<size_t>(curr)])
                plan.join_idx_sequences[static_cast<size_t>(i)].push_back(inverted[static_cast<size_t>(v)]);
    }
    return plan;
}

bool has_edge(const Graph& g, int u, int v) {
    const auto& list = g[static_cast<size_t>(u)];
    return std::binary_search(list.begin(), list.end(), v);
}

// Every match, as a tuple in the order of the plan, sorted.
std::vector<std::vector<int>> all_matches(const Graph& g, const Graph& q, const SmPlan& plan) {
    const int n = static_cast<int>(g.size()), k = plan.k;
    std::vector<int> ids(static_cast<size_t>(n));
    std::iota(ids.begin(), ids.end(), 0);
    std::vector<std::vector<int>> found;
    std::vector<int> mapping(static_cast<size_t>(k));
    std::function<void(int)> place = [&](int i) {
        if (i == k) {
            std::vector<int> tuple(static_cast<size_t>(k));
            for (int pos = 0; pos < k; ++pos) tuple[static_cast<size_t>(pos)] = mapping[static_cast<size_t>(plan.join_order[static_cast<size_t>(pos)])];
            found.push_back(tuple);
            return;
        }
        for (int v : ids) {
            bool ok = true;
            for (int j = 0; j < i && ok; ++j) {
                const int other = plan.join_order[static_cast<size_t>(j)];
                ok = mapping[static_cast<size_t>(other)] != v &&
                     (!has_edge(q, plan.join_order[static_cast<size_t>(i)], other) ||
                      has_edge(g, v, mapping[static_cast<size_t>(other)]));
            }
            if (!ok) continue;
            mapping[static_cast<size_t>(plan.join_order[static_cast<size_t>(i)])] = v;
            place(i + 1);
        }
    };
    place(0);
    std::sort(found.begin(), found.end());
    return found;
}

// The count of HERO's search with a limit: the matches come in groups that share
// their first k-1 vertices; the groups are taken in order until the total is above the limit.
long long expected_with_limit(const std::vector<std::vector<int>>& matches, long long limit) {
    long long total = 0;
    for (size_t i = 0; i < matches.size();) {
        size_t j = i;
        while (j < matches.size() && std::equal(matches[i].begin(), matches[i].end() - 1, matches[j].begin()))
            ++j;
        total += static_cast<long long>(j - i);
        if (total > limit) break;
        i = j;
    }
    return total;
}

struct ListOperator : SmOperator {
    const Graph& g;
    explicit ListOperator(const Graph& graph) : g(graph) {}
    void neighbours(int u, std::vector<int>& out) override { out = g[static_cast<size_t>(u)]; }
    void intersect(const std::vector<int>& sets, std::vector<int>& out) override {
        out = g[static_cast<size_t>(sets[0])];
        for (size_t i = 1; i < sets.size(); ++i) {
            std::vector<int> next;
            const auto& b = g[static_cast<size_t>(sets[i])];
            std::set_intersection(out.begin(), out.end(), b.begin(), b.end(), std::back_inserter(next));
            out.swap(next);
        }
    }
};

// Keeps every neighbour set as a std::set and builds the answer by looking each element
// of the smallest set up in the others: another way to the same sorted list.
struct SetOperator : SmOperator {
    std::vector<std::set<int>> g;
    explicit SetOperator(const Graph& graph) {
        for (const auto& list : graph) g.emplace_back(list.begin(), list.end());
    }
    void neighbours(int u, std::vector<int>& out) override {
        for (int v : g[static_cast<size_t>(u)]) out.push_back(v);
    }
    void intersect(const std::vector<int>& sets, std::vector<int>& out) override {
        size_t smallest = 0;
        for (size_t i = 1; i < sets.size(); ++i)
            if (g[static_cast<size_t>(sets[i])].size() < g[static_cast<size_t>(sets[smallest])].size()) smallest = i;
        for (int v : g[static_cast<size_t>(sets[smallest])]) {
            bool in_all = true;
            for (size_t i = 0; i < sets.size() && in_all; ++i)
                in_all = g[static_cast<size_t>(sets[i])].count(v) != 0;
            if (in_all) out.push_back(v);
        }
    }
};

}  // namespace

int main() {
    std::mt19937 rng(20261128);
    long long trials = 0, truncated = 0, nonempty = 0, clique_trials = 0;
    int failures = 0;
    for (int trial = 0; trial < 20000; ++trial) {
        const int n = 4 + static_cast<int>(rng() % 11);
        const double density = std::vector<double>{0.2, 0.35, 0.5, 0.7}[rng() % 4];
        const int k = 3 + static_cast<int>(rng() % 4);
        const bool clique = rng() % 3 == 0;
        const Graph g = random_graph(rng, n, density);
        const Graph q = random_query(rng, k, clique);
        const SmPlan plan = make_plan(q);
        std::vector<int> deg(static_cast<size_t>(n));
        for (int u = 0; u < n; ++u) deg[static_cast<size_t>(u)] = static_cast<int>(g[static_cast<size_t>(u)].size());
        const auto matches = all_matches(g, q, plan);
        const long long limit = rng() % 2 ? 1000000000LL : static_cast<long long>(rng() % 30);
        const long long expected = expected_with_limit(matches, limit);

        ListOperator lists(g);
        SetOperator sets(g);
        const SmStats a = sm_run<false>(plan, n, deg.data(), lists, limit);
        const SmStats b = sm_run<false>(plan, n, deg.data(), sets, limit);
        const SmStats t = sm_run<true>(plan, n, deg.data(), lists, limit);
        ++trials;
        clique_trials += clique ? 1 : 0;
        nonempty += a.matches > 0 ? 1 : 0;
        truncated += (limit < static_cast<long long>(matches.size())) ? 1 : 0;
        bool ok = a.matches == expected && b.matches == expected && t.matches == expected;
        if (limit >= static_cast<long long>(matches.size()) && a.matches != static_cast<long long>(matches.size()))
            ok = false;
        // The timed search has to account for what it handed out, with no calls of one set;
        // it makes no call at all only if no vertex has the degree of the first query vertex.
        const bool has_root = *std::max_element(deg.begin(), deg.end()) >= plan.min_degree;
        if (has_root != (t.neighbour_calls + t.intersect_calls > 0)) ok = false;
        if (t.sets_fed < 2 * t.intersect_calls) ok = false;
        if (a.seconds <= 0) ok = false;
        if (!ok && failures++ < 5)
            std::printf(
                "trial %d: n=%d density=%.2f k=%d clique=%d limit=%lld: lists %lld, sets %lld, timed %lld, "
                "expected %lld (%zu matches)\n",
                trial, n, density, k, clique ? 1 : 0, limit, a.matches, b.matches, t.matches, expected,
                matches.size());
    }
    std::printf("%lld trials (%lld with a clique query, %lld with matches, %lld cut off by the limit), %d failures\n",
                trials, clique_trials, nonempty, truncated, failures);
    return failures ? 1 : 0;
}
