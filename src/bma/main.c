#include <string.h>
#define BMA_IMPL
#include "ccal.h"
#include "cmdln.h"
#include "log.h"
#include "build.h"

#define BMA_CMD_TYPE_BAUMA   1

typedef struct BmaCmdLnArgs {
	unsigned int cmd;
	const char *pBldFldr;
} BmaCmdLnArgs;

static const bma_CmdLnCmdDef kMainCmd = {
		 /* pName      */ ""
		,/* pDesc      */ "Builds the current project"
		,/* enumOffs   */ offsetof(BmaCmdLnArgs, cmd)
		,/* enumVal    */ BMA_CMD_TYPE_BAUMA
		,/* pSubCmds   */ NULL
		,/* numSubCmds */ 0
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
	resultCode = bma_bldBuild(bma_getStr(cmdLnArgs.pBldFldr)) ? 0 : 1;
	mainClnUp(&mainClnUpUsrData);
	return resultCode;
}
