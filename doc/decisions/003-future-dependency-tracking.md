# Dependency tracking

## Decided and implemented

Use the include scanner as the basis for tracking source and header
dependencies, resolving quoted and angle-bracket includes as closely as
possible to the selected compiler. Compiler options, configured paths,
environment, and compiler-specific rules affect search order.

For an include marked conditional, search for the header without evaluating
the condition. If found, treat it as a dependency; if not found, store it as
unresolved and recheck it on every invocation. The scanner recognizes
conventional include guards and does not mark includes inside those guards as
conditional merely because of the guard.

An unconditional include is a hard dependency: its header must be found,
otherwise the build fails.

Scan source and header dependencies recursively on every invocation so
unresolved includes and dependency-set changes can be detected. The ordered
profile lists `cinc`/`cxxinc` and `csysinc`/`cxxsysinc` drive resolution.
Normal include directories are emitted as compiler arguments using `incflag`;
system lists describe the compiler's implicit system paths and must match its
actual search paths and order. The project `include/` directory is also part
of normal include search. Quoted includes first search the including file's
directory; with the profile's `incstyle: msvc`, ancestor include-file
directories are also searched. Angle includes begin with the configured
normal paths. The `incstyle` field is required and selects compiler behavior
independently of the host operating system.

When a resolved header is in a system include directory, do not recurse into
it and do not record it. For each resolved non-system header, scan it
recursively. Flatten the transitive dependency closure into a reverse index
in `bld_info.nj`, under `hdrdeps`: each map entry has a normalized absolute
non-system header path as its key and a list of relative source paths that
depend on it. Source/dependency collections are semantically sets; include
directory order is significant because the first matching header wins.

Recheck unresolved conditional includes on every invocation so a newly
appearing header becomes a dependency. If a source contains a macro-form
include that `scninc` cannot resolve, rebuild that source on every invocation.

Timestamp-based incremental compilation and dependency tracking are
implemented single-threaded. Parallel compiler execution using the existing
thread facilities remains future work.

## Known tradeoff

Because system headers are intentionally not scanned, a non-system header
included transitively by a system header will not be tracked by `hdrdeps`.
