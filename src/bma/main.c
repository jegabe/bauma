#include <stdio.h>
#include <string.h>
#define BMA_IMPL
#include <bma/ccal.h>
#include <bma/cmdln.h>
#include <bma/fs.h>
#include <bma/nj.h>
#include <bma/scninc.h>
#include <bma/log.h>

#define BMA_CMD_TYPE_BAUMA   1
#define BMA_CMD_TYPE_GET_INC 2

#define BMA_HME_SUB_DIR ".bauma"
#define BMA_DFLT_PRFL_NAME "dflt_dbg_prfl.nj"
#define BMA_BLDFLDR_NAME "build"
#define BMA_BLDINFO_FL_NAME "bld_info.nj"

typedef struct bma_CmdLnArgs {
	unsigned int cmd;
	const char *pFilePath;
	const char *pBldFldr;
} BmaCmdLnArgs;

typedef struct bma_BuildInfo {
	bma_FlNmSet srcFls; /* Sources files relative to <project root>/src */
} bma_BuildInfo;

BMA_DEF void bma_BuildInfo_ctor_ext(bma_BuildInfo *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	bma_assert(pAlloc != NULL);
	bma_FlNmSet_ctor_ext(&pSelf->srcFls, pAlloc);
}

#define bma_BuildInfo_ctor(pSelf) bma_BuildInfo_ctor_ext(pSelf, bma_getDfltMemAlloc())

BMA_DEF void bma_BuildInfo_dtor(bma_BuildInfo *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	bma_assert(pAlloc != NULL);
	bma_FlNmSet_dtor(&pSelf->srcFls, pAlloc);
}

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
	pRet = bma_njParseExt(&parseSrc, &errFmt, bma_getDfltMemAlloc());
	if (pRet == NULL) {
		fprintf(stderr, "Error parsing file '%s': %s\n", pPath, bma_StrBldr_getStr(&errFmt));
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
		,/* pSubCmds   */ NULL /* no sub-commands*/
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

BMA_DEF void BmaCmdLnArgs_dtor(BmaCmdLnArgs *pSelf, bma_IMemAlloc *pAlloc) {
	if (pSelf->pFilePath != NULL) {
		bma_free_ext(pAlloc, (void*)pSelf->pFilePath);
		pSelf->pFilePath = NULL;
	}
}

typedef struct MainClnUpUsrData {
	bma_bool_t dummy; /* no real usr data needed yet */
} MainClnUpUsrData;

void mainClnUp(void *pClnUpUsrData) {
	MainClnUpUsrData* pMainClnUpUsrData = (MainClnUpUsrData*)pClnUpUsrData;
	(void)pMainClnUpUsrData;
	bma_Log_clnup();
}

bma_bool_t bma_fltrDirs(const bma_DirEnt *pEnt, void *pOptUsrDta) {
	(void)pOptUsrDta;
	bma_assert(pEnt != NULL);
	return (pEnt->type == BMA_DIR_ENT_TYPE_DIR);
}

bma_bool_t bma_fltrSrcFls(const bma_DirEnt *pEnt, void *pOptUsrDta) {
	(void)pOptUsrDta;
	bma_assert(pEnt != NULL);
	if (pEnt->type != BMA_DIR_ENT_TYPE_FILE) return BMA_FALSE;
	return (bma_endsWth(pEnt->pName, ".c") ||
	        bma_endsWth(pEnt->pName, ".cpp") ||
	        bma_endsWth(pEnt->pName, ".cxx"));
}

void bma_appndEachFlNmToStrBldr(void *pCurrentElement, void *pOptUsrDta) {
	char** ppFlNm = (char**)pCurrentElement;
	bma_StrBldr *pDst = (bma_StrBldr*)pOptUsrDta;
	bma_assert(ppFlNm != NULL);
	bma_assert(*ppFlNm != NULL);
	bma_assert(pDst != NULL);
	bma_StrBldr_appndStr(pDst, *ppFlNm);
}


void bma_getPrjNmFromSrcSubDir(bma_StrBldr *pOut, const char *pSrcDir) {
	bma_FlNmSet set;
	bma_assert(pOut != NULL);
	bma_assert(pSrcDir != NULL);
	bma_FlNmSet_ctor(&set);
	bma_scnFrFles(pSrcDir, &set, BMA_FALSE, &bma_fltrDirs, NULL);
	if (bma_FlNmSet_getSz(&set) != 1U) {
		bma_StrBldr_clear(pOut);
		goto out;
	}
	bma_FlNmSet_each(&set, &bma_appndEachFlNmToStrBldr, pOut);
out:
	bma_FlNmSet_dtor(&set, NULL);
}

bma_bool_t bma_isVldPrjNm(const char *pPrjNm) {
	bma_assert(pPrjNm != NULL);
	while(*pPrjNm != '\0') {
		char c = *pPrjNm;
		if (!((c >= 'A' && c <= 'Z') ||
		      (c >= 'a' && c <= 'z') ||
		      (c >= '0' && c <= '9') ||
		      (c == '_') ||
		      (c == '-'))) return BMA_FALSE;
		++pPrjNm;
	}
	return BMA_TRUE;
}

typedef unsigned int bma_PrjTp;

#define BMA_PRJ_TP_INVLD        ((bma_PrjTp)0)
#define BMA_PRJ_TP_HDR_ONLY_LIB ((bma_PrjTp)1)
#define BMA_PRJ_TP_STTC_LIB     ((bma_PrjTp)2)
#define BMA_PRJ_TP_DMC_LIB      ((bma_PrjTp)3)
#define BMA_PRJ_TP_APPLCTN      ((bma_PrjTp)4)
#define BMA_PRJ_TP_NUM          ((bma_PrjTp)5)

bma_bool_t bma_hsMainCFl(const char *pSrcFldr, const char *pPrjNm) {
	bma_StrBldr path;
	bma_bool_t rslt;
	bma_assert(pSrcFldr != NULL);
	bma_assert(pPrjNm != NULL);
	bma_StrBldr_ctor(&path);
	bma_StrBldr_appndStr(&path, pSrcFldr);
	bma_entrPth(&path, pPrjNm);
	bma_entrPth(&path, "main.c");
	rslt = bma_isFile(bma_StrBldr_getStr(&path));
	bma_StrBldr_dtor(&path, NULL);
	return rslt;
}

bma_bool_t bma_hsMainCppFl(const char *pSrcFldr, const char *pPrjNm) {
	bma_StrBldr path;
	bma_bool_t rslt = BMA_FALSE;
	bma_assert(pSrcFldr != NULL);
	bma_assert(pPrjNm != NULL);
	bma_StrBldr_ctor(&path);
	bma_StrBldr_appndStr(&path, pSrcFldr);
	bma_entrPth(&path, pPrjNm);
	bma_entrPth(&path, "main.cpp");
	if (bma_isFile(bma_StrBldr_getStr(&path))) {
		rslt = BMA_TRUE;
		goto out;
	}
	bma_leavPth(&path);
	bma_entrPth(&path, "main.cc");
	if (bma_isFile(bma_StrBldr_getStr(&path))) {
		rslt = BMA_TRUE;
		goto out;
	}
	bma_leavPth(&path);
	bma_entrPth(&path, "main.cxx");
	if (bma_isFile(bma_StrBldr_getStr(&path))) {
		rslt = BMA_TRUE;
		goto out;
	}
out:
	bma_StrBldr_dtor(&path, NULL);
	return rslt;
}

bma_bool_t rdTrgetTupleFrmPrfl(bma_NjNode *pRoot, bma_StrBldr *pOut) {
	bma_bool_t rslt = BMA_FALSE;
	bma_NjNode *pTrgtSttngs;
	bma_assert(pRoot != NULL);
	bma_assert(pOut != NULL);
	pTrgtSttngs = bma_njGet(pRoot, "target");
	if (pTrgtSttngs == NULL) goto out;
	if (!bma_njGetString(pOut, pTrgtSttngs, "cpu")) goto out;
	bma_StrBldr_appndChr(pOut, '-', 1U);
	if (!bma_njGetString(pOut, pTrgtSttngs, "vendor")) goto out;
	bma_StrBldr_appndChr(pOut, '-', 1U);
	if (!bma_njGetString(pOut, pTrgtSttngs, "os")) goto out;
	bma_StrBldr_appndChr(pOut, '-', 1U);
	if (!bma_njGetString(pOut, pTrgtSttngs, "abi")) goto out;
	bma_StrBldr_appndChr(pOut, '-', 1U);
	if (!bma_njGetString(pOut, pTrgtSttngs, "build")) goto out;
	rslt = BMA_TRUE;
out:
	return rslt;
}

bma_bool_t bma_strNodeToFlNmSet(bma_NjNode *pArrElem, void *pUserData) {
	bma_StrBldr b;
	bma_bool_t ok;
	bma_FlNmSet *p;
	bma_assert(pArrElem != NULL);
	bma_assert(pUserData != NULL);
	p = (bma_FlNmSet*)pUserData;
	bma_StrBldr_ctor_ext(&b, p->impl.pAlloc); /* TODO getter needed to get alloc */
	ok = bma_njGetString(&b, pArrElem, "") && (bma_StrBldr_getSz(&b) > 0);
	if (ok) {
		char *pFlNm = bma_StrBldr_rlse(&b);
		bma_FlNmSet_put(p, &pFlNm);
	}
	bma_StrBldr_dtor(&b, NULL);
	return BMA_TRUE; /* don't abort for-each */
}

void bma_rdBldInfo(const char *pBldFldr, bma_BuildInfo *pOut) {
	bma_StrBldr path;
	bma_NjNode *pRoot = NULL;
	bma_NjNode *pSrces;
	bma_assert(pBldFldr != NULL);
	bma_assert(pOut != NULL);
	bma_StrBldr_ctor(&path);
	bma_StrBldr_appndStr(&path, pBldFldr);
	bma_entrPth(&path, BMA_BLDINFO_FL_NAME);
	if (!bma_isFile(bma_StrBldr_getStr(&path))) goto out;
	pRoot = bma_rdNjFile(bma_StrBldr_getStr(&path));
	if (pRoot == NULL) goto out;
        pSrces = bma_njGet(pRoot, "srces");
	if (pSrces == NULL) {
		bma_njArrEach(pSrces, &bma_strNodeToFlNmSet, &pOut->srcFls);
	}
out:
	bma_njDelete(pRoot);
	bma_StrBldr_dtor(&path, NULL);
}

void bma_ppStrToFl(void *pCurrentElement, void *pOptUsrDta) {
	char **ppStr = (char**)pCurrentElement;
	FILE *pFl = (FILE*)pOptUsrDta;
	bma_assert(ppStr != NULL);
	bma_assert(*ppStr != NULL);
	bma_assert(pFl != NULL);
	/* TODO escaping of file name */
	fprintf(pFl, "\t\t%s\n", *ppStr);
}

bma_bool_t bma_wrtBldInfo(const char *pBldFldr, bma_BuildInfo *pIn) {
	bma_bool_t rslt = BMA_FALSE;
	bma_StrBldr path;
	FILE *pFl = NULL;
	bma_assert(pBldFldr != NULL);
	bma_assert(pIn != NULL);
	bma_StrBldr_ctor(&path);
	bma_StrBldr_appndStr(&path, pBldFldr);
	bma_entrPth(&path, BMA_BLDINFO_FL_NAME);
	pFl = bma_fopen_wrt(bma_StrBldr_getStr(&path));
	if (pFl == NULL) goto out;
	fputs("{\n", pFl);
	fputs("\tsrces: [\n", pFl);
	bma_FlNmSet_each(&pIn->srcFls, &bma_ppStrToFl, pFl);
	fputs("\t]\n", pFl);
	fputs("}\n", pFl);
	rslt = BMA_TRUE;
out:
	if (pFl) {
		fclose(pFl);
	}
	bma_StrBldr_dtor(&path, NULL);
	return rslt;
}

bma_bool_t build(const char *pBldFldr) {
	bma_bool_t result = BMA_FALSE;
	bma_PrjTp prjTp = BMA_PRJ_TP_INVLD;
	bma_bool_t isCpp = BMA_FALSE;
	bma_StrBldr path;
	bma_StrBldr cwd;
	bma_StrBldr prjNm;
	bma_StrBldr bldFldr;
	bma_StrBldr trgtTpl;
	bma_FlNmSet srcFls;
	bma_NjNode *pRoot = NULL;
	bma_BuildInfo bldInfo; /* read from and written to <build folder>/bld_info.nj */
	bma_StrBldr_ctor(&path);
	bma_StrBldr_ctor(&cwd);
	bma_StrBldr_ctor(&prjNm);
	bma_StrBldr_ctor(&bldFldr);
	bma_StrBldr_ctor(&trgtTpl);
	bma_FlNmSet_ctor(&srcFls);
	bma_BuildInfo_ctor(&bldInfo);
	if (!bma_getHomeDir(&path)) {
		fprintf(stderr, "Could not determine home directory.\n");
		fflush(stderr);
		goto out;	
	}
	bma_entrPth(&path, BMA_HME_SUB_DIR);
	bma_entrPth(&path, BMA_DFLT_PRFL_NAME);
	if (!bma_isFile(bma_StrBldr_getStr(&path))) {
		fprintf(stderr, "Default profile file '%s' not found.\n", bma_StrBldr_getStr(&path));
		fflush(stderr);
		goto out;
	}
	pRoot = bma_rdNjFile(bma_StrBldr_getStr(&path));
	bma_StrBldr_clear(&path);
	if (!rdTrgetTupleFrmPrfl(pRoot, &trgtTpl)) {
		fprintf(stderr, "Couldn't read target tuple (cpu, vendor, os, abi, build) from profile file.");
		goto out;
	}
	if (!bma_getCwd(&cwd)) {
		fprintf(stderr, "Could not determine current working directory.\n");
		fflush(stderr);
		goto out;
	}
	if (pBldFldr[0] != '\0') {
		bma_StrBldr_appndStr(&bldFldr, pBldFldr);
	}
	else {
		/* derive build folder from CWD */
		bma_StrBldr_appndStrN(&bldFldr, bma_StrBldr_getStr(&cwd), bma_StrBldr_getSz(&cwd));
		bma_entrPth(&bldFldr, BMA_BLDFLDR_NAME);
		bma_entrPth(&bldFldr, bma_StrBldr_getStr(&trgtTpl));
	}
	if (!bma_creatDirs(bma_StrBldr_getStr(&bldFldr))) {
		fprintf(stderr, "Couldn't create build directory '%s'.\n", bma_StrBldr_getStr(&bldFldr));
		fflush(stderr);
		goto out;
	}
	bma_rdBldInfo(bma_StrBldr_getStr(&bldFldr), &bldInfo);
	bma_StrBldr_appndStrN(&path, bma_StrBldr_getStr(&cwd), bma_StrBldr_getSz(&cwd));
	bma_entrPth(&path, "src");
	if (!bma_isDir(bma_StrBldr_getStr(&path))) {
		fprintf(stderr, "'src/' subdirectory not found.\n");
		fflush(stderr);
		goto out;
	}
	bma_getPrjNmFromSrcSubDir(&prjNm, bma_StrBldr_getStr(&path));
	if (bma_StrBldr_getSz(&prjNm) == 0) {
		fprintf(stderr, "Can't extract project name from 'src/' sub directory name' .\n");
		fflush(stderr);
		goto out;
	}
	if (!bma_isVldPrjNm(bma_StrBldr_getStr(&prjNm))) {
		fprintf(stderr, "'%s' is not a valid project name. It must consist of [A-Za-z0-9_-] characters'\n", bma_StrBldr_getStr(&prjNm));
		fflush(stderr);
		goto out;
	}
	if (bma_hsMainCFl(bma_StrBldr_getStr(&path), bma_StrBldr_getStr(&prjNm))) {
		prjTp = BMA_PRJ_TP_APPLCTN;
		isCpp = BMA_FALSE;
	}
	else if (bma_hsMainCppFl(bma_StrBldr_getStr(&path), bma_StrBldr_getStr(&prjNm))) {
		prjTp = BMA_PRJ_TP_APPLCTN;
		isCpp = BMA_FALSE;
	}
	else {
		fprintf(stderr, "Can't figure out project type for project '%s'\n", bma_StrBldr_getStr(&prjNm));
		fflush(stderr);
		goto out;
	}

	bma_scnFrFles(bma_StrBldr_getStr(&path), &srcFls, BMA_TRUE, &bma_fltrSrcFls, NULL);
	bma_wrtBldInfo(bma_StrBldr_getStr(&bldFldr), &bldInfo);
	result = BMA_TRUE;
out:
	bma_njDelete(pRoot);
	bma_BuildInfo_dtor(&bldInfo, NULL);
	bma_FlNmSet_dtor(&srcFls, NULL);
	bma_StrBldr_dtor(&trgtTpl, NULL);
	bma_StrBldr_dtor(&bldFldr, NULL);
	bma_StrBldr_dtor(&prjNm, NULL);
	bma_StrBldr_dtor(&cwd, NULL);
	bma_StrBldr_dtor(&path, NULL);
	return result;
}

bma_bool_t getinc(const char *pSourceFile) {
	bma_ScnndIncldStmtVec scnndIncldStmnts;
	bma_StrBldr fileContent;
	bma_StrBldr errFmt;
	bma_bool_t result = BMA_FALSE;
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
	                             &scnndIncldStmnts,
	                             &errFmt);
	if (result) {
		size_t i;
		if (bma_StrBldr_getSz(&errFmt) > 0) {
			fprintf(stderr, "WARNING: %s\n", bma_StrBldr_getStr(&errFmt));
			fflush(stderr);
		}
		printf("Include statements of file '%s':\n", pSourceFile);
		if (bma_ScnndIncldStmtVec_getSz(&scnndIncldStmnts) == 0) {
			printf("  None.\n");
		}
		for (i=0; i<bma_ScnndIncldStmtVec_getSz(&scnndIncldStmnts); ++i) {
			const bma_ScnndIncldStmt* pIncStmnt = bma_ScnndIncldStmtVec_at(&scnndIncldStmnts, i);
			bma_assert(pIncStmnt != NULL);
			printf("  Type: '%s', path: '%s', conditional: '%s'\n",
			       (pIncStmnt->type == BMA_SCNND_INCLD_STMT_TYPE_SYS_FIRST) ? "system" : "local",
			       pIncStmnt->pPath,
			       bma_bool2str(pIncStmnt->isCndtnl));
		}
	}
	else
	{
		if (bma_StrBldr_getSz(&errFmt) > 0) {
			fprintf(stderr, "ERROR: %s\n", bma_StrBldr_getStr(&errFmt));
			fflush(stderr);
		}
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
	bma_CmdLn_prseOrExit(argc, argv,
	                     &kMainCmd,
	                     &cmdLnArgs,
	                     (bma_dtor_t)&BmaCmdLnArgs_dtor,
	                     &mainClnUp,
	                     &mainClnUpUsrData);
	switch(cmdLnArgs.cmd)
	{
	case BMA_CMD_TYPE_BAUMA: {
		resultCode = (build(bma_getStr(cmdLnArgs.pBldFldr))) ? 0 : 1;
		goto out;
	}
	case BMA_CMD_TYPE_GET_INC: {
		bma_assert(cmdLnArgs.pFilePath != NULL); /* because it was marked as mandatory */
		resultCode = (getinc(cmdLnArgs.pFilePath)) ? 0 : 1;
		goto out;
	}
	default: {
		fprintf(stderr, "Something very unpredictable happened... Please investigate!\n");
		fflush(stderr);
		resultCode = 1;
		goto out; /* NOLINT */
	}
	}
out:
	mainClnUp(&mainClnUpUsrData);
	return resultCode;
}
