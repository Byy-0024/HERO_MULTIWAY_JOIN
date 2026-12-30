#pragma once
#include <cstdint>

#include "smis_iface.hpp"

// Multi-way intersections over sorted arrays, that is without any index.
//
// lists[i] is a sorted array of lens[i] distinct integers; out holds min(lens) elements and
// scratch holds list_scratch_elems(lens, d) elements. Every function returns the size of
// the intersection and writes it to out in ascending order.

long long list_scratch_elems(const long long* lens, int d);

// ((A1 ∩ A2) ∩ A3) ∩ ..., with the given pairwise kernel.
long long list_pipeline(const std::int32_t* const* lists, const long long* lens, int d,
                        std::int32_t* out, std::int32_t* scratch, Simd kernel);

// Leapfrog Triejoin's k-way intersection: one position per list, and the list with the
// largest current value is the pivot that all the others seek to.
long long list_leapfrog(const std::int32_t* const* lists, const long long* lens, int d,
                        std::int32_t* out);

// Reviewer 4's probing: every element of the smallest list is looked up in all other
// lists, here by binary search.
long long list_probe(const std::int32_t* const* lists, const long long* lens, int d,
                     std::int32_t* out);

// Reviewer 4's balanced reduction tree: in every round the remaining lists are sorted by
// length and paired as (1, d), (2, d-1), ..., the middle one of an odd count is carried
// over, and the ceil(d/2) intersections of a round run in parallel when threads > 1.
long long list_reduction_tree(const std::int32_t* const* lists, const long long* lens, int d,
                              std::int32_t* out, std::int32_t* scratch, Simd kernel, int threads);
