#ifndef BMA_FS_H_INCLUDED
#define BMA_FS_H_INCLUDED

/*
==============================================================================
MIT License

Copyright (c) 2026 Jens Ganter-Benzing

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
==============================================================================

File system utilities
*/
#include <stdio.h>
#include <time.h>
#include "ccal.h"

#ifdef __cplusplus
	extern "C" {
#endif

#if (BMA_IS_DOS || BMA_IS_WINDOWS)
	#define BMA_FS_SEP "\\"
	#define BMA_FS_SEP_CHR '\\'
	#define BMS_FS_SEP_UTF16 L"\\"
#else
	#define BMA_FS_SEP "/"
	#define BMA_FS_SEP_CHR '/'
#endif

typedef unsigned int bma_DirEntType;

#define BMA_DIR_ENT_TYPE_UNKNWN  ((bma_DirEntType)0)
#define BMA_DIR_ENT_TYPE_FILE    ((bma_DirEntType)1)
#define BMA_DIR_ENT_TYPE_DIR     ((bma_DirEntType)2)

typedef struct bma_DirEnt {
	bma_DirEntType type;
	const char *pName;
} bma_DirEnt;

typedef struct bma_FlTm {
	time_t sec;
	int msec;
} bma_FlTm;

BMA_DEF void bma_DirEnt_dtor(bma_DirEnt *pSelf, bma_IMemAlloc *pAlloc);

BMA_DEF_HSHST(bma_FlNmSet, char*, &bma_memblck_dtor, &bma_strhash, &bma_streq)

typedef bma_bool_t (*bma_dirEntFltr_t)(const bma_DirEnt *pEnt, void *pOptUsrDta);

BMA_DEF FILE *bma_fopen_rd(const char *pPath);
BMA_DEF FILE *bma_fopen_wrt(const char *pPath);

BMA_DEF bma_bool_t bma_rdFile(const char *pPath, bma_StrBldr *pOut);
BMA_DEF bma_bool_t bma_wrtFile(const char *pPath, const char *pData, size_t dataSz);

BMA_DEF bma_bool_t bma_getHomeDir(bma_StrBldr* pOut);
BMA_DEF bma_bool_t bma_getCwd(bma_StrBldr* pOut);
BMA_DEF void bma_entrPth(bma_StrBldr *pPath, const char *pSubPth);
BMA_DEF void bma_leavPth(bma_StrBldr *pSubPth);

BMA_DEF bma_bool_t bma_creatDir(const char *pPath);
BMA_DEF bma_bool_t bma_creatDirs(const char *pPath);

#if BMA_IS_WINDOWS

BMA_DEF void bma_entrPthUtf16(bma_Utf16StrBldr* pPath, const char* pSubPth);
BMA_DEF void bma_entrPthToUtf8(bma_StrBldr* pPath, const wchar_t* pSubPth);
BMA_DEF void bma_leavPthUtf16(bma_Utf16StrBldr* pSubPth);


#endif

BMA_DEF bma_bool_t bma_isFile(const char *pPath);
BMA_DEF bma_bool_t bma_isDir(const char *pPath);
BMA_DEF bma_bool_t bma_getFlTm(const char *pPath, bma_FlTm *pOut);
BMA_DEF bma_bool_t bma_rmFile(const char *pPath);
BMA_DEF bma_bool_t bma_getFullPath(const char *pPath, bma_StrBldr *pOut);

BMA_DEF bma_bool_t bma_scnFrFles(const char *pPath, bma_FlNmSet* pOut, bma_bool_t recursive, bma_dirEntFltr_t pFltr, void *pFltrUsrDta);

#ifdef __cplusplus
	} /* extern "C" */
#endif

#if (defined(BMA_FS_IMPL) || defined(BMA_IMPL))

#if BMA_IS_WINDOWS
	#include "win.h"
	#include <wchar.h>
#elif BMA_IS_POSIX
	#include <errno.h>
	#include <limits.h>
	#include <sys/stat.h>
	#include <unistd.h>
	#include <dirent.h>
#else
	#error "Unsupported platform"
#endif

#ifdef __cplusplus
	extern "C" {
#endif

BMA_DEF void bma_DirEnt_dtor(bma_DirEnt *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	bma_assert(pAlloc != NULL);
	bma_free_ext(pAlloc, (void*)pSelf->pName);
}

BMA_DEF FILE *bma_fopen_rd(const char *pPath) {
	#if BMA_IS_WINDOWS
		wchar_t *pWidePath;
		bma_assert(pPath != NULL);
		/* Under windows, the default narrow encoding isn't UTF-8,
		   so we use the wchar_t variant to get the file names right */
		pWidePath = bma_strWdup(pPath);
		FILE *pFile = _wfopen(pWidePath, L"rb");
		bma_free(pWidePath);
		return pFile;
	#elif BMA_IS_POSIX
		bma_assert(pPath != NULL);
		return fopen(pPath, "rb");
	#else
		#error "Unsupported platform"
	#endif
}

BMA_DEF FILE *bma_fopen_wrt(const char *pPath) {
	#if BMA_IS_WINDOWS
		wchar_t *pWidePath;
		bma_assert(pPath != NULL);
		/* Under windows, the default narrow encoding isn't UTF-8,
		   so we use the wchar_t variant to get the file names right */
		pWidePath = bma_strWdup(pPath);
		FILE *pFile = _wfopen(pWidePath, L"wb");
		bma_free(pWidePath);
		return pFile;
	#elif BMA_IS_POSIX
		bma_assert(pPath != NULL);
		return fopen(pPath, "wb");
	#else
		#error "Unsupported platform"
	#endif
}

BMA_DEF bma_bool_t bma_rdFile(const char *pPath, bma_StrBldr *pOut) {
	FILE *pFile;
#if BMA_IS_WINDOWS
	long long fileSize;
#else
	long fileSize;
#endif
	size_t sFileSize;
	size_t numRead;
	bma_assert(pPath != NULL);
	bma_assert(pOut != NULL);
	pFile = bma_fopen_rd(pPath);
	if (pFile == NULL) return BMA_FALSE;
	if (fseek(pFile, 0, SEEK_END) != 0) {
		(void)fclose(pFile);
		return BMA_FALSE;
	}
#if BMA_IS_WINDOWS
	fileSize = _ftelli64(pFile);
#else	
	fileSize = ftell(pFile);
#endif
	if (fileSize < 0) {
		(void)fclose(pFile);
		return BMA_FALSE;
	}
	(void)fseek(pFile, 0L, SEEK_SET);
	sFileSize = (size_t)fileSize;
	bma_StrBldr_rsz(pOut, sFileSize);
	numRead = fread((char*)bma_StrBldr_getStr(pOut), 1, sFileSize, pFile);
	(void)fclose(pFile);
	if (numRead != sFileSize) {
		return BMA_FALSE;
	}
	return BMA_TRUE;
}

BMA_DEF bma_bool_t bma_wrtFile(const char *pPath, const char *pData, size_t dataSz) {
	FILE *pFile;
	size_t numWritten;
	bma_assert(pPath != NULL);
	bma_assert((pData != NULL) || (dataSz == 0));
	pFile = bma_fopen_wrt(pPath);
	if (pFile == NULL) return BMA_FALSE;
	numWritten = fwrite(pData, 1, dataSz, pFile);
	if (fclose(pFile) != 0) return BMA_FALSE;
	return (numWritten == dataSz);
}

BMA_DEF bma_bool_t bma_getHomeDir(bma_StrBldr* pOut) {
	#if BMA_IS_WINDOWS
		DWORD res;
		size_t i;
		bma_IMemAlloc *pAlloc = bma_getDfltMemAlloc();
		const wchar_t *const kNames[] = {
			L"HOME", L"USERPROFILE"
		};
		for(i=0; i<bma_ary_sz(kNames); ++i) {
			const wchar_t *pName = kNames[i];
			wchar_t* pContent;
			res = GetEnvironmentVariableW(pName, NULL, 0);
			if (res == 0) continue;
			pContent = (*pAlloc->pRllc)(pAlloc, NULL, (size_t)res * sizeof(wchar_t), NULL);
			(void)GetEnvironmentVariableW(pName, pContent, res);
			bma_StrBldr_appndUtf16(pOut, pContent);
			bma_free_ext(pAlloc, pContent);
			return BMA_TRUE;
		}
		return BMA_FALSE;
	#else
		const char *p;
		bma_assert(pOut != NULL);
		p = getenv("HOME");
		if (p == NULL) return BMA_FALSE;
		bma_StrBldr_appndStr(pOut, p);
		return BMA_TRUE;
	#endif
}

BMA_DEF bma_bool_t bma_getCwd(bma_StrBldr* pOut) {
	#if BMA_IS_WINDOWS
		DWORD res;
		size_t i;
		wchar_t *pContent;
		bma_IMemAlloc *pAlloc = bma_getDfltMemAlloc();
		res = GetCurrentDirectoryW(0, NULL);
		if (res == 0) return BMA_FALSE;
		pContent = (*pAlloc->pRllc)(pAlloc, NULL, (size_t)res * sizeof(wchar_t), NULL);
		(void)GetCurrentDirectoryW(res, pContent);
		bma_StrBldr_appndUtf16(pOut, pContent);
		bma_free_ext(pAlloc, pContent);
		return BMA_TRUE;
	#elif BMA_IS_POSIX
		bma_StrBldr_rsz(pOut, 256U); /* initial buffer size */
		for (;;) {
			errno = 0;
			if (getcwd((char *)bma_StrBldr_getStr(pOut), bma_StrBldr_getSz(pOut)) != NULL) {
				bma_StrBldr_rsz(pOut, strlen(bma_StrBldr_getStr(pOut)));
				return BMA_TRUE;
			}
			if (errno != ERANGE) {
				bma_StrBldr_clear(pOut);
				return BMA_FALSE; /* some other error occurred */
			}
			bma_StrBldr_rsz(pOut, bma_StrBldr_getSz(pOut) * 2U); /* double the buffer size and try again */
		}
	#else
		return BMA_FALSE;
	#endif
}

BMA_DEF void bma_entrPth(bma_StrBldr *pPath, const char *pSubPth) {
	bma_assert(pPath != NULL);
	bma_assert(pSubPth != NULL);
	if (!bma_StrBldr_endsWth(pPath, BMA_FS_SEP) &&
	    !bma_strtsWth(pSubPth, BMA_FS_SEP) &&
	    (bma_StrBldr_getSz(pPath) > 0)) {
		bma_StrBldr_appndStr(pPath, BMA_FS_SEP);
	}
	bma_StrBldr_appndStr(pPath, pSubPth);
}

BMA_DEF void bma_leavPth(bma_StrBldr *pSubPth) {
	size_t i;
	bma_assert(pSubPth != NULL);
	i = bma_StrBldr_getSz(pSubPth);
	while (i-- > 0) {
		char c = bma_StrBldr_at(pSubPth, i);
		if (c == BMA_FS_SEP[0]) {
			bma_StrBldr_rsz(pSubPth, i);
			return;
		}
	}
	bma_StrBldr_clear(pSubPth);
}

BMA_DEF bma_bool_t bma_creatDir(const char *pPath) {
#if BMA_IS_WINDOWS
	wchar_t* pWPath;
	bma_bool_t rslt = BMA_TRUE;
	DWORD attr;
	bma_assert(pPath != NULL);
	pWPath = bma_strWdup(pPath);
	attr = GetFileAttributesW(pWPath);
	if ((attr == INVALID_FILE_ATTRIBUTES) || (!(attr & FILE_ATTRIBUTE_DIRECTORY))) {
		rslt = (CreateDirectoryW(pWPath, NULL) == TRUE);
	}
	bma_free(pWPath);
	return rslt;
#elif BMA_IS_POSIX
	bma_bool_t rslt;
	if (bma_isDir(pPath)) return BMA_TRUE;
	rslt = (mkdir(pPath, 0755) != -1);
	return rslt;
#else
	return BMA_FALSE;
#endif
}

BMA_DEF bma_bool_t bma_creatDirs(const char *pPath) {
#if BMA_IS_WINDOWS
	bma_bool_t rslt = BMA_FALSE;
	bma_Utf16StrBldr chpped;
	wchar_t *p, *q;
	size_t l, i;
	DWORD attr;
	assert(pPath != NULL);
	if (pPath[0] == '\0') return BMA_FALSE;
	bma_Utf16StrBldr_ctor(&chpped);
	bma_Utf16StrBldr_appndStr(&chpped, pPath);
	p = (wchar_t*)bma_Utf16StrBldr_getUtf16Str(&chpped);
	l = bma_Utf16StrBldr_getSz(&chpped);
	for (i=2U; i<l; ++i) { /* 2U: Skip stuff like C: or double backslash */
		if (p[i] == (wchar_t)BMA_FS_SEP_CHR) {
			p[i] = L'\0';
			attr = GetFileAttributesW(p);
			if ((attr == INVALID_FILE_ATTRIBUTES) || (!(attr & FILE_ATTRIBUTE_DIRECTORY))) {
				if (!CreateDirectoryW(p, NULL)) goto out;
			}
			p[i] = (wchar_t)BMA_FS_SEP_CHR;
		}
	}
	attr = GetFileAttributesW(p);
	if ((attr == INVALID_FILE_ATTRIBUTES) || (!(attr & FILE_ATTRIBUTE_DIRECTORY))) {
		if (!CreateDirectoryW(p, NULL)) goto out;
	}
	rslt = BMA_TRUE;
out:
	bma_Utf16StrBldr_dtor(&chpped, NULL);
	return rslt;
#elif BMA_IS_POSIX
	bma_bool_t rslt = BMA_FALSE;
	bma_StrBldr chpped;
	char *p;
	size_t l, i;
	assert(pPath != NULL);
	if (pPath[0] == '\0') return BMA_FALSE;
	if (bma_isDir(pPath)) return BMA_TRUE;
	bma_StrBldr_ctor(&chpped);
	bma_StrBldr_appndStr(&chpped, pPath);
	p = (char*)bma_StrBldr_getStr(&chpped);
	l = bma_StrBldr_getSz(&chpped);
	for (i=1U; i<l; ++i) { /* 1U: skip initial separator if present */
		if (p[i] == BMA_FS_SEP_CHR) {
			p[i] = '\0';
			if (!bma_isDir(p)) {
				if (!bma_creatDir(p)) goto out;
			}
			p[i] = BMA_FS_SEP_CHR;
		}
	}
	if (!bma_isDir(p)) {
		if (!bma_creatDir(p)) goto out;
	}
	rslt = BMA_TRUE;
out:
	bma_StrBldr_dtor(&chpped, NULL);
	return rslt;
#else
	(void)pPath;
	return BMA_FALSE;
#endif
}

#if BMA_IS_WINDOWS

BMA_DEF void bma_entrPthUtf16(bma_Utf16StrBldr* pPath, const char* pSubPth) {
	bma_assert(pPath != NULL);
	bma_assert(pSubPth != NULL);
	if (!bma_Utf16StrBldr_endsWthUtf16(pPath, BMS_FS_SEP_UTF16) &&
		!bma_strtsWth(pSubPth, BMA_FS_SEP) &&
		(bma_Utf16StrBldr_getSz(pPath) > 0)) {
		bma_Utf16StrBldr_appndUtf16Str(pPath, BMS_FS_SEP_UTF16);
	}
	bma_Utf16StrBldr_appndStr(pPath, pSubPth);
}

BMA_DEF void bma_entrPthToUtf8(bma_StrBldr* pPath, const wchar_t* pSubPth) {
	bma_assert(pPath != NULL);
	bma_assert(pSubPth != NULL);
	if (!bma_StrBldr_endsWth(pPath, BMA_FS_SEP) &&
		!bma_strtsWthUtf16(pSubPth, BMS_FS_SEP_UTF16) &&
		(bma_StrBldr_getSz(pPath) > 0)) {
		bma_StrBldr_appndStr(pPath, BMA_FS_SEP);
	}
	bma_StrBldr_appndUtf16(pPath, pSubPth);
}


BMA_DEF void bma_leavPthUtf16(bma_Utf16StrBldr* pSubPth) {
	size_t i;
	bma_assert(pSubPth != NULL);
	i = bma_Utf16StrBldr_getSz(pSubPth);
	while (i-- > 0) {
		wchar_t c = bma_Utf16StrBldr_at(pSubPth, i);
		if (c == BMS_FS_SEP_UTF16[0]) {
			bma_Utf16StrBldr_rsz(pSubPth, i);
			return;
		}
	}
	bma_Utf16StrBldr_clear(pSubPth);
}

#endif

BMA_DEF bma_bool_t bma_isFile(const char *pPath) {
#if BMA_IS_WINDOWS
	wchar_t *pWidePath;
	DWORD attr;
	bma_assert(pPath != NULL);
	pWidePath = bma_strWdup(pPath);
	attr = GetFileAttributesW(pWidePath);
	bma_free(pWidePath);
	if (attr == INVALID_FILE_ATTRIBUTES) {
		return BMA_FALSE;
	}
	if (attr & FILE_ATTRIBUTE_DIRECTORY) {
		return BMA_FALSE;
	}
	return BMA_TRUE;
#elif BMA_IS_POSIX
	struct stat st;
	bma_assert(pPath != NULL);
	if (stat(pPath, &st) != 0) {
		return BMA_FALSE;
	}
	if (S_ISREG(st.st_mode)) {
		return BMA_TRUE;
	}
	return BMA_FALSE;
#else
	#error "Unsupported platform"
#endif
}

BMA_DEF bma_bool_t bma_isDir(const char *pPath) {
#if BMA_IS_WINDOWS
	wchar_t *pWidePath;
	DWORD attr;
	bma_assert(pPath != NULL);
	pWidePath = bma_strWdup(pPath);
	attr = GetFileAttributesW(pWidePath);
	bma_free(pWidePath);
	if (attr == INVALID_FILE_ATTRIBUTES) {
		return BMA_FALSE;
	}
	if (attr & FILE_ATTRIBUTE_DIRECTORY) {
		return BMA_TRUE;
	}
	return BMA_FALSE;
#elif BMA_IS_POSIX
	struct stat st;
	bma_assert(pPath != NULL);
	if (stat(pPath, &st) != 0) {
		return BMA_FALSE;
	}
	if (S_ISDIR(st.st_mode)) {
		return BMA_TRUE;
	}
	return BMA_FALSE;
#else
	#error "Unsupported platform"
#endif
}

BMA_DEF bma_bool_t bma_getFlTm(const char *pPath, bma_FlTm *pOut) {
	bma_assert(pPath != NULL);
	bma_assert(pOut != NULL);
#if BMA_IS_WINDOWS
	{
		wchar_t *pWidePath = bma_strWdup(pPath);
		WIN32_FILE_ATTRIBUTE_DATA data;
		ULARGE_INTEGER ticks;
		bma_bool_t result = BMA_FALSE;
		if (GetFileAttributesExW(pWidePath, GetFileExInfoStandard, &data)) {
			ticks.HighPart = data.ftLastWriteTime.dwHighDateTime;
			ticks.LowPart = data.ftLastWriteTime.dwLowDateTime;
			pOut->sec = (time_t)(ticks.QuadPart / 10000000ULL - 11644473600ULL);
			pOut->msec = (int)((ticks.QuadPart % 10000000ULL) / 10000ULL);
			result = BMA_TRUE;
		}
		bma_free(pWidePath);
		return result;
	}
#elif BMA_IS_POSIX
	{
		struct stat st;
		if (stat(pPath, &st) != 0) return BMA_FALSE;
		pOut->sec = st.st_mtime;
		#if defined(__APPLE__)
			pOut->msec = (int)(st.st_mtimespec.tv_nsec / 1000000L);
		#elif defined(__linux__) || defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__)
			pOut->msec = (int)(st.st_mtim.tv_nsec / 1000000L);
		#else
			pOut->msec = 0;
		#endif
		return BMA_TRUE;
	}
#else
	return BMA_FALSE;
#endif
}

BMA_DEF bma_bool_t bma_rmFile(const char *pPath) {
	bma_assert(pPath != NULL);
#if BMA_IS_WINDOWS
	{
		wchar_t *pWidePath = bma_strWdup(pPath);
		BOOL result = DeleteFileW(pWidePath);
		DWORD error = result ? ERROR_SUCCESS : GetLastError();
		bma_free(pWidePath);
		return (result || error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
			? BMA_TRUE : BMA_FALSE;
	}
#elif BMA_IS_POSIX
	if (unlink(pPath) == 0 || errno == ENOENT) return BMA_TRUE;
	return BMA_FALSE;
#else
	return BMA_FALSE;
#endif
}

BMA_DEF bma_bool_t bma_getFullPath(const char *pPath, bma_StrBldr *pOut) {
	bma_assert(pPath != NULL);
	bma_assert(pOut != NULL);
#if BMA_IS_WINDOWS
	{
		wchar_t *pWidePath = bma_strWdup(pPath);
		DWORD required = GetFullPathNameW(pWidePath, 0, NULL, NULL);
		wchar_t *pFullPath;
		DWORD written;
		if (required == 0) {
			bma_free(pWidePath);
			return BMA_FALSE;
		}
		pFullPath = (wchar_t*)bma_malloc_ext(bma_getDfltMemAlloc(),
		                                    ((size_t)required + 1U) * sizeof(wchar_t));
		written = GetFullPathNameW(pWidePath, required + 1U, pFullPath, NULL);
		bma_free(pWidePath);
		if (written == 0 || written > required) {
			bma_free(pFullPath);
			return BMA_FALSE;
		}
		bma_StrBldr_clear(pOut);
		bma_StrBldr_appndUtf16(pOut, pFullPath);
		bma_free(pFullPath);
		return BMA_TRUE;
	}
#elif BMA_IS_POSIX
	{
		#ifndef PATH_MAX
			#define PATH_MAX 4096
		#endif
		char resolved[PATH_MAX];
		if (realpath(pPath, resolved) == NULL) return BMA_FALSE;
		bma_StrBldr_clear(pOut);
		bma_StrBldr_appndStr(pOut, resolved);
		return BMA_TRUE;
	}
#else
	return BMA_FALSE;
#endif
}

bma_bool_t bma_scnFrFles_impl(const char *pPath, const char* pPrefix, bma_FlNmSet* pOut, bma_bool_t recursive, bma_dirEntFltr_t pFltr, void *pFltrUsrDta) {
#if BMA_IS_WINDOWS
	WIN32_FIND_DATAW fData;
	HANDLE h = INVALID_HANDLE_VALUE;
	bma_bool_t result = BMA_FALSE;
	bma_IMemAlloc *pAlloc;
	bma_Utf16StrBldr pathBldr;
	bma_StrBldr flNm;
	size_t oldSz;
	bma_assert(pPath != NULL);
	bma_assert(pPrefix != NULL);
	bma_assert(pOut != NULL);
	pAlloc = pOut->impl.pAlloc;
	bma_assert(pAlloc != NULL);
	bma_StrBldr_ctor_ext(&flNm, pAlloc);
	bma_StrBldr_appndStr(&flNm, pPrefix);
	oldSz = bma_StrBldr_getSz(&flNm);
	bma_Utf16StrBldr_ctor_ext(&pathBldr, pAlloc);
	bma_Utf16StrBldr_appndStr(&pathBldr, pPath);
	bma_entrPthUtf16(&pathBldr, "\\*"); /* append wildcard for FindFirstFileW */
	h = FindFirstFileW(bma_Utf16StrBldr_getUtf16Str(&pathBldr), &fData);
	bma_Utf16StrBldr_dtor(&pathBldr, pAlloc);
	if (h == INVALID_HANDLE_VALUE) {
		goto out;
	}
	do {
		bma_DirEnt ent;
		if ((wcscmp(fData.cFileName, L".") == 0) || (wcscmp(fData.cFileName, L"..") == 0)) {
			continue; /* skip current and parent directory entries */
		}
		if ((fData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
			ent.type = BMA_DIR_ENT_TYPE_DIR;
		} else {
			ent.type = BMA_DIR_ENT_TYPE_FILE;
		}
		bma_StrBldr_rsz(&flNm, oldSz);
		bma_entrPthToUtf8(&flNm, fData.cFileName);
		ent.pName = bma_StrBldr_getStr(&flNm);
		if ((pFltr == NULL) || (*pFltr)(&ent, pFltrUsrDta)) {
			char *pName = bma_strdup_ext(ent.pName, pAlloc);
			(void)bma_FlNmSet_put(pOut, &pName);
		}
		if (((fData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) && recursive) {
			bma_StrBldr subPath;
			bma_StrBldr subPrefix;
			bma_bool_t subRslt;
			bma_StrBldr_ctor_ext(&subPath, pAlloc);
			bma_StrBldr_appndStr(&subPath, pPath);
			bma_entrPthToUtf8(&subPath, fData.cFileName);
			bma_StrBldr_ctor_ext(&subPrefix, pAlloc);
			bma_StrBldr_appndStr(&subPrefix, pPrefix);
			bma_entrPthToUtf8(&subPrefix, fData.cFileName);
			subRslt = bma_scnFrFles_impl(bma_StrBldr_getStr(&subPath), bma_StrBldr_getStr(&subPrefix), pOut, recursive, pFltr, pFltrUsrDta);
			bma_StrBldr_dtor(&subPrefix, pAlloc);
			bma_StrBldr_dtor(&subPath, pAlloc);
			if (!subRslt) {
				goto out;
			}
		}
	} while (FindNextFileW(h, &fData));
	result = BMA_TRUE;
out:
	if (h != INVALID_HANDLE_VALUE) {
		FindClose(h);
	}
	bma_StrBldr_dtor(&flNm, NULL);
	return result;
#elif BMA_IS_POSIX
	DIR *pDir;
	struct dirent *pEnt;
	bma_bool_t result = BMA_FALSE;
	bma_IMemAlloc *pAlloc;
	bma_StrBldr flNm;
	size_t oldSz;
	bma_assert(pPath != NULL);
	bma_assert(pPrefix != NULL);
	bma_assert(pOut != NULL);
	pAlloc = pOut->impl.pAlloc;
	bma_assert(pAlloc != NULL);
	bma_StrBldr_ctor_ext(&flNm, pAlloc);
	bma_StrBldr_appndStr(&flNm, pPrefix);
	oldSz = bma_StrBldr_getSz(&flNm);
	pDir = opendir(pPath);
	if (pDir == NULL) {
		goto out;
	}
	while ((pEnt = readdir(pDir)) != NULL) {
		bma_DirEnt ent;
		if (strcmp(pEnt->d_name, ".") == 0 || strcmp(pEnt->d_name, "..") == 0) {
			continue; /* skip current and parent directory entries */
		}
		switch (pEnt->d_type) {
		case DT_REG: ent.type = BMA_DIR_ENT_TYPE_FILE; break;
		case DT_DIR: ent.type = BMA_DIR_ENT_TYPE_DIR; break;
		default: continue; /* skip unknown types */
		}
		bma_StrBldr_rsz(&flNm, oldSz);
		bma_entrPth(&flNm, pEnt->d_name);
		ent.pName = bma_StrBldr_getStr(&flNm);
		if ((pFltr == NULL) || (*pFltr)(&ent, pFltrUsrDta)) {
			char *pName = bma_strdup_ext(ent.pName, pAlloc);
			(void)bma_FlNmSet_put(pOut, &pName);
		}
		if ((pEnt->d_type == DT_DIR) && recursive) {
			bma_StrBldr subPath;
			bma_StrBldr subPrefix;
			bma_bool_t subRslt;
			bma_StrBldr_ctor_ext(&subPath, pAlloc);
			bma_StrBldr_appndStr(&subPath, pPath);
			bma_entrPth(&subPath, pEnt->d_name);
			bma_StrBldr_ctor_ext(&subPrefix, pAlloc);
			bma_StrBldr_appndStr(&subPrefix, pPrefix);
			bma_entrPth(&subPrefix, pEnt->d_name);
			subRslt = bma_scnFrFles_impl(bma_StrBldr_getStr(&subPath), bma_StrBldr_getStr(&subPrefix), pOut, recursive, pFltr, pFltrUsrDta);
			bma_StrBldr_dtor(&subPrefix, pAlloc);
			bma_StrBldr_dtor(&subPath, pAlloc);
			if (!subRslt) {
				goto out;
			}
		}
	}
	result = BMA_TRUE;
out:
	if (pDir != NULL) {
		(void)closedir(pDir);
	}
	bma_StrBldr_dtor(&flNm, NULL);
	return result;
#else
	return BMA_FALSE; /* Not implemented yet */
#endif
}

BMA_DEF bma_bool_t bma_scnFrFles(const char *pPath, bma_FlNmSet* pOut, bma_bool_t recursive, bma_dirEntFltr_t pFltr, void *pFltrUsrDta) {
	return bma_scnFrFles_impl(pPath, "", pOut, recursive, pFltr, pFltrUsrDta);
}

#ifdef __cplusplus
	} /* extern "C" */
#endif

#endif /* BMA_FS_IMPL || BMA_IMPL */

#ifdef BMA_FS_TEST

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef __cplusplus
	extern "C" {
#endif

void bma_test_exit_fail(const char *exp, const char *file, int line) {
	fprintf(stderr, "Expectation '%s' failed (file %s line %d)\n", exp, file, line);
	fflush(stderr);
	exit(1);
}

#define BMA_EXPECT(x) \
	do { \
		if(!(x)) { \
			bma_test_exit_fail(#x, __FILE__, __LINE__); \
		} \
	} while(0)

#define BMA_TEST(f) \
	do { \
		printf("Executing '" #f "()'...\n"); \
		f(); \
	} while(0)

void test_readWholeFile(void) {
	bma_StrBldr b;
	bma_StrBldr_ctor(&b);
#ifdef _WIN32
	BMA_EXPECT(bma_rdFile("C:\\Windows\\System32\\kernel32.dll", &b));
#else
	BMA_EXPECT(bma_rdFile("/etc/hosts", &b));
#endif
	BMA_EXPECT(bma_StrBldr_getStr(&b) != NULL);
	BMA_EXPECT(bma_StrBldr_getSz(&b) > 0);
	bma_StrBldr_dtor(&b, NULL);
}

void test_getHomeDir(void) {
	bma_StrBldr bldr;
	bma_bool_t result;
	bma_StrBldr_ctor(&bldr);
	result = bma_getHomeDir(&bldr);
	BMA_EXPECT(result);
	BMA_EXPECT(bma_StrBldr_getSz(&bldr) > 0);
	bma_StrBldr_dtor(&bldr, NULL);
}

void test_fileTimestampAndRemoval(void) {
	const char *pPath = "fs_test_timestamp.tmp";
	bma_FlTm time;
	bma_StrBldr fullPath;
	bma_StrBldr_ctor(&fullPath);
	BMA_EXPECT(bma_wrtFile(pPath, "timestamp", strlen("timestamp")));
	BMA_EXPECT(bma_getFlTm(pPath, &time));
	BMA_EXPECT(time.msec >= 0 && time.msec <= 999);
	BMA_EXPECT(bma_getFullPath(pPath, &fullPath));
	BMA_EXPECT(bma_StrBldr_getSz(&fullPath) > strlen(pPath));
	BMA_EXPECT(bma_rmFile(pPath));
	BMA_EXPECT(!bma_isFile(pPath));
	BMA_EXPECT(bma_rmFile(pPath));
	bma_StrBldr_dtor(&fullPath, NULL);
}

bma_bool_t test_filterFile(const bma_DirEnt *pEnt, void *pUsrDta) {
	const char *pName = (const char*)pUsrDta;
	return (strcmp(pEnt->pName, pName) == 0);
}

void test_scanFiles(void) {
	bma_FlNmSet entries;
	char *pKey;
	bma_StrBldr path;
	size_t size;
	bma_StrBldr_ctor(&path);
#if BMA_IS_WINDOWS
	{
		const char *p;
		for (p = __FILE__; *p != '\0'; ++p) {
			bma_StrBldr_appndChr(&path, (*p == '/') ? '\\' : *p, 1u);
		}
	}
#else
	bma_StrBldr_appndStr(&path, __FILE__);
#endif
	bma_leavPth(&path);
	bma_FlNmSet_ctor(&entries);

	BMA_EXPECT(bma_scnFrFles(bma_StrBldr_getStr(&path), &entries, BMA_FALSE, NULL, NULL));
	pKey = (char*)"fs.h";
	BMA_EXPECT(bma_FlNmSet_cntns(&entries, &pKey));
	size = bma_FlNmSet_getSz(&entries);
	BMA_EXPECT(bma_scnFrFles(bma_StrBldr_getStr(&path), &entries, BMA_FALSE, NULL, NULL));
	BMA_EXPECT(bma_FlNmSet_getSz(&entries) == size);

	bma_FlNmSet_clear(&entries);
	bma_leavPth(&path);
	pKey = (char*)"bma" BMA_FS_SEP "fs.h";
	BMA_EXPECT(bma_scnFrFles(bma_StrBldr_getStr(&path), &entries, BMA_TRUE, &test_filterFile, (void*)pKey));
	BMA_EXPECT(bma_FlNmSet_getSz(&entries) == 1u);
	BMA_EXPECT(bma_FlNmSet_cntns(&entries, &pKey));
	BMA_EXPECT(bma_scnFrFles(bma_StrBldr_getStr(&path), &entries, BMA_TRUE, &test_filterFile, (void*)pKey));
	BMA_EXPECT(bma_FlNmSet_getSz(&entries) == 1u);

	bma_FlNmSet_dtor(&entries, NULL);
	bma_StrBldr_dtor(&path, NULL);
}

#ifdef __cplusplus
	} /* extern "C" */
#endif

BMA_MAIN(argc, argv) {
	(void)argc;
	(void)argv;
	BMA_TEST(test_readWholeFile);
	BMA_TEST(test_getHomeDir);
	BMA_TEST(test_fileTimestampAndRemoval);
	BMA_TEST(test_scanFiles);

	printf("All tests passed.\n");
	fflush(stdout);
	return 0;
}

#endif /* BMA_FS_TEST */

#endif /* BMA_FS_H_INCLUDED */
