# Pairwise set-intersection kernels from RapidsAtHKUST/SubgraphMatching

`utility/computesetintersection.{h,cpp}`, `configuration/types.h` and `LICENSE` are copies
of the files with the same paths in https://github.com/RapidsAtHKUST/SubgraphMatching
(commit `bcaa935`, 2023-10-26, MIT License). This is the implementation Reviewer 2 asked to
compare with.

The repository selects the instruction set and the merge/galloping choice at compile time
through the macros `SI` and `HYBRID` in `configuration/config.h`. To have the AVX2, the
AVX-512 and the scalar variant in one program, that file is the only one that was changed:
the two `#define`s are wrapped in `#ifndef`, so a translation unit can set them first.
Line endings were normalised to LF.
