# Initial build scope

## Decided

The first milestone is building a simple application like
`src/hello/main.c` in the current project. Its project name, and therefore
its executable name, comes from the project subdirectory under `src/` or
`include/`; for this example it is `hello`.

The language is detected from the source file extension. Compilation and
linking are separate steps, driven by command templates in the default
profile. Commands are executed directly through the process facilities, not
through an intermediate build tool. Execution is initially single-threaded.

The initial work is a plan and design discussion, not an implementation.
Projects with multiple source files and headers are a later milestone.

The first implementation supports a single C source file. C++ and multiple
source files are deferred.

Template substitutions will use cmdsl functions, which automatically
escape their arguments for process execution; profile authors do not quote
the placeholders. For the single-source milestone, the linker receives the
object directly rather than through a response file.

The existing local default profile may be corrected during implementation,
and its expected format should be documented.
