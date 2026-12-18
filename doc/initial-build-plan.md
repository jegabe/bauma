# Initial hello-world build plan

This is a plan, not an implementation. The scope and decisions are recorded
in [decisions/](decisions/).

## Intended result

Running `bauma` from the root of a project containing
`src/hello/main.c` compiles and links it using the default profile. For the
current example profile, the result is:

```text
build/x86_64-pc-linux-gnu-debug/
    main.o
    hello
    bld_info.nj
```

Running `hello` prints `Hello, World!`. Each invocation recompiles and
relinks; the state file records the source list after a successful build.

## Steps

1. Define and document the minimum profile contract: target tuple, C compile
   and link templates, and supported cmdsl functions. Correct the local
   default profile's malformed compiler flags and use the compiler driver for
   C linking. Link the object directly rather than using a response file.
2. Provide a clear cmdsl evaluation interface and define how substituted
   paths become individual arguments in the command-string format accepted by
   `proc.h`. Account for spaces and quotes; commands are not shell scripts.
   Surface template and process errors, including nonzero compiler or linker
   exits and their output.
3. Replace the temporary build flow with single-C-source application
   discovery, target-directory creation, compilation, and linking. Derive
   `hello` from the `src/hello` directory. Reject unsupported or ambiguous
   project layouts explicitly rather than reporting a partial build as
   successful.
4. Serialize a valid NJ source list to `bld_info.nj` after successful
   compilation and linking. Define a minimal schema and safely replace any
   previous state; do not claim a failed build succeeded.
5. Add focused automated tests using isolated temporary projects and
   profiles. Verify executable output, paths containing spaces, a second
   invocation rebuilding, state contents, and failures in profile parsing,
   compilation and linking. Run the existing tests and the hello example.

## Deferred

C++, multiple source files, header dependency scanning, incremental builds,
parallelism, profile auto-detection, and command-line selection of the build
directory are outside this first milestone.

Before implementing dependency-based builds, match include resolution to the
compiler's actual search order: for example, GCC normally searches `-I`
directories before system directories, while MSVC has its own rules for
quoted includes. The scanner also skips macro-form includes and does not
evaluate conditionals. The policy for conditional includes and remaining
questions are recorded in [future dependency tracking](decisions/003-future-dependency-tracking.md).
