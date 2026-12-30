#!/usr/bin/env bash
# Builds everything into ./build: HERO (src/), the comparison programs (bench/) and the reordering
# drivers (ordering/). The binaries end up in build/bin.
#   bash build.sh
#       with the compiler of the system. PRISM needs C++23 (GCC 13 or newer, Clang 17 or newer);
#       with an older compiler build without it:  HERO_WITH_PRISM=OFF bash build.sh
#   TOOLCHAIN_ENV=/path/of/a/conda/environment bash build.sh
#       with the GCC that a conda environment ships (gxx_linux-64), when it is newer than the
#       compiler of the system. The experiments of the paper were compiled that way: GCC 14.3 from
#       an environment, next to a GCC 12.
# Every variable of the environment that is a CMake cache variable is passed on (PRISM_DIR=...,
# HERO_WITH_PRISM=OFF, ...).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ARGS=(-S "$HERE" -B "$HERE/build" -DCMAKE_BUILD_TYPE=Release)
if [ -n "${TOOLCHAIN_ENV:-}" ]; then
  export CONDA_PREFIX="$TOOLCHAIN_ENV"
  export CONDA_BUILD_SYSROOT="$TOOLCHAIN_ENV/x86_64-conda-linux-gnu/sysroot"
  export PATH="$TOOLCHAIN_ENV/bin:$PATH"
  # Both compilers of the environment: with its bin first in the path, the cc of the system would
  # link with the ld of the environment, which does not fit the libc of the system.
  ARGS+=(-DCMAKE_C_COMPILER="$TOOLCHAIN_ENV/bin/x86_64-conda-linux-gnu-gcc"
         -DCMAKE_CXX_COMPILER="$TOOLCHAIN_ENV/bin/x86_64-conda-linux-gnu-g++" -DHERO_STATIC_RUNTIME=ON)
fi
for v in PRISM_DIR HERO_WITH_PRISM HERO_BUILD_BENCH HERO_BUILD_ORDERING; do
  [ -n "${!v:-}" ] && ARGS+=("-D$v=${!v}")
done
cmake "${ARGS[@]}" "$@"
cmake --build "$HERE/build" -j "${BUILD_JOBS:-8}"
ls "$HERE/build/bin"
