# Build directory and state

## Decided

The default build directory is `build/` in the project root. Its target
subdirectory is named from the profile's target tuple. For the current
example the subdirectory is `build/x86_64-pc-linux-gnu-debug/`.
The example's object and executable are `main.o` and `hello` inside that
target subdirectory.

A `bld_info.nj` file in the target subdirectory records the project's source
files so later builds can detect additions and removals. The dependency
information produced by include scanning can also be stored there for future
incremental builds.

For the first milestone, compile and link on every invocation, and write the
source list after a successful build. Reading the state to skip work and
dependency scanning are deferred.

Selecting a build directory on the command line is deferred.

## Open

- The state file schema and how to safely replace it after a successful build.
