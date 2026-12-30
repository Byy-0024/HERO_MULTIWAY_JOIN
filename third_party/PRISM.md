# PRISM

The comparison programs of `bench/` run PRISM's k-way intersection next to the methods of the
paper. PRISM is not part of this repository: its repository is public but carries no licence
file, so we do not redistribute it. Fetch it yourself:

```bash
git clone https://gitlab.db.in.tum.de/AdrianRiedl/intersection-vldb27 third_party/PRISM
cd third_party/PRISM && git checkout 5965669c4c9e1a12e013026912f73d399929800a && cd ../..
bash build.sh
```

The commit is the one the paper's runs were built from ("update for camera ready submission",
2026-08-27). Another place: `PRISM_DIR=/path/of/the/checkout bash build.sh`. The build looks for
`$PRISM_DIR/prism/PRISM.h`.

PRISM needs C++23 (GCC 13 or newer), the fmt and the SIMDe headers (both under `third_party/`),
and, for its AVX-512 code paths, a machine with AVX-512; without AVX-512 its scalar mode is used.
A build without PRISM (`HERO_WITH_PRISM=OFF bash build.sh`) has every other method, and a program
stops with a message when one of PRISM's methods is asked for.

The PRISM methods of the programs are:

| program | methods |
|---|---|
| `compare_ot` | `prism_kway_tree`, `prism_kway_list`, `prism_kway_pairlist` (the k-way intersection; the paper shows the list variant in its single-threaded mode), `prism_cascade_list` |
| `compare_tc` | `prism` (modes `S` and `C`; the paper shows `S`) |
| `compare_mc` | `prism:<pivot rule>` |
| `compare_dm` | `prism_kway64`, `prism_kway16`, with `_idx` or `_val` for the way the neighbour lists are read (the paper: `prism_kway64_idx`), `prism_cascade` |
| `compare_sm` | `prism_kway` (the paper), `prism_kway_list`, `prism_kway_values`, `prism_cascade`, `prism_cascade_values` |
