#ifndef BMA_BLD_H_INCLUDED
#define BMA_BLD_H_INCLUDED

#include "ccal.h"

#ifdef __cplusplus
	extern "C" {
#endif

BMA_DEF_VEC(BmaPathVec, char*, &bma_memblck_dtor)

BMA_DEF bma_bool_t bma_bldPathVecAdd(BmaPathVec *pVec, const char *pValue);
BMA_DEF bma_bool_t bma_bldBuild(const char *pBuildFolder);

#ifdef __cplusplus
	} /* extern "C" */
#endif

#if (defined(BMA_BUILD_IMPL) || defined(BMA_IMPL))

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cmdsl.h"
#include "fs.h"
#include "nj.h"
#include "proc.h"
#include "scninc.h"

#ifdef __cplusplus
	extern "C" {
#endif

#define BMA_BLD_FLDR_NAME "build"
#define BMA_BLDINFO_FL_NAME "bld_info.nj"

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

typedef struct BmaHdrDep {
	char *pHeader;
	bma_FlNmSet sources;
} BmaHdrDep;

typedef struct BmaUnresolved {
	char *pSource;
	char *pIncludingFile;
	char *pInclude;
	char *pKind;
} BmaUnresolved;

void bma_bldHdrDepDtor(BmaHdrDep *pSelf, bma_IMemAlloc *pAlloc);
void bma_bldUnresolvedDtor(BmaUnresolved *pSelf, bma_IMemAlloc *pAlloc);
BMA_DEF_VEC(BmaHdrDepVec, BmaHdrDep, (bma_dtor_t)&bma_bldHdrDepDtor)
BMA_DEF_VEC(BmaUnresolvedVec, BmaUnresolved, (bma_dtor_t)&bma_bldUnresolvedDtor)

typedef struct BmaBldScanCtx {
	const char *pSource;
	BmaPathVec *pUserPaths;
	BmaPathVec *pSystemPaths;
	BmaHdrDepVec *pHdrDeps;
	BmaUnresolvedVec *pUnresolved;
	bma_FlNmSet *pVisited;
	bma_FlNmSet *pMacroSources;
	BmaPathVec *pIncludeStack;
	bma_bool_t msvcIncludes;
} BmaBldScanCtx;

typedef struct BmaBldArg {
	const char *pValue;
	const char *pTemplate;
	unsigned int flag;
	unsigned int *pUsed;
} BmaBldArg;

#define BMA_BLD_ARG_SRC 1U
#define BMA_BLD_ARG_OBJ 2U
#define BMA_BLD_ARG_EXE 4U
#define BMA_BLD_ARG_INCS 8U
#define BMA_BLD_ARG_RSP 16U

void bma_bldHdrDepDtor(BmaHdrDep *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	bma_free_ext(pAlloc, pSelf->pHeader);
	bma_FlNmSet_dtor(&pSelf->sources, NULL);
}

void bma_bldUnresolvedDtor(BmaUnresolved *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	bma_free_ext(pAlloc, pSelf->pSource);
	bma_free_ext(pAlloc, pSelf->pIncludingFile);
	bma_free_ext(pAlloc, pSelf->pInclude);
	bma_free_ext(pAlloc, pSelf->pKind);
}

bma_bool_t bma_bldSetAdd(bma_FlNmSet *pSet, const char *pValue) {
	char *pCopy;
	char *pKey = (char*)pValue;
	bma_bool_t result;
	bma_assert(pSet != NULL);
	bma_assert(pValue != NULL);
	if (bma_FlNmSet_cntns(pSet, &pKey)) return BMA_TRUE;
	pCopy = bma_strdup(pValue);
	result = bma_FlNmSet_put(pSet, &pCopy);
	if (!result) bma_free(pCopy);
	return result;
}

bma_bool_t bma_bldSetContains(bma_FlNmSet *pSet, const char *pValue) {
	char *pKey = (char*)pValue;
	return bma_FlNmSet_cntns(pSet, &pKey);
}

BMA_DEF bma_bool_t bma_bldPathVecAdd(BmaPathVec *pVec, const char *pValue) {
	char *pCopy;
	bma_assert(pVec != NULL);
	bma_assert(pValue != NULL);
	pCopy = bma_strdup(pValue);
	BmaPathVec_appnd(pVec, &pCopy);
	return BMA_TRUE;
}

bma_bool_t bma_bldIsCSource(const char *pPath) {
	return bma_endsWth(pPath, ".c");
}

bma_bool_t bma_bldIsCxxSource(const char *pPath) {
	return bma_endsWth(pPath, ".cpp") ||
	       bma_endsWth(pPath, ".cc") ||
	       bma_endsWth(pPath, ".cxx");
}

bma_bool_t bma_bldIsSource(const char *pPath) {
	return bma_bldIsCSource(pPath) || bma_bldIsCxxSource(pPath);
}

bma_bool_t bma_bldSafeSourcePath(const char *pPath, const char *pProject) {
	size_t prefixSz = strlen(pProject);
	const char *pPart;
	if (strlen(pPath) <= prefixSz + 1U ||
	    strncmp(pPath, pProject, prefixSz) != 0 ||
	    pPath[prefixSz] != BMA_FS_SEP_CHR || !bma_bldIsSource(pPath)) return BMA_FALSE;
	pPart = pPath + prefixSz + 1U;
	while (*pPart != '\0') {
		const char *pEnd = strchr(pPart, BMA_FS_SEP_CHR);
		size_t len = pEnd != NULL ? (size_t)(pEnd - pPart) : strlen(pPart);
		if (len == 0U || (len == 1U && pPart[0] == '.') ||
		    (len == 2U && pPart[0] == '.' && pPart[1] == '.')) return BMA_FALSE;
#if BMA_IS_WINDOWS
		if (memchr(pPart, '/', len) != NULL || memchr(pPart, ':', len) != NULL)
			return BMA_FALSE;
#endif
		if (pEnd == NULL) break;
		pPart = pEnd + 1;
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldFilterSource(const bma_DirEnt *pEnt, void *pUserData) {
	(void)pUserData;
	return pEnt->type == BMA_DIR_ENT_TYPE_FILE &&
	       (bma_bldIsSource(pEnt->pName) ||
	        bma_endsWth(pEnt->pName, ".s") ||
	        bma_endsWth(pEnt->pName, ".S") ||
	        bma_endsWth(pEnt->pName, ".asm"));
}

bma_bool_t bma_bldFilterDir(const bma_DirEnt *pEnt, void *pUserData) {
	(void)pUserData;
	return pEnt->type == BMA_DIR_ENT_TYPE_DIR;
}

bma_bool_t bma_bldIsVldName(const char *pName) {
	bma_assert(pName != NULL);
	while (*pName != '\0') {
		char c = *pName++;
		if (!((c >= 'A' && c <= 'Z') ||
		      (c >= 'a' && c <= 'z') ||
		      (c >= '0' && c <= '9') ||
		      c == '_' || c == '-')) return BMA_FALSE;
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldIsAbsPath(const char *pPath) {
#if BMA_IS_WINDOWS
	return (strlen(pPath) >= 3U && pPath[1] == ':' &&
	        (pPath[2] == '\\' || pPath[2] == '/')) ||
	       (pPath[0] == '\\' && pPath[1] == '\\');
#else
	return pPath[0] == '/';
#endif
}

void bma_bldAppendName(void *pCurrentElement, void *pUserData) {
	char **ppName = (char**)pCurrentElement;
	bma_StrBldr *pOut = (bma_StrBldr*)pUserData;
	bma_assert(ppName != NULL);
	bma_assert(*ppName != NULL);
	bma_assert(pOut != NULL);
	bma_StrBldr_appndStr(pOut, *ppName);
}

bma_bool_t bma_bldGetProjectName(bma_StrBldr *pOut, const char *pSrcRoot) {
	bma_FlNmSet dirs;
	bma_bool_t result = BMA_FALSE;
	bma_FlNmSet_ctor(&dirs);
	if (!bma_scnFrFles(pSrcRoot, &dirs, BMA_FALSE, &bma_bldFilterDir, NULL)) goto out;
	if (bma_FlNmSet_getSz(&dirs) != 1U) goto out;
	bma_FlNmSet_each(&dirs, &bma_bldAppendName, pOut);
	result = BMA_TRUE;
out:
	bma_FlNmSet_dtor(&dirs, NULL);
	return result;
}

bma_bool_t bma_bldFullPath(bma_StrBldr *pOut, const char *pPath) {
	bma_bool_t result;
	bma_StrBldr input;
	bma_StrBldr_ctor(&input);
	bma_StrBldr_appndStr(&input, pPath);
	result = bma_getFullPath(bma_StrBldr_getStr(&input), pOut);
	bma_StrBldr_dtor(&input, NULL);
	return result;
}

bma_bool_t bma_bldPathEq(const char *pLhs, const char *pRhs) {
#if BMA_IS_WINDOWS
	return _stricmp(pLhs, pRhs) == 0;
#else
	return strcmp(pLhs, pRhs) == 0;
#endif
}

bma_bool_t bma_bldPathIsWithin(const char *pPath, const char *pDir) {
	size_t dirLen = strlen(pDir);
	if (strlen(pPath) < dirLen) return BMA_FALSE;
	if (dirLen == 0) return BMA_FALSE;
#if BMA_IS_WINDOWS
	if (_strnicmp(pPath, pDir, dirLen) != 0) return BMA_FALSE;
#else
	if (strncmp(pPath, pDir, dirLen) != 0) return BMA_FALSE;
#endif
	if (pPath[dirLen] == '\0') return BMA_TRUE;
	if (pDir[dirLen - 1U] == BMA_FS_SEP_CHR) return BMA_TRUE;
	return pPath[dirLen] == BMA_FS_SEP_CHR;
}

bma_bool_t bma_bldIsSystemPath(const char *pPath, BmaPathVec *pSystemPaths) {
	size_t i;
	for (i = 0; i < BmaPathVec_getSz(pSystemPaths); ++i) {
		char **ppPath = BmaPathVec_at(pSystemPaths, i);
		if (bma_bldPathIsWithin(pPath, *ppPath)) return BMA_TRUE;
	}
	return BMA_FALSE;
}

void bma_bldGetParentDir(bma_StrBldr *pOut, const char *pPath) {
	bma_StrBldr_clear(pOut);
	bma_StrBldr_appndStr(pOut, pPath);
	bma_leavPth(pOut);
}

bma_bool_t bma_bldTryIncludeInDir(const char *pDir, const char *pInclude,
                                  bma_StrBldr *pResolved) {
	bma_StrBldr candidate;
	bma_bool_t found = BMA_FALSE;
	bma_StrBldr_ctor(&candidate);
	bma_StrBldr_appndStr(&candidate, pDir);
	bma_entrPth(&candidate, pInclude);
	if (bma_isFile(bma_StrBldr_getStr(&candidate)) &&
	    bma_bldFullPath(pResolved, bma_StrBldr_getStr(&candidate))) found = BMA_TRUE;
	bma_StrBldr_dtor(&candidate, NULL);
	return found;
}

bma_bool_t bma_bldResolveInclude(BmaBldScanCtx *pCtx,
                                  const char *pIncludingFile,
                                  const bma_ScnndIncldStmt *pInclude,
                                  bma_StrBldr *pResolved) {
	bma_StrBldr dir;
	bma_bool_t result = BMA_FALSE;
	size_t i;
	bma_StrBldr_ctor(&dir);
	if (bma_bldIsAbsPath(pInclude->pPath)) {
		result = bma_isFile(pInclude->pPath) &&
		         bma_bldFullPath(pResolved, pInclude->pPath);
		goto out;
	}
	if (pInclude->type == BMA_SCNND_INCLD_STMT_TYPE_LOCAL_FIRST) {
		bma_bldGetParentDir(&dir, pIncludingFile);
		if (bma_bldTryIncludeInDir(bma_StrBldr_getStr(&dir), pInclude->pPath, pResolved)) {
			result = BMA_TRUE;
			goto out;
		}
		if (pCtx->msvcIncludes) {
			i = BmaPathVec_getSz(pCtx->pIncludeStack);
			while (i > 1U) {
				char **ppAncestor = BmaPathVec_at(pCtx->pIncludeStack, i - 2U);
				--i;
				bma_bldGetParentDir(&dir, *ppAncestor);
				if (bma_bldTryIncludeInDir(bma_StrBldr_getStr(&dir), pInclude->pPath, pResolved)) {
					result = BMA_TRUE;
					goto out;
				}
			}
		}
	}
	for (i = 0; i < BmaPathVec_getSz(pCtx->pUserPaths); ++i) {
		char **ppDir = BmaPathVec_at(pCtx->pUserPaths, i);
		if (bma_bldTryIncludeInDir(*ppDir, pInclude->pPath, pResolved)) {
			result = BMA_TRUE;
			goto out;
		}
	}
	for (i = 0; i < BmaPathVec_getSz(pCtx->pSystemPaths); ++i) {
		char **ppDir = BmaPathVec_at(pCtx->pSystemPaths, i);
		if (bma_bldTryIncludeInDir(*ppDir, pInclude->pPath, pResolved)) {
			result = BMA_TRUE;
			goto out;
		}
	}
out:
	bma_StrBldr_dtor(&dir, NULL);
	return result;
}

BmaHdrDep *bma_bldFindHdrDep(BmaHdrDepVec *pDeps, const char *pHeader) {
	size_t i;
	for (i = 0; i < BmaHdrDepVec_getSz(pDeps); ++i) {
		BmaHdrDep *pDep = BmaHdrDepVec_at(pDeps, i);
		if (bma_bldPathEq(pDep->pHeader, pHeader)) return pDep;
	}
	return NULL;
}

bma_bool_t bma_bldAddHdrDep(BmaHdrDepVec *pDeps, const char *pHeader,
                             const char *pSource) {
	BmaHdrDep *pDep = bma_bldFindHdrDep(pDeps, pHeader);
	if (pDep == NULL) {
		BmaHdrDep dep;
		dep.pHeader = bma_strdup(pHeader);
		bma_FlNmSet_ctor(&dep.sources);
		BmaHdrDepVec_appnd(pDeps, &dep);
		pDep = BmaHdrDepVec_at(pDeps, BmaHdrDepVec_getSz(pDeps) - 1U);
	}
	return bma_bldSetAdd(&pDep->sources, pSource);
}

bma_bool_t bma_bldAddUnresolved(BmaUnresolvedVec *pVec, const char *pSource,
                                 const char *pIncludingFile,
                                 const char *pInclude, const char *pKind) {
	BmaUnresolved entry;
	entry.pSource = bma_strdup(pSource);
	entry.pIncludingFile = bma_strdup(pIncludingFile);
	entry.pInclude = bma_strdup(pInclude);
	entry.pKind = bma_strdup(pKind);
	BmaUnresolvedVec_appnd(pVec, &entry);
	return BMA_TRUE;
}

bma_bool_t bma_bldScanFile(BmaBldScanCtx *pCtx, const char *pFile,
                            bma_bool_t conditional) {
	bma_bool_t result = BMA_FALSE;
	bma_StrBldr content, scanError, resolved;
	bma_ScnndIncldStmtVec includes;
	size_t i;
	if (bma_bldSetContains(pCtx->pVisited, pFile)) return BMA_TRUE;
	if (!bma_bldSetAdd(pCtx->pVisited, pFile)) return BMA_FALSE;
	bma_bldPathVecAdd(pCtx->pIncludeStack, pFile);
	bma_StrBldr_ctor(&content);
	bma_StrBldr_ctor(&scanError);
	bma_StrBldr_ctor(&resolved);
	bma_ScnndIncldStmtVec_ctor(&includes);
	if (!bma_rdFile(pFile, &content)) {
		fprintf(stderr, "Could not read dependency file '%s'.\n", pFile);
		goto out;
	}
	if (!bma_scnFrInclds_ext(bma_StrBldr_getStr(&content),
	                         bma_StrBldr_getSz(&content),
	                         &includes, &scanError)) {
		fprintf(stderr, "Could not scan includes in '%s': %s\n",
		        pFile, bma_StrBldr_getStr(&scanError));
		goto out;
	}
	if (bma_StrBldr_getSz(&scanError) != 0U) {
		fprintf(stderr, "WARNING: %s\n", bma_StrBldr_getStr(&scanError));
		if (strstr(bma_StrBldr_getStr(&scanError),
		           "macro-form #include operand was skipped") != NULL) {
			if (!bma_bldSetAdd(pCtx->pMacroSources, pCtx->pSource)) goto out;
		}
	}
	for (i = 0; i < bma_ScnndIncldStmtVec_getSz(&includes); ++i) {
		const bma_ScnndIncldStmt *pInclude = bma_ScnndIncldStmtVec_at(&includes, i);
		if (!bma_bldResolveInclude(pCtx, pFile, pInclude, &resolved)) {
			if (conditional || pInclude->isCndtnl) {
				const char *pKind = pInclude->type == BMA_SCNND_INCLD_STMT_TYPE_LOCAL_FIRST
					? "quoted" : "angle";
				if (!bma_bldAddUnresolved(pCtx->pUnresolved, pCtx->pSource,
				                           pFile, pInclude->pPath, pKind)) goto out;
				continue;
			}
			fprintf(stderr, "Required header '%s' included by '%s' was not found.\n",
			        pInclude->pPath, pFile);
			goto out;
		}
		if (bma_bldIsSystemPath(bma_StrBldr_getStr(&resolved), pCtx->pSystemPaths)) continue;
		if (!bma_bldAddHdrDep(pCtx->pHdrDeps, bma_StrBldr_getStr(&resolved),
		                      pCtx->pSource) ||
		    !bma_bldScanFile(pCtx, bma_StrBldr_getStr(&resolved),
		                     conditional || pInclude->isCndtnl)) goto out;
	}
	result = BMA_TRUE;
out:
	{
		char *pKey = (char*)pFile;
		(void)bma_FlNmSet_rmv(pCtx->pVisited, &pKey);
		(void)BmaPathVec_rmv(pCtx->pIncludeStack,
		                     BmaPathVec_getSz(pCtx->pIncludeStack) - 1U, NULL);
	}
	bma_ScnndIncldStmtVec_dtor(&includes, NULL);
	bma_StrBldr_dtor(&resolved, NULL);
	bma_StrBldr_dtor(&scanError, NULL);
	bma_StrBldr_dtor(&content, NULL);
	return result;
}

bma_bool_t bma_bldReadStringArray(bma_NjNode *pArray, bma_FlNmSet *pOut) {
	size_t i;
	if (pArray == NULL || pArray->type != BMA_NJ_NODE_TYPE_ARR) return BMA_FALSE;
	for (i = 0; i < bma_NjNodePtrVec_getSz(&pArray->value.v); ++i) {
		bma_NjNode *pValue = *bma_NjNodePtrVec_at(&pArray->value.v, i);
		if (pValue->type != BMA_NJ_NODE_TYPE_STR ||
		    !bma_bldSetAdd(pOut, pValue->value.p)) return BMA_FALSE;
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldReadUnresolved(bma_NjNode *pArray, BmaUnresolvedVec *pOut) {
	size_t i;
	if (pArray == NULL || pArray->type != BMA_NJ_NODE_TYPE_ARR) return BMA_FALSE;
	for (i = 0; i < bma_NjNodePtrVec_getSz(&pArray->value.v); ++i) {
		bma_NjNode *pEntry = *bma_NjNodePtrVec_at(&pArray->value.v, i);
		bma_NjNode *pSource, *pIncluding, *pInclude, *pKind;
		if (pEntry->type != BMA_NJ_NODE_TYPE_OBJ) return BMA_FALSE;
		pSource = bma_njGet(pEntry, "source");
		pIncluding = bma_njGet(pEntry, "including_file");
		pInclude = bma_njGet(pEntry, "include");
		pKind = bma_njGet(pEntry, "kind");
		if (pSource == NULL || pSource->type != BMA_NJ_NODE_TYPE_STR ||
		    pIncluding == NULL || pIncluding->type != BMA_NJ_NODE_TYPE_STR ||
		    pInclude == NULL || pInclude->type != BMA_NJ_NODE_TYPE_STR ||
		    pKind == NULL || pKind->type != BMA_NJ_NODE_TYPE_STR ||
		    (strcmp(pKind->value.p, "quoted") != 0 &&
		     strcmp(pKind->value.p, "angle") != 0)) return BMA_FALSE;
		bma_bldAddUnresolved(pOut, pSource->value.p, pIncluding->value.p,
		                     pInclude->value.p, pKind->value.p);
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldReadHdrDeps(bma_NjNode *pArray, BmaHdrDepVec *pOut) {
	size_t i;
	if (pArray == NULL || pArray->type != BMA_NJ_NODE_TYPE_ARR) return BMA_FALSE;
	for (i = 0; i < bma_NjNodePtrVec_getSz(&pArray->value.v); ++i) {
		bma_NjNode *pEntry = *bma_NjNodePtrVec_at(&pArray->value.v, i);
		bma_NjNode *pKey;
		BmaHdrDep dep;
		if (pEntry->type != BMA_NJ_NODE_TYPE_OBJ ||
		    bma_NjNodePtrVec_getSz(&pEntry->value.v) != 1U) return BMA_FALSE;
		pKey = *bma_NjNodePtrVec_at(&pEntry->value.v, 0U);
		if (pKey->type != BMA_NJ_NODE_TYPE_STR || pKey->pObjectValue == NULL ||
		    pKey->pObjectValue->type != BMA_NJ_NODE_TYPE_ARR) return BMA_FALSE;
		dep.pHeader = bma_strdup(pKey->value.p);
		bma_FlNmSet_ctor(&dep.sources);
		if (!bma_bldReadStringArray(pKey->pObjectValue, &dep.sources)) {
			bma_bldHdrDepDtor(&dep, NULL);
			return BMA_FALSE;
		}
		BmaHdrDepVec_appnd(pOut, &dep);
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldIsValidSuffix(const char *pSuffix) {
	return !((pSuffix[0] != '\0' && (pSuffix[0] != '.' || pSuffix[1] == '\0')) ||
	         strcmp(pSuffix, "..") == 0 || strchr(pSuffix, '/') != NULL ||
	         strchr(pSuffix, '\\') != NULL || strchr(pSuffix, ':') != NULL);
}

bma_bool_t bma_bldLoadState(const char *pPath, bma_FlNmSet *pSources,
                             BmaHdrDepVec *pHdrDeps, BmaUnresolvedVec *pUnresolved,
                             bma_FlTm *pProfileTime, bma_StrBldr *pObjExt) {
	bma_bool_t result = BMA_FALSE;
	bma_StrBldr content, error;
	bma_NjParseSrc parseSrc;
	bma_NjNode *pRoot = NULL, *pTimeObj, *pSec, *pMsec;
	bma_NjNode *pVersion, *pSavedObjExt;
	bma_intmax_t secValue, msecValue;
	bma_bool_t version1;
	bma_StrBldr_ctor(&content);
	bma_StrBldr_ctor(&error);
	if (!bma_rdFile(pPath, &content)) goto out;
	parseSrc.pStr = bma_StrBldr_getStr(&content);
	parseSrc.pBegin = parseSrc.pStr;
	parseSrc.len = bma_StrBldr_getSz(&content);
	pRoot = bma_njParseRoot(&parseSrc, &error, bma_getDfltMemAlloc());
	if (pRoot == NULL || pRoot->type != BMA_NJ_NODE_TYPE_OBJ) goto out;
	pVersion = bma_njGet(pRoot, "version");
	if (pVersion == NULL) goto out;
	version1 = (pVersion->type == BMA_NJ_NODE_TYPE_SGND && pVersion->value.si == 1) ||
	           (pVersion->type == BMA_NJ_NODE_TYPE_UNSGND && pVersion->value.ui == 1U);
	if (!version1 &&
	    !((pVersion->type == BMA_NJ_NODE_TYPE_SGND && pVersion->value.si == 2) ||
	      (pVersion->type == BMA_NJ_NODE_TYPE_UNSGND && pVersion->value.ui == 2U))) goto out;
	if (version1) bma_StrBldr_appndStr(pObjExt, ".o");
	else {
		pSavedObjExt = bma_njGet(pRoot, "objext");
		if (pSavedObjExt == NULL || pSavedObjExt->type != BMA_NJ_NODE_TYPE_STR ||
		    !bma_bldIsValidSuffix(pSavedObjExt->value.p)) goto out;
		bma_StrBldr_appndStr(pObjExt, pSavedObjExt->value.p);
	}
	pTimeObj = bma_njGet(pRoot, "profile_mtime");
	pSec = bma_njGet(pRoot, "profile_mtime/sec");
	pMsec = bma_njGet(pRoot, "profile_mtime/msec");
	if (pTimeObj == NULL || pTimeObj->type != BMA_NJ_NODE_TYPE_OBJ ||
	    pSec == NULL || (pSec->type != BMA_NJ_NODE_TYPE_SGND &&
	                     pSec->type != BMA_NJ_NODE_TYPE_UNSGND) ||
	    pMsec == NULL || (pMsec->type != BMA_NJ_NODE_TYPE_SGND &&
	                      pMsec->type != BMA_NJ_NODE_TYPE_UNSGND)) goto out;
	if (pSec->type == BMA_NJ_NODE_TYPE_SGND) secValue = pSec->value.si;
	else {
		if (pSec->value.ui > (bma_uintmax_t)BMA_INTMAX_MAX) goto out;
		secValue = (bma_intmax_t)pSec->value.ui;
	}
	if (pMsec->type == BMA_NJ_NODE_TYPE_SGND) msecValue = pMsec->value.si;
	else {
		if (pMsec->value.ui > 999U) goto out;
		msecValue = (bma_intmax_t)pMsec->value.ui;
	}
	if (msecValue < 0 || msecValue > 999) goto out;
	pProfileTime->sec = (time_t)secValue;
	pProfileTime->msec = (int)msecValue;
	if (!bma_bldReadStringArray(bma_njGet(pRoot, "srces"), pSources) ||
	    !bma_bldReadHdrDeps(bma_njGet(pRoot, "hdrdeps"), pHdrDeps) ||
	    !bma_bldReadUnresolved(bma_njGet(pRoot, "unresolved"), pUnresolved)) goto out;
	result = BMA_TRUE;
out:
	bma_njDelete(pRoot);
	bma_StrBldr_dtor(&error, NULL);
	bma_StrBldr_dtor(&content, NULL);
	return result;
}

bma_bool_t bma_bldUnresolvedEq(const BmaUnresolved *pLhs, const BmaUnresolved *pRhs) {
	return bma_bldPathEq(pLhs->pSource, pRhs->pSource) &&
	       bma_bldPathEq(pLhs->pIncludingFile, pRhs->pIncludingFile) &&
	       strcmp(pLhs->pInclude, pRhs->pInclude) == 0 &&
	       strcmp(pLhs->pKind, pRhs->pKind) == 0;
}

bma_bool_t bma_bldSourceHdrDepsEqual(BmaHdrDepVec *pOld, BmaHdrDepVec *pNew,
                                      const char *pSource) {
	size_t i;
	for (i = 0; i < BmaHdrDepVec_getSz(pOld); ++i) {
		BmaHdrDep *pDep = BmaHdrDepVec_at(pOld, i);
		bma_bool_t oldHas = bma_bldSetContains(&pDep->sources, pSource);
		BmaHdrDep *pNewDep = bma_bldFindHdrDep(pNew, pDep->pHeader);
		bma_bool_t newHas = pNewDep != NULL &&
		                    bma_bldSetContains(&pNewDep->sources, pSource);
		if (oldHas != newHas) return BMA_FALSE;
	}
	for (i = 0; i < BmaHdrDepVec_getSz(pNew); ++i) {
		BmaHdrDep *pDep = BmaHdrDepVec_at(pNew, i);
		bma_bool_t newHas = bma_bldSetContains(&pDep->sources, pSource);
		BmaHdrDep *pOldDep = bma_bldFindHdrDep(pOld, pDep->pHeader);
		bma_bool_t oldHas = pOldDep != NULL &&
		                    bma_bldSetContains(&pOldDep->sources, pSource);
		if (oldHas != newHas) return BMA_FALSE;
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldSourceUnresolvedEqual(BmaUnresolvedVec *pOld,
                                         BmaUnresolvedVec *pNew,
                                         const char *pSource) {
	size_t i, j;
	for (i = 0; i < BmaUnresolvedVec_getSz(pOld); ++i) {
		BmaUnresolved *pOldEntry = BmaUnresolvedVec_at(pOld, i);
		bma_bool_t found = BMA_FALSE;
		if (!bma_bldPathEq(pOldEntry->pSource, pSource)) continue;
		for (j = 0; j < BmaUnresolvedVec_getSz(pNew); ++j) {
			BmaUnresolved *pNewEntry = BmaUnresolvedVec_at(pNew, j);
			if (bma_bldUnresolvedEq(pOldEntry, pNewEntry)) {
				found = BMA_TRUE;
				break;
			}
		}
		if (!found) return BMA_FALSE;
	}
	for (i = 0; i < BmaUnresolvedVec_getSz(pNew); ++i) {
		BmaUnresolved *pNewEntry = BmaUnresolvedVec_at(pNew, i);
		bma_bool_t found = BMA_FALSE;
		if (!bma_bldPathEq(pNewEntry->pSource, pSource)) continue;
		for (j = 0; j < BmaUnresolvedVec_getSz(pOld); ++j) {
			BmaUnresolved *pOldEntry = BmaUnresolvedVec_at(pOld, j);
			if (bma_bldUnresolvedEq(pOldEntry, pNewEntry)) {
				found = BMA_TRUE;
				break;
			}
		}
		if (!found) return BMA_FALSE;
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldReadProfilePaths(bma_NjNode *pProfile, const char *pName,
                                    BmaPathVec *pOut) {
	bma_NjNode *pArray = bma_njGet(pProfile, pName);
	size_t i;
	if (pArray == NULL) return BMA_TRUE;
	if (pArray->type != BMA_NJ_NODE_TYPE_ARR) {
		fprintf(stderr, "Profile field '%s' must be an array of paths.\n", pName);
		return BMA_FALSE;
	}
	for (i = 0; i < bma_NjNodePtrVec_getSz(&pArray->value.v); ++i) {
		bma_NjNode *pItem = *bma_NjNodePtrVec_at(&pArray->value.v, i);
		bma_StrBldr fullPath;
		if (pItem->type != BMA_NJ_NODE_TYPE_STR) {
			fprintf(stderr, "Profile field '%s' contains a non-string path.\n", pName);
			return BMA_FALSE;
		}
		bma_StrBldr_ctor(&fullPath);
		if (!bma_bldFullPath(&fullPath, pItem->value.p) ||
		    !bma_isDir(bma_StrBldr_getStr(&fullPath))) {
			fprintf(stderr, "Profile include directory '%s' does not exist.\n",
			        pItem->value.p);
			bma_StrBldr_dtor(&fullPath, NULL);
			return BMA_FALSE;
		}
		bma_bldPathVecAdd(pOut, bma_StrBldr_getStr(&fullPath));
		bma_StrBldr_dtor(&fullPath, NULL);
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldMakeIncludeArgs(bma_NjNode *pProfile, BmaPathVec *pPaths,
                                   bma_StrBldr *pOut) {
	bma_StrBldr flag, arg;
	size_t i;
	bma_bool_t result = BMA_FALSE;
	bma_StrBldr_ctor(&flag);
	bma_StrBldr_ctor(&arg);
	if (BmaPathVec_getSz(pPaths) == 0U) {
		result = BMA_TRUE;
		goto out;
	}
	if (!bma_njGetString(&flag, pProfile, "incflag") ||
	    bma_StrBldr_getSz(&flag) == 0U) {
		fprintf(stderr, "Profile must define 'incflag' when include paths exist.\n");
		goto out;
	}
	for (i = 0; i < BmaPathVec_getSz(pPaths); ++i) {
		char **ppPath = BmaPathVec_at(pPaths, i);
		bma_StrBldr_clear(&arg);
		bma_StrBldr_appndStr(&arg, bma_StrBldr_getStr(&flag));
		bma_StrBldr_appndStr(&arg, *ppPath);
		if (bma_StrBldr_getSz(pOut) != 0U)
			bma_StrBldr_appndChr(pOut, ' ', 1U);
		bma_procAppndArg(pOut, bma_StrBldr_getStr(&arg));
	}
	result = BMA_TRUE;
out:
	bma_StrBldr_dtor(&arg, NULL);
	bma_StrBldr_dtor(&flag, NULL);
	return result;
}

bma_bool_t bma_bldGetTargetTuple(bma_NjNode *pProfile, bma_StrBldr *pOut) {
	const char *fields[] = { "cpu", "vendor", "os", "abi", "build" };
	bma_NjNode *pTarget = bma_njGet(pProfile, "target");
	bma_StrBldr value;
	size_t i;
	if (pTarget == NULL || pTarget->type != BMA_NJ_NODE_TYPE_OBJ) return BMA_FALSE;
	bma_StrBldr_ctor(&value);
	for (i = 0; i < bma_ary_sz(fields); ++i) {
		bma_StrBldr_clear(&value);
		if (!bma_njGetString(&value, pTarget, fields[i]) ||
		    bma_StrBldr_getSz(&value) == 0U ||
		    !bma_bldIsVldName(bma_StrBldr_getStr(&value))) {
			bma_StrBldr_dtor(&value, NULL);
			return BMA_FALSE;
		}
		if (i != 0U) bma_StrBldr_appndChr(pOut, '-', 1U);
		bma_StrBldr_appndStr(pOut, bma_StrBldr_getStr(&value));
	}
	bma_StrBldr_dtor(&value, NULL);
	return BMA_TRUE;
}

bma_bool_t bma_bldTimeEq(const bma_FlTm *pLhs, const bma_FlTm *pRhs) {
	return pLhs->sec == pRhs->sec && pLhs->msec == pRhs->msec;
}

bma_bool_t bma_bldTimeAfter(const bma_FlTm *pLhs, const bma_FlTm *pRhs) {
	return pLhs->sec > pRhs->sec ||
	       (pLhs->sec == pRhs->sec && pLhs->msec > pRhs->msec);
}

bma_bool_t bma_bldTimeNotBefore(const bma_FlTm *pLhs, const bma_FlTm *pRhs) {
	return bma_bldTimeAfter(pLhs, pRhs) || bma_bldTimeEq(pLhs, pRhs);
}

bma_bool_t bma_bldGetObjectPath(bma_StrBldr *pOut, const char *pBuildDir,
                                 const char *pSource, const char *pProject,
                                 const char *pObjExt) {
	bma_StrBldr relative;
	size_t prefixSz = strlen(pProject);
	const char *pRelative;
	size_t sz;
	if (strlen(pSource) <= prefixSz ||
	    strncmp(pSource, pProject, prefixSz) != 0 ||
	    pSource[prefixSz] != BMA_FS_SEP_CHR) return BMA_FALSE;
	pRelative = pSource + prefixSz + 1U;
	sz = strlen(pRelative);
	bma_StrBldr_ctor(&relative);
	bma_StrBldr_appndStr(&relative, pRelative);
	while (sz > 0U && relative.pStr[sz - 1U] != '.') --sz;
	if (sz == 0U) {
		bma_StrBldr_dtor(&relative, NULL);
		return BMA_FALSE;
	}
	bma_StrBldr_rsz(&relative, sz - 1U);
	bma_StrBldr_appndStr(&relative, pObjExt);
	bma_StrBldr_clear(pOut);
	bma_StrBldr_appndStr(pOut, pBuildDir);
	bma_entrPth(pOut, bma_StrBldr_getStr(&relative));
	bma_StrBldr_dtor(&relative, NULL);
	return BMA_TRUE;
}

bma_bool_t bma_bldMakeAbsSource(bma_StrBldr *pOut, const char *pSrcRoot,
                                 const char *pRelative) {
	bma_StrBldr path;
	bma_bool_t result;
	bma_StrBldr_ctor(&path);
	bma_StrBldr_appndStr(&path, pSrcRoot);
	bma_entrPth(&path, pRelative);
	result = bma_bldFullPath(pOut, bma_StrBldr_getStr(&path));
	bma_StrBldr_dtor(&path, NULL);
	return result;
}

void bma_bldAppendStateSource(void *pCurrentElement, void *pUserData) {
	char **ppSource = (char**)pCurrentElement;
	bma_NjNode *pArray = (bma_NjNode*)pUserData;
	bma_njArrAppnd(pArray, bma_njNewStr(*ppSource));
}

void bma_bldCopyString(void *pDst, const void *pSrc, bma_IMemAlloc *pAlloc) {
	const char *pValue = *(const char * const *)pSrc;
	char *pCopy = bma_strdup_ext(pValue, pAlloc);
	memcpy(pDst, &pCopy, sizeof(pCopy));
}

bma_bool_t bma_bldWriteState(const char *pPath, bma_FlNmSet *pSources,
                              BmaHdrDepVec *pHdrDeps,
                              BmaUnresolvedVec *pUnresolved,
                              const bma_FlTm *pProfileTime, const char *pObjExt) {
	bma_bool_t result = BMA_FALSE;
	bma_NjNode *pRoot = bma_njNewObj();
	bma_NjNode *pTime = bma_njNewObj();
	bma_NjNode *pSourcesArray = bma_njNewArr();
	bma_NjNode *pHdrDepsArray = bma_njNewArr();
	bma_NjNode *pUnresolvedArray = bma_njNewArr();
	bma_StrBldr content;
	FILE *pFile = NULL;
	size_t written;
	size_t i;
	bma_StrBldr_ctor(&content);
	bma_njObjAppnd(pTime, bma_njNewStr("sec"),
	               bma_njNewSigned((bma_intmax_t)pProfileTime->sec));
	bma_njObjAppnd(pTime, bma_njNewStr("msec"),
	               bma_njNewSigned((bma_intmax_t)pProfileTime->msec));
	bma_njObjAppnd(pRoot, bma_njNewStr("version"), bma_njNewSigned(2));
	bma_njObjAppnd(pRoot, bma_njNewStr("profile_mtime"), pTime);
	bma_njObjAppnd(pRoot, bma_njNewStr("objext"), bma_njNewStr(pObjExt));
	bma_FlNmSet_each(pSources, (bma_each_t)&bma_bldAppendStateSource, pSourcesArray);
	for (i = 0; i < BmaHdrDepVec_getSz(pHdrDeps); ++i) {
		BmaHdrDep *pDep = BmaHdrDepVec_at(pHdrDeps, i);
		bma_NjNode *pEntry = bma_njNewObj();
		bma_NjNode *pSourceArray = bma_njNewArr();
		bma_FlNmSet_each(&pDep->sources, (bma_each_t)&bma_bldAppendStateSource,
		                 pSourceArray);
		bma_njObjAppnd(pEntry, bma_njNewStr(pDep->pHeader), pSourceArray);
		bma_njArrAppnd(pHdrDepsArray, pEntry);
	}
	for (i = 0; i < BmaUnresolvedVec_getSz(pUnresolved); ++i) {
		BmaUnresolved *pEntry = BmaUnresolvedVec_at(pUnresolved, i);
		bma_NjNode *pNode = bma_njNewObj();
		bma_njObjAppnd(pNode, bma_njNewStr("source"), bma_njNewStr(pEntry->pSource));
		bma_njObjAppnd(pNode, bma_njNewStr("including_file"),
		               bma_njNewStr(pEntry->pIncludingFile));
		bma_njObjAppnd(pNode, bma_njNewStr("include"), bma_njNewStr(pEntry->pInclude));
		bma_njObjAppnd(pNode, bma_njNewStr("kind"), bma_njNewStr(pEntry->pKind));
		bma_njArrAppnd(pUnresolvedArray, pNode);
	}
	bma_njObjAppnd(pRoot, bma_njNewStr("srces"), pSourcesArray);
	bma_njObjAppnd(pRoot, bma_njNewStr("hdrdeps"), pHdrDepsArray);
	bma_njObjAppnd(pRoot, bma_njNewStr("unresolved"), pUnresolvedArray);
	bma_njToStr_ext(&content, pRoot, BMA_NJ_DIALECT_NJ, BMA_TRUE, "\t");
	pFile = bma_fopen_wrt(pPath);
	if (pFile == NULL) goto out;
	written = fwrite(bma_StrBldr_getStr(&content), 1U,
	                 bma_StrBldr_getSz(&content), pFile);
	result = written == bma_StrBldr_getSz(&content);
	if (fclose(pFile) != 0) result = BMA_FALSE;
	pFile = NULL;
out:
	if (pFile != NULL) (void)fclose(pFile);
	if (!result) fprintf(stderr, "Could not write build state '%s'.\n", pPath);
	bma_StrBldr_dtor(&content, NULL);
	bma_njDelete(pRoot);
	return result;
}

bma_bool_t bma_bldGnuRspQuote(bma_StrBldr *pDst, bma_Cmdsl *pCmdsl,
                              void *pUserData, const bma_StrBldr *pParams,
                              size_t numParams) {
	const char *p;
	(void)pCmdsl;
	(void)pUserData;
	if (numParams != 1U) {
		bma_StrBldr_appndStr(pDst, "rspquote_gnu requires one argument");
		return BMA_FALSE;
	}
	bma_StrBldr_appndChr(pDst, '"', 1U);
	for (p = bma_StrBldr_getStr(&pParams[0]); *p != '\0'; ++p) {
		if (*p == '\\' || *p == '"') bma_StrBldr_appndChr(pDst, '\\', 1U);
		bma_StrBldr_appndChr(pDst, *p, 1U);
	}
	bma_StrBldr_appndChr(pDst, '"', 1U);
	return BMA_TRUE;
}

bma_bool_t bma_bldMsvcRspQuote(bma_StrBldr *pDst, bma_Cmdsl *pCmdsl,
                               void *pUserData, const bma_StrBldr *pParams,
                               size_t numParams) {
	const char *p;
	size_t slashes;
	(void)pCmdsl;
	(void)pUserData;
	if (numParams != 1U) {
		bma_StrBldr_appndStr(pDst, "rspquote_msvc requires one argument");
		return BMA_FALSE;
	}
	p = bma_StrBldr_getStr(&pParams[0]);
	bma_StrBldr_appndChr(pDst, '"', 1U);
	while (*p != '\0') {
		slashes = 0U;
		while (*p == '\\') { ++slashes; ++p; }
		if (*p == '"' || *p == '\0') {
			bma_StrBldr_appndChr(pDst, '\\', slashes * 2U);
			if (*p == '"') bma_StrBldr_appndChr(pDst, '\\', 1U);
		}
		else bma_StrBldr_appndChr(pDst, '\\', slashes);
		if (*p != '\0') bma_StrBldr_appndChr(pDst, *p++, 1U);
	}
	bma_StrBldr_appndChr(pDst, '"', 1U);
	return BMA_TRUE;
}

bma_bool_t bma_bldEvalTemplate(const char *pTemplate, const char *pVarName,
                                const char *pVarValue, bma_StrBldr *pOut) {
	bma_bool_t result = BMA_FALSE;
	bma_Cmdsl cmdsl;
	bma_CmdslFuncWthUsrData func;
	bma_StrBldr error;
	bma_Cmdsl_ctor(&cmdsl);
	bma_StrBldr_ctor(&error);
	memset(&func, 0, sizeof(func));
	func.pFunc = &bma_bldGnuRspQuote;
	if (!bma_Cmdsl_addFunc(&cmdsl, "rspquote_gnu", &func)) {
		fprintf(stderr, "Could not register GNU response-file quoting function.\n");
		goto out;
	}
	func.pFunc = &bma_bldMsvcRspQuote;
	if (!bma_Cmdsl_addFunc(&cmdsl, "rspquote_msvc", &func)) {
		fprintf(stderr, "Could not register MSVC response-file quoting function.\n");
		goto out;
	}
	if (pVarName != NULL &&
	    !bma_Cmdsl_setVar(&cmdsl, pVarName, pVarValue)) goto out;
	if (!bma_Cmdsl_parseStr_ext(&cmdsl, pTemplate, &error)) {
		fprintf(stderr, "Invalid response-file template: %s\n",
		        bma_StrBldr_getStr(&error));
		goto out;
	}
	if (!bma_Cmdsl_eval(&cmdsl, pOut)) {
		fprintf(stderr, "Could not evaluate response-file template: %s\n",
		        bma_StrBldr_getStr(pOut));
		goto out;
	}
	result = BMA_TRUE;
out:
	bma_StrBldr_dtor(&error, NULL);
	bma_Cmdsl_dtor(&cmdsl, NULL);
	return result;
}

bma_bool_t bma_bldCmdArg(bma_StrBldr *pDst, bma_Cmdsl *pCmdsl,
                          void *pUserData, const bma_StrBldr *pParams,
                          size_t numParams) {
	BmaBldArg *pArg = (BmaBldArg*)pUserData;
	(void)pCmdsl;
	(void)pParams;
	if (numParams != 0U) {
		bma_StrBldr_appndStr(pDst, "Build template functions take no arguments");
		return BMA_FALSE;
	}
	*pArg->pUsed |= pArg->flag;
	if (pArg->flag == BMA_BLD_ARG_RSP) {
		bma_StrBldr rspArgument;
		bma_StrBldr_ctor(&rspArgument);
		if (pArg->pTemplate == NULL ||
		    !bma_bldEvalTemplate(pArg->pTemplate, "RSP_FILE",
		                         pArg->pValue, &rspArgument)) {
			bma_StrBldr_dtor(&rspArgument, NULL);
			bma_StrBldr_appndStr(pDst, "Invalid response-file argument template");
			return BMA_FALSE;
		}
		bma_procAppndArg(pDst, bma_StrBldr_getStr(&rspArgument));
		bma_StrBldr_dtor(&rspArgument, NULL);
	}
	else if (pArg->flag == BMA_BLD_ARG_INCS && pArg->pValue != NULL) {
		bma_StrBldr_appndStr(pDst, pArg->pValue);
	}
	else if (pArg->pValue != NULL) {
		bma_procAppndArg(pDst, pArg->pValue);
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldRunCmd(const char *pTemplate, const char *pSrc,
                          const char *pObj, const char *pExe,
                          const char *pInc, const char *pRsp,
                          const char *pRspArgTemplate,
                          unsigned int required, bma_Env *pEnv) {
	bma_bool_t result = BMA_FALSE;
	bma_Cmdsl cmdsl;
	bma_CmdslFuncWthUsrData func;
	bma_StrBldr command, output, error;
	unsigned int used = 0U;
	BmaBldArg args[5];
	const char *names[] = { "src", "obj", "exe", "incs", "rsp" };
	size_t i;
	int exitCode;
	args[0].pValue = pSrc; args[0].pTemplate = NULL; args[0].flag = BMA_BLD_ARG_SRC;
	args[1].pValue = pObj; args[1].pTemplate = NULL; args[1].flag = BMA_BLD_ARG_OBJ;
	args[2].pValue = pExe; args[2].pTemplate = NULL; args[2].flag = BMA_BLD_ARG_EXE;
	args[3].pValue = pInc; args[3].pTemplate = NULL; args[3].flag = BMA_BLD_ARG_INCS;
	args[4].pValue = pRsp; args[4].pTemplate = pRspArgTemplate; args[4].flag = BMA_BLD_ARG_RSP;
	bma_Cmdsl_ctor(&cmdsl);
	bma_StrBldr_ctor(&command);
	bma_StrBldr_ctor(&output);
	bma_StrBldr_ctor(&error);
	memset(&func, 0, sizeof(func));
	func.pFunc = &bma_bldCmdArg;
	for (i = 0; i < bma_ary_sz(args); ++i) {
		BmaBldArg *pArg = bma_malloc_d(BmaBldArg);
		args[i].pUsed = &used;
		*pArg = args[i];
		func.pUserData = pArg;
		if (!bma_Cmdsl_addFunc(&cmdsl, names[i], &func)) {
			bma_free(pArg);
			fprintf(stderr, "Could not register build template function '%s'.\n", names[i]);
			goto out;
		}
	}
	if (!bma_Cmdsl_parseStr_ext(&cmdsl, pTemplate, &error)) {
		fprintf(stderr, "Invalid build template: %s\n", bma_StrBldr_getStr(&error));
		goto out;
	}
	if (!bma_Cmdsl_eval(&cmdsl, &command)) {
		fprintf(stderr, "Could not evaluate build template: %s\n",
		        bma_StrBldr_getStr(&command));
		goto out;
	}
	if ((used & required) != required) {
		fprintf(stderr, "Build template is missing a required path function.\n");
		goto out;
	}
	printf("%s\n", bma_StrBldr_getStr(&command));
	fflush(stdout);
	if (!bma_runCmd_ext(bma_StrBldr_getStr(&command), &exitCode, &output, pEnv)) {
		fprintf(stderr, "Could not run command: %s\n%s",
		        bma_StrBldr_getStr(&command), bma_StrBldr_getStr(&output));
		goto out;
	}
	if (bma_StrBldr_getSz(&output) != 0U)
		fprintf(stderr, "%s", bma_StrBldr_getStr(&output));
	if (exitCode != 0) {
		fprintf(stderr, "Command exited with code %d.\n", exitCode);
		goto out;
	}
	result = BMA_TRUE;
out:
	bma_StrBldr_dtor(&error, NULL);
	bma_StrBldr_dtor(&output, NULL);
	bma_StrBldr_dtor(&command, NULL);
	bma_Cmdsl_dtor(&cmdsl, NULL);
	return result;
}

int bma_bldPathCompare(const void *pLhs, const void *pRhs) {
	const char *const *ppLhs = (const char *const*)pLhs;
	const char *const *ppRhs = (const char *const*)pRhs;
	return strcmp(*ppLhs, *ppRhs);
}

void bma_bldAppendPath(void *pCurrentElement, void *pUserData) {
	char **ppPath = (char**)pCurrentElement;
	BmaPathVec *pPaths = (BmaPathVec*)pUserData;
	bma_bldPathVecAdd(pPaths, *ppPath);
}

bma_bool_t bma_bldWriteResponseFile(bma_NjNode *pProfile,
                                     const char *pBuildDir,
                                     const char *pProject,
                                     const char *pObjExt,
                                     bma_FlNmSet *pSources,
                                     const char *pRspPath,
                                     bma_StrBldr *pRspArgTemplate) {
	bma_bool_t result = BMA_FALSE;
	bma_StrBldr objTemplate, content, objectPath, line;
	bma_NjNode *pEncoding = bma_njGet(pProfile, "rspenc");
	BmaPathVec paths;
	size_t i;
	bma_StrBldr_ctor(&objTemplate);
	bma_StrBldr_ctor(&content);
	bma_StrBldr_ctor(&objectPath);
	bma_StrBldr_ctor(&line);
	BmaPathVec_ctor(&paths);
	if (pEncoding != NULL &&
	    (pEncoding->type != BMA_NJ_NODE_TYPE_STR ||
	     (strcmp(pEncoding->value.p, "utf8") != 0 &&
	      strcmp(pEncoding->value.p, "utf16le") != 0))) {
		fprintf(stderr, "Profile rspenc must be 'utf8' or 'utf16le'.\n");
		goto out;
	}
	if (!bma_njGetString(pRspArgTemplate, pProfile, "rspargtmplt") ||
	    !bma_njGetString(&objTemplate, pProfile, "rspobjtmplt") ||
	    bma_StrBldr_getSz(pRspArgTemplate) == 0U ||
	    bma_StrBldr_getSz(&objTemplate) == 0U) {
		fprintf(stderr, "Profile must define rspargtmplt and rspobjtmplt.\n");
		goto out;
	}
	bma_FlNmSet_each(pSources, (bma_each_t)&bma_bldAppendPath, &paths);
	qsort(BmaPathVec_getData(&paths), BmaPathVec_getSz(&paths),
	      sizeof(char*), &bma_bldPathCompare);
	for (i = 0; i < BmaPathVec_getSz(&paths); ++i) {
		char **ppSource = BmaPathVec_at(&paths, i);
		bma_StrBldr_clear(&objectPath);
		bma_StrBldr_clear(&line);
		if (!bma_bldGetObjectPath(&objectPath, pBuildDir, *ppSource,
		                          pProject, pObjExt) ||
		    !bma_bldEvalTemplate(bma_StrBldr_getStr(&objTemplate), "OBJ",
		                         bma_StrBldr_getStr(&objectPath), &line)) goto out;
		bma_StrBldr_appndStr(&content, bma_StrBldr_getStr(&line));
		bma_StrBldr_appndChr(&content, '\n', 1U);
	}
	if (pEncoding != NULL && strcmp(pEncoding->value.p, "utf16le") == 0) {
#if BMA_IS_WINDOWS
		bma_Utf16StrBldr wide;
		bma_bool_t wrote;
		bma_Utf16StrBldr_ctor(&wide);
		bma_Utf16StrBldr_appndUtf16Str(&wide, L"\xFEFF");
		bma_Utf16StrBldr_appndStr(&wide, bma_StrBldr_getStr(&content));
		wrote = bma_wrtFile(pRspPath, (const char*)bma_Utf16StrBldr_getUtf16Str(&wide),
		                    bma_Utf16StrBldr_getSz(&wide) * sizeof(wchar_t));
		bma_Utf16StrBldr_dtor(&wide, NULL);
		if (!wrote) {
			fprintf(stderr, "Could not write response file '%s'.\n", pRspPath);
			goto out;
		}
#else
		fprintf(stderr, "UTF-16LE response files are currently supported only on Windows.\n");
		goto out;
#endif
	}
	else if (!bma_wrtFile(pRspPath, bma_StrBldr_getStr(&content),
	                      bma_StrBldr_getSz(&content))) {
		fprintf(stderr, "Could not write response file '%s'.\n",
		        pRspPath);
		goto out;
	}
	result = BMA_TRUE;
out:
	BmaPathVec_dtor(&paths, NULL);
	bma_StrBldr_dtor(&line, NULL);
	bma_StrBldr_dtor(&objectPath, NULL);
	bma_StrBldr_dtor(&content, NULL);
	bma_StrBldr_dtor(&objTemplate, NULL);
	return result;
}

bma_bool_t bma_bldMakeSortedPaths(bma_FlNmSet *pSet, BmaPathVec *pOut) {
	bma_FlNmSet_each(pSet, (bma_each_t)&bma_bldAppendPath, pOut);
	qsort(BmaPathVec_getData(pOut), BmaPathVec_getSz(pOut),
	      sizeof(char*), &bma_bldPathCompare);
	return BMA_TRUE;
}

bma_bool_t bma_bldGetMainSource(bma_FlNmSet *pSources, const char *pProject,
                                 bma_StrBldr *pOut, bma_bool_t *pIsCxx) {
	bma_StrBldr candidate;
	const char *extensions[] = { ".c", ".cpp", ".cc", ".cxx" };
	size_t i;
	bma_StrBldr_ctor(&candidate);
	for (i = 0; i < bma_ary_sz(extensions); ++i) {
		bma_StrBldr_clear(&candidate);
		bma_StrBldr_appndStr(&candidate, pProject);
		bma_entrPth(&candidate, "main");
		bma_StrBldr_appndStr(&candidate, extensions[i]);
		if (bma_bldSetContains(pSources, bma_StrBldr_getStr(&candidate))) {
			if (bma_StrBldr_getSz(pOut) != 0U) {
				fprintf(stderr, "Project must contain exactly one main C or C++ source.\n");
				bma_StrBldr_dtor(&candidate, NULL);
				return BMA_FALSE;
			}
			bma_StrBldr_appndStr(pOut, bma_StrBldr_getStr(&candidate));
			*pIsCxx = i != 0U;
		}
	}
	bma_StrBldr_dtor(&candidate, NULL);
	if (bma_StrBldr_getSz(pOut) == 0U) {
		fprintf(stderr, "Expected main.c or a C++ main source in src/%s/.\n", pProject);
		return BMA_FALSE;
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldSourceSupported(BmaPathVec *pSources) {
	size_t i;
	for (i = 0; i < BmaPathVec_getSz(pSources); ++i) {
		char **ppPath = BmaPathVec_at(pSources, i);
		if (!bma_bldIsSource(*ppPath)) {
			fprintf(stderr, "Assembly source '%s' is not supported yet.\n", *ppPath);
			return BMA_FALSE;
		}
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldValidateSourcePaths(BmaPathVec *pSources,
                                       const char *pProject,
                                       const char *pBuildDir,
                                       const char *pObjExt,
                                       const char *pExePath,
                                       const char *pStatePath,
                                       const char *pRspPath) {
	bma_FlNmSet objects;
	bma_StrBldr object;
	size_t i;
	bma_bool_t result = BMA_FALSE;
	bma_FlNmSet_ctor(&objects);
	bma_StrBldr_ctor(&object);
	for (i = 0; i < BmaPathVec_getSz(pSources); ++i) {
		char **ppSource = BmaPathVec_at(pSources, i);
		if (!bma_bldSafeSourcePath(*ppSource, pProject) ||
		    !bma_bldGetObjectPath(&object, pBuildDir, *ppSource, pProject, pObjExt)) {
			fprintf(stderr, "Invalid source path '%s'.\n", *ppSource);
			goto out;
		}
		if (bma_bldPathEq(bma_StrBldr_getStr(&object), pExePath) ||
		    bma_bldPathEq(bma_StrBldr_getStr(&object), pStatePath) ||
		    bma_bldPathEq(bma_StrBldr_getStr(&object), pRspPath)) {
			fprintf(stderr, "Object path '%s' conflicts with another build output.\n",
			        bma_StrBldr_getStr(&object));
			goto out;
		}
		if (bma_bldSetContains(&objects, bma_StrBldr_getStr(&object))) {
			fprintf(stderr, "Multiple sources map to object '%s'.\n",
			        bma_StrBldr_getStr(&object));
			goto out;
		}
		if (!bma_bldSetAdd(&objects, bma_StrBldr_getStr(&object))) goto out;
	}
	result = BMA_TRUE;
out:
	bma_StrBldr_dtor(&object, NULL);
	bma_FlNmSet_dtor(&objects, NULL);
	return result;
}

bma_bool_t bma_bldGetNeedsCompile(const char *pSource,
                                  const char *pSourcePath,
                                  const char *pObjectPath,
                                  bma_FlNmSet *pNeedsCompile,
                                  BmaHdrDepVec *pHdrDeps,
                                  bma_FlNmSet *pMacroSources,
                                  bma_bool_t fullBuild,
                                  bma_bool_t dependencyChanged,
                                  bma_bool_t *pOutNeedsCompile) {
	bma_FlTm objectTime, sourceTime, headerTime;
	size_t i;
	*pOutNeedsCompile = fullBuild ||
	                    bma_bldSetContains(pNeedsCompile, pSource) ||
	                    dependencyChanged ||
	                    bma_bldSetContains(pMacroSources, pSource);
	if (*pOutNeedsCompile) return BMA_TRUE;
	if (!bma_getFlTm(pObjectPath, &objectTime)) {
		*pOutNeedsCompile = BMA_TRUE;
		return BMA_TRUE;
	}
	if (!bma_getFlTm(pSourcePath, &sourceTime)) {
		fprintf(stderr, "Could not read source timestamp for '%s'.\n", pSourcePath);
		return BMA_FALSE;
	}
	if (bma_bldTimeNotBefore(&sourceTime, &objectTime)) {
		*pOutNeedsCompile = BMA_TRUE;
		return BMA_TRUE;
	}
	for (i = 0; i < BmaHdrDepVec_getSz(pHdrDeps); ++i) {
		BmaHdrDep *pDep = BmaHdrDepVec_at(pHdrDeps, i);
		if (!bma_bldSetContains(&pDep->sources, pSource)) continue;
		if (!bma_getFlTm(pDep->pHeader, &headerTime)) {
			fprintf(stderr, "Could not read header timestamp for '%s'.\n", pDep->pHeader);
			return BMA_FALSE;
		}
		if (bma_bldTimeNotBefore(&headerTime, &objectTime)) {
			*pOutNeedsCompile = BMA_TRUE;
			return BMA_TRUE;
		}
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldCompileSource(const char *pSourceRel,
                                 const char *pSourceAbs,
                                 const char *pObject,
                                 const char *pCCompiler,
                                 const char *pCxxCompiler,
                                 const char *pCIncludeArgs,
                                 const char *pCxxIncludeArgs,
                                 bma_bool_t hasCIncludeArgs,
                                 bma_bool_t hasCxxIncludeArgs, bma_Env *pEnv) {
	bma_StrBldr objectDir;
	bma_bool_t result = BMA_FALSE;
	bma_bool_t isCSource = bma_bldIsCSource(pSourceRel);
	const char *pCompiler = isCSource ? pCCompiler : pCxxCompiler;
	const char *pIncludeArgs = isCSource ? pCIncludeArgs : pCxxIncludeArgs;
	bma_bool_t hasIncludeArgs = isCSource ? hasCIncludeArgs : hasCxxIncludeArgs;
	bma_StrBldr_ctor(&objectDir);
	bma_StrBldr_appndStr(&objectDir, pObject);
	bma_leavPth(&objectDir);
	if (!bma_creatDirs(bma_StrBldr_getStr(&objectDir))) {
		fprintf(stderr, "Could not create object directory '%s'.\n",
		        bma_StrBldr_getStr(&objectDir));
		goto out;
	}
	if (!bma_rmFile(pObject)) {
		fprintf(stderr, "Could not remove old object '%s'.\n", pObject);
		goto out;
	}
	if (!bma_bldRunCmd(pCompiler, pSourceAbs, pObject, NULL,
	                    hasIncludeArgs ? pIncludeArgs : NULL, NULL, NULL,
	                    BMA_BLD_ARG_SRC | BMA_BLD_ARG_OBJ |
	                    (hasIncludeArgs ? BMA_BLD_ARG_INCS : 0U), pEnv)) goto out;
	if (!bma_isFile(pObject)) {
		fprintf(stderr, "Compiler did not produce '%s'.\n", pObject);
		goto out;
	}
	result = BMA_TRUE;
out:
	bma_StrBldr_dtor(&objectDir, NULL);
	return result;
}

bma_bool_t bma_bldReadEnv(bma_NjNode *pProfile, bma_Env *pEnv, bma_bool_t *pHasEnv) {
	bma_NjNode *pVars = bma_njGet(pProfile, "env");
	size_t i;
	*pHasEnv = BMA_FALSE;
	if (pVars == NULL) return BMA_TRUE;
	if (pVars->type != BMA_NJ_NODE_TYPE_OBJ) {
		fprintf(stderr, "Profile env must be an object of string values.\n");
		return BMA_FALSE;
	}
	for (i = 0; i < bma_NjNodePtrVec_getSz(&pVars->value.v); ++i) {
		bma_NjNode *pKey = *bma_NjNodePtrVec_at(&pVars->value.v, i);
		if (pKey->type != BMA_NJ_NODE_TYPE_STR || pKey->value.p[0] == '\0' ||
		    strchr(pKey->value.p, '=') != NULL || pKey->pObjectValue == NULL ||
		    pKey->pObjectValue->type != BMA_NJ_NODE_TYPE_STR) {
			fprintf(stderr, "Profile env contains an invalid name or non-string value.\n");
			return BMA_FALSE;
		}
		bma_Env_set(pEnv, pKey->value.p, pKey->pObjectValue->value.p);
	}
	*pHasEnv = BMA_TRUE;
	return BMA_TRUE;
}

bma_bool_t bma_bldProfileString(bma_StrBldr *pOut, bma_NjNode *pProfile,
                                 const char *pName, bma_bool_t required) {
	bma_NjNode *pValue = bma_njGet(pProfile, pName);
	if (pValue == NULL) {
		if (required)
			fprintf(stderr, "Profile must define string field '%s'.\n", pName);
		return required ? BMA_FALSE : BMA_TRUE;
	}
	if (pValue->type != BMA_NJ_NODE_TYPE_STR) {
		fprintf(stderr, "Profile field '%s' must be a string.\n", pName);
		return BMA_FALSE;
	}
	bma_StrBldr_appndStr(pOut, pValue->value.p);
	if (required && bma_StrBldr_getSz(pOut) == 0U) {
		fprintf(stderr, "Profile field '%s' must not be empty.\n", pName);
		return BMA_FALSE;
	}
	return BMA_TRUE;
}

bma_bool_t bma_bldProfileSuffix(bma_StrBldr *pOut, bma_NjNode *pProfile,
                                 const char *pName) {
	bma_NjNode *pValue = bma_njGet(pProfile, pName);
	const char *pSuffix;
	if (pValue == NULL || pValue->type != BMA_NJ_NODE_TYPE_STR) {
		fprintf(stderr, "Profile must define string field '%s'.\n", pName);
		return BMA_FALSE;
	}
	pSuffix = pValue->value.p;
	if (!bma_bldIsValidSuffix(pSuffix)) {
		fprintf(stderr, "Profile field '%s' must be empty or a suffix starting with '.' and contain no path separators.\n",
		        pName);
		return BMA_FALSE;
	}
	bma_StrBldr_appndStr(pOut, pSuffix);
	return BMA_TRUE;
}

BMA_DEF bma_bool_t bma_bldBuild(const char *pBuildFolder) {
	bma_bool_t result = BMA_FALSE, fullBuild = BMA_TRUE;
	bma_bool_t stateInvalidated = BMA_FALSE;
	bma_bool_t isCxxMain = BMA_FALSE;
	bma_bool_t hasCIncludeArgs = BMA_FALSE, hasCxxIncludeArgs = BMA_FALSE;
	bma_bool_t hasCSource = BMA_FALSE, hasCxxSource = BMA_FALSE;
	bma_bool_t shouldLink = BMA_FALSE;
	bma_bool_t msvcIncludes = BMA_FALSE;
	bma_bool_t hasEnv = BMA_FALSE;
	bma_Env env;
	bma_StrBldr profilePath, cwd, srcRoot, project, tuple, buildDir, statePath;
	bma_StrBldr mainSource, mainAbs, exePath, includePath, includeArgC, includeArgCxx;
	bma_StrBldr cCompiler, cxxCompiler, cLinker, cxxLinker, rspPath, rspArgTemplate;
	bma_StrBldr exeExt, objExt, oldObjExt, rspFile;
	bma_FlNmSet sources, oldSources, addedSources, removedSources, needsCompile;
	bma_FlNmSet visited, macroSources;
	BmaHdrDepVec oldHdrDeps, hdrDeps;
	BmaUnresolvedVec oldUnresolved, unresolved;
	BmaPathVec sortedSources, removedPaths, cSystemPaths, cxxSystemPaths;
	BmaPathVec cUserPaths, cxxUserPaths, includeStack;
	bma_NjNode *pProfile = NULL;
	bma_FlTm profileTime, savedProfileTime;
	size_t i;
	bma_Env_ctor(&env);
	bma_Env_rdFrmOs(&env);
	bma_StrBldr_ctor(&profilePath);
	bma_StrBldr_ctor(&cwd);
	bma_StrBldr_ctor(&srcRoot);
	bma_StrBldr_ctor(&project);
	bma_StrBldr_ctor(&tuple);
	bma_StrBldr_ctor(&buildDir);
	bma_StrBldr_ctor(&statePath);
	bma_StrBldr_ctor(&mainSource);
	bma_StrBldr_ctor(&mainAbs);
	bma_StrBldr_ctor(&exePath);
	bma_StrBldr_ctor(&includePath);
	bma_StrBldr_ctor(&includeArgC);
	bma_StrBldr_ctor(&includeArgCxx);
	bma_StrBldr_ctor(&cCompiler);
	bma_StrBldr_ctor(&cxxCompiler);
	bma_StrBldr_ctor(&cLinker);
	bma_StrBldr_ctor(&cxxLinker);
	bma_StrBldr_ctor(&rspPath);
	bma_StrBldr_ctor(&rspArgTemplate);
	bma_StrBldr_ctor(&exeExt);
	bma_StrBldr_ctor(&objExt);
	bma_StrBldr_ctor(&oldObjExt);
	bma_StrBldr_ctor(&rspFile);
	bma_FlNmSet_ctor(&sources);
	bma_FlNmSet_ctor(&oldSources);
	bma_FlNmSet_ctor(&addedSources);
	bma_FlNmSet_ctor(&removedSources);
	bma_FlNmSet_ctor(&needsCompile);
	bma_FlNmSet_ctor(&visited);
	bma_FlNmSet_ctor(&macroSources);
	BmaHdrDepVec_ctor(&oldHdrDeps);
	BmaHdrDepVec_ctor(&hdrDeps);
	BmaUnresolvedVec_ctor(&oldUnresolved);
	BmaUnresolvedVec_ctor(&unresolved);
	BmaPathVec_ctor(&sortedSources);
	BmaPathVec_ctor(&removedPaths);
	BmaPathVec_ctor(&cSystemPaths);
	BmaPathVec_ctor(&cxxSystemPaths);
	BmaPathVec_ctor(&cUserPaths);
	BmaPathVec_ctor(&cxxUserPaths);
	BmaPathVec_ctor(&includeStack);

	if (!bma_getHomeDir(&profilePath)) {
		fprintf(stderr, "Could not determine home directory.\n");
		goto out;
	}
	bma_entrPth(&profilePath, ".bauma");
	bma_entrPth(&profilePath, "dflt_dbg_prfl.nj");
	pProfile = bma_rdNjFile(bma_StrBldr_getStr(&profilePath));
	if (pProfile == NULL) goto out;
	if (bma_njGet(pProfile, "rspencoding") != NULL) {
		fprintf(stderr, "Profile field rspencoding was renamed to rspenc.\n");
		goto out;
	}
	if (!bma_bldReadEnv(pProfile, &env, &hasEnv)) goto out;
	if (bma_njGet(pProfile, "include_style") != NULL ||
	    bma_njGet(pProfile, "rsp_arg_template") != NULL ||
	    bma_njGet(pProfile, "rsp_file") != NULL ||
	    bma_njGet(pProfile, "rsp_obj_template") != NULL) {
		fprintf(stderr, "Profile fields were renamed: include_style to incstyle, "
		                "rsp_arg_template to rspargtmplt, rsp_file to rspfl, "
		                "and rsp_obj_template to rspobjtmplt.\n");
		goto out;
	}
	{
		bma_NjNode *pStyle = bma_njGet(pProfile, "incstyle");
		if (pStyle == NULL || pStyle->type != BMA_NJ_NODE_TYPE_STR ||
		    (strcmp(pStyle->value.p, "gcc") != 0 &&
		     strcmp(pStyle->value.p, "msvc") != 0)) {
			fprintf(stderr, "Profile incstyle must be 'gcc' or 'msvc'.\n");
			goto out;
		}
		msvcIncludes = strcmp(pStyle->value.p, "msvc") == 0;
	}
	if (!bma_bldProfileSuffix(&exeExt, pProfile, "exeext") ||
	    !bma_bldProfileSuffix(&objExt, pProfile, "objext") ||
	    !bma_bldProfileString(&rspFile, pProfile, "rspfl", BMA_TRUE)) goto out;
	if (strchr(bma_StrBldr_getStr(&rspFile), '/') != NULL ||
	    strchr(bma_StrBldr_getStr(&rspFile), '\\') != NULL ||
	    strcmp(bma_StrBldr_getStr(&rspFile), ".") == 0 ||
	    strcmp(bma_StrBldr_getStr(&rspFile), "..") == 0) {
		fprintf(stderr, "Profile rspfl must be a file name, not a path.\n");
		goto out;
	}
	if (!bma_bldGetTargetTuple(pProfile, &tuple)) {
		fprintf(stderr, "Invalid target tuple (cpu, vendor, os, abi, build) in profile.\n");
		goto out;
	}
	if (!bma_bldProfileString(&cCompiler, pProfile, "c", BMA_FALSE) ||
	    !bma_bldProfileString(&cLinker, pProfile, "lnk", BMA_FALSE) ||
	    !bma_bldProfileString(&cxxCompiler, pProfile, "cxx", BMA_FALSE) ||
	    !bma_bldProfileString(&cxxLinker, pProfile, "lnkxx", BMA_FALSE)) goto out;
	if (!bma_getCwd(&cwd)) {
		fprintf(stderr, "Could not determine current working directory.\n");
		goto out;
	}
	bma_StrBldr_appndStr(&srcRoot, bma_StrBldr_getStr(&cwd));
	bma_entrPth(&srcRoot, "src");
	if (!bma_isDir(bma_StrBldr_getStr(&srcRoot))) {
		fprintf(stderr, "'src/' subdirectory not found.\n");
		goto out;
	}
	if (!bma_bldGetProjectName(&project, bma_StrBldr_getStr(&srcRoot))) {
		fprintf(stderr, "Expected exactly one project directory in 'src/'.\n");
		goto out;
	}
	if (!bma_bldIsVldName(bma_StrBldr_getStr(&project))) {
		fprintf(stderr, "'%s' is not a valid project name; use [A-Za-z0-9_-].\n",
		        bma_StrBldr_getStr(&project));
		goto out;
	}
	if (!bma_scnFrFles(bma_StrBldr_getStr(&srcRoot), &sources, BMA_TRUE,
	                    &bma_bldFilterSource, NULL) ||
	    bma_FlNmSet_getSz(&sources) == 0U) {
		fprintf(stderr, "No C or C++ source files found under 'src/'.\n");
		goto out;
	}
	bma_bldMakeSortedPaths(&sources, &sortedSources);
	if (!bma_bldSourceSupported(&sortedSources) ||
	    !bma_bldGetMainSource(&sources, bma_StrBldr_getStr(&project),
	                          &mainSource, &isCxxMain)) goto out;
	for (i = 0; i < BmaPathVec_getSz(&sortedSources); ++i) {
		char **ppSource = BmaPathVec_at(&sortedSources, i);
		if (bma_bldIsCSource(*ppSource)) hasCSource = BMA_TRUE;
		else if (bma_bldIsCxxSource(*ppSource)) hasCxxSource = BMA_TRUE;
	}
	if ((hasCSource && bma_StrBldr_getSz(&cCompiler) == 0U) ||
	    (!isCxxMain && bma_StrBldr_getSz(&cLinker) == 0U)) {
		fprintf(stderr, "C sources and a C main require profile fields 'c' and 'lnk'.\n");
		goto out;
	}
	if (!isCxxMain && hasCxxSource) {
		fprintf(stderr, "A C main cannot be linked with C++ sources; use a C++ main source.\n");
		goto out;
	}
	if ((hasCxxSource && bma_StrBldr_getSz(&cxxCompiler) == 0U) ||
	    (isCxxMain && bma_StrBldr_getSz(&cxxLinker) == 0U)) {
		fprintf(stderr, "C++ sources/main require profile fields 'cxx' and 'lnkxx'.\n");
		goto out;
	}
	if (!bma_bldFullPath(&srcRoot, bma_StrBldr_getStr(&srcRoot)) ||
	    !bma_bldMakeAbsSource(&mainAbs, bma_StrBldr_getStr(&srcRoot),
	                          bma_StrBldr_getStr(&mainSource))) {
		fprintf(stderr, "Could not resolve project source paths.\n");
		goto out;
	}
	if (pBuildFolder != NULL && pBuildFolder[0] != '\0') {
		bma_StrBldr_appndStr(&buildDir, pBuildFolder);
		if (!bma_bldIsAbsPath(bma_StrBldr_getStr(&buildDir))) {
			bma_StrBldr tmp;
			bma_StrBldr_ctor(&tmp);
			bma_StrBldr_appndStr(&tmp, bma_StrBldr_getStr(&cwd));
			bma_entrPth(&tmp, bma_StrBldr_getStr(&buildDir));
			bma_StrBldr_clear(&buildDir);
			bma_StrBldr_appndStr(&buildDir, bma_StrBldr_getStr(&tmp));
			bma_StrBldr_dtor(&tmp, NULL);
		}
	}
	else {
		bma_StrBldr_appndStr(&buildDir, bma_StrBldr_getStr(&cwd));
		bma_entrPth(&buildDir, BMA_BLD_FLDR_NAME);
		bma_entrPth(&buildDir, bma_StrBldr_getStr(&tuple));
	}
	if (!bma_creatDirs(bma_StrBldr_getStr(&buildDir))) {
		fprintf(stderr, "Could not create build directory '%s'.\n",
		        bma_StrBldr_getStr(&buildDir));
		goto out;
	}
	if (!bma_bldFullPath(&buildDir, bma_StrBldr_getStr(&buildDir))) {
		fprintf(stderr, "Could not resolve build directory paths.\n");
		goto out;
	}
	bma_StrBldr_appndStr(&statePath, bma_StrBldr_getStr(&buildDir));
	bma_entrPth(&statePath, BMA_BLDINFO_FL_NAME);
	bma_StrBldr_appndStr(&exePath, bma_StrBldr_getStr(&buildDir));
	bma_entrPth(&exePath, bma_StrBldr_getStr(&project));
	bma_StrBldr_appndStr(&exePath, bma_StrBldr_getStr(&exeExt));
	bma_StrBldr_appndStr(&rspPath, bma_StrBldr_getStr(&buildDir));
	bma_entrPth(&rspPath, bma_StrBldr_getStr(&rspFile));
	if (bma_bldPathEq(bma_StrBldr_getStr(&exePath), bma_StrBldr_getStr(&statePath)) ||
	    bma_bldPathEq(bma_StrBldr_getStr(&exePath), bma_StrBldr_getStr(&rspPath)) ||
	    bma_bldPathEq(bma_StrBldr_getStr(&statePath), bma_StrBldr_getStr(&rspPath))) {
		fprintf(stderr, "Executable, build state, and response file paths must be distinct.\n");
		goto out;
	}
	if (!bma_getFlTm(bma_StrBldr_getStr(&profilePath), &profileTime)) {
		fprintf(stderr, "Could not read profile timestamp '%s'.\n",
		        bma_StrBldr_getStr(&profilePath));
		goto out;
	}
	if (bma_isFile(bma_StrBldr_getStr(&statePath))) {
		if (bma_bldLoadState(bma_StrBldr_getStr(&statePath), &oldSources,
		                     &oldHdrDeps, &oldUnresolved, &savedProfileTime,
		                     &oldObjExt)) {
			fullBuild = !bma_bldTimeEq(&profileTime, &savedProfileTime) ||
			            strcmp(bma_StrBldr_getStr(&objExt), bma_StrBldr_getStr(&oldObjExt)) != 0;
		}
		else {
			fprintf(stderr, "Ignoring invalid build state; performing a full build.\n");
			bma_FlNmSet_clear(&oldSources);
			BmaHdrDepVec_clear(&oldHdrDeps);
			BmaUnresolvedVec_clear(&oldUnresolved);
		}
	}
	bma_bldMakeSortedPaths(&oldSources, &removedPaths);
	if (!bma_bldValidateSourcePaths(&removedPaths, bma_StrBldr_getStr(&project),
	                                bma_StrBldr_getStr(&buildDir),
	                                bma_StrBldr_getStr(&oldObjExt), bma_StrBldr_getStr(&exePath),
	                                bma_StrBldr_getStr(&statePath), bma_StrBldr_getStr(&rspPath))) {
		fprintf(stderr, "Ignoring invalid build state; performing a full build.\n");
		bma_FlNmSet_clear(&oldSources);
		BmaHdrDepVec_clear(&oldHdrDeps);
		BmaUnresolvedVec_clear(&oldUnresolved);
		fullBuild = BMA_TRUE;
	}
	BmaPathVec_clear(&removedPaths);
	if (!bma_bldValidateSourcePaths(&sortedSources, bma_StrBldr_getStr(&project),
	                                bma_StrBldr_getStr(&buildDir),
	                                bma_StrBldr_getStr(&objExt), bma_StrBldr_getStr(&exePath),
	                                bma_StrBldr_getStr(&statePath), bma_StrBldr_getStr(&rspPath))) goto out;
	/* Invalidate before changing outputs so an interrupted build cannot reuse old state. */
	if (!bma_rmFile(bma_StrBldr_getStr(&statePath))) {
		fprintf(stderr, "Could not invalidate build state '%s'.\n",
		        bma_StrBldr_getStr(&statePath));
		goto out;
	}
	stateInvalidated = BMA_TRUE;
	if (!bma_bldReadProfilePaths(pProfile, "csysinc", &cSystemPaths) ||
	    !bma_bldReadProfilePaths(pProfile, "cxxsysinc", &cxxSystemPaths)) goto out;
	if (!bma_bldReadProfilePaths(pProfile, "cinc", &cUserPaths) ||
	    !bma_bldReadProfilePaths(pProfile, "cxxinc", &cxxUserPaths)) goto out;
	bma_StrBldr_appndStr(&includePath, bma_StrBldr_getStr(&cwd));
	bma_entrPth(&includePath, "include");
	if (bma_isDir(bma_StrBldr_getStr(&includePath))) {
		bma_StrBldr fullInclude;
		bma_StrBldr_ctor(&fullInclude);
		if (!bma_bldFullPath(&fullInclude, bma_StrBldr_getStr(&includePath))) {
			bma_StrBldr_dtor(&fullInclude, NULL);
			goto out;
		}
		bma_bldPathVecAdd(&cUserPaths, bma_StrBldr_getStr(&fullInclude));
		bma_bldPathVecAdd(&cxxUserPaths, bma_StrBldr_getStr(&fullInclude));
		bma_StrBldr_dtor(&fullInclude, NULL);
	}
	if (!bma_bldMakeIncludeArgs(pProfile, &cUserPaths, &includeArgC) ||
	    !bma_bldMakeIncludeArgs(pProfile, &cxxUserPaths, &includeArgCxx)) goto out;
	hasCIncludeArgs = BmaPathVec_getSz(&cUserPaths) != 0U;
	hasCxxIncludeArgs = BmaPathVec_getSz(&cxxUserPaths) != 0U;
	bma_FlNmSet_split(&oldSources, &sources, NULL, &removedSources,
	                  &addedSources, &bma_bldCopyString);
	if (bma_FlNmSet_getSz(&removedSources) != 0U ||
	    bma_FlNmSet_getSz(&addedSources) != 0U) shouldLink = BMA_TRUE;
	if (strcmp(bma_StrBldr_getStr(&objExt), bma_StrBldr_getStr(&oldObjExt)) != 0)
		bma_bldMakeSortedPaths(&oldSources, &removedPaths);
	else
		bma_bldMakeSortedPaths(&removedSources, &removedPaths);
	for (i = 0; i < BmaPathVec_getSz(&removedPaths); ++i) {
		char **ppSource = BmaPathVec_at(&removedPaths, i);
		bma_StrBldr objectPath;
		bma_StrBldr_ctor(&objectPath);
		if (!bma_bldGetObjectPath(&objectPath, bma_StrBldr_getStr(&buildDir),
		                          *ppSource, bma_StrBldr_getStr(&project),
		                          bma_StrBldr_getStr(&oldObjExt)) ||
		    !bma_rmFile(bma_StrBldr_getStr(&objectPath))) {
			fprintf(stderr, "Could not remove obsolete object for '%s'.\n", *ppSource);
			bma_StrBldr_dtor(&objectPath, NULL);
			goto out;
		}
		bma_StrBldr_dtor(&objectPath, NULL);
	}
	for (i = 0; i < BmaPathVec_getSz(&sortedSources); ++i) {
		char **ppSource = BmaPathVec_at(&sortedSources, i);
		BmaBldScanCtx scan;
		bma_StrBldr absSource;
		bma_StrBldr_ctor(&absSource);
		if (!bma_bldMakeAbsSource(&absSource, bma_StrBldr_getStr(&srcRoot),
		                          *ppSource)) {
			bma_StrBldr_dtor(&absSource, NULL);
			goto out;
		}
		scan.pSource = *ppSource;
		scan.pUserPaths = bma_bldIsCSource(*ppSource) ? &cUserPaths : &cxxUserPaths;
		scan.pSystemPaths = bma_bldIsCSource(*ppSource) ? &cSystemPaths : &cxxSystemPaths;
		scan.pHdrDeps = &hdrDeps;
		scan.pUnresolved = &unresolved;
		scan.pVisited = &visited;
		scan.pMacroSources = &macroSources;
		scan.pIncludeStack = &includeStack;
		scan.msvcIncludes = msvcIncludes;
		bma_FlNmSet_clear(&visited);
		if (!bma_bldScanFile(&scan, bma_StrBldr_getStr(&absSource), BMA_FALSE)) {
			bma_StrBldr_dtor(&absSource, NULL);
			goto out;
		}
		bma_StrBldr_dtor(&absSource, NULL);
		if ((!bma_bldSourceHdrDepsEqual(&oldHdrDeps, &hdrDeps, *ppSource) ||
		     !bma_bldSourceUnresolvedEqual(&oldUnresolved, &unresolved, *ppSource)) &&
		    !bma_bldSetAdd(&needsCompile, *ppSource)) goto out;
	}
	for (i = 0; i < BmaPathVec_getSz(&sortedSources); ++i) {
		char **ppSource = BmaPathVec_at(&sortedSources, i);
		bma_StrBldr absSource, objectPath;
		bma_bool_t compile;
		bma_StrBldr_ctor(&absSource);
		if (!bma_bldMakeAbsSource(&absSource, bma_StrBldr_getStr(&srcRoot),
		                          *ppSource)) {
			bma_StrBldr_dtor(&absSource, NULL);
			goto out;
		}
		bma_StrBldr_ctor(&objectPath);
		if (!bma_bldGetObjectPath(&objectPath, bma_StrBldr_getStr(&buildDir),
		                          *ppSource, bma_StrBldr_getStr(&project),
		                          bma_StrBldr_getStr(&objExt)) ||
		    !bma_bldGetNeedsCompile(*ppSource, bma_StrBldr_getStr(&absSource),
		                            bma_StrBldr_getStr(&objectPath), &addedSources,
		                            &hdrDeps, &macroSources, fullBuild,
		                            bma_bldSetContains(&needsCompile, *ppSource),
		                            &compile)) {
			bma_StrBldr_dtor(&objectPath, NULL);
			bma_StrBldr_dtor(&absSource, NULL);
			goto out;
		}
		if (compile) {
			if (!bma_bldCompileSource(*ppSource,
			                          bma_StrBldr_getStr(&absSource),
			                          bma_StrBldr_getStr(&objectPath),
			                          bma_StrBldr_getStr(&cCompiler),
			                          bma_StrBldr_getStr(&cxxCompiler),
			                          bma_StrBldr_getStr(&includeArgC),
			                          bma_StrBldr_getStr(&includeArgCxx),
			                          hasCIncludeArgs, hasCxxIncludeArgs,
			                          hasEnv ? &env : NULL)) {
				bma_StrBldr_dtor(&objectPath, NULL);
				bma_StrBldr_dtor(&absSource, NULL);
				goto out;
			}
			shouldLink = BMA_TRUE;
		}
		bma_StrBldr_dtor(&objectPath, NULL);
		bma_StrBldr_dtor(&absSource, NULL);
	}
	if (!bma_isFile(bma_StrBldr_getStr(&exePath))) shouldLink = BMA_TRUE;
	if (!shouldLink) {
		bma_FlTm exeTime;
		if (!bma_getFlTm(bma_StrBldr_getStr(&exePath), &exeTime)) {
			fprintf(stderr, "Could not read executable timestamp '%s'.\n",
			        bma_StrBldr_getStr(&exePath));
			goto out;
		}
		for (i = 0; i < BmaPathVec_getSz(&sortedSources); ++i) {
			char **ppSource = BmaPathVec_at(&sortedSources, i);
			bma_StrBldr object;
			bma_FlTm objectTime;
			bma_StrBldr_ctor(&object);
			if (!bma_bldGetObjectPath(&object, bma_StrBldr_getStr(&buildDir),
			                          *ppSource, bma_StrBldr_getStr(&project),
			                          bma_StrBldr_getStr(&objExt)) ||
			    !bma_getFlTm(bma_StrBldr_getStr(&object), &objectTime)) {
				fprintf(stderr, "Could not read object timestamp for '%s'.\n", *ppSource);
				bma_StrBldr_dtor(&object, NULL);
				goto out;
			}
			bma_StrBldr_dtor(&object, NULL);
			if (bma_bldTimeNotBefore(&objectTime, &exeTime)) {
				shouldLink = BMA_TRUE;
				break;
			}
		}
	}
	if (shouldLink) {
		const char *pLinker = isCxxMain
			? bma_StrBldr_getStr(&cxxLinker) : bma_StrBldr_getStr(&cLinker);
		if (!bma_bldWriteResponseFile(pProfile, bma_StrBldr_getStr(&buildDir),
		                              bma_StrBldr_getStr(&project), bma_StrBldr_getStr(&objExt),
		                              &sources, bma_StrBldr_getStr(&rspPath), &rspArgTemplate)) goto out;
		if (!bma_rmFile(bma_StrBldr_getStr(&exePath))) {
			fprintf(stderr, "Could not remove old executable '%s'.\n",
			        bma_StrBldr_getStr(&exePath));
			goto out;
		}
		if (!bma_bldRunCmd(pLinker, NULL, NULL, bma_StrBldr_getStr(&exePath),
		                    NULL, bma_StrBldr_getStr(&rspPath),
		                    bma_StrBldr_getStr(&rspArgTemplate),
		                    BMA_BLD_ARG_EXE | BMA_BLD_ARG_RSP,
		                    hasEnv ? &env : NULL)) goto out;
		if (!bma_isFile(bma_StrBldr_getStr(&exePath))) {
			fprintf(stderr, "Linker did not produce '%s'.\n",
			        bma_StrBldr_getStr(&exePath));
			goto out;
		}
	}
	if (!bma_bldWriteState(bma_StrBldr_getStr(&statePath), &sources,
	                       &hdrDeps, &unresolved, &profileTime,
	                       bma_StrBldr_getStr(&objExt))) goto out;
	result = BMA_TRUE;
out:
	if (!result && stateInvalidated &&
	    !bma_rmFile(bma_StrBldr_getStr(&statePath)))
		fprintf(stderr, "Could not invalidate build state '%s'.\n",
		        bma_StrBldr_getStr(&statePath));
	bma_njDelete(pProfile);
	bma_Env_dtor(&env, NULL);
	BmaPathVec_dtor(&includeStack, NULL);
	BmaPathVec_dtor(&cxxUserPaths, NULL);
	BmaPathVec_dtor(&cUserPaths, NULL);
	BmaPathVec_dtor(&cxxSystemPaths, NULL);
	BmaPathVec_dtor(&cSystemPaths, NULL);
	BmaPathVec_dtor(&removedPaths, NULL);
	BmaPathVec_dtor(&sortedSources, NULL);
	BmaUnresolvedVec_dtor(&unresolved, NULL);
	BmaUnresolvedVec_dtor(&oldUnresolved, NULL);
	BmaHdrDepVec_dtor(&hdrDeps, NULL);
	BmaHdrDepVec_dtor(&oldHdrDeps, NULL);
	bma_FlNmSet_dtor(&macroSources, NULL);
	bma_FlNmSet_dtor(&visited, NULL);
	bma_FlNmSet_dtor(&needsCompile, NULL);
	bma_FlNmSet_dtor(&removedSources, NULL);
	bma_FlNmSet_dtor(&addedSources, NULL);
	bma_FlNmSet_dtor(&oldSources, NULL);
	bma_FlNmSet_dtor(&sources, NULL);
	bma_StrBldr_dtor(&rspFile, NULL);
	bma_StrBldr_dtor(&oldObjExt, NULL);
	bma_StrBldr_dtor(&objExt, NULL);
	bma_StrBldr_dtor(&exeExt, NULL);
	bma_StrBldr_dtor(&rspArgTemplate, NULL);
	bma_StrBldr_dtor(&rspPath, NULL);
	bma_StrBldr_dtor(&cxxLinker, NULL);
	bma_StrBldr_dtor(&cLinker, NULL);
	bma_StrBldr_dtor(&cxxCompiler, NULL);
	bma_StrBldr_dtor(&cCompiler, NULL);
	bma_StrBldr_dtor(&includeArgCxx, NULL);
	bma_StrBldr_dtor(&includeArgC, NULL);
	bma_StrBldr_dtor(&includePath, NULL);
	bma_StrBldr_dtor(&exePath, NULL);
	bma_StrBldr_dtor(&mainAbs, NULL);
	bma_StrBldr_dtor(&mainSource, NULL);
	bma_StrBldr_dtor(&statePath, NULL);
	bma_StrBldr_dtor(&buildDir, NULL);
	bma_StrBldr_dtor(&tuple, NULL);
	bma_StrBldr_dtor(&project, NULL);
	bma_StrBldr_dtor(&srcRoot, NULL);
	bma_StrBldr_dtor(&cwd, NULL);
	bma_StrBldr_dtor(&profilePath, NULL);
	return result;
}

#ifdef __cplusplus
	} /* extern "C" */
#endif

#endif /* BMA_BUILD_IMPL || BMA_IMPL */

#endif /* BMA_BLD_H_INCLUDED */
