// metis_stub.cpp — porder.cpp of the QFilter repository calls METIS in metis_order(), which the
// timing driver never calls (the METIS ordering is not in the paper). The program is built without
// the METIS library, so this definition satisfies the one reference: it says that it was called
// and stops.
#include "metis.h"

#include <cstdio>
#include <cstdlib>

extern "C" int METIS_PartGraphRecursive(idx_t* nvtxs, idx_t* ncon, idx_t* xadj, idx_t* adjncy,
                                        idx_t* vwgt, idx_t* vsize, idx_t* adjwgt, idx_t* nparts,
                                        real_t* tpwgts, real_t* ubvec, idx_t* options, idx_t* objval,
                                        idx_t* part) {
    (void) nvtxs; (void) ncon; (void) xadj; (void) adjncy; (void) vwgt; (void) vsize; (void) adjwgt;
    (void) nparts; (void) tpwgts; (void) ubvec; (void) options; (void) objval; (void) part;
    fprintf(stderr, "metis_stub: METIS_PartGraphRecursive was called; the revision does not measure the METIS ordering\n");
    abort();
}
