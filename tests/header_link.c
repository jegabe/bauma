#if defined(BMA_TEST_DEPENDENCIES)
#define BMA_IMPL
#include "bma/ccal.h"
#include "bma/cmdsl.h"
#include "bma/fs.h"
#include "bma/nj.h"
#include "bma/proc.h"
#include "bma/scninc.h"
#elif defined(BMA_TEST_BUILD_IMPL)
#define BMA_BUILD_IMPL
#include "bma/bld.h"
#include "bma/prfl.h"
#elif defined(BMA_TEST_PROFILE_IMPL)
#define BMA_PROFILE_IMPL
#include "bma/prfl.h"
#include "bma/bld.h"
#else
#include "bma/bld.h"
#include "bma/prfl.h"
#include "bma/bld.h"
#include "bma/prfl.h"

int main(int argc, char **argv) {
	if (argc > 2) return bma_bldBuild(argv[1]) ? 0 : 1;
	if (argc > 1) return bma_profileDetect(BMA_FALSE) ? 0 : 1;
	return 0;
}
#endif
