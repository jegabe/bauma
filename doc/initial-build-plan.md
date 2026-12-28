# Initial build implementation

The initial build flow is implemented. Running `bauma` from a project root
with one directory under `src/` compiles all supported C/C++ sources, tracks
non-system header dependencies, and links the executable into
`build/<target-tuple>/`.

The target directory contains mirrored object files, the executable,
`objects.rsp`, and `bld_info.nj`. Subsequent invocations use source, header,
and profile timestamps to decide what to recompile or relink. Missing or
invalid state triggers a full build; a failed build invalidates the state.

The behavior and schema are detailed in [build directory and state](decisions/002-build-directory-and-state.md)
and [dependency tracking](decisions/003-future-dependency-tracking.md).
The implementation remains single-threaded. Assembly sources, build-directory
selection on the command line, and parallel compilation are deferred.
