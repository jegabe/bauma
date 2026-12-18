# Future dependency tracking

## Decided direction

Use the include scanner as the basis for tracking source and header
dependencies, resolving quoted and angle-bracket includes as closely as
possible to the compiler actually used. This replaces the earlier assumption
that angle-bracket includes always search system directories first. Compiler
options, configured paths, environment, and compiler-specific rules affect
the search order.

For an include marked conditional, search for the header without evaluating
the condition. If found, treat it as a dependency; if not found, do not treat
it as a dependency. The scanner recognizes conventional include guards and
does not mark includes inside those guards as conditional merely because of
the guard.

An include that is not conditional is a hard dependency: its header must be
found, otherwise the build fails with an error.

The initial direction was to stop recursion at system headers and recursively
scan headers outside the system directories. Whether that remains safe for
incremental builds needs investigation, since a system header can itself
include a non-system header. Later, modification timestamps and the resulting
dependency graph can determine which source files need recompilation.

Parallel compiler execution using the existing thread facilities is also
future work; the first milestone is single-threaded and defers dependency
scanning and timestamp-based incremental builds.

## Open

- How to detect when a previously missing conditional header appears, or
  resolution changes, without incorrectly declaring a build up to date.
- How to handle macro-generated includes.
- How the scanner's search order is kept consistent with the compiler's actual
  include search order, including GCC and MSVC differences.
- Whether stopping at system headers can miss dependencies that affect a build.
