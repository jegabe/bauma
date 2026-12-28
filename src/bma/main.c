#include <stdio.h>
#include <string.h>
#define BMA_IMPL
#define BMA_CMDSL_IMPL
#include "ccal.h"
#include "cmdln.h"
#include "cmdsl.h"
#include "fs.h"
#include "nj.h"
#include "proc.h"
#include "scninc.h"
#include "log.h"
#include "build.h"

#define BMA_CMD_TYPE_BAUMA   1
#define BMA_CMD_TYPE_GET_INC 2

typedef struct BmaCmdLnArgs {
	unsigned int cmd;
	const char *pFilePath;
	const char *pBldFldr;
} BmaCmdLnArgs;

bma_NjNode* bma_rdNjFile(const char *pPath) {
	bma_NjNode* pRet = NULL;
	bma_StrBldr cntnt;
	bma_StrBldr errFmt;
	bma_NjParseSrc parseSrc;
	bma_StrBldr_ctor(&cntnt);
	bma_StrBldr_ctor(&errFmt);
	if (!bma_isFile(pPath)) {
		fprintf(stderr, "File '%s' not found.\n", pPath);
		fflush(stderr);
		goto out;
	}
	if (!bma_rdFile(pPath, &cntnt)) {
		fprintf(stderr, "Could not read file '%s'.\n", pPath);
		fflush(stderr);
		goto out;
	}
	parseSrc.pStr = bma_StrBldr_getStr(&cntnt);
	parseSrc.pBegin = parseSrc.pStr;
	parseSrc.len = bma_StrBldr_getSz(&cntnt);
	pRet = bma_njParseRoot(&parseSrc, &errFmt, bma_getDfltMemAlloc());
	if (pRet == NULL) {
		fprintf(stderr, "Error parsing file '%s': %s\n",
		        pPath, bma_StrBldr_getStr(&errFmt));
		fflush(stderr);
		goto out;
	}
out:
	bma_StrBldr_dtor(&errFmt, NULL);
	bma_StrBldr_dtor(&cntnt, NULL);
	return pRet;
}

static const bma_CmdLnArgDef kGetIncArgs[] = {
	{
		 /* type    */ BMA_CMDLN_ARG_TYPE_STR
		,/* pShort  */ "f"
		,/* pLong   */ "file"
		,/* pDesc   */ "What file to check for include statements"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(BmaCmdLnArgs, pFilePath)
	}
};

static const bma_CmdLnCmdDef kMainSubCmds[] = {
	{
		 /* pName      */ "getinc"
		,/* pDesc      */ "Scan a C or C++ source/include file and print the file names contained in the #include statements"
		,/* enumOffs   */ offsetof(BmaCmdLnArgs, cmd)
		,/* enumVal    */ BMA_CMD_TYPE_GET_INC
		,/* pSubCmds   */ NULL
		,/* numSubCmds */ 0
		,/* pArgs      */ kGetIncArgs
		,/* numArgs    */ bma_ary_sz(kGetIncArgs)
	}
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

void BmaCmdLnArgs_dtor(BmaCmdLnArgs *pSelf, bma_IMemAlloc *pAlloc) {
	if (pSelf->pFilePath != NULL) {
		bma_free_ext(pAlloc, (void*)pSelf->pFilePath);
		pSelf->pFilePath = NULL;
	}
}

typedef struct MainClnUpUsrData {
	bma_bool_t dummy;
} MainClnUpUsrData;

void mainClnUp(void *pClnUpUsrData) {
	MainClnUpUsrData* pMainClnUpUsrData = (MainClnUpUsrData*)pClnUpUsrData;
	(void)pMainClnUpUsrData;
	bma_Log_clnup();
}

bma_bool_t getinc(const char *pSourceFile) {
	bma_ScnndIncldStmtVec scnndIncldStmnts;
	bma_StrBldr fileContent;
	bma_StrBldr errFmt;
	bma_bool_t result = BMA_FALSE;
	size_t i;
	bma_assert(pSourceFile != NULL);
	bma_StrBldr_ctor(&fileContent);
	bma_StrBldr_ctor(&errFmt);
	bma_ScnndIncldStmtVec_ctor(&scnndIncldStmnts);
	if (!bma_rdFile(pSourceFile, &fileContent)) {
		fprintf(stderr, "File '%s' not found or can't be opened.", pSourceFile);
		fflush(stderr);
		goto out;
	}
	result = bma_scnFrInclds_ext(bma_StrBldr_getStr(&fileContent),
	                             bma_StrBldr_getSz(&fileContent),
	                             &scnndIncldStmnts, &errFmt);
	if (result) {
		if (bma_StrBldr_getSz(&errFmt) > 0U) {
			fprintf(stderr, "WARNING: %s\n", bma_StrBldr_getStr(&errFmt));
			fflush(stderr);
		}
		printf("Include statements of file '%s':\n", pSourceFile);
		if (bma_ScnndIncldStmtVec_getSz(&scnndIncldStmnts) == 0U)
			printf("  None.\n");
		for (i = 0; i < bma_ScnndIncldStmtVec_getSz(&scnndIncldStmnts); ++i) {
			const bma_ScnndIncldStmt *pInclude =
				bma_ScnndIncldStmtVec_at(&scnndIncldStmnts, i);
			bma_assert(pInclude != NULL);
			printf("  Type: '%s', path: '%s', conditional: '%s'\n",
			       pInclude->type == BMA_SCNND_INCLD_STMT_TYPE_SYS_FIRST
			           ? "system" : "local",
			       pInclude->pPath, bma_bool2str(pInclude->isCndtnl));
		}
	}
	else if (bma_StrBldr_getSz(&errFmt) > 0U) {
		fprintf(stderr, "ERROR: %s\n", bma_StrBldr_getStr(&errFmt));
		fflush(stderr);
	}
out:
	bma_ScnndIncldStmtVec_dtor(&scnndIncldStmnts, NULL);
	bma_StrBldr_dtor(&errFmt, NULL);
	bma_StrBldr_dtor(&fileContent, NULL);
	return result;
}

BMA_MAIN(argc, argv) {
	BmaCmdLnArgs cmdLnArgs;
	int resultCode = 0; /* NOLINT */
	MainClnUpUsrData mainClnUpUsrData;
	memset(&cmdLnArgs, 0, sizeof(cmdLnArgs));
	memset(&mainClnUpUsrData, 0, sizeof(mainClnUpUsrData));
	bma_Log_init();
	bma_CmdLn_prseOrExit(argc, argv, &kMainCmd, &cmdLnArgs,
	                     (bma_dtor_t)&BmaCmdLnArgs_dtor,
	                     &mainClnUp, &mainClnUpUsrData);
	switch (cmdLnArgs.cmd) {
	case BMA_CMD_TYPE_BAUMA:
		resultCode = bma_bldBuild(bma_getStr(cmdLnArgs.pBldFldr)) ? 0 : 1;
		break;
	case BMA_CMD_TYPE_GET_INC:
		bma_assert(cmdLnArgs.pFilePath != NULL);
		resultCode = getinc(cmdLnArgs.pFilePath) ? 0 : 1;
		break;
	default:
		fprintf(stderr, "Something very unpredictable happened... Please investigate!\n");
		fflush(stderr);
		resultCode = 1;
		break;
	}
	mainClnUp(&mainClnUpUsrData);
	return resultCode;
}
