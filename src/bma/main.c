#include <string.h>
#define BMA_IMPL
#include "ccal.h"
#include "cmdln.h"
#include "log.h"
#include "bld.h"
#include "prfl.h"

#define BMA_CMD_TYPE_BAUMA   1
#define BMA_CMD_TYPE_DETECT  2

typedef struct BmaCmdLnArgs {
	unsigned int cmd;
	const char *pBldFldr;
	bma_bool_t force;
} BmaCmdLnArgs;

static const bma_CmdLnArgDef kDetectArgs[] = {
	{ BMA_CMDLN_ARG_TYPE_FLAG, "f", "force", "Replace existing profiles", BMA_FALSE,
	  offsetof(BmaCmdLnArgs, force) }
};

static const bma_CmdLnCmdDef kProfileCmds[] = {
	{ "detect", "Detect the default compiler and generate profiles",
	  offsetof(BmaCmdLnArgs, cmd), BMA_CMD_TYPE_DETECT, NULL, 0,
	  kDetectArgs, bma_ary_sz(kDetectArgs) }
};

static const bma_CmdLnCmdDef kMainSubCmds[] = {
	{ "profile", "Manage profiles", BMA_SIZE_MAX, 0,
	  kProfileCmds, bma_ary_sz(kProfileCmds), NULL, 0 }
};

static const bma_CmdLnCmdDef kMainCmd = {
		 /* pName      */ ""
		,/* pDesc      */ "Builds the current project"
		,/* enumOffs   */ offsetof(BmaCmdLnArgs, cmd)
		,/* enumVal    */ BMA_CMD_TYPE_BAUMA
		,/* pSubCmds   */ kMainSubCmds
		,/* numSubCmds */ bma_ary_sz(kMainSubCmds)
		,/* pArgs      */ NULL
		,/* numArgs    */ 0
};

typedef struct MainClnUpUsrData {
	bma_bool_t dummy;
} MainClnUpUsrData;

void mainClnUp(void *pClnUpUsrData) {
	MainClnUpUsrData* pMainClnUpUsrData = (MainClnUpUsrData*)pClnUpUsrData;
	(void)pMainClnUpUsrData;
	bma_Log_clnup();
}

BMA_MAIN(argc, argv) {
	BmaCmdLnArgs cmdLnArgs;
	int resultCode = 0; /* NOLINT */
	MainClnUpUsrData mainClnUpUsrData;
	memset(&cmdLnArgs, 0, sizeof(cmdLnArgs));
	memset(&mainClnUpUsrData, 0, sizeof(mainClnUpUsrData));
	bma_Log_init();
	bma_CmdLn_prseOrExit(argc, argv, &kMainCmd, &cmdLnArgs, NULL,
	                     &mainClnUp, &mainClnUpUsrData);
	if (cmdLnArgs.cmd == BMA_CMD_TYPE_DETECT)
		resultCode = bma_profileDetect(cmdLnArgs.force) ? 0 : 1;
	else
		resultCode = bma_bldBuild(bma_getStr(cmdLnArgs.pBldFldr)) ? 0 : 1;
	mainClnUp(&mainClnUpUsrData);
	return resultCode;
}
