#pragma once
// Internal to the gsi_*.cpp translation units: what the class headers of the authors'
// baseline pull in, included before anything of theirs, and the edge list as their loader
// hands it to the classes.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include <bits/stdc++.h>
extern "C" {
#include "roaring/roaring.h"
}
#include "roaring/roaring.hh"
#include "util.hpp"
#include "set_operation.hpp"

using GsiClock = std::chrono::steady_clock;

// Every directed edge (u, v), u != v, of the adjacency array: the edge list that
// load_graph_from_csr_binfile gives the classes in the drivers of GraphSetIntersection.
inline EdgeVector gsi_edge_vector(int n, const int* const* adj, const int* deg) {
    long long total = 0;
    for (int u = 0; u < n; ++u) total += deg[u];
    EdgeVector ev;
    ev.reserve(static_cast<size_t>(total));
    for (int u = 0; u < n; ++u)
        for (int i = 0; i < deg[u]; ++i)
            if (u != adj[u][i]) ev.emplace_back(u, adj[u][i]);
    return ev;
}
