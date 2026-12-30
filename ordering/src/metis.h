// metis.h - what porder.hpp and porder.cpp of the QFilter repository (third_party/GraphSetIntersection)
// need of the header of METIS: the type of its indices and of its reals, the code of a successful
// call, and the one function that metis_order() calls. The METIS ordering is not in the paper and
// the timing driver never calls metis_order(), so the METIS library is not needed either:
// src/metis_stub.cpp answers the one reference. With this file first in the include path ordtime
// builds on a machine without METIS; a METIS installation is used when METIS_INCLUDE_DIR names it.
#ifndef HERO_METIS_STAND_IN_H
#define HERO_METIS_STAND_IN_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef int32_t idx_t;   // IDXTYPEWIDTH 32 in the METIS build that the repository was used with
typedef float real_t;    // REALTYPEWIDTH 32
#define METIS_OK 1
int METIS_PartGraphRecursive(idx_t *nvtxs, idx_t *ncon, idx_t *xadj, idx_t *adjncy, idx_t *vwgt, idx_t *vsize,
                             idx_t *adjwgt, idx_t *nparts, real_t *tpwgts, real_t *ubvec, idx_t *options,
                             idx_t *objval, idx_t *part);
#ifdef __cplusplus
}
#endif
#endif
