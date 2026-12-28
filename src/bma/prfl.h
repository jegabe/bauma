#ifndef BMA_PRFL_H_INCLUDED
#define BMA_PRFL_H_INCLUDED

#include "ccal.h"

#ifdef __cplusplus
	extern "C" {
#endif

BMA_DEF bma_bool_t bma_profileDetect(bma_bool_t force);

#ifdef __cplusplus
	} /* extern "C" */
#endif

#if (defined(BMA_PROFILE_IMPL) || defined(BMA_IMPL))

#include <stdio.h>
#include <string.h>
#include "bld.h"
#include "fs.h"
#include "nj.h"
#include "proc.h"

#if BMA_IS_WINDOWS
	#include "win.h"
#elif BMA_IS_POSIX
	#include <errno.h>
	#include <fcntl.h>
	#include <unistd.h>
#endif

#ifdef __cplusplus
	extern "C" {
#endif

typedef struct BmaDetectedProfile {
	bma_StrBldr cpu, compiler, cxx, linker, cxxLinker;
	BmaPathVec cIncludes, cxxIncludes;
	bma_NjNode *pEnv;
} BmaDetectedProfile;

void bma_profileAddString(bma_NjNode *pObj, const char *pName, const char *pValue) {
	bma_njObjAppnd(pObj, bma_njNewStr(pName), bma_njNewStr(pValue));
}

void bma_profileAddPaths(bma_NjNode *pObj, const char *pName, BmaPathVec *pPaths) {
	bma_NjNode *pArray = bma_njNewArr();
	size_t i;
	for (i = 0; i < BmaPathVec_getSz(pPaths); ++i)
		bma_njArrAppnd(pArray, bma_njNewStr(*BmaPathVec_at(pPaths, i)));
	bma_njObjAppnd(pObj, bma_njNewStr(pName), pArray);
}

bma_bool_t bma_profileRun(const char *pCmd, bma_Env *pEnv, bma_bool_t utf8,
                          bma_StrBldr *pOutput) {
	int exitCode = 0;
	if (!(utf8 ? bma_runCmdUtf8_ext(pCmd, &exitCode, pOutput, pEnv)
	           : bma_runCmd_ext(pCmd, &exitCode, pOutput, pEnv)) || exitCode != 0) {
		fprintf(stderr, "Detection command failed: %s\n%s\n", pCmd,
		        bma_StrBldr_getStr(pOutput));
		return BMA_FALSE;
	}
	return BMA_TRUE;
}

#if BMA_IS_WINDOWS
bma_bool_t bma_profileDetectMsvc(BmaDetectedProfile *pDetected) {
	bma_bool_t result = BMA_FALSE;
	bma_Env current, tools;
	bma_StrBldr path, cmd, out, vsDir, value;
	const char *names[] = { "PATH", "INCLUDE", "LIB", "LIBPATH" };
	size_t i;
	bma_Env_ctor(&current);
	bma_Env_ctor(&tools);
	bma_StrBldr_ctor(&path);
	bma_StrBldr_ctor(&cmd);
	bma_StrBldr_ctor(&out);
	bma_StrBldr_ctor(&vsDir);
	bma_StrBldr_ctor(&value);
	bma_Env_rdFrmOs(&current);
	bma_Env_get(&current, "ProgramFiles(x86)", &path);
	if (bma_StrBldr_getSz(&path) == 0U) {
		fprintf(stderr, "ProgramFiles(x86) is not set; cannot find vswhere.exe.\n");
		goto out;
	}
	bma_entrPth(&path, "Microsoft Visual Studio");
	bma_entrPth(&path, "Installer");
	bma_entrPth(&path, "vswhere.exe");
	if (!bma_isFile(bma_StrBldr_getStr(&path))) {
		fprintf(stderr, "Visual Studio locator not found: %s\n", bma_StrBldr_getStr(&path));
		goto out;
	}
	bma_procAppndArg(&cmd, bma_StrBldr_getStr(&path));
	bma_StrBldr_appndStr(&cmd, " -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath -utf8");
	if (!bma_profileRun(bma_StrBldr_getStr(&cmd), NULL, BMA_TRUE, &out)) goto out;
	bma_trmWhtSpc((char*)bma_StrBldr_getStr(&out));
	if (bma_StrBldr_getStr(&out)[0] == '\0') {
		fprintf(stderr, "No Visual Studio installation with x64 C++ tools was found.\n");
		goto out;
	}
	bma_StrBldr_appndStr(&vsDir, bma_StrBldr_getStr(&out));
	bma_entrPth(&vsDir, "Common7");
	bma_entrPth(&vsDir, "Tools");
	bma_entrPth(&vsDir, "VsDevCmd.bat");
	if (!bma_isFile(bma_StrBldr_getStr(&vsDir)) ||
	    strpbrk(bma_StrBldr_getStr(&vsDir), "%!\r\n\"") != NULL) {
		fprintf(stderr, "Invalid or unsupported VsDevCmd.bat path: %s\n", bma_StrBldr_getStr(&vsDir));
		goto out;
	}
	bma_StrBldr_clear(&cmd);
	bma_StrBldr_clear(&out);
	bma_StrBldr_appndStr(&cmd, "cmd.exe /D /U /V:OFF /C \"call \"");
	bma_StrBldr_appndStr(&cmd, bma_StrBldr_getStr(&vsDir));
	bma_StrBldr_appndStr(&cmd, "\" -arch=x64 -host_arch=x64 >NUL && set\"");
	{
		int exitCode = 0;
		if (!bma_runCmdUtf16_ext(bma_StrBldr_getStr(&cmd), &exitCode, &out, NULL) ||
		    exitCode != 0) {
			fprintf(stderr, "VsDevCmd.bat failed (exit %d): %s\n",
			        exitCode, bma_StrBldr_getStr(&out));
			goto out;
		}
	}
	bma_Env_rdFrmOs(&tools);
	pDetected->pEnv = bma_njNewObj();
	for (i = 0; i < bma_ary_sz(names); ++i) {
		const char *pLine = bma_StrBldr_getStr(&out);
		size_t nameLen = strlen(names[i]);
		bma_bool_t found = BMA_FALSE;
		bma_StrBldr_clear(&value);
		while (*pLine != '\0') {
			const char *pEnd = strchr(pLine, '\n');
			size_t len = pEnd != NULL ? (size_t)(pEnd - pLine) : strlen(pLine);
			if (len > nameLen && pLine[nameLen] == '=' &&
			    _strnicmp(pLine, names[i], nameLen) == 0) {
				bma_StrBldr_appndStrN(&value, pLine + nameLen + 1U, len - nameLen - 1U);
				found = BMA_TRUE;
				break;
			}
			if (pEnd == NULL) break;
			pLine = pEnd + 1;
		}
		if (i != 3U && (!found || bma_StrBldr_getSz(&value) == 0U)) {
			fprintf(stderr, "VsDevCmd did not provide %s.\n", names[i]);
			goto out;
		}
		bma_profileAddString(pDetected->pEnv, names[i], bma_StrBldr_getStr(&value));
		bma_Env_set(&tools, names[i], bma_StrBldr_getStr(&value));
		if (strcmp(names[i], "INCLUDE") == 0) {
			const char *p = bma_StrBldr_getStr(&value);
			while (*p != '\0') {
				const char *pEnd = strchr(p, ';');
				bma_StrBldr dir;
				bma_StrBldr_ctor(&dir);
				bma_StrBldr_appndStrN(&dir, p, pEnd ? (size_t)(pEnd - p) : strlen(p));
				if (bma_StrBldr_getSz(&dir) != 0U) {
					if (!bma_isDir(bma_StrBldr_getStr(&dir))) {
						fprintf(stderr, "MSVC include directory does not exist: %s\n",
						        bma_StrBldr_getStr(&dir));
						bma_StrBldr_dtor(&dir, NULL);
						goto out;
					}
					bma_bldPathVecAdd(&pDetected->cIncludes, bma_StrBldr_getStr(&dir));
					bma_bldPathVecAdd(&pDetected->cxxIncludes, bma_StrBldr_getStr(&dir));
				}
				bma_StrBldr_dtor(&dir, NULL);
				if (pEnd == NULL) break;
				p = pEnd + 1;
			}
		}
	}
	if (BmaPathVec_getSz(&pDetected->cIncludes) == 0U) {
		fprintf(stderr, "MSVC INCLUDE contains no directories.\n");
		goto out;
	}
	bma_StrBldr_clear(&out);
	if (!bma_profileRun("cl.exe /?", &tools, BMA_FALSE, &out)) goto out;
	bma_StrBldr_clear(&out);
	{
		int exitCode = 0;
		if (!bma_runCmd_ext("link.exe /?", &exitCode, &out, &tools) ||
		    (exitCode != 0 && exitCode != 1100)) {
			fprintf(stderr, "Could not run MSVC linker (exit %d): %s\n",
			        exitCode, bma_StrBldr_getStr(&out));
			goto out;
		}
	}
	bma_StrBldr_appndStr(&pDetected->cpu, "x86_64");
	bma_StrBldr_appndStr(&pDetected->compiler, "cl.exe /nologo /TC /c /Fo%obj() %incs() %src()");
	bma_StrBldr_appndStr(&pDetected->cxx, "cl.exe /nologo /TP /c /Fo%obj() %incs() %src()");
	bma_StrBldr_appndStr(&pDetected->linker, "link.exe /nologo /OUT:%exe() %rsp()");
	bma_StrBldr_appndStr(&pDetected->cxxLinker, bma_StrBldr_getStr(&pDetected->linker));
	result = BMA_TRUE;
out:
	bma_StrBldr_dtor(&value, NULL);
	bma_StrBldr_dtor(&vsDir, NULL);
	bma_StrBldr_dtor(&out, NULL);
	bma_StrBldr_dtor(&cmd, NULL);
	bma_StrBldr_dtor(&path, NULL);
	bma_Env_dtor(&tools, NULL);
	bma_Env_dtor(&current, NULL);
	return result;
}
#elif BMA_IS_POSIX
void bma_profileAppendExecutable(bma_StrBldr *pOut, const char *pExecutable) {
	bma_StrBldr quoted;
	const char *p;
	bma_bool_t needsQuotes = BMA_FALSE;
	bma_StrBldr_ctor(&quoted);
	for (p = pExecutable; *p != '\0'; ++p) {
		if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
		      (*p >= '0' && *p <= '9') || strchr("/._+-", *p) != NULL)) {
			needsQuotes = BMA_TRUE;
			break;
		}
	}
	if (needsQuotes || pExecutable[0] == '\0') bma_procAppndArg(&quoted, pExecutable);
	else bma_StrBldr_appndStr(&quoted, pExecutable);
	for (p = bma_StrBldr_getStr(&quoted); *p != '\0'; ++p) {
		if (*p == '%') bma_StrBldr_appndChr(pOut, '%', 1U);
		bma_StrBldr_appndChr(pOut, *p, 1U);
	}
	bma_StrBldr_dtor(&quoted, NULL);
}

bma_bool_t bma_profileGccIncludes(const char *pCompiler, const char *pLanguage,
                                 bma_Env *pEnv, BmaPathVec *pPaths) {
	bma_bool_t result = BMA_FALSE, found = BMA_FALSE, ended = BMA_FALSE;
	bma_StrBldr cmd, out;
	const char *p;
	bma_StrBldr_ctor(&cmd);
	bma_StrBldr_ctor(&out);
	bma_procAppndArg(&cmd, pCompiler);
	bma_StrBldr_appndStr(&cmd, " -E -x ");
	bma_StrBldr_appndStr(&cmd, pLanguage);
	bma_StrBldr_appndStr(&cmd, " -v /dev/null");
	if (!bma_profileRun(bma_StrBldr_getStr(&cmd), pEnv, BMA_FALSE, &out)) goto out;
	p = strstr(bma_StrBldr_getStr(&out), "#include <...> search starts here:");
	if (p == NULL || (p = strchr(p, '\n')) == NULL) goto out;
	++p;
	found = BMA_TRUE;
	while (*p != '\0') {
		const char *pEnd = strchr(p, '\n');
		size_t len = pEnd ? (size_t)(pEnd - p) : strlen(p);
		bma_StrBldr dir;
		if (len >= strlen("End of search list.") &&
		    strncmp(p, "End of search list.", strlen("End of search list.")) == 0) {
			ended = BMA_TRUE;
			break;
		}
		while (len > 0U && (*p == ' ' || *p == '\t')) { ++p; --len; }
		while (len > 0U && (p[len - 1U] == ' ' || p[len - 1U] == '\r')) --len;
		bma_StrBldr_ctor(&dir);
		bma_StrBldr_appndStrN(&dir, p, len);
		if (len == 0U || !bma_isDir(bma_StrBldr_getStr(&dir))) {
			fprintf(stderr, "Invalid GCC include directory: %s\n", bma_StrBldr_getStr(&dir));
			bma_StrBldr_dtor(&dir, NULL);
			goto out;
		}
		bma_bldPathVecAdd(pPaths, bma_StrBldr_getStr(&dir));
		bma_StrBldr_dtor(&dir, NULL);
		if (pEnd == NULL) break;
		p = pEnd + 1;
	}
	result = found && ended && BmaPathVec_getSz(pPaths) != 0U;
out:
	if (!result) fprintf(stderr, "Could not read GCC %s include search paths.\n", pLanguage);
	bma_StrBldr_dtor(&out, NULL);
	bma_StrBldr_dtor(&cmd, NULL);
	return result;
}

bma_bool_t bma_profileDetectGcc(BmaDetectedProfile *pDetected) {
	bma_bool_t result = BMA_FALSE;
	bma_Env env;
	bma_StrBldr gcc, gxx, cmd, out, target;
	const char *pDash;
	bma_Env_ctor(&env);
	bma_StrBldr_ctor(&gcc);
	bma_StrBldr_ctor(&gxx);
	bma_StrBldr_ctor(&cmd);
	bma_StrBldr_ctor(&out);
	bma_StrBldr_ctor(&target);
	bma_Env_rdFrmOs(&env);
	bma_Env_set(&env, "LC_ALL", "C");
	if (!bma_lkupExeUsngPth("gcc", &gcc) || !bma_lkupExeUsngPth("g++", &gxx)) {
		fprintf(stderr, "Both gcc and g++ must be available on PATH.\n");
		goto out;
	}
	bma_procAppndArg(&cmd, bma_StrBldr_getStr(&gcc));
	bma_StrBldr_appndStr(&cmd, " -dumpmachine");
	if (!bma_profileRun(bma_StrBldr_getStr(&cmd), &env, BMA_FALSE, &out)) goto out;
	bma_trmWhtSpc((char*)bma_StrBldr_getStr(&out));
	bma_StrBldr_appndStr(&target, bma_StrBldr_getStr(&out));
	pDash = strchr(bma_StrBldr_getStr(&target), '-');
	if (pDash == NULL || strstr(bma_StrBldr_getStr(&target), "linux") == NULL ||
	    strstr(bma_StrBldr_getStr(&target), "gnu") == NULL) {
		fprintf(stderr, "Unsupported GCC target: %s\n", bma_StrBldr_getStr(&target));
		goto out;
	}
	bma_StrBldr_appndStrN(&pDetected->cpu, bma_StrBldr_getStr(&target),
	                      (size_t)(pDash - bma_StrBldr_getStr(&target)));
	bma_StrBldr_clear(&cmd);
	bma_StrBldr_clear(&out);
	bma_procAppndArg(&cmd, bma_StrBldr_getStr(&gxx));
	bma_StrBldr_appndStr(&cmd, " -dumpmachine");
	if (!bma_profileRun(bma_StrBldr_getStr(&cmd), &env, BMA_FALSE, &out)) goto out;
	bma_trmWhtSpc((char*)bma_StrBldr_getStr(&out));
	if (strcmp(bma_StrBldr_getStr(&target), bma_StrBldr_getStr(&out)) != 0) {
		fprintf(stderr, "gcc and g++ target different platforms.\n");
		goto out;
	}
	if (!bma_profileGccIncludes(bma_StrBldr_getStr(&gcc), "c", &env, &pDetected->cIncludes) ||
	    !bma_profileGccIncludes(bma_StrBldr_getStr(&gxx), "c++", &env, &pDetected->cxxIncludes))
		goto out;
	bma_profileAppendExecutable(&pDetected->compiler, bma_StrBldr_getStr(&gcc));
	bma_StrBldr_appndStr(&pDetected->compiler, " -c -o %obj() %incs() %src()");
	bma_profileAppendExecutable(&pDetected->cxx, bma_StrBldr_getStr(&gxx));
	bma_StrBldr_appndStr(&pDetected->cxx, " -c -o %obj() %incs() %src()");
	bma_profileAppendExecutable(&pDetected->linker, bma_StrBldr_getStr(&gcc));
	bma_StrBldr_appndStr(&pDetected->linker, " -o %exe() %rsp()");
	bma_profileAppendExecutable(&pDetected->cxxLinker, bma_StrBldr_getStr(&gxx));
	bma_StrBldr_appndStr(&pDetected->cxxLinker, " -o %exe() %rsp()");
	result = BMA_TRUE;
out:
	bma_StrBldr_dtor(&target, NULL);
	bma_StrBldr_dtor(&out, NULL);
	bma_StrBldr_dtor(&cmd, NULL);
	bma_StrBldr_dtor(&gxx, NULL);
	bma_StrBldr_dtor(&gcc, NULL);
	bma_Env_dtor(&env, NULL);
	return result;
}
#endif

void bma_profileSerialize(BmaDetectedProfile *pDetected, bma_bool_t release,
                          bma_StrBldr *pOut) {
	bma_NjNode *pRoot = bma_njNewObj(), *pTarget = bma_njNewObj();
	bma_StrBldr cmd;
	bma_StrBldr_ctor(&cmd);
	bma_profileAddString(pTarget, "cpu", bma_StrBldr_getStr(&pDetected->cpu));
	bma_profileAddString(pTarget, "vendor", "pc");
#if BMA_IS_WINDOWS
	bma_profileAddString(pTarget, "os", "windows");
	bma_profileAddString(pTarget, "abi", "msvc");
#else
	bma_profileAddString(pTarget, "os", "linux");
	bma_profileAddString(pTarget, "abi", "gnu");
#endif
	bma_profileAddString(pTarget, "build", release ? "release" : "debug");
	bma_njObjAppnd(pRoot, bma_njNewStr("target"), pTarget);
#if BMA_IS_WINDOWS
	bma_profileAddString(pRoot, "incflag", "/I");
	bma_profileAddString(pRoot, "incstyle", "msvc");
	bma_profileAddString(pRoot, "exeext", ".exe");
	bma_profileAddString(pRoot, "objext", ".obj");
#else
	bma_profileAddString(pRoot, "incflag", "-I");
	bma_profileAddString(pRoot, "incstyle", "gcc");
	bma_profileAddString(pRoot, "exeext", "");
	bma_profileAddString(pRoot, "objext", ".o");
#endif
	bma_StrBldr_appndStr(&cmd, bma_StrBldr_getStr(&pDetected->compiler));
#if BMA_IS_WINDOWS
	bma_StrBldr_appndStr(&cmd, release ? " /O2 /MD /DNDEBUG" : " /Od /Z7 /MDd");
#else
	bma_StrBldr_appndStr(&cmd, release ? " -O2 -DNDEBUG" : " -O0 -g");
#endif
	bma_profileAddString(pRoot, "c", bma_StrBldr_getStr(&cmd));
	bma_StrBldr_clear(&cmd);
	bma_StrBldr_appndStr(&cmd, bma_StrBldr_getStr(&pDetected->cxx));
#if BMA_IS_WINDOWS
	bma_StrBldr_appndStr(&cmd, release ? " /O2 /MD /DNDEBUG" : " /Od /Z7 /MDd");
#else
	bma_StrBldr_appndStr(&cmd, release ? " -O2 -DNDEBUG" : " -O0 -g");
#endif
	bma_profileAddString(pRoot, "cxx", bma_StrBldr_getStr(&cmd));
	bma_StrBldr_clear(&cmd);
	bma_StrBldr_appndStr(&cmd, bma_StrBldr_getStr(&pDetected->linker));
#if BMA_IS_WINDOWS
	if (!release) bma_StrBldr_appndStr(&cmd, " /DEBUG");
#endif
	bma_profileAddString(pRoot, "lnk", bma_StrBldr_getStr(&cmd));
	bma_StrBldr_clear(&cmd);
	bma_StrBldr_appndStr(&cmd, bma_StrBldr_getStr(&pDetected->cxxLinker));
#if BMA_IS_WINDOWS
	if (!release) bma_StrBldr_appndStr(&cmd, " /DEBUG");
#endif
	bma_profileAddString(pRoot, "lnkxx", bma_StrBldr_getStr(&cmd));
	bma_profileAddString(pRoot, "rspfl", "objects.rsp");
	bma_profileAddString(pRoot, "rspargtmplt", "@%get(RSP_FILE)");
#if BMA_IS_WINDOWS
	bma_profileAddString(pRoot, "rspobjtmplt", "%rspquote_msvc(%get(OBJ))");
	bma_profileAddString(pRoot, "rspenc", "utf16le");
#else
	bma_profileAddString(pRoot, "rspobjtmplt", "%rspquote_gnu(%get(OBJ))");
#endif
	bma_profileAddPaths(pRoot, "csysinc", &pDetected->cIncludes);
	bma_profileAddPaths(pRoot, "cxxsysinc", &pDetected->cxxIncludes);
	if (pDetected->pEnv != NULL) {
		/* The same environment is serialized for each profile. */
		bma_NjNode *pCopy = bma_njNewObj();
		size_t i;
		for (i = 0; i < bma_NjNodePtrVec_getSz(&pDetected->pEnv->value.v); ++i) {
			bma_NjNode *pKey = *bma_NjNodePtrVec_at(&pDetected->pEnv->value.v, i);
			bma_profileAddString(pCopy, pKey->value.p, pKey->pObjectValue->value.p);
		}
		bma_njObjAppnd(pRoot, bma_njNewStr("env"), pCopy);
	}
	bma_njToStr_ext(pOut, pRoot, BMA_NJ_DIALECT_NJ, BMA_TRUE, "\t");
	bma_njDelete(pRoot);
	bma_StrBldr_dtor(&cmd, NULL);
}

bma_bool_t bma_profileStage(const char *pDest, const bma_StrBldr *pContent,
                            bma_StrBldr *pTemp) {
	unsigned int attempt;
	for (attempt = 0U; attempt < 1000U; ++attempt) {
		bma_StrBldr_clear(pTemp);
		bma_StrBldr_appndStr(pTemp, pDest);
#if BMA_IS_WINDOWS
		bma_StrBldr_appndPrnt(pTemp, ".tmp-%lu-%u", (unsigned long)GetCurrentProcessId(), attempt);
		{
			wchar_t *pWide = bma_strWdup(bma_StrBldr_getStr(pTemp));
			HANDLE file = CreateFileW(pWide, GENERIC_WRITE, 0, NULL, CREATE_NEW,
			                          FILE_ATTRIBUTE_NORMAL, NULL);
			DWORD createError = file == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
			DWORD written = 0;
			bma_bool_t ok;
			bma_free(pWide);
			if (file == INVALID_HANDLE_VALUE) {
				if (createError == ERROR_FILE_EXISTS || createError == ERROR_ALREADY_EXISTS) continue;
				break;
			}
			ok = bma_StrBldr_getSz(pContent) <= (size_t)MAXDWORD &&
			     WriteFile(file, bma_StrBldr_getStr(pContent),
			               (DWORD)bma_StrBldr_getSz(pContent), &written, NULL) &&
			     written == bma_StrBldr_getSz(pContent);
			if (!CloseHandle(file)) ok = BMA_FALSE;
			if (ok) return BMA_TRUE;
			(void)bma_rmFile(bma_StrBldr_getStr(pTemp));
			break;
		}
#else
		bma_StrBldr_appndPrnt(pTemp, ".tmp-%ld-%u", (long)getpid(), attempt);
		{
			int fd = open(bma_StrBldr_getStr(pTemp), O_WRONLY | O_CREAT | O_EXCL, 0600);
			size_t total = 0U;
			bma_bool_t ok = BMA_TRUE;
			if (fd < 0) {
				if (errno == EEXIST) continue;
				break;
			}
			while (total < bma_StrBldr_getSz(pContent)) {
				ssize_t n = write(fd, bma_StrBldr_getStr(pContent) + total,
				                  bma_StrBldr_getSz(pContent) - total);
				if (n < 0 && errno == EINTR) continue;
				if (n <= 0) { ok = BMA_FALSE; break; }
				total += (size_t)n;
			}
			if (close(fd) != 0) ok = BMA_FALSE;
			if (ok) return BMA_TRUE;
			(void)bma_rmFile(bma_StrBldr_getStr(pTemp));
			break;
		}
#endif
	}
	fprintf(stderr, "Could not stage profile for '%s'.\n", pDest);
	bma_StrBldr_clear(pTemp);
	return BMA_FALSE;
}

bma_bool_t bma_profilePublish(const char *pTemp, const char *pDest, bma_bool_t force) {
#if BMA_IS_WINDOWS
	wchar_t *pWideTemp = bma_strWdup(pTemp);
	wchar_t *pWideDest = bma_strWdup(pDest);
	bma_bool_t result = MoveFileExW(pWideTemp, pWideDest,
	                                force ? MOVEFILE_REPLACE_EXISTING : 0) != 0;
	bma_free(pWideDest);
	bma_free(pWideTemp);
	return result;
#else
	if (force) return rename(pTemp, pDest) == 0;
	if (link(pTemp, pDest) != 0) return BMA_FALSE;
	if (unlink(pTemp) != 0) {
		fprintf(stderr, "Could not remove temporary profile '%s'.\n", pTemp);
		return BMA_FALSE;
	}
	return BMA_TRUE;
#endif
}

BMA_DEF bma_bool_t bma_profileDetect(bma_bool_t force) {
	bma_bool_t result = BMA_FALSE;
	BmaDetectedProfile detected;
	bma_StrBldr dir, debugPath, releasePath, debugData, releaseData, debugTemp, releaseTemp;
	memset(&detected, 0, sizeof(detected));
	bma_StrBldr_ctor(&detected.cpu);
	bma_StrBldr_ctor(&detected.compiler);
	bma_StrBldr_ctor(&detected.cxx);
	bma_StrBldr_ctor(&detected.linker);
	bma_StrBldr_ctor(&detected.cxxLinker);
	BmaPathVec_ctor(&detected.cIncludes);
	BmaPathVec_ctor(&detected.cxxIncludes);
	bma_StrBldr_ctor(&dir);
	bma_StrBldr_ctor(&debugPath);
	bma_StrBldr_ctor(&releasePath);
	bma_StrBldr_ctor(&debugData);
	bma_StrBldr_ctor(&releaseData);
	bma_StrBldr_ctor(&debugTemp);
	bma_StrBldr_ctor(&releaseTemp);
	if (!bma_getHomeDir(&dir)) {
		fprintf(stderr, "Could not determine home directory.\n");
		goto out;
	}
	bma_entrPth(&dir, ".bauma");
	bma_StrBldr_appndStr(&debugPath, bma_StrBldr_getStr(&dir));
	bma_entrPth(&debugPath, "dflt_dbg_prfl.nj");
	bma_StrBldr_appndStr(&releasePath, bma_StrBldr_getStr(&dir));
	bma_entrPth(&releasePath, "dflt_rlse_prfl.nj");
	if (!force && (bma_isFile(bma_StrBldr_getStr(&debugPath)) ||
	               bma_isDir(bma_StrBldr_getStr(&debugPath)) ||
	               bma_isFile(bma_StrBldr_getStr(&releasePath)) ||
	               bma_isDir(bma_StrBldr_getStr(&releasePath)))) {
		fprintf(stderr, "A default profile already exists; use --force to replace it.\n");
		goto out;
	}
#if BMA_IS_WINDOWS
	if (!bma_profileDetectMsvc(&detected)) goto out;
#elif BMA_IS_POSIX
	if (!bma_profileDetectGcc(&detected)) goto out;
#else
	fprintf(stderr, "Profile detection is unsupported on this platform.\n");
	goto out;
#endif
	bma_profileSerialize(&detected, BMA_FALSE, &debugData);
	bma_profileSerialize(&detected, BMA_TRUE, &releaseData);
	if (!bma_creatDirs(bma_StrBldr_getStr(&dir))) {
		fprintf(stderr, "Could not create profile directory '%s'.\n", bma_StrBldr_getStr(&dir));
		goto out;
	}
	if (!bma_profileStage(bma_StrBldr_getStr(&debugPath), &debugData, &debugTemp) ||
	    !bma_profileStage(bma_StrBldr_getStr(&releasePath), &releaseData, &releaseTemp)) goto out;
	if (!bma_profilePublish(bma_StrBldr_getStr(&debugTemp), bma_StrBldr_getStr(&debugPath), force)) {
		fprintf(stderr, "Could not publish debug profile '%s'.\n", bma_StrBldr_getStr(&debugPath));
		goto out;
	}
	bma_StrBldr_clear(&debugTemp);
	if (!bma_profilePublish(bma_StrBldr_getStr(&releaseTemp), bma_StrBldr_getStr(&releasePath), force)) {
		fprintf(stderr, "Could not publish release profile '%s'; debug profile was already written.\n",
		        bma_StrBldr_getStr(&releasePath));
		goto out;
	}
	bma_StrBldr_clear(&releaseTemp);
	printf("Wrote %s\nWrote %s\n", bma_StrBldr_getStr(&debugPath), bma_StrBldr_getStr(&releasePath));
	result = BMA_TRUE;
out:
	if (bma_StrBldr_getSz(&debugTemp) != 0U &&
	    !bma_rmFile(bma_StrBldr_getStr(&debugTemp)))
		fprintf(stderr, "Could not remove temporary profile '%s'.\n", bma_StrBldr_getStr(&debugTemp));
	if (bma_StrBldr_getSz(&releaseTemp) != 0U &&
	    !bma_rmFile(bma_StrBldr_getStr(&releaseTemp)))
		fprintf(stderr, "Could not remove temporary profile '%s'.\n", bma_StrBldr_getStr(&releaseTemp));
	bma_StrBldr_dtor(&releaseTemp, NULL);
	bma_StrBldr_dtor(&debugTemp, NULL);
	bma_StrBldr_dtor(&releaseData, NULL);
	bma_StrBldr_dtor(&debugData, NULL);
	bma_StrBldr_dtor(&releasePath, NULL);
	bma_StrBldr_dtor(&debugPath, NULL);
	bma_StrBldr_dtor(&dir, NULL);
	bma_njDelete(detected.pEnv);
	BmaPathVec_dtor(&detected.cxxIncludes, NULL);
	BmaPathVec_dtor(&detected.cIncludes, NULL);
	bma_StrBldr_dtor(&detected.cxxLinker, NULL);
	bma_StrBldr_dtor(&detected.linker, NULL);
	bma_StrBldr_dtor(&detected.cxx, NULL);
	bma_StrBldr_dtor(&detected.compiler, NULL);
	bma_StrBldr_dtor(&detected.cpu, NULL);
	return result;
}

#ifdef __cplusplus
	} /* extern "C" */
#endif

#endif /* BMA_PROFILE_IMPL || BMA_IMPL */

#endif /* BMA_PRFL_H_INCLUDED */
