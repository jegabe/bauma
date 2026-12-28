#!/bin/sh
set -eu

bauma=$1
root=$2
home="$root/home"
project="$root/project with spaces"
profile="$home/.bauma/dflt_dbg_prfl.nj"
release="$home/.bauma/dflt_rlse_prfl.nj"
mkdir -p "$home" "$project/src/sample"

build_project() {
	if ! (cd "$project" && HOME="$home" "$bauma") >"$root/build.out" 2>"$root/build.err"; then
		cat "$root/build.out" "$root/build.err" >&2
		exit 1
	fi
}

HOME="$home" "$bauma" profile --help | grep -q detect
HOME="$home" "$bauma" profile detect
test -s "$profile"
test -s "$release"
cp "$profile" "$root/debug.original"
cp "$release" "$root/release.original"
if HOME="$home" "$bauma" profile detect >"$root/detect.out" 2>&1; then
	echo "Detection overwrote existing profiles" >&2
	exit 1
fi
cmp "$profile" "$root/debug.original"
cmp "$release" "$root/release.original"
rm "$release"
if HOME="$home" "$bauma" profile detect >"$root/detect.out" 2>&1; then
	echo "Detection accepted an existing debug profile" >&2
	exit 1
fi
cmp "$profile" "$root/debug.original"
test ! -e "$release"
HOME="$home" "$bauma" profile detect --force

printf '%s\n' 'int f(void) { return 42; }' >"$project/src/sample/f.c"
printf '%s\n' 'extern "C" int f(void); int main() { return f() != 42; }' >"$project/src/sample/main.cpp"
for mode in debug release; do
	if [ "$mode" = release ]; then cp "$release" "$profile"; fi
	build_project
	set -- "$project"/build/*-"$mode"/sample
	if [ "$#" -ne 1 ] || [ ! -x "$1" ]; then
		echo "Expected one $mode executable" >&2
		exit 1
	fi
	"$1"
	build_project
	if [ -s "$root/build.out" ]; then
		echo "$mode incremental build ran commands" >&2
		exit 1
	fi
	if ! (cd "$project" && HOME="$home" BMA_PROFILE_TEST_ENV_CHANGE=1 "$bauma") >"$root/build.out" 2>"$root/build.err"; then
		cat "$root/build.out" "$root/build.err" >&2
		exit 1
	fi
	if [ -s "$root/build.out" ]; then
		echo "$mode environment change caused a rebuild" >&2
		exit 1
	fi
done
{
	printf '%s\n' '{' 'env: { invalid: 42 },'
	sed '1d' "$profile"
} >"$root/invalid-profile"
cp "$root/invalid-profile" "$profile"
if (cd "$project" && HOME="$home" "$bauma") >"$root/build.out" 2>"$root/build.err"; then
	echo "Invalid environment value was accepted" >&2
	exit 1
fi
grep -q 'Profile env contains an invalid' "$root/build.err"

gcc_path=$(command -v gcc)
gxx_path=$(command -v g++)
for kind in plain special; do
	if [ "$kind" = plain ]; then
		compiler_dir="$root/compiler-bin"
	else
		compiler_dir="$root/compiler % \"with spaces\""
	fi
	test_home="$root/home-$kind"
	test_project="$root/project-$kind"
	mkdir -p "$compiler_dir" "$test_home" "$test_project/src/sample"
	ln -s "$gcc_path" "$compiler_dir/gcc"
	ln -s "$gxx_path" "$compiler_dir/g++"
	HOME="$test_home" PATH="$compiler_dir:$PATH" "$bauma" profile detect
	detected="$test_home/.bauma/dflt_dbg_prfl.nj"
	case "$compiler_dir" in
		*[!a-zA-Z0-9/._+-]*) grep -Fq 'c: "\"' "$detected" ;;
		*) grep -Fq "c: \"$compiler_dir/gcc -c" "$detected" ;;
	esac
	if [ "$kind" = special ]; then grep -Fq '%%' "$detected"; fi
	printf '%s\n' 'int part(void) { return 42; }' >"$test_project/src/sample/part.c"
	printf '%s\n' 'extern "C" int part(void); int main() { return part() != 42; }' >"$test_project/src/sample/main.cpp"
	if ! (cd "$test_project" && HOME="$test_home" PATH="$compiler_dir:$PATH" "$bauma") >"$root/build.out" 2>"$root/build.err"; then
		cat "$root/build.out" "$root/build.err" >&2
		exit 1
	fi
	set -- "$test_project"/build/*-debug/sample
	if [ "$#" -ne 1 ] || [ ! -x "$1" ]; then
		echo "Expected one executable for $kind compiler path" >&2
		exit 1
	fi
	"$1"
done
echo "Profile detection tests passed."
