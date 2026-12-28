#!/bin/sh
set -eu

cd "$(dirname "$0")"

run_tests=false
case "${1-}" in
	"") ;;
	--test) run_tests=true ;;
	*) echo "Usage: $0 [--test]" >&2; exit 1 ;;
esac
if [ "$#" -gt 1 ]; then
	echo "Usage: $0 [--test]" >&2
	exit 1
fi

mkdir -p build
gcc -Wall -Wextra src/bma/main.c -o build/bauma

gcc -Wall -Wextra -x c -DBMA_IMPL -DBMA_CCAL_TEST src/bma/ccal.h -o build/test_ccal
gcc -Wall -Wextra -x c -DBMA_IMPL -DBMA_CMDLN_TEST src/bma/cmdln.h -o build/test_cmdln
gcc -Wall -Wextra -x c -DBMA_IMPL -DBMA_CMDSL_TEST src/bma/cmdsl.h -o build/test_cmdsl
gcc -Wall -Wextra -x c -DBMA_IMPL -DBMA_FS_TEST src/bma/fs.h -o build/test_fs
gcc -Wall -Wextra -x c -DBMA_IMPL -DBMA_LOG_TEST src/bma/log.h -o build/test_log
gcc -Wall -Wextra -x c -DBMA_IMPL -DBMA_NJ_TEST src/bma/nj.h -o build/test_nj
gcc -Wall -Wextra -x c -DBMA_IMPL -DBMA_PROC_TEST src/bma/proc.h -o build/test_proc
gcc -Wall -Wextra -x c -DBMA_IMPL -DBMA_SCNINC_TEST src/bma/scninc.h -o build/test_scninc
gcc -Wall -Wextra -x c -DBMA_IMPL -DBMA_THRD_TEST src/bma/thrd.h -o build/test_thrd

gcc -Wall -Wextra -Isrc -DBMA_DEF=extern -DBMA_TEST_DEPENDENCIES -c tests/header_link.c -o build/header_deps.o
gcc -Wall -Wextra -Isrc -DBMA_DEF=extern -DBMA_TEST_BUILD_IMPL -c tests/header_link.c -o build/header_build.o
gcc -Wall -Wextra -Isrc -DBMA_DEF=extern -DBMA_TEST_PROFILE_IMPL -c tests/header_link.c -o build/header_profile.o
gcc -Wall -Wextra -Isrc -DBMA_DEF=extern tests/header_link.c \
	build/header_deps.o build/header_build.o build/header_profile.o -o build/test_header_link

if "$run_tests"; then
	sh tests/run.sh
fi
