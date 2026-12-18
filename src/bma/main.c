#include <stdio.h>
#include <string.h>
#define BMA_IMPL
#include "ccal.h"
#include "cmdln.h"
#include "cmdsl.h"
#include "fs.h"
#include "nj.h"
#include "proc.h"
#include "scninc.h"
#include "log.h"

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

void BmaCmdLnArgs_dtor(BmaCmdLnArgs *pSelf, bma_IMemAlloc *pAlloc) {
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
	        bma_endsWth(pEnt->pName, ".cc") ||
	        bma_endsWth(pEnt->pName, ".cxx") ||
	        bma_endsWth(pEnt->pName, ".s") ||
	        bma_endsWth(pEnt->pName, ".S") ||
	        bma_endsWth(pEnt->pName, ".asm"));
}

void bma_appndEachFlNmToStrBldr(void *pCurrentElement, void *pOptUsrDta) {
	char** ppFlNm = (char**)pCurrentElement;
	bma_StrBldr *pDst = (bma_StrBldr*)pOptUsrDta;
	bma_assert(ppFlNm != NULL);
	bma_assert(*ppFlNm != NULL);
	bma_assert(pDst != NULL);
	bma_StrBldr_appndStr(pDst, *ppFlNm);
}


bma_bool_t bma_getPrjNmFromSrcSubDir(bma_StrBldr *pOut, const char *pSrcDir) {
	bma_FlNmSet set;
	bma_bool_t result = BMA_FALSE;
	bma_assert(pOut != NULL);
	bma_assert(pSrcDir != NULL);
	bma_FlNmSet_ctor(&set);
	if (!bma_scnFrFles(pSrcDir, &set, BMA_FALSE, &bma_fltrDirs, NULL)) goto out;
	if (bma_FlNmSet_getSz(&set) != 1U) {
		bma_StrBldr_clear(pOut);
		goto out;
	}
	bma_FlNmSet_each(&set, &bma_appndEachFlNmToStrBldr, pOut);
	result = BMA_TRUE;
out:
	bma_FlNmSet_dtor(&set, NULL);
	return result;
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

bma_bool_t rdTrgetTupleFrmPrfl(bma_NjNode *pRoot, bma_StrBldr *pOut) {
	bma_bool_t rslt = BMA_FALSE;
	bma_NjNode *pTrgtSttngs;
	bma_StrBldr part;
	const char *fields[] = { "cpu", "vendor", "os", "abi", "build" };
	size_t i;
	bma_assert(pRoot != NULL);
	bma_assert(pOut != NULL);
	bma_StrBldr_ctor(&part);
	pTrgtSttngs = bma_njGet(pRoot, "target");
	if (pTrgtSttngs == NULL) goto out;
	for (i = 0; i < bma_ary_sz(fields); ++i) {
		bma_StrBldr_clear(&part);
		if (!bma_njGetString(&part, pTrgtSttngs, fields[i]) ||
		    bma_StrBldr_getSz(&part) == 0 ||
		    !bma_isVldPrjNm(bma_StrBldr_getStr(&part))) goto out;
		if (i != 0) bma_StrBldr_appndChr(pOut, '-', 1U);
		bma_StrBldr_appndStr(pOut, bma_StrBldr_getStr(&part));
	}
	rslt = BMA_TRUE;
out:
	bma_StrBldr_dtor(&part, NULL);
	return rslt;
}

typedef struct bma_BldArg {
	const char *pValue;
	unsigned int flag;
	unsigned int *pUsed;
} bma_BldArg;

#define BMA_BLD_ARG_SRC 1U
#define BMA_BLD_ARG_OBJ 2U
#define BMA_BLD_ARG_EXE 4U
#define BMA_BLD_ARG_INCS 8U

bma_bool_t bma_bldCmdArg(bma_StrBldr *pDst, bma_Cmdsl *pCmdsl, void *pUserData,
                         const bma_StrBldr *pParams, size_t numParams) {
	bma_BldArg *pArg = (bma_BldArg*)pUserData;
	(void)pCmdsl;
	(void)pParams;
	if (numParams != 0) {
		bma_StrBldr_appndStr(pDst, "Build template functions take no arguments");
		return BMA_FALSE;
	}
	*pArg->pUsed |= pArg->flag;
	if (pArg->pValue != NULL) bma_procAppndArg(pDst, pArg->pValue);
	return BMA_TRUE;
}

bma_bool_t bma_runBldCmd(const char *pTemplate, const char *pSrc, const char *pObj,
                         const char *pExe, const char *pInc, unsigned int required) {
	bma_bool_t result = BMA_FALSE;
	bma_Cmdsl cmdsl;
	bma_CmdslFuncWthUsrData func;
	bma_StrBldr cmd;
	bma_StrBldr output;
	unsigned int used = 0;
	bma_BldArg args[4];
	const char *names[] = { "src", "obj", "exe", "incs" };
	size_t i;
	int exitCode;
	args[0].pValue = pSrc; args[0].flag = BMA_BLD_ARG_SRC;
	args[1].pValue = pObj; args[1].flag = BMA_BLD_ARG_OBJ;
	args[2].pValue = pExe; args[2].flag = BMA_BLD_ARG_EXE;
	args[3].pValue = pInc; args[3].flag = BMA_BLD_ARG_INCS;
	bma_Cmdsl_ctor(&cmdsl);
	bma_StrBldr_ctor(&cmd);
	bma_StrBldr_ctor(&output);
	memset(&func, 0, sizeof(func));
	func.pFunc = &bma_bldCmdArg;
	for (i = 0; i < bma_ary_sz(args); ++i) {
		bma_BldArg *pArg;
		args[i].pUsed = &used;
		pArg = bma_malloc_d(bma_BldArg);
		*pArg = args[i];
		func.pUserData = pArg;
		if (!bma_Cmdsl_addFunc(&cmdsl, names[i], &func)) {
			bma_free(pArg);
			fprintf(stderr, "Could not register build template function '%s'.\n", names[i]);
			goto out;
		}
	}
	if (!bma_Cmdsl_parseStr_ext(&cmdsl, pTemplate, &output)) {
		fprintf(stderr, "Invalid build template: %s\n", bma_StrBldr_getStr(&output));
		goto out;
	}
	if (!bma_Cmdsl_eval(&cmdsl, &cmd)) {
		fprintf(stderr, "Could not evaluate build template: %s\n", bma_StrBldr_getStr(&cmd));
		goto out;
	}
	if ((used & required) != required) {
		fprintf(stderr, "Build template is missing a required path function.\n");
		goto out;
	}
	printf("%s\n", bma_StrBldr_getStr(&cmd));
	fflush(stdout);
	if (!bma_runCmd(bma_StrBldr_getStr(&cmd), &exitCode, &output)) {
		fprintf(stderr, "Could not run command: %s\n%s", bma_StrBldr_getStr(&cmd), bma_StrBldr_getStr(&output));
		goto out;
	}
	if (bma_StrBldr_getSz(&output) != 0) {
		fprintf(stderr, "%s", bma_StrBldr_getStr(&output));
	}
	if (exitCode != 0) {
		fprintf(stderr, "Command exited with code %d.\n", exitCode);
		goto out;
	}
	result = BMA_TRUE;
out:
	bma_StrBldr_dtor(&output, NULL);
	bma_StrBldr_dtor(&cmd, NULL);
	bma_Cmdsl_dtor(&cmdsl, NULL);
	return result;
}

bma_bool_t bma_wrtBldInfo(const char *pBldFldr, const char *pSrc) {
	bma_bool_t result = BMA_FALSE;
	bma_bool_t tmpCreated = BMA_FALSE;
	bma_StrBldr path, content;
	bma_NjNode *pRoot, *pSources;
	FILE *pFile = NULL;
#if BMA_IS_WINDOWS
	wchar_t tmp[MAX_PATH];
	wchar_t *pDir = NULL;
	wchar_t *pPath = NULL;
#else
	char *pTmp = NULL;
	int fd;
#endif
	bma_StrBldr_ctor(&path);
	bma_StrBldr_ctor(&content);
	pRoot = bma_njNewObj();
	pSources = bma_njNewArr();
	bma_njArrAppnd(pSources, bma_njNewStr(pSrc));
	bma_njObjAppnd(pRoot, bma_njNewStr("srces"), pSources);
	bma_njToStr(&content, pRoot);
	bma_StrBldr_appndStr(&path, pBldFldr);
	bma_entrPth(&path, BMA_BLDINFO_FL_NAME);
#if BMA_IS_WINDOWS
	pDir = bma_strWdup(pBldFldr);
	pPath = bma_strWdup(bma_StrBldr_getStr(&path));
	if (GetTempFileNameW(pDir, L"bma", 0, tmp) == 0) goto out;
	tmpCreated = BMA_TRUE;
	pFile = _wfopen(tmp, L"wb");
#else
	bma_StrBldr_appndStr(&path, ".tmp.XXXXXX");
	pTmp = bma_strdup(bma_StrBldr_getStr(&path));
	bma_StrBldr_rsz(&path, bma_StrBldr_getSz(&path) - strlen(".tmp.XXXXXX"));
	fd = mkstemp(pTmp);
	if (fd < 0) goto out;
	tmpCreated = BMA_TRUE;
	pFile = fdopen(fd, "wb");
	if (pFile == NULL) (void)close(fd);
#endif
	if (pFile == NULL) goto out;
	if (fwrite(bma_StrBldr_getStr(&content), 1U, bma_StrBldr_getSz(&content), pFile) != bma_StrBldr_getSz(&content)) {
		(void)fclose(pFile);
		pFile = NULL;
		goto out;
	}
	if (fclose(pFile) != 0) {
		pFile = NULL;
		goto out;
	}
	pFile = NULL;
#if BMA_IS_WINDOWS
	result = MoveFileExW(tmp, pPath, MOVEFILE_REPLACE_EXISTING) != 0;
#else
	result = rename(pTmp, bma_StrBldr_getStr(&path)) == 0;
#endif
	if (result) tmpCreated = BMA_FALSE;
out:
	if (!result) fprintf(stderr, "Could not write build state '%s'.\n", bma_StrBldr_getStr(&path));
	if (tmpCreated) {
#if BMA_IS_WINDOWS
		if (!DeleteFileW(tmp)) fprintf(stderr, "Could not remove temporary build state.\n");
#else
		if (unlink(pTmp) != 0) fprintf(stderr, "Could not remove temporary build state '%s'.\n", pTmp);
#endif
	}
#if BMA_IS_WINDOWS
	bma_free(pPath);
	bma_free(pDir);
#else
	bma_free(pTmp);
#endif
	bma_njDelete(pRoot);
	bma_StrBldr_dtor(&content, NULL);
	bma_StrBldr_dtor(&path, NULL);
	return result;
}

bma_bool_t build(const char *pBldFldr) {
	bma_bool_t result = BMA_FALSE;
	bma_StrBldr path, cwd, prjNm, bldFldr, trgtTpl;
	bma_StrBldr src, relSrc, obj, exe, inc, incFlag, cCmd, lnkCmd;
	bma_FlNmSet srcFls;
	bma_NjNode *pRoot = NULL;
	bma_StrBldr_ctor(&path);
	bma_StrBldr_ctor(&cwd);
	bma_StrBldr_ctor(&prjNm);
	bma_StrBldr_ctor(&bldFldr);
	bma_StrBldr_ctor(&trgtTpl);
	bma_StrBldr_ctor(&src);
	bma_StrBldr_ctor(&relSrc);
	bma_StrBldr_ctor(&obj);
	bma_StrBldr_ctor(&exe);
	bma_StrBldr_ctor(&inc);
	bma_StrBldr_ctor(&incFlag);
	bma_StrBldr_ctor(&cCmd);
	bma_StrBldr_ctor(&lnkCmd);
	bma_FlNmSet_ctor(&srcFls);
	if (!bma_getHomeDir(&path)) {
		fprintf(stderr, "Could not determine home directory.\n");
		goto out;
	}
	bma_entrPth(&path, BMA_HME_SUB_DIR);
	bma_entrPth(&path, BMA_DFLT_PRFL_NAME);
	pRoot = bma_rdNjFile(bma_StrBldr_getStr(&path));
	if (pRoot == NULL) goto out;
	bma_StrBldr_clear(&path);
	if (!rdTrgetTupleFrmPrfl(pRoot, &trgtTpl)) {
		fprintf(stderr, "Invalid target tuple (cpu, vendor, os, abi, build) in profile.\n");
		goto out;
	}
	if (!bma_njGetString(&cCmd, pRoot, "c") || bma_StrBldr_getSz(&cCmd) == 0 ||
	    !bma_njGetString(&lnkCmd, pRoot, "lnk") || bma_StrBldr_getSz(&lnkCmd) == 0) {
		fprintf(stderr, "Profile must define C compiler and linker templates 'c' and 'lnk'.\n");
		goto out;
	}
	if (!bma_getCwd(&cwd)) {
		fprintf(stderr, "Could not determine current working directory.\n");
		goto out;
	}
	if (pBldFldr[0] != '\0') {
		bma_StrBldr_appndStr(&bldFldr, pBldFldr);
	}
	else {
		bma_StrBldr_appndStrN(&bldFldr, bma_StrBldr_getStr(&cwd), bma_StrBldr_getSz(&cwd));
		bma_entrPth(&bldFldr, BMA_BLDFLDR_NAME);
		bma_entrPth(&bldFldr, bma_StrBldr_getStr(&trgtTpl));
	}
	bma_StrBldr_appndStrN(&path, bma_StrBldr_getStr(&cwd), bma_StrBldr_getSz(&cwd));
	bma_entrPth(&path, "src");
	if (!bma_isDir(bma_StrBldr_getStr(&path))) {
		fprintf(stderr, "'src/' subdirectory not found.\n");
		goto out;
	}
	if (!bma_getPrjNmFromSrcSubDir(&prjNm, bma_StrBldr_getStr(&path))) {
		fprintf(stderr, "Expected exactly one project directory in 'src/'.\n");
		goto out;
	}
	if (!bma_isVldPrjNm(bma_StrBldr_getStr(&prjNm))) {
		fprintf(stderr, "'%s' is not a valid project name; use [A-Za-z0-9_-].\n", bma_StrBldr_getStr(&prjNm));
		goto out;
	}
	if (!bma_hsMainCFl(bma_StrBldr_getStr(&path), bma_StrBldr_getStr(&prjNm)) ||
	    !bma_scnFrFles(bma_StrBldr_getStr(&path), &srcFls, BMA_TRUE, &bma_fltrSrcFls, NULL) ||
	    bma_FlNmSet_getSz(&srcFls) != 1U) {
		fprintf(stderr, "Only a single C application source 'src/%s/main.c' is supported.\n", bma_StrBldr_getStr(&prjNm));
		goto out;
	}
	bma_StrBldr_appndStr(&relSrc, bma_StrBldr_getStr(&prjNm));
	bma_entrPth(&relSrc, "main.c");
	bma_StrBldr_appndStr(&src, bma_StrBldr_getStr(&path));
	bma_entrPth(&src, bma_StrBldr_getStr(&relSrc));
	bma_StrBldr_appndStr(&obj, bma_StrBldr_getStr(&bldFldr));
	bma_entrPth(&obj, "main.o");
	bma_StrBldr_appndStr(&exe, bma_StrBldr_getStr(&bldFldr));
	bma_entrPth(&exe, bma_StrBldr_getStr(&prjNm));
#if BMA_IS_WINDOWS
	bma_StrBldr_appndStr(&exe, ".exe");
#endif
	bma_StrBldr_appndStr(&inc, bma_StrBldr_getStr(&cwd));
	bma_entrPth(&inc, "include");
	if (bma_isDir(bma_StrBldr_getStr(&inc))) {
		if (!bma_njGetString(&incFlag, pRoot, "incflag") || bma_StrBldr_getSz(&incFlag) == 0) {
			fprintf(stderr, "Profile must define 'incflag' when 'include/' exists.\n");
			goto out;
		}
		bma_StrBldr_appndStr(&incFlag, bma_StrBldr_getStr(&inc));
	}
	if (!bma_creatDirs(bma_StrBldr_getStr(&bldFldr))) {
		fprintf(stderr, "Couldn't create build directory '%s'.\n", bma_StrBldr_getStr(&bldFldr));
		goto out;
	}
	if (!bma_runBldCmd(bma_StrBldr_getStr(&cCmd), bma_StrBldr_getStr(&src), bma_StrBldr_getStr(&obj),
	                   bma_StrBldr_getStr(&exe), bma_StrBldr_getSz(&incFlag) ? bma_StrBldr_getStr(&incFlag) : NULL,
	                   BMA_BLD_ARG_SRC | BMA_BLD_ARG_OBJ |
	                   (bma_StrBldr_getSz(&incFlag) ? BMA_BLD_ARG_INCS : 0U))) goto out;
	if (!bma_isFile(bma_StrBldr_getStr(&obj))) {
		fprintf(stderr, "Compiler did not produce '%s'.\n", bma_StrBldr_getStr(&obj));
		goto out;
	}
	if (!bma_runBldCmd(bma_StrBldr_getStr(&lnkCmd), bma_StrBldr_getStr(&src), bma_StrBldr_getStr(&obj),
	                   bma_StrBldr_getStr(&exe), NULL, BMA_BLD_ARG_OBJ | BMA_BLD_ARG_EXE)) goto out;
	if (!bma_isFile(bma_StrBldr_getStr(&exe))) {
		fprintf(stderr, "Linker did not produce '%s'.\n", bma_StrBldr_getStr(&exe));
		goto out;
	}
	if (!bma_wrtBldInfo(bma_StrBldr_getStr(&bldFldr), bma_StrBldr_getStr(&relSrc))) goto out;
	result = BMA_TRUE;
out:
	bma_njDelete(pRoot);
	bma_FlNmSet_dtor(&srcFls, NULL);
	bma_StrBldr_dtor(&lnkCmd, NULL);
	bma_StrBldr_dtor(&cCmd, NULL);
	bma_StrBldr_dtor(&incFlag, NULL);
	bma_StrBldr_dtor(&inc, NULL);
	bma_StrBldr_dtor(&exe, NULL);
	bma_StrBldr_dtor(&obj, NULL);
	bma_StrBldr_dtor(&relSrc, NULL);
	bma_StrBldr_dtor(&src, NULL);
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
