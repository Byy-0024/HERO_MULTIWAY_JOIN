#pragma once
#include <vector>

// Subgraph matching, the paper's task SM, as HERO does it. The query vertices are
// matched in a depth-first order that starts at a vertex of minimum degree; the candidates
// of a query vertex are the common neighbours of the vertices that its already matched
// neighbours are matched to. The search is written down here once, so that only the
// operator behind it can be exchanged.
struct SmPlan {
    int k = 0;                      // query vertices
    int min_degree = 0;             // the smallest degree of a query vertex
    bool connected = true;
    std::vector<int> join_order;    // the query vertices, in the order they are matched
    // For every position from 1 on: the positions of the earlier neighbours of the query
    // vertex that is matched at that position.
    std::vector<std::vector<int>> join_idx_sequences;
};

struct SmOperator {
    virtual ~SmOperator() = default;
    // The neighbour list of u, ascending.
    virtual void neighbours(int u, std::vector<int>& out) = 0;
    // The common neighbours of the vertices in `sets`, ascending. `sets` has at least two
    // elements; one set is asked for through neighbours(). `out` is empty and has room for
    // the smallest of the sets, like the candidate vector of HERO.
    virtual void intersect(const std::vector<int>& sets, std::vector<int>& out) = 0;
};

struct SmStats {
    long long matches = 0;  // the count stops once it is above the limit
    double seconds = 0;
    // Filled in by sm_run<true>, which also times every call of the operator.
    double neighbours_s = 0, intersect_s = 0;
    long long neighbour_calls = 0, intersect_calls = 0;
    long long sets_fed = 0;    // sets given to intersect(), added over the calls
    long long candidates = 0;  // candidates handed out, over all levels
    long long calls_by_join[8] = {0};  // calls of intersect(), by their number of sets
    double seconds_by_join[8] = {0};
};

// Counts the matches, in the order of HERO, until more than `limit` were found.
// deg is the degree array of the data graph. With kTime every call of the operator is
// timed as well, which costs two clock readings per call.
template <bool kTime>
SmStats sm_run(const SmPlan& plan, int n, const int* deg, SmOperator& op, long long limit);
