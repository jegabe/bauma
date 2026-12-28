# Build directory and state

## Decided

The default build directory is `build/` in the project root. Its target
subdirectory is named from the profile's target tuple. For the current
example the subdirectory is `build/x86_64-pc-linux-gnu-debug/`.
The example's object and executable are `main.o` and `hello` inside that
target subdirectory.

A `bld_info.nj` file in the target subdirectory records the project's source
files and dependency information for incremental builds.

The file has `version: 2` and contains the timestamp of the profile used for
the last successful build under `profile_mtime: { sec, msec }` and the object
suffix under `objext`. Version 1 state is read with its original `.o` suffix.
Its `srces`
field is a source-path list. Its `hdrdeps` field is a list of single-entry
maps from a normalized absolute non-system header path to the relative source
paths that depend on it. Its `unresolved` field records conditional includes
that were not found, including `source` (relative to `src/`), `including_file`
(normalized absolute path), `include` (the spelled include), and `kind`
(quoted or angle form). These source/dependency collections are sets
semantically; their order in the NJ serialization has no meaning.

The file is serialized using the NJ dialect and written directly to
`bld_info.nj`, without an intermediate temporary file. If writing fails and
leaves invalid or incomplete state, a later build can truncate and rewrite it.

The current implementation reads valid state on each invocation. Missing or
invalid state triggers a full build. A profile timestamp change also triggers
a full rebuild. Environment changes do not trigger a rebuild. New and changed sources are compiled; removed sources have
their object files removed. Changing `objext` removes objects recorded with
the previous suffix and triggers a full rebuild. Header changes rebuild every dependent source.
The executable is relinked when sources or objects change, or when it is
missing. After a successful build, the state is rewritten directly in NJ
dialect. Before touching build outputs, the existing state is removed so an
interrupted or failed build forces a full build on the next invocation.

Selecting a build directory on the command line is deferred.

## Incremental source-list handling

The builder scans the available sources with `bma_scnFrFles` and compares
that set with the `srces` list in `bld_info.nj`. If the state file is missing,
malformed, or otherwise unreadable, it performs a full build. Otherwise, the
hash-set split operation identifies added and removed source paths.

Compile added sources to object files. If sources were added or removed,
relink the executable. For removed sources, remove their corresponding object
files from the build directory.

Object paths mirror source paths below `src/<project-name>/` inside the
target build directory, replacing the source extension with the profile's
required `objext`. This keeps same-named sources in different subdirectories
distinct while mapping a top-level `main.c` to `main.o` for `objext: ".o"`.
The required `exeext` selects the executable suffix. Both fields are strings
that include the leading dot when nonempty; an empty suffix is allowed. Neither
is inferred from the host or target tuple.

Use filesystem modification timestamps to detect changed sources and
dependencies. `fs.h` provides a timestamp type with `time_t` seconds and an
`int` milliseconds field, a timestamp lookup, absolute-path normalization,
and file removal. A missing object or a source newer than its object requires
compilation. Equal timestamps conservatively trigger compilation too, because
the stored precision is milliseconds. A changed header requires recompiling
the dependent sources recorded in `hdrdeps`.

Store the profile file's timestamp in `bld_info.nj` after a successful build.
If the current profile timestamp differs from the saved timestamp, perform a
full rebuild.

Before modifying build outputs, invalidate `bld_info.nj` so a failure during
the build makes the next invocation perform a full build. A failure detected
before modifying outputs leaves the existing state untouched.

Pass the complete object list to the selected linker through a response file
in the target build directory, named `objects.rsp`. Put one object path per
line; `%rsp()` emits the `@` response-file argument with its path quoted.
Response-file syntax and object-path escaping are configurable in the profile
using shared `rspfl`, `rspargtmplt`, and `rspobjtmplt` settings
for C and C++ linkers. The templates are cmdsl strings: evaluate the argument
template with `RSP_FILE` set to the response-file path, and evaluate the
object template once per object with `OBJ` set to that object's path. The
argument template's result is escaped as one process argument; the object
template writes the selected toolchain's response-file syntax.

## Open

- How the state file schema will evolve beyond version 1.
