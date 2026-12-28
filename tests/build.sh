#!/bin/sh
set -eu

bauma=$1
root=$2
home="$root/home"
project="$root/project \"quoted\""
profile="$home/.bauma/dflt_dbg_prfl.nj"
target="$project/build/test-pc-linux-gnu-debug"
mkdir -p "$home/.bauma" "$project/src/hello" "$project/include"

write_profile() {
	c=${1:-'gcc -c -o %obj() -Wall -Wextra %incs() %src()'}
	link=${2:-'gcc -o %exe() %rsp()'}
	cat >"$profile" <<EOF
{
target: { cpu: test vendor: pc os: linux abi: gnu build: debug }
incflag: "-I"
incstyle: gcc
exeext: ""
objext: ".o"
csysinc: []
cxxsysinc: []
c: "$c"
cxx: "g++ -c -o %obj() -Wall -Wextra %incs() %src()"
lnk: "$link"
lnkxx: "g++ -o %exe() %rsp()"
rspfl: "objects.rsp"
rspargtmplt: "@%get(RSP_FILE)"
rspobjtmplt: "%rspquote_gnu(%get(OBJ))"
}
EOF
}

run_bauma() {
	(cd "$project" && HOME="$home" "$bauma" "$@") >"$root/out" 2>"$root/err"
}

fail() {
	echo "$1" >&2
	cat "$root/out" "$root/err" >&2
	exit 1
}

printf '%s\n' '#ifndef F_H' '#define F_H' '#include "value.h"' '#endif' >"$project/include/f.h"
printf '%s\n' '#define VALUE 42' >"$project/include/value.h"
printf '%s\n' '#include <f.h>' 'int f(void);' '#if 0' '#include "later.h"' '#endif' \
	'int main(void) { return f() != 42; }' >"$project/src/hello/main.c"
printf '%s\n' '#include <f.h>' 'int f(void) { return VALUE; }' >"$project/src/hello/f.c"
printf '%s\n' 'int independent(void) { return 7; }' >"$project/src/hello/independent.c"
write_profile
if run_bauma getinc -f "$project/src/hello/main.c"; then fail "Removed command was accepted"; fi
run_bauma || fail "Initial build failed"
for file in main.o f.o hello bld_info.nj objects.rsp; do
	test -f "$target/$file" || fail "Missing $file"
done
"$target/hello"
grep -q 'hello/main.c' "$target/bld_info.nj"
grep -q 'hello/f.c' "$target/bld_info.nj"
grep -q 'value.h' "$target/bld_info.nj"
grep -q 'later.h' "$target/bld_info.nj"
run_bauma || fail "Incremental build failed"
test ! -s "$root/out" || fail "Incremental build ran commands"

sed -e 's/version: 2/version: 1/' -e '/objext: ".o"/d' "$target/bld_info.nj" >"$root/state-v1"
cp "$root/state-v1" "$target/bld_info.nj"
run_bauma || fail "Version 1 state migration failed"
test ! -s "$root/out" || fail "Version 1 state caused a rebuild"
grep -q 'version: 2' "$target/bld_info.nj"
grep -q 'objext: ".o"' "$target/bld_info.nj"

sleep 1
printf '%s\n' '#define VALUE 41' >"$project/include/value.h"
run_bauma || fail "Header rebuild failed"
grep -q 'main.c' "$root/out" || fail "main.c was not rebuilt"
grep -q 'f.c' "$root/out" || fail "f.c was not rebuilt"
if grep -q 'independent.c' "$root/out"; then fail "Unrelated source rebuilt"; fi
if "$target/hello"; then fail "Header change did not affect executable"; fi

sleep 1
printf '%s\n' '#include "unavailable.h"' '#define LATER_VALUE 1' >"$project/src/hello/later.h"
run_bauma || fail "Conditional include rebuild failed"
grep -q 'main.c' "$root/out" || fail "Conditional include did not rebuild main.c"
grep -q 'unavailable.h' "$target/bld_info.nj"
printf '%s\n' 'int extra(void) { return 0; }' >"$project/src/hello/extra.c"
run_bauma || fail "Adding source failed"
test -f "$target/extra.o" || fail "Added object missing"
rm "$project/src/hello/extra.c"
run_bauma || fail "Removing source failed"
test ! -e "$target/extra.o" || fail "Removed object remains"
if grep -q extra.o "$target/objects.rsp"; then fail "Removed object remains in response file"; fi

printf '%s\n' trailing >>"$target/bld_info.nj"
run_bauma || fail "Invalid state recovery failed"
grep -q 'main.c' "$root/out" || fail "Invalid state did not rebuild main.c"
grep -q 'f.c' "$root/out" || fail "Invalid state did not rebuild f.c"
sleep 1
printf '\n' >>"$profile"
run_bauma || fail "Profile change rebuild failed"
grep -q 'independent.c' "$root/out" || fail "Profile change did not rebuild all sources"
sleep 1
touch "$target/f.o"
run_bauma || fail "Link-only build failed"
if grep -q -- '-c -o' "$root/out"; then fail "Link-only build compiled sources"; fi
grep -q 'objects.rsp' "$root/out" || fail "Link-only build did not link"

printf '%s\n' '#define CHOSEN_HEADER "value.h"' '#include CHOSEN_HEADER' >"$project/include/macro.h"
printf '%s\n' '#include <macro.h>' 'int f(void) { return VALUE; }' >"$project/src/hello/f.c"
run_bauma || fail "Macro include build failed"
run_bauma || fail "Macro include rebuild failed"
grep -q 'f.c' "$root/out" || fail "Macro include did not rebuild"
if grep -q 'independent.c' "$root/out"; then fail "Macro include rebuilt unrelated source"; fi
printf '%s\n' '#include <f.h>' 'int f(void) { return VALUE; }' >"$project/src/hello/f.c"

printf '%s\n' 'this is not valid C' >"$project/src/hello/main.c"
if run_bauma; then fail "Invalid source succeeded"; fi
grep -q 'Command exited' "$root/err"
test ! -e "$target/bld_info.nj" || fail "Failed compilation retained build state"
printf '%s\n' '#include <f.h>' 'int f(void); int main(void) { return f() != 41; }' >"$project/src/hello/main.c"
write_profile '' 'gcc -o %exe() %rsp() -lbauma_missing_test_library'
if run_bauma; then fail "Invalid linker command succeeded"; fi
grep -q 'Command exited' "$root/err"
test ! -e "$target/bld_info.nj" || fail "Failed link retained build state"
write_profile 'gcc -c -o %obj() %incs() %src() %missing()'
if run_bauma; then fail "Unknown template function was accepted"; fi
grep -q missing "$root/err"
write_profile '' 'gcc -o %exe()'
if run_bauma; then fail "Missing response function was accepted"; fi
grep -q 'missing a required path function' "$root/err"

write_profile
cp "$profile" "$root/valid-profile"
for field in incstyle exeext objext; do
	sed "/^$field:/d" "$root/valid-profile" >"$profile"
	if run_bauma; then fail "Missing $field was accepted"; fi
	grep -q "$field" "$root/err"
done
for field in exeext objext; do
	sed "s|^$field:.*|$field: \"../bad\"|" "$root/valid-profile" >"$profile"
	if run_bauma; then fail "Invalid $field was accepted"; fi
	grep -q "$field" "$root/err"
done
sed 's/incstyle: gcc/incstyle: invalid/' "$root/valid-profile" >"$profile"
if run_bauma; then fail "Invalid include style was accepted"; fi
grep -q incstyle "$root/err"
for pair in incstyle:include_style rspargtmplt:rsp_arg_template rspfl:rsp_file rspobjtmplt:rsp_obj_template; do
	new=${pair%%:*}
	old=${pair#*:}
	sed "s/^$new:/$old:/" "$root/valid-profile" >"$profile"
	if run_bauma; then fail "Legacy field $old was accepted"; fi
	grep -q "$old to $new" "$root/err"
done
sed 's|rspfl: "objects.rsp"|rspfl: "dir/objects.rsp"|' "$root/valid-profile" >"$profile"
if run_bauma; then fail "Invalid response path was accepted"; fi
grep -q 'rspfl must be a file name' "$root/err"
printf '%s\n' '{ invalid' >"$profile"
if run_bauma; then fail "Malformed profile was accepted"; fi
grep -q 'Error parsing' "$root/err"
rm "$profile"
if run_bauma; then fail "Missing profile was accepted"; fi
grep -q 'not found' "$root/err"

project="$root/mixed cxx"
target="$project/build/test-pc-linux-gnu-debug"
mkdir -p "$project/src/mixed"
printf '%s\n' 'extern "C" int cpart(void); int main() { int *p = new int(cpart()); int r = *p != 42; delete p; return r; }' >"$project/src/mixed/main.cpp"
printf '%s\n' 'int cpart(void) { return 42; }' >"$project/src/mixed/cpart.c"
write_profile
run_bauma || fail "Mixed C/C++ build failed"
test -f "$target/cpart.o" && test -f "$target/main.o" || fail "Mixed objects missing"
"$target/mixed"
printf '%s\n' 'int other() { return 1; }' >"$project/src/mixed/cpart.cpp"
if run_bauma; then fail "Object collision was accepted"; fi
grep -q 'Multiple sources map to object' "$root/err"
rm "$project/src/mixed/cpart.cpp"

project="$root/include-order"
target="$project/build/test-pc-linux-gnu-debug"
normal="$root/normal-includes"
system="$root/system-includes"
mkdir -p "$project/src/order" "$normal" "$system"
printf '%s\n' '#include "local.h"' >"$normal/choose.h"
printf '%s\n' '#define CHOICE 42' >"$normal/local.h"
printf '%s\n' '#error Incorrect include search order' >"$system/choose.h"
printf '%s\n' '#if 0' '#include "not-present.h"' '#endif' >"$system/system.h"
printf '%s\n' '#include <choose.h>' '#include <system.h>' 'int main(void) { return CHOICE != 42; }' >"$project/src/order/main.c"
write_profile "gcc -c -o %obj() -isystem \\\"$system\\\" %incs() %src()"
sed "s|csysinc: \\[\\]|cinc: [\"$normal\"]\ncsysinc: [\"$system\"]|" "$profile" >"$root/modified-profile"
cp "$root/modified-profile" "$profile"
run_bauma || fail "Include precedence build failed"
grep -q choose.h "$target/bld_info.nj"
grep -q local.h "$target/bld_info.nj"
if grep -q 'system.h\|not-present.h' "$target/bld_info.nj"; then fail "System headers recorded"; fi

project="$root/configured-suffixes"
target="$project/build/test-pc-linux-gnu-debug"
mkdir -p "$project/src/custom/sub"
printf '%s\n' '#include "sub/nested.h"' 'int main(void) { return 0; }' >"$project/src/custom/main.c"
printf '%s\n' '#if 0' '#include "ancestor.h"' '#endif' >"$project/src/custom/sub/nested.h"
printf '%s\n' '/* ancestor */' >"$project/src/custom/ancestor.h"
write_profile
sed -e 's/incstyle: gcc/incstyle: msvc/' -e 's/exeext: ""/exeext: ".exe"/' \
	-e 's/objext: ".o"/objext: ".obj"/' "$profile" >"$root/modified-profile"
cp "$root/modified-profile" "$profile"
run_bauma || fail "Configured suffix build failed"
test -f "$target/main.obj" && test -f "$target/custom.exe" || fail "Configured outputs missing"
grep -q main.obj "$target/objects.rsp"
grep -q ancestor.h "$target/bld_info.nj"
if grep -q 'including_file.*ancestor.h' "$target/bld_info.nj"; then fail "Ancestor include unresolved"; fi
"$target/custom.exe"
run_bauma || fail "Configured incremental build failed"
test ! -s "$root/out" || fail "Configured incremental build ran commands"
printf '%s\n' 'int extra(void) { return 0; }' >"$project/src/custom/extra.c"
run_bauma || fail "Configured source addition failed"
test -f "$target/extra.obj" || fail "Configured added object missing"
rm "$project/src/custom/extra.c"
run_bauma || fail "Configured source removal failed"
test ! -e "$target/extra.obj" || fail "Configured removed object remains"
printf '%s\n' 'int extra(void) { return 0; }' >"$project/src/custom/extra.c"
run_bauma || fail "Preparing suffix migration failed"
rm "$project/src/custom/extra.c"
sed 's/objext: ".obj"/objext: ".o"/' "$profile" >"$root/modified-profile"
cp "$root/modified-profile" "$profile"
run_bauma || fail "Object suffix migration failed"
test -f "$target/main.o" && test ! -e "$target/main.obj" && test ! -e "$target/extra.obj" || fail "Obsolete objects remain"

project="$root/output-collision"
target="$project/build/test-pc-linux-gnu-debug"
mkdir -p "$project/src/main" "$target"
printf '%s\n' 'int main(void) { return 0; }' >"$project/src/main/main.c"
printf '%s\n' 'existing executable' >"$target/main.exe"
printf '%s\n' 'existing state' >"$target/bld_info.nj"
write_profile
sed -e 's/exeext: ""/exeext: ".exe"/' -e 's/objext: ".o"/objext: ".exe"/' \
	"$profile" >"$root/modified-profile"
cp "$root/modified-profile" "$profile"
if run_bauma; then fail "Output collision was accepted"; fi
grep -q 'conflicts with another build output' "$root/err"
test "$(cat "$target/main.exe")" = 'existing executable' || fail "Collision modified executable"
test "$(cat "$target/bld_info.nj")" = 'existing state' || fail "Collision modified state"
echo "Incremental build tests passed."
