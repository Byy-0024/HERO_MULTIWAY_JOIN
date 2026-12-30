// prism_none.cpp stands in for prism_iface.cpp in a build without PRISM (HERO_WITH_PRISM=OFF). Every
// function keeps its signature, so the programs build unchanged and run every method that does not
// need PRISM. A method that needs it stops with a message as soon as it asks for the index, and the
// setting of PRISM's SIMD mode is refused.
#include "prism_iface.hpp"

#include <cstdio>
#include <cstdlib>

namespace {

[[noreturn]] void without_prism(const char* what) {
    std::fprintf(stderr,
                 "%s: this build was made without PRISM. Fetch the PRISM sources as third_party/PRISM.md "
                 "says and build again.\n",
                 what);
    std::exit(2);
}

}  // namespace

struct PrismIndex {};
struct PrismQuery {};
struct PrismSlots {};
struct PrismDm {};

bool prism_available() { return false; }
PrismIndex* prism_create() { without_prism("prism_create"); }
void prism_destroy(PrismIndex*) {}
bool prism_set_mode(const char*) { return false; }
int prism_mode_code() { return -1; }
double prism_build(PrismIndex*, int, const int* const*, const int*) { without_prism("prism_build"); }
long long prism_memory_bytes(const PrismIndex*) { without_prism("prism_memory_bytes"); }
PrismQuery* prism_make_query(PrismIndex*, const int*, int) { without_prism("prism_make_query"); }
void prism_free_query(PrismQuery*) {}
PrismSlots* prism_make_slots(int) { without_prism("prism_make_slots"); }
void prism_free_slots(PrismSlots*) {}
void prism_slots_clear(PrismSlots*) {}
const std::uint64_t* prism_list_data(const PrismSlots*, int) { without_prism("prism_list_data"); }
long long prism_list_size(const PrismSlots*, int) { without_prism("prism_list_size"); }
long long prism_kway_tree(PrismIndex*, const PrismQuery*) { without_prism("prism_kway_tree"); }
long long prism_kway_list(PrismIndex*, const PrismQuery*, PrismSlots*, int) { without_prism("prism_kway_list"); }
long long prism_kway_pairlist(PrismIndex*, const PrismQuery*, PrismSlots*, int) { without_prism("prism_kway_pairlist"); }
long long prism_cascade_list(PrismIndex*, const PrismQuery*, PrismSlots*, int) { without_prism("prism_cascade_list"); }
PrismDm* prism_dm_new(int) { without_prism("prism_dm_new"); }
void prism_dm_free(PrismDm*) {}
int prism_dm_size(const PrismDm*, int) { without_prism("prism_dm_size"); }
const int* prism_dm_data(const PrismDm*, int) { without_prism("prism_dm_data"); }
double prism_dm_kway(PrismIndex*, int, const int* const*, const int*, int, PrismDm*, int) { without_prism("prism_dm_kway"); }
double prism_dm_cascade(PrismIndex*, int, const int* const*, const int*, PrismDm*, int) { without_prism("prism_dm_cascade"); }
std::unique_ptr<SmOperator> prism_sm_operator(const PrismIndex*, const int*, bool, bool, bool, bool) { without_prism("prism_sm_operator"); }
long long prism_tc(PrismIndex*, int, const int* const*, const int*) { without_prism("prism_tc"); }
std::unique_ptr<McOperator> prism_mc_operator(const PrismIndex*, int) { without_prism("prism_mc_operator"); }
