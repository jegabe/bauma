# Initial build scope

## Implemented scope

The builder finds exactly one project directory under `src/`. Its name
determines the executable name. The main source is `src/<name>/main.c` or a
C++ `main` source with `.cpp`, `.cc`, or `.cxx`; the extension determines the
language. All supported C/C++ sources under `src/` are compiled.

Compile `.c` sources with the C profile template and C++ sources with the C++
template. A C main selects C linking; a C++ main selects C++ linking and may
be combined with C sources. A C main with C++ sources is not supported.
Assembly sources are rejected explicitly.

Compilation and linking are separate cmdsl-template-driven steps. Linkers
receive the object list through the profile-configured response file.
Commands are run directly through the process facilities. Compilation is
single-threaded.

Template path substitutions use cmdsl functions, which escape process
arguments; profile authors do not add shell quoting around them. Response
file syntax and object escaping are configured separately by cmdsl templates.

The default profile's expected format is documented in the README.
