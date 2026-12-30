#include "mc_engine.hpp"

namespace {

// The pivot by one of the three rules of QFilter's implementation (mc_engine.hpp), as
// OrgMaximalClique::Tomita chooses it: P first, then X, both ascending, a strict comparison.
void choose_pivot_qf(McOperator& op, const McSets* s, McPivot rule, const int* deg,
                     std::vector<int>& scratch, int* pivot) {
    scratch.clear();
    op.list_p(s, scratch);
    const size_t p_end = scratch.size();
    op.list_x(s, scratch);
    if (rule == kMcPivotQf3) {
        *pivot = scratch.size() > p_end ? scratch[p_end] : scratch[0];  // P is not empty here
        return;
    }
    long long best = -1;
    for (const int u : scratch) {
        const long long key = rule == kMcPivotQf1 ? op.count_p(s, u) : deg[u];
        if (key > best) {
            best = key;
            *pivot = u;
        }
    }
}

// One call on the candidate sets `s`; `depth + 1` is the depth of the sets of the next level.
long long search(McOperator& op, McSets* s, int depth, McPivot rule, const int* deg,
                 std::vector<int>& scratch) {
    if (op.size_p(s) == 0) return op.empty_s(s) ? 1 : 0;
    int pivot = -1;
    if (rule == kMcPivotHero) op.choose_pivot(s, &pivot);
    else choose_pivot_qf(op, s, rule, deg, scratch, &pivot);
    long long res = 0;
    McCursor cursor;
    cursor.a = -1;
    int v = -1;
    while (op.next_branch(s, pivot, &cursor, &v)) {
        McSets* next = op.restrict(v, s, depth + 1);
        res += search(op, next, depth + 1, rule, deg, scratch);
        op.move_to_x(v, s);
    }
    return res;
}

}  // namespace

void mc_degeneracy_order(int n, const int* const* adj, const int* deg, std::vector<int>& order) {
    // Graph::degenracy_order, on the adjacency array.
    std::vector<int> rem(n);  // the degree that is left
    int md = 0;
    for (int i = 0; i < n; ++i) {
        rem[i] = deg[i];
        if (rem[i] > md) md = rem[i];
    }
    std::vector<int> bin(static_cast<size_t>(md) + 1, 0);
    for (int i = 0; i < n; ++i) ++bin[static_cast<size_t>(rem[i])];
    int start = 0;
    for (int i = 0; i <= md; ++i) {
        const int num = bin[static_cast<size_t>(i)];
        bin[static_cast<size_t>(i)] = start;
        start += num;
    }
    std::vector<int> vert(n), pos(n);
    for (int i = 0; i < n; ++i) {
        pos[static_cast<size_t>(i)] = bin[static_cast<size_t>(rem[i])];
        vert[static_cast<size_t>(pos[static_cast<size_t>(i)])] = i;
        ++bin[static_cast<size_t>(rem[i])];
    }
    for (int i = md; i > 0; --i) bin[static_cast<size_t>(i)] = bin[static_cast<size_t>(i - 1)];
    bin[0] = 0;

    order.clear();
    order.reserve(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        const int v = vert[static_cast<size_t>(i)];
        order.push_back(v);
        for (int k = 0; k < deg[v]; ++k) {
            const int u = adj[v][k];
            if (rem[static_cast<size_t>(u)] > rem[static_cast<size_t>(v)]) {
                const int du = rem[static_cast<size_t>(u)], pu = pos[static_cast<size_t>(u)];
                const int pw = bin[static_cast<size_t>(du)], w = vert[static_cast<size_t>(pw)];
                if (u != w) {
                    pos[static_cast<size_t>(u)] = pw;
                    vert[static_cast<size_t>(pu)] = w;
                    pos[static_cast<size_t>(w)] = pu;
                    vert[static_cast<size_t>(pw)] = u;
                }
                ++bin[static_cast<size_t>(du)];
                --rem[static_cast<size_t>(u)];
            }
        }
    }
}

long long mc_enumerate(McOperator& op, int n, const int* deg, const std::vector<int>& order,
                       std::vector<char>& visited, McPivot pivot) {
    visited.assign(static_cast<size_t>(n), 0);
    std::vector<int> scratch;  // P and X of one level while the pivot is chosen
    long long res = 0;
    for (int u : order) {
        if (deg[u] == 0) {  // P and X are both empty: a maximal clique of one vertex
            ++res;
            continue;
        }
        McSets* s = op.root(u, visited);
        res += search(op, s, 0, pivot, deg, scratch);
        op.destroy(s);
        visited[static_cast<size_t>(u)] = 1;
    }
    return res;
}
