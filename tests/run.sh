#!/bin/sh
set -eu

cd "$(dirname "$0")/.."

for name in header_link ccal cmdln cmdsl fs log nj proc scninc thrd; do
	echo "Running test_$name"
	"build/test_$name"
done
gcc -std=gnu89 -Isrc -fsyntax-only src/bma/main.c
if command -v g++ >/dev/null 2>&1; then
	for standard in c++98 c++17; do
		g++ -std="$standard" -Isrc -x c++ -fsyntax-only src/bma/main.c
		for mode in client build profile; do
			case "$mode" in
				client) g++ -std="$standard" -Isrc -x c++ -fsyntax-only tests/header_link.c ;;
				build) g++ -std="$standard" -Isrc -DBMA_TEST_BUILD_IMPL -x c++ -fsyntax-only tests/header_link.c ;;
				profile) g++ -std="$standard" -Isrc -DBMA_TEST_PROFILE_IMPL -x c++ -fsyntax-only tests/header_link.c ;;
			esac
		done
	done
else
	echo "Skipping C++ syntax checks: g++ not found" >&2
fi
test_root=$(mktemp -d "$(pwd)/build/standalone-tests.XXXXXXXX")
echo "Integration test files: $test_root"
sh tests/profile.sh "$(pwd)/build/bauma" "$test_root/profile"
sh tests/build.sh "$(pwd)/build/bauma" "$test_root/build"
