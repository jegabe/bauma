# Bau 'ma

## TL;DR

Bau 'ma is one of the most simplistic ways of building a C- or C++ project
and should make programming a joy without thinking about the build system too much.

Usage example:

```
# Create a file src/hello_world/main.c file and call on the command line:
bauma
```

Bau'ma detects that as application and will create a `hello_world` executable.
No script, no configuration file (at least for simple cases). Just directory layout.

## What is it mainly?

What is Bau 'ma?

Bau 'ma is a fun/hobby project to build a simple, minimalistic build and packaging system for C and C++. Ideally, only a bunch of .c, .cpp and/or .h files is needed for a project and all can be built and packaged with a single command without having any script, CMake file or whatsoever. So it is kind of an anti-approach to CMake, conan, vcpackage and all of that stuff. Bau' ma will call the compiler, linker and other tools directly, without having another intermediate build tool such as `Make` involved. That reduces risk that something goes wrong to a minimum. When using transitive dependencies and downloading other code while building, external programs like `Git` might get called for doing that (see below).

Bau 'ma only consists of a bunch of header files and one C file and can be compiled and linked by any C compiler with only ONE command. So,
additionally to bauma being simplistic, building of it is also simplistic and requires no further build system or script.

The project is in a very early stage, so don't expect anything yet.

"Bau 'ma" is german slang and translates to something like "Just go and build it".

This simplicity is possible by having conventions about how code is organised, so that the build system can detect that (convention over configuration approach).

## Current build support

Run `bauma` from a project root containing one project directory under `src/`
and an entry point such as `src/<name>/main.c` or `main.cpp`. The project
directory name determines the executable name. Bau'ma compiles `.c` sources
with the C profile template and `.cpp`, `.cc`, and `.cxx` sources with the C++
template. A C++ main selects the C++ linker and can be combined with C sources.
A C main requires C-only sources. Assembly sources are not supported yet.

Objects, the executable, `objects.rsp`, and `bld_info.nj` are stored under
`build/<target tuple>/`. Object paths mirror paths below `src/<name>/`; for
example, `src/hello/main.c` becomes `main.o` when the configured object suffix
is `.o`. The executable and object suffixes are selected by the profile, not
by the host operating system.

Builds are incremental. New sources are compiled, removed sources have their
objects removed, and the executable is relinked when sources or objects
change. Source and recursively discovered non-system header timestamps are
compared with their objects. Missing or invalid state and profile changes
trigger a full build. Before changing outputs, a build removes `bld_info.nj` so
an interrupted or failed build starts cleanly next time. The state records
source paths relative to `src/`, a reverse header-dependency index, unresolved
conditional includes, the profile timestamp, and the object suffix.
Environment changes do not trigger a rebuild; remove the build directory when
changing environment variables that affect compiler or linker output.

The scanner resolves quoted includes relative to the including file before
profile include paths; angle includes start with configured include paths.
Project `include/`, language-specific `cinc`/`cxxinc`, and ordered
`csysinc`/`cxxsysinc` profile lists participate in resolution. System headers
are not recursively scanned, so non-system headers reached only through them
are not tracked. Macro-form includes cause their source to be rebuilt every
invocation. Parallel compilation is not implemented yet.

The default profile is `~/.bauma/dflt_dbg_prfl.nj`. For example:

```text
{
    target: { cpu: x86_64 vendor: pc os: linux abi: gnu build: debug }
    incflag: "-I"
    incstyle: gcc
    exeext: ""
    objext: ".o"
    cinc: []
    cxxinc: []
    csysinc: [ "/usr/local/include" "/usr/include" ]
    cxxsysinc: [ "/usr/include/c++/version" "/usr/include" ]
    c: "gcc -c -o %obj() -O0 -g -Wall -Wextra %incs() %src()"
    cxx: "g++ -c -o %obj() -O0 -g -Wall -Wextra %incs() %src()"
    lnk: "gcc -o %exe() %rsp()"
    lnkxx: "g++ -o %exe() %rsp()"
    rspfl: "objects.rsp"
    rspargtmplt: "@%get(RSP_FILE)"
    rspobjtmplt: "%rspquote_gnu(%get(OBJ))"
}
```

Detected GCC profiles omit inner executable-path quotes when the path contains
only simple path characters; paths needing escaping remain quoted.

The five target fields form the build directory name in the order shown.
The required `exeext` and `objext` strings specify executable and object file
suffixes, including the leading dot; either may be empty. For example, a
toolchain targeting Windows may use `.exe` and `.obj`. Suffixes do not imply
any particular compiler or target.
Compiler, linker, and response-file fields are cmdsl templates. `%src()`,
`%obj()`, and `%exe()` emit one automatically quoted process argument;
`%incs()` emits the quoted include arguments; and `%rsp()` evaluates
`rspargtmplt` with `RSP_FILE` set to the response-file path. Each
`rspobjtmplt` evaluation receives an object path in `OBJ`. Do not add
shell quotes around the path functions. Commands are launched directly, not
through a shell. `incflag` is joined to each configured normal include path.
`%rspquote_gnu(...)` quotes one argument for GNU response-file parsing,
including embedded quotes and backslashes.
MSVC profiles can use `%rspquote_msvc(...)` and `rspenc: utf16le` for
UTF-16LE response files with a byte-order mark. The default response-file
encoding is UTF-8. UTF-16LE response-file output currently requires Windows.
System include lists must match the selected compiler's search paths and
order; those lists describe the compiler's implicit system paths and are not
added to the command line. Set the required `incstyle` to `gcc` or `msvc` to
select quoted-include lookup semantics. Compiler flags or environment variables that
alter search paths must be reflected in the profile.
An optional `env` object maps environment variable names to string values.
These values override a copy of Bau'ma's environment for compiler and linker
processes, including executable lookup through the resulting `PATH`. If `env`
is absent, child processes inherit Bau'ma's environment unchanged.
Older profiles must rename `include_style`, `rsp_arg_template`, `rsp_file`, and
`rsp_obj_template` to `incstyle`, `rspargtmplt`, `rspfl`, and `rspobjtmplt`,
respectively.
Profiles using `rspencoding` must rename it to `rspenc`.
Profiles must also explicitly define `incstyle`, `exeext`, and `objext`.

## Examples

Example projects live under `examples/`. To build and run the hello example:

```sh
cd examples/hello
/path/to/bauma
./build/<target-tuple>/hello
```

Replace `/path/to/bauma` with the path to the Bau'ma executable. Each example
is a separate project root and gets its own `build/` directory. Both examples
are built by Bau'ma; the `multifiles` example prints `42`.

The `multifiles` example demonstrates a C application split across
`main.c`, `f.c`, and `f.h`.

## What it is as well

It is also a fun place to try things out, like minimalistic STB-style C header-only general purpose libs that have little or no dependencies. Those libs (parts of bauma) can be used anywhere else since they can be just downloaded and used without package managing. Development of it should be fun since it is a hobby project anyways.

## What it is not

Bau 'ma should make life easier, so it isn't anything comparable to other build systems or package managers. If you need mega-configurability and invoke a thousand tools, it won't be the right thing.

# Conventions

Conventions help. Even when later transitioning away from Bau 'ma and using something else to build, the conventions can stay and help to have everything pretty and organized. Anyone who uses CMake or package managers like conan know what a pain it is to deal with code that doesn't
follow conventions.

## General

Conventions are preferred over configuration. When configuration is needed, it should be as descriptive and short as possible. For instance, transitive dependencies can't be modeled with a simple source directory layout, so some kind of description where to pull those dependencies is needed.

The name of a library or application is inferred from the sub-directory name of `include/` or `src/`. So, if a project has a
`include/hello_world` sub directory and/or a `src/hello_world` sub directory, the name of the current application/library is inferred
as "hello_world"

For libraries, public header files are placed in `include/<project name>`. Private header files go to `src/<project_name>`

Header files should be named as:

- C projects: File extension `.h`
- C++ projects: File extensions `.h` or `.hpp` or `.hxx`

Source files should be named as:

- C projects: File extension `.c`
- C++ projects: File extensions `.cpp` or `.cc` or `.cxx`
- Assembler: File extensions `.s`, `.S` or `.asm`

Header file extensions aren't critical and could also deviate from that standard, but best practise is to
have everything consistent.

We prefer: `.h` for header files (both C and C++) and `.c` for C source files and `.cpp` for C++ source files
and `.S` or `.asm` for assembler files, depending on the conventions of the build environment

## Applications

An application has a `src/` directory in the source tree, inside of it a sub-directory containing a `main.c` or `main.cpp` file. The file extension determines if it is a C or a C++ project.
The main file should be in a sub folder named as the application, so `src/myapp/main.cpp` is a C++ application named `myapp`.

## Libraries

A library is organised into a `src/` subfolder for private sources and a `include/` folder for public header files. By default, a statically linked library is assumed. When the `main.c`/`main.cpp` is present as described in "Application", the project is compiled and linked to be an executable. When `src/` is missing and only `include/` is there, it is assumed to be a header-only library for which no compilation/linking steps are done. Such a library doesn't need building but can be packaged and consumed by another project.

When a project should be compiled and linked as dynamically linked/shared library, a `bauma.nj` configuration file is needed
in the root of the project because that can't be auto-detected.

## Specifying the sources to be compiled

By default, all code found is compiled: `.c` files as C code, `.cpp` or `.cc` or `.cxx` as C++ code, but `.cpp` should be used as a standard. When code should only be compiled under a specific OS, compiler, architecture or build type (such as `debug` vs. `release`), it should be organized in a folder such as `src/<projectname>/only_<something>/`, for example `src/myproj/only_os_windows/mycode.cpp` will only be compiled when the operating system for which it is built is windows. That way, portable code can be organized. The `only_` approach will work for architectures as well, so code in `src/myproj/only_arch_x86/` will only be built when the architecture for what is built is `x86`. Same for `src/myproj/only_build_debug` which has code for debug builds.

# How Bau'ma itself is built and organized

The idea is to have a simple build system written in the common sub-set of both C++98 and C89, which I call "Eternal C" because it's basically a subset which will compile now, 20 years in the past and in the future as well. C as language isn't really going anywhere but is available everywhere, which is a very good thing. Yes, it is an old and unsafe language, but we are experts and know how to deal with that *smile*. Common sub-set means that the incompatible regions between C and C++ are avoided or abstracted away.

On Linux, build checks cover GNU C89, C++98, and C++17. Strict ISO C89
conformance is not complete yet; some code uses mixed declarations and
statements or `long long`.

For what is incompatible, read https://en.wikipedia.org/wiki/Compatibility_of_C_and_C%2B%2B.

Bau 'ma only consists of a bunch of general purpose header-only libraries in form of some `.h` files and one `.c` file as entry point.
To build the executable for use as a build system, a single compiler call from
the repository root is sufficient:

```sh
gcc src/bma/main.c -o bauma
```

On Windows, run this in a Visual Studio Developer Command Prompt:

```bat
cl src\bma\main.c /Fe:bauma.exe
```

The build scripts are for Bau'ma maintainers: they also build the unit tests.
On Linux, `./build.sh` builds Bau'ma and its unit tests using GCC;
`./build.sh --test` also runs the tests. On Windows, use `build.bat` or
`build.bat --test` in a Visual Studio Developer Command Prompt. Integration
tests use isolated profiles and leave their working directories under `build/`.

## Coding conventions

The library parts are built in form of STB-style header only libraries. If you don't know what that is, google it. Basically, each
library is build by putting declarations first in the heade file, followed by implementation under a "#define" (preprocessor switch).
That way, when consuming the library, the compiler only reads out the declarations. When defining the switch, which here is called
BMA_<LIBRARY_NAME>_IMPL or BMA_IMPL, the definitions are also passed to the compiler. Thus, only one single .c/.cpp file should include
a library with the switch set to not have linker errors

Decorate public function declarations and their definitions with `BMA_DEF`.
It is empty by default and can later be customized when experimenting with
linkage and inlining. Functions already generated as `BMA_INLINE` remain so.

For the build and profile headers, the individual switches are
`BMA_BUILD_IMPL` and `BMA_PROFILE_IMPL`. The profile implementation also
requires the build implementation and the dependencies declared by those
headers to be linked.

We prefer tabs for indentation. This way, the developer can choose the displayed tab width like he/she wants to. Tabs are only used
as indenter and shouldn't appear anywhere else. The original maintainer uses 8 space-wide tabs, like Linus Torvald prefers it.

The brace style is basically K&R style, but for functions, we also put the opening curly brace in the same line as the declarations,

like

```
int func() {
	return 0;
}
```

## Error handling and resource allocation

A function should be organized by first declaring all variables (C89 dictates that partially), then resource allocation, then the logic, then the cleanup. Clean-up is usually done by code that appears after the "out" label. When anything happens in a function, it is easy to jump out of the function and doing the clean-up by using the "out" label. This way, the clean-ip is coded only once. Abstract example:

```
int func(int arg) {
	int result = 0;
	resource_type_a resource_a;
	resource_type_b resource_b;

	resource_type_a_ctor(&resource_a);
	resource_type_b_ctor(&resource_b);

	/* some code that does something */
	if (error_occured) goto out;

	/* some code that does something */
	if (error_occured) goto out;

	/* success result immediately before the "out" label */
	result = 1;
out:
	/* clean-up code goes after the "out" label */
	resource_type_b_ctor(&resource_b, NULL);
	resource_type_a_ctor(&resource_b, NULL);
	return result;
}
```

That particular style has been proven to be very robust and it also avoids to much code nesting.

## Code nesting

Code nesting should be avoided. Best stick to max. 2-3 levels of nesting/indentation. The "goto out" approach
helps with avoiding to much nesting in error handling

## Containers, Algorithms and Type Erasure

bau'mas container and algorith library is called "ccal" (C container and algorithms) and contained in ccal.h.
Various containers perform what is commonly called "type erasure": They don't store type information but only
data in form of void pointers and size_t length. This has several advantages and disadvantages:

Advantages:
- One compiled-out implementation for one container type -> less code
- Type agnostic containers can be used for a big variety of types and can also be nested, like vector of vector of int

Disadvantages:
- API is type unsafe and contains much void pointer stuff -> but see below how this can be fixed
- Data type size and pointers to destructors need to be stored inside the container, making it slightly bigger than needed

To avoid the bigges disadvantage of type-unsafety, the generic containers offer some wrapper macro like BMA_DEF_VEC that
spits out a set of inline functions and a struct that wraps a container and provides a type safe API on top of the generic one.
The user is free to use the generic, type-unsafe API or the type safe one. The inline functions are one-liners and should inline
with every compiler when optimizations are turned on, giving zero overhead over that abstraction. Only for old compilers that don't
know the inline keyword or when optimization is turned off or debug information generation is turned on, the inlining won't happen.

If you are an experienced programmer, you will grasp very quickly how the container and algorithms work.

Containers can either be "owning" the data or just "storing" data in a referencing way. When storing complex data that needs destruction,
a destructor function pointer can be passed to the container. Then, in the "owning" case, the container will call that destructor
on every living element in the container. Destructors usually have an allocator argument; this can mostly be ignored. It can be
used for container elements that need dynamic memory allocation. Since a container passes its allocator to the destuctor, the same allocator
can be used for the container and for the contained elements. The default memory allocator should be appropriate for most cases, but
for special cases, custom allocators, like pools or linear/thread-local allocators can be passed to the containers.

## Brief description of the libraries

- ccal.h:   Containers and algorithms. The foundation of bauma
- cmdln.h:  A versatile command line argument parser that supports a declarative style
- cmdsl.h:  A command-line generating DSL implementation (string template generator, domain specific language)
- fs.h:     Functionalty around files, using C's FILE type as basic
- log.h:    Minimalistic versatile logging framework
- nj.h:     A parser for a variety of JSON called "Nice JSON or NJ"
- proc.h:   Functions for easy launching of sub-processes, like compiler invocation
- scninc.h: For scanning .c and .cpp (and .h) files for "#include" statements to detect header dependencies
- thrd.h:   Multithreading abstractions (mutexes, threads) based on C89 and OS-specific APIs
- win.h:    Windows.h wrapper that contains switches to speed-up compilation and to avoid macro clashes
- main.c:   Entry point (main function) of bau'ma

## bauma.nj file format

TODO

## Profiles

Bau 'ma somehow needs to know how to invoke compiler, assembler linker and maybe other tools. This is defined in a 
profile file.

The default profile is chosen when no profile is passed via command line. It is stored in the user's folder under the hidden path
`<user home folder>/.bauma/dflt_dbg_prfl.nj` and is used for debug builds (without optimizations and using debug C/C++ runtime).

That file and its release counterpart
`<user home folder>/.bauma/dflt_rlse_prfl.nj` can be generated by Bau'ma.
On Linux, detection uses `gcc` and `g++` from `PATH` and queries their
individual system include paths. On Windows, it uses `vswhere.exe` to locate
the latest Visual Studio or Build Tools installation with x64 C++ tools,
then captures the x64 `VsDevCmd.bat` environment.

The command for that is:

```
bauma profile detect
```

Detection refuses to overwrite either existing profile unless `--force` or
`-f` is supplied. Both profiles are staged before publication; if publishing
the second file fails, an error identifies the already-written first file.
On Windows, the captured environment contains machine-specific paths, including
the current `PATH`. Run detection again after a Visual Studio or SDK update.
Windows detection currently targets x64; Linux detection requires a GNU/Linux
GCC target. The build command currently selects only the debug profile; a
command-line release-profile selector is not implemented yet.

## Profile file format

# License

Bau' ma is licensed under the MIT License.
