#include "list_baselines.hpp"

#include <algorithm>
#include <cstring>
#include <numeric>
#include <vector>

namespace {

// Per-list state lives on the stack for up to this many lists; beyond that it is put on
// the heap. The reduction tree falls back to the pipeline instead.
constexpr int kMaxStack = 64;

// The lists sorted by length, shortest first (insertion sort: d is small).
void by_length(const long long* lens, int d, int* order) {
    std::iota(order, order + d, 0);
    for (int i = 1; i < d; ++i) {
        const int x = order[i];
        int j = i;
        for (; j > 0 && lens[order[j - 1]] > lens[x]; --j) order[j] = order[j - 1];
        order[j] = x;
    }
}

// First position in [lo, hi) whose value is at least x, found by galloping.
int gallop(const std::int32_t* a, int lo, int hi, std::int32_t x) {
    if (lo >= hi || a[lo] >= x) return lo;
    int step = 1;
    while (lo + step < hi && a[lo + step] < x) step <<= 1;
    int left = lo + (step >> 1);          // a[left] < x
    int right = std::min(lo + step, hi);  // a[right] >= x, or right == hi
    while (left + 1 < right) {
        const int mid = left + ((right - left) >> 1);
        if (a[mid] < x)
            left = mid;
        else
            right = mid;
    }
    return right;
}

// One integer per list: on the stack for the common case, on the heap otherwise.
struct PerList {
    std::vector<int> heap;
    int* const p;
    int stack[kMaxStack];
    explicit PerList(int d)
        : p(d <= kMaxStack ? stack : (heap.resize(d), heap.data())) {}
    int& operator[](int i) const { return p[i]; }
};

// Number of rounds of the reduction tree for d lists, which is also the number of buffers
// it needs: every round writes a buffer of its own, so a list that is carried over is
// never overwritten while it is still an input. With only two buffers that alternate, a
// list carried over twice would be written by one thread and read by another.
int reduction_rounds(int d) {
    int rounds = 0;
    for (int m = d; m > 1; m = (m + 1) / 2) ++rounds;
    return rounds;
}

}  // namespace

long long list_scratch_elems(const long long* lens, int d) {
    const long long longest = *std::max_element(lens, lens + d);
    return longest * ((d + 1) / 2) * reduction_rounds(d)  // one buffer per list and round
         + 2 * longest;                                   // the pipeline's two buffers
}

long long list_pipeline(const std::int32_t* const* lists, const long long* lens, int d,
                        std::int32_t* out, std::int32_t* scratch, Simd kernel) {
    const std::int32_t* cur = lists[0];
    long long cur_len = lens[0];
    std::int32_t* buf = scratch;
    for (int i = 1; i < d && cur_len > 0; ++i) {
        cur_len = smis_intersect(kernel, cur, cur_len, lists[i], lens[i], buf);
        cur = buf;
        buf = (buf == scratch) ? scratch + lens[0] : scratch;
    }
    if (cur != out) std::memcpy(out, cur, static_cast<size_t>(cur_len) * sizeof(std::int32_t));
    return cur_len;
}

long long list_leapfrog(const std::int32_t* const* lists, const long long* lens, int d,
                        std::int32_t* out) {
    if (d == 1) {
        std::memcpy(out, lists[0], static_cast<size_t>(lens[0]) * sizeof(std::int32_t));
        return lens[0];
    }
    PerList order(d), pos(d);
    by_length(lens, d, order.p);  // the shortest list is the first pivot
    for (int i = 0; i < d; ++i) pos[i] = 0;

    long long n = 0;
    int pivot = 0;
    while (true) {
        const std::int32_t* p = lists[order[pivot]];
        if (pos[pivot] >= lens[order[pivot]]) return n;
        const std::int32_t x = p[pos[pivot]];
        int i = pivot;
        bool moved = false;
        for (int k = 1; k < d; ++k) {
            i = (i + 1 == d) ? 0 : i + 1;
            const std::int32_t* a = lists[order[i]];
            pos[i] = gallop(a, pos[i], static_cast<int>(lens[order[i]]), x);
            if (pos[i] >= lens[order[i]]) return n;
            if (a[pos[i]] > x) {  // x is missing here: that list becomes the pivot
                pivot = i;
                moved = true;
                break;
            }
        }
        if (moved) continue;
        out[n++] = x;  // x is in every list
        ++pos[pivot];
    }
}

long long list_probe(const std::int32_t* const* lists, const long long* lens, int d,
                     std::int32_t* out) {
    int smallest = 0;
    for (int i = 1; i < d; ++i)
        if (lens[i] < lens[smallest]) smallest = i;
    long long n = 0;
    for (long long t = 0; t < lens[smallest]; ++t) {
        const std::int32_t x = lists[smallest][t];
        bool everywhere = true;
        for (int i = 0; i < d && everywhere; ++i) {
            if (i != smallest) everywhere = std::binary_search(lists[i], lists[i] + lens[i], x);
        }
        if (everywhere) out[n++] = x;
    }
    return n;
}

long long list_reduction_tree(const std::int32_t* const* lists, const long long* lens, int d,
                              std::int32_t* out, std::int32_t* scratch, Simd kernel, int threads) {
    if (d > kMaxStack) return list_pipeline(lists, lens, d, out, scratch, kernel);
    const long long longest = *std::max_element(lens, lens + d);
    const int half = (d + 1) / 2;

    const std::int32_t* cur[kMaxStack];
    long long cur_len[kMaxStack], next_len[kMaxStack];
    int order[kMaxStack];
    for (int i = 0; i < d; ++i) {
        cur[i] = lists[i];
        cur_len[i] = lens[i];
    }

    int m = d;
    for (int round = 0; m > 1; ++round) {  // m lists are left
        by_length(cur_len, m, order);
        const int pairs = m / 2;
        const bool carried = m % 2 == 1;  // the middle list of an odd count is taken over
        const std::int32_t* kept = carried ? cur[order[m / 2]] : nullptr;
        const long long kept_len = carried ? cur_len[order[m / 2]] : 0;
        std::int32_t* const block = scratch + static_cast<long long>(round) * half * longest;
#pragma omp parallel for schedule(dynamic, 1) num_threads(threads) if (threads > 1)
        for (int j = 0; j < pairs; ++j) {
            const int lo = order[j], hi = order[m - 1 - j];
            next_len[j] = smis_intersect(kernel, cur[lo], cur_len[lo], cur[hi], cur_len[hi],
                                         block + static_cast<long long>(j) * longest);
        }
        for (int j = 0; j < pairs; ++j) {
            cur[j] = block + static_cast<long long>(j) * longest;
            cur_len[j] = next_len[j];
        }
        if (carried) {
            cur[pairs] = kept;
            cur_len[pairs] = kept_len;
        }
        m = pairs + carried;
    }
    if (cur[0] != out) std::memcpy(out, cur[0], static_cast<size_t>(cur_len[0]) * sizeof(std::int32_t));
    return cur_len[0];
}
