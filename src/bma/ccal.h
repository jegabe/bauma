#ifndef BMA_CCAL_H_INCLUDED
#define BMA_CCAL_H_INCLUDED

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

Bau 'ma's general purpose C container and algorithms library (CCAL).
This is to be some kind of STL-like library, but in the spirit of C.
This means that containers treat their data as opaque (void* plus size_t pair)
and move memory around, just like qsort(), memcpy() and memmove() does.
Fun fact: C had "move semantics" from the beginning *grin*.

CCAL has no dependencies except for some common C89 header such as <string.h>,
<stdlib.h> and <stddef.h>, so it should compile everywhere.

The following data structures and algorithms are supported:

- bma_Vec: Powerful, general purpose dynamic array, also nestable in other containers
- bma_HshMp: Hash map with owned keys and values
- bma_HshSt: Hash set with owned keys

How to include in other projects:

This is an stb-style C header only library.
Just download this file and #include <bauma/ccal.h> and you're done when only declarations
are needed.
When also the function definitions are needed, define the macro BMA_CCAL_IMPL or BMA_IMPL
and #include <bauma/ccal.h> after that, but only in one source file. Or just pass ccal.h to
a compiler as C source file and pass "-DBMA_CCAL_IMPL" which will give an object file
containg the function definitions, which can be linked afterwards.

*/

#include <stddef.h> /* for size_t, NULL and stuff */
#include <limits.h> /* for size limits */
#include <stdarg.h> /* for va_list, va_start, va_end */
#include <assert.h>
#ifdef __cplusplus
	#include <cstddef>
#endif

#ifdef bma_ccal_cstm_assert
	#define bma_assert(x) bma_ccal_cstm_assert(x)
#else
	#define bma_assert(x) assert(x)
#endif

#ifndef BMA_DEF
	#define BMA_DEF
#endif

/* Define this before including when something else is needed */
#ifndef BMA_DBG
	#ifdef NDEBUG /* Standard way of detecting release build */
		#define BMA_DBG 0 /* release build */
	#else
		#define BMA_DBG 1 /* debug build */
	#endif
#endif

/* Optional parameters only present in debug builds */
#if BMA_DBG
	#define BMA_DBG_OPT_PARAM(x) , x
#else
	#define BMA_DBG_OPT_PARAM(x)
#endif

/* Detect old vs. new langugage standards. C99 and C++11 and
   newer are considered "modern" */
#if defined(__cplusplus) && (__cplusplus >= 201103L)
	#define BMA_MDRN_C 1
#elif ((!defined(__cplusplus)) && (__STDC_VERSION__ >= 199901L))
	#define BMA_MDRN_C 1
#elif (defined(_MSC_VER) && (_MSC_VER >= 1900))
	/* _MSVC defines its __STDC_VERSION__ lower than it needs to be: VS2015 basically supports modern C */
	#define BMA_MDRN_C 1
#else
	#define BMA_MDRN_C 0 /* old compilers */
#endif

/* Static assertions */

#if defined(__cplusplus) && (__cplusplus >= 201103L)
	#define BMA_STATIC_ASSERT(x) static_assert((x), "Static assertion failed: " #x)
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
	#define BMA_STATIC_ASSERT(x) _Static_assert((x), "Static assertion failed: " #x)
#else
	#define BMA_STATIC_ASSERT(x) extern char bma_static_assertion_failed_##__LINE__[(x) ? 1 : -1]
#endif

/* OS detection */

#if defined(__MSDOS__) || defined(MSDOS) || defined(_MSDOS)
	#define BMA_IS_DOS 1
#else
	#define BMA_IS_DOS 0
#endif

#ifdef _WIN32
	#define BMA_IS_WINDOWS 1
#else
	#define BMA_IS_WINDOWS 0
#endif

#if defined (__unix__) || defined(__unix) || defined(unix) || \
    defined(__linux__) || defined(__gnu_linux__) || \
    defined(__APPLE__) || defined(__MACH__) || \
    defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__) || defined(__DragonFly__)
	#define BMA_IS_POSIX 1
#else
	#define BMA_IS_POSIX 0
#endif

/* Boolean data type */
#ifdef __cplusplus
	typedef bool bma_bool_t;
#else /* C */
	#if BMA_MDRN_C
		typedef _Bool bma_bool_t;
	#else /* older C compiler */
		typedef unsigned char bma_bool_t;
	#endif
#endif

#define BMA_TRUE  ((bma_bool_t)1)
#define BMA_FALSE ((bma_bool_t)0)

#define bma_bool2str(x) ((x) ? "true" : "false")

#if BMA_IS_WINDOWS
	/* Native Windows encoding is UTF-16, so wchar_t APIs and operations needed. */
	#include <wchar.h>
#endif

/* Find fitting (u)intmax_t data type */
#if BMA_MDRN_C
	#include <stdint.h>
	typedef intmax_t bma_intmax_t;
	typedef uintmax_t bma_uintmax_t;
	#if UINTMAX_MAX == UINT_MAX
		#define BMA_INTMAX_PRFX ""
		#define BMA_INTMAX_MIN INT_MIN
		#define BMA_INTMAX_MAX INT_MAX
		#define BMA_UINTMAX_MAX UINT_MAX
	#elif UINTMAX_MAX == ULONG_MAX
		#define BMA_INTMAX_PRFX "l"
		#define BMA_INTMAX_MIN LONG_MIN
		#define BMA_INTMAX_MAX LONG_MAX
		#define BMA_UINTMAX_MAX ULONG_MAX
	#elif UINTMAX_MAX == ULLONG_MAX
		#define BMA_INTMAX_PRFX "ll"
		#define BMA_INTMAX_MIN LLONG_MIN
		#define BMA_INTMAX_MAX LLONG_MAX
		#define BMA_UINTMAX_MAX ULLONG_MAX
	#else
		#error "Can't detect printf prefix for bma_(u)intmax_t"
	#endif
	#if UINTMAX_MAX > 0xFFFFFFFFFFFFFFFF
		#error "Can't handle UINTMAX_MAX greater than 64 bits, please fix"
	#elif UINTMAX_MAX >= 0xFFFFFFFFFFFFFFFF
		#define BMA_UINTMAX_MAX_DEC_LEN 20u
	#elif UINTMAX_MAX >= 0xFFFFFFFF
		#define BMA_UINTMAX_MAX_DEC_LEN 11u
	#endif
#else /* older compiler */
	/* This is a guess but usually those types reflect
		the maximum (C89, C++98) */
	typedef long bma_intmax_t;
	typedef unsigned long bma_uintmax_t;
	#define BMA_INTMAX_PRFX "l"
	#define BMA_INTMAX_MIN LONG_MIN
	#define BMA_INTMAX_MAX LONG_MAX
	#define BMA_UINTMAX_MAX ULONG_MAX
	#if ULONG_MAX > 0xFFFFFFFFFFFFFFFF
		#error "Can't handle UINTMAX_MAX greater than 64 bits, please fix"
	#elif ULONG_MAX >= 0xFFFFFFFFFFFFFFFF
		#define BMA_UINTMAX_MAX_DEC_LEN 20u
	#elif ULONG_MAX >= 0xFFFFFFFF
		#define BMA_UINTMAX_MAX_DEC_LEN 11u
	#endif
#endif

/* Max. value of size_t data type */
#ifdef SIZE_MAX /* Available on modern compilers */
	#define BMA_SIZE_MAX SIZE_MAX
#elif defined(_WIN64)
	#define BMA_SIZE_MAX (0xFFFFFFFFFFFFFFFF)
#elif defined(_WIN32) /* but not _WIN64 */
	#define BMA_SIZE_MAX (0xFFFFFFFF)
#elif defined(__SIZEOF_POINTER__)
	#if ((__SIZEOF_POINTER__ * CHAR_BIT) == 64)
		#define BMA_SIZE_MAX (0xFFFFFFFFFFFFFFFF)
	#elif ((__SIZEOF_POINTER__ * CHAR_BIT) == 32)
		#define BMA_SIZE_MAX (0xFFFFFFFF)
	#elif ((__SIZEOF_POINTER__ * CHAR_BIT) == 16)
		#define BMA_SIZE_MAX (0xFFFF)
	#else
		#error "Can't determine SIZE_MAX for this __SIZEOF_POINTER__, please fix"
	#endif
#else
	#error "Can't determine SIZE_MAX for this platform, please fix"
#endif

BMA_STATIC_ASSERT(((size_t)BMA_SIZE_MAX) == BMA_SIZE_MAX); /* no narrowing conversion */
BMA_STATIC_ASSERT((((size_t)BMA_SIZE_MAX) + 1u) == 0u);    /* the real maximum */

/* What prefix to use to printf a size_t */
#if BMA_MDRN_C
	#define BMA_SIZE_T_PRFX "z"
#elif (BMA_SIZE_MAX == UINT_MAX)
	#define BMA_SIZE_T_PRFX ""
#elif (BMA_SIZE_MAX == ULONG_MAX)
	#define BMA_SIZE_T_PRFX "l"
#elif defined(ULLONG_MAX) && (BMA_SIZE_MAX == ULLONG_MAX)
	#define BMA_SIZE_T_PRFX "ll"
#else
	#error "Can't determine printf specifier of size_t for this platform, please fix"
#endif

/* Find type with max. alignment requirements*/
#ifdef __cplusplus
	#if BMA_MDRN_C /* C++11 or newer */
		typedef std::max_align_t bma_max_align_t;
	#else
		typedef double bma_max_align_t;
	#endif
#else /* C */
	#if (__STDC_VERSION__ >= 201112L)
		#ifdef _MSC_VER
			/* Visual Studio misses that */
			typedef double bma_max_align_t;
		#else
			typedef max_align_t bma_max_align_t;
		#endif
	#else
		typedef double bma_max_align_t;
	#endif
#endif

#ifndef bma_lndr_cast
	#if defined(__cplusplus) && (__cplusplus >= 201703L)
		#include <new>
		/* C++17 introduces std::launder for casting raw memory (byte array) into types */
		#define bma_lndr_cast(type, ptr) ::std::launder((type*)(ptr))
	#else
		#define bma_lndr_cast(type, ptr) ((type*)(ptr))
	#endif
#endif

/* Support for suppression of maybe unused static inline functions */
#if (defined(__cplusplus) && __cplusplus >= 201703L)
	#define BMA_MAYBE_UNUSED [[maybe_unused]]
#elif (defined(__GNUC__) && (__GNUC__ >= 3))
	#define BMA_MAYBE_UNUSED __attribute__((unused))
#elif defined(__clang__)
	#define BMA_MAYBE_UNUSED __attribute__((unused))
#else /* Unknown compiler */
	#define BMA_MAYBE_UNUSED
#endif

#ifdef __cplusplus
	#define BMA_COMPILER_SUPPORTS_INLINE 1
#elif (defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 199901L))
	#define BMA_COMPILER_SUPPORTS_INLINE 1
#elif (defined(__GNUC__) && ((__GNUC__ > 3) || ((__GNUC__ == 3 && __GNUC_MINOR__ >= 1))))
	#define BMA_COMPILER_SUPPORTS_INLINE 1
#elif defined (__clang__)
	#define BMA_COMPILER_SUPPORTS_INLINE 1
#elif (defined(_MSC_VER) && (_MSC_VER >= 1200))
	#define BMA_COMPILER_SUPPORTS_INLINE 1
#else
	#define BMA_COMPILER_SUPPORTS_INLINE 0
#endif

/*
Support for static inline functions, if the compiler supports it.
For old or unknown compilers, it just resolves into a normal static function
which might produce slower and bloatier code, but it will still
compile and work just fine
*/
#if BMA_COMPILER_SUPPORTS_INLINE
	#if !defined(__cplusplus) && (!defined(__STDC_VERSION__) || (__STDC_VERSION__ < 199901L))
		#if defined(__GNUC__) || defined(__clang__)
			#define BMA_INLINE BMA_MAYBE_UNUSED static __inline__
		#elif defined(_MSC_VER)
			#define BMA_INLINE BMA_MAYBE_UNUSED static __inline
		#else
			#define BMA_INLINE BMA_MAYBE_UNUSED static
		#endif
	#else
		#define BMA_INLINE BMA_MAYBE_UNUSED static inline
	#endif
#else
	#define BMA_INLINE BMA_MAYBE_UNUSED static
#endif

/*! For %g to printf double's that don't loose precision when re-parsed from string */
#define BMA_DBL_DEC_PRECSN_STR "17"

/*!
When printf'ing a double with %.17g, this is the max. num of characters put out
inclusive a possible null terminator.
Example: "-9.999999999999999e+308"
*/
#define BMA_DBL_PRNT_NUM 25u

#ifdef __cplusplus
	extern "C" {
#endif

/*! Initial dynamic array capacity for various containers */
#define BMA_INIT_CAP 16u

/*! Capacity increase for various containers */
#define bma_cap_incr(cap) ((cap) + ((cap) / 2u)) /* cap growth 1.5 */

#define bma_min(a, b) ((a) < (b) ? (a) : (b))
#define bma_max(a, b) ((a) < (b) ? (a) : (b))
#define bma_ary_sz(a) (sizeof(a)/sizeof(a[0]))

typedef struct bma_IMemAlloc {
	void *(*pRllc)(void *pSelf,
	               void *pOld,
	               size_t newSz,
	               size_t *pOptRealSz);
} bma_IMemAlloc;

extern const bma_IMemAlloc bma_dfltMemAlloc;

#define bma_getDfltMemAlloc() \
	((bma_IMemAlloc* const)&bma_dfltMemAlloc)

#define bma_malloc_ext(pAlloc, size) \
	((*(pAlloc)->pRllc)((pAlloc), NULL, (size), NULL))

#define bma_malloc(size) bma_malloc_ext(bma_getDfltMemAlloc(), size)

#define bma_malloc_d_ext(pAlloc, datatype) \
	((datatype*)((*(pAlloc)->pRllc)((pAlloc), NULL, sizeof(datatype), NULL)))

#define bma_malloc_d(datatype) bma_malloc_d_ext(bma_getDfltMemAlloc(), datatype)

#define bma_free_ext(pAlloc, p) \
	((void)((*(pAlloc)->pRllc)((pAlloc), (p), 0, NULL)))

#define bma_free(p) bma_free_ext(bma_getDfltMemAlloc(), (p))

#define bma_realloc_ext(pAlloc, pOld, newSz) \
	((*(pAlloc)->pRllc)((pAlloc), (pOld), newSz, NULL))

#define bma_realloc(pOld, newSz) bma_realloc_ext(bma_getDfltMemAlloc(), pOld, newSz)

BMA_DEF void *bma_realloc_d_impl(bma_IMemAlloc *pAlloc, void *pOld, size_t typeSize, size_t newCnt, size_t *pOptRealNewCnt);

#define bma_realloc_d_ext(pAlloc, type, pOld, newCnt, pRealNewCnt) \
	(type*)bma_realloc_d_impl((pAlloc), (void*)(pOld), sizeof(type), (newCnt), (pRealNewCnt))

#define bma_realloc_d(pOld, type, newCnt) bma_realloc_d_ext(bma_getDfltMemAlloc(), pOld, type, newCnt)

typedef void (*bma_dtor_t)(void *p, bma_IMemAlloc *pOptAlloc);

typedef void (*bma_each_t)(void *pCurrentElement, void *pOptUsrDta);

typedef size_t (*bma_hash_t)(const void *pKey);

typedef bma_bool_t (*bma_eq_t)(const void *pLhs, const void *pRhs);

typedef void (*bma_cpy_t)(void* pDst, const void *pSrc, bma_IMemAlloc *pAlloc);

/*! \brief Prints error message to stderr and calls abort() to terminate the application */
BMA_DEF void bma_exit_err(const char *msg);

/*!
Returns the proper memory alignment for a data type of known size.
For char, this will return 1 and so on. The maximum possible value is
the alignment of bma_memalign_t. The return value is guaranteed to
be a power of two.
 */
BMA_DEF size_t bma_alignof(size_t typeSz);

/*!
Does run-time structure alignment (insert gaps where needed) to fit a new data type
at a known offset by conditionally increasing that offset.
Example for a compiler-generated "gapped" structure:
\code
struct X { char a, int b; };
\endcode
The compiler will insert gap bytes (usually 3 bytes for 32 bit machines)
between element "a" and "b".
If such gaps need to be calculated at run-time rather than compile time,
for instance in type-generic containers like bma_HshMp,
bma_memgap() can be called to find suitable offsets for structuring
data in memory.
\param offset A data structure offset in bytes
\param typeSize Size of a data type that has to be put at that offset
\return Adjusted offset which might contain gap bytes; the returned value is bigger
        or equal to offset
*/
BMA_DEF size_t bma_memgap(size_t offset, size_t typeSize);

/*!
Can be used as element destructor (e.g. for vectors) when the container
element type is just a pointer to a memory block allocated with some allocator.
This function dereferences the pointer (after casting it to void**) an calls
the passed allocator on the de-referenced pointer to free the memory
block. Usage example: bma_Vec constructed with "char*" as data type where
each element is a heap-allocated string (e.g. created by bma_strdup).
ATTENTION: This is a very simple implementation; For more complex elements that
also need destruction besides freeing of memory, this function might not do enough.
So this is just for memory blocks containing plain old data.
 */
BMA_DEF void bma_memblck_dtor(void* ppMemBlock, bma_IMemAlloc *pAlloc);

BMA_DEF size_t bma_strhash(const void *ppStr);

BMA_DEF bma_bool_t bma_streq(const void* ppLhs, const void *ppRhs);

/*
\brief Allocates a copy of the passed null-terminated string and returns it
\param p A null-terminated string
\param alloc Memory allocator to be used
*/
BMA_DEF char* bma_strdup_ext(const char* p, bma_IMemAlloc *pAlloc);

/*!
\brief Short-hand of bma_strdup_ext() using the default allocator
\param p A null-terminated string
*/
#define bma_strdup(p) bma_strdup_ext(p, bma_getDfltMemAlloc())

/*
\brief Allocates a copy of the passed null-terminated string and returns it
\param p A null-terminated string
\param alloc Memory allocator to be used
*/
BMA_DEF char *bma_strndup_ext(const char* p, size_t n, bma_IMemAlloc *pAlloc);

/*
\brief Determines how big a buffer must be to printf into it, INCLUDING the null terminator, and returns that size.
       In case of errors, the application is terminated. This function won't return any size less than 1.
\param pFmt A null-terminated string describing a printf format
\param args A variadic argument list initialized by va_start
\return A suitable buffer size for doing a sprintf() or snprintf()
*/
BMA_DEF size_t bma_printfSz(const char* pFmt, va_list args);

/*
\brief Determines the needed buffer size for printing, allocates it using the default memory
       allocator, prints into the allocated buffer (inclusive NULL terminator) and returns
       the allocated buffer with the printed string
\param pAlloc The memory allocator to use
\param pFmt A null-terminated string describing a printf format
\return A null-terminated string (which must be freed after use) containing the content
*/
BMA_DEF char* bma_strPrintf_ext(bma_IMemAlloc *pAlloc, const char* pFmt, ...);

/*
\brief Same as bma_strPrintf_ext but using the default mem allocator
       Can't use a macro here because old-style C doesn't support variadic macros yet.
\param pFmt A null-terminated string describing a printf format
\return A null-terminated string (which must be freed after use) containing the content
*/
BMA_DEF char* bma_strPrintf(const char* pFmt, ...);

/*!
\brief Short-hand of bma_strdup_ext() using the default allocator
\param p A null-terminated string
*/
#define bma_strndup(p, l) bma_strndup_ext(p, l, bma_getDfltMemAlloc())

/*!
\brief Tokenizes a string using the specified delimiters which are single characters.
IMPORTANT: This function modifies the string by replacing all characters that match the delimiters with
the '\0' character. This results in many consecutive null terminated substrings which can be accessed individually,
e.g. with the function bma_strNextTok.
Example: When calling with the string "a;b:c" and pDelim is set to ";:", the string will be modified to "a\0b\0c"
and the function will return 5 which is the original string length. When the source string would have been "a;b:c:", the string will be modified to "a\0b\0c\0"
and the function would return still 5 because a new end marker was introduced, effectively reducing the string by one byte.
This function returns the length of the pStr string which needs to be passed to bma_strNextTok to continue tokenization.
\param pStr The string to tokenize. This string will be modified.
\param pDelim The delimiter string; each character in this string is considered a delimiter.
\return The length of the original string, possible modified/shortened when additional null chars were inserted
        at the end of the source string, effectively reducing its length.
*/
BMA_DEF size_t bma_strTok(char *pStr, const char* pDelim);

/*!
\brief Returns the next token from a tokenized string previously processed with bma_strTok().
Such a string may look like "a\0\0b\0\c\0" and contain the tokens a, b and c.
Between the tokens, any number of null bytes/characters may appear, which this function skips to find the next token.
Usage example:
\code
char str[] = "a;b;c";
char *pStr, *pTok;
size_t len;
len = bma_strTok(str, ";");
pStr = &str[0];
while ((pTok = bma_strNextTok(&pStr, &len)) != NULL) {
  ... do sth with pTok
}
\endcode
\param ppStr Pointer to a string pointer, will be incremented to point after the next token after the call
\param pLen Pointer to a size_t variable that will be adjusted to the remaining string
\return A pointer to the next token, or NULL if no more tokens are found.
*/
BMA_DEF char *bma_strNextTok(char **ppStr, size_t* pLen);

/*!
\brief Simplistic in-place string replacement, replacing all occurence of
pFrom in the string pStr by the pTo string. Works only when the length of
the pTo substring is less or equal to the pFrom substring, so only when the string
length can potentially become smaller or stays equal. This is so because this
function won't allocate memory for a new string.
What is does though is to squeeze/shrink the pStr string when the replacement
leads to a smaller string.
\param pStr String which will be modified by the replacement
\param pFrom Sub-string in pStr to be replaced by pTo
\param pTo replacement, must be smaller or equal in length to pFrom
\return BMA_TRUE when length of pTo is less or equal to pFrom. BMA_FALSE in all other
        cases, which is that the replacement couldn't be performed.
        However, when pFrom is an empty string, this function will return BMA_TRUE and do nothing.
        When at compile it can be made sure that BMA_TRUE whould be returned in any case,
        the return value can be ignored.
*/
BMA_DEF bma_bool_t bma_strRplc(char *pStr, const char *pFrom, const char *pTo);

/*!
\brief Complex replacement-duplication involving allocating a new string using
       the passed allocator with potential growth of
       the string. Does not modify input string but returns a new one which must later be de-allocated.
       In contrast to bma_strRplc, this version can replace a shorter sub-string with a longer one.
\param pStr Source string which will be read
\param pFrom Sub-string which should be replaced by pTo
\param pAlloc The allocator to be used
\return A null-terminated copy allocated with pAlloc and filled with the source string where every occurence
        of pFrom has been replaced by pTo.
        When pFrom is an empty string, this function just returns a copy of the input string
*/ 
BMA_DEF char *bma_strRplcDup_ext(const char *pStr, const char *pFrom, const char *pTo, bma_IMemAlloc *pAlloc);

/*! \brief Same but using the default memory allocator */
#define bma_strRplcDup(pStr, pFrom, pTo) bma_strRplcDup_ext(pStr, pFrom, pTo, bma_getDfltMemAlloc())

/*!
\brief Looks for leading- and trailing whitespace in the string and shortens the
string by stripping that whitespace, potentially moving the string to the beginning of the buffer.
The string is modified in place.
*/
BMA_DEF void bma_trmWhtSpc(char *pStr);

/*!
\brief Returns pStr if pStr is not NULL, otherwise returns an empty string.
To be used to access string pointers that are probably NULL,
but where a valid null terminated string is needed in any case.
*/
BMA_DEF const char *bma_getStr(const char *pStr);

#if BMA_IS_WINDOWS

/*!
\brief Calculates the buffers size needed to encode the passed
UTF-16 string into a UTF-8 encoded buffer, without the terminating
'\0'. Can be used to pre-determine the needed buffer size for
a later conversion.
Since Windows is very UTF-16 centric and we use UTF-8 in this
library, having such a function to quickly calculate is useful.
*/
BMA_DEF size_t bma_utf16ToUtf8Len(const wchar_t* pUtf16);


/*!
\brief Calculates the buffer size needed to encode the passed UTF-8 string into
a UTF-16 encoded buffer, without the terminating '\0'.
Can be used to prepare for WinAPI calls which are natively UTF-16.
\param pUtf8 A null-terminated UTF-8 string
\return The size of the buffer needed for the UTF-16 encoded string
*/
BMA_DEF size_t bma_utf8ToUtf16Len(const char* pUtf8);

/*!
\brief Converts UTF-16 into UTF-8, e.g. to convert the result of WinAPI
functions. The buffer size must be big enough to also hold the terminating
'\0' character, i.e. at least bma_utf16ToUtf8Len(pUtf16) + 1.
Unpaired surrogates are replaced by U+FFFD.
\return BMA_FALSE if the buffer is too small; then an empty string is
written to pUtf8 (if utf8BufSize > 0).
*/
BMA_DEF bma_bool_t bma_utf16ToUtf8(char* pUtf8, size_t utf8BufSize, const wchar_t* pUtf16);

/*!
\brief Converts UTF-8 into UTF-16, e.g. to prepare strings for WinAPI calls.
The buffer size must be big enough to also hold the terminating '\0' character,
i.e. at least bma_utf8ToUtf16Len(pUtf8) + 1.
Each byte not being part of a well-formed UTF-8 sequence is replaced by U+FFFD.
\return BMA_FALSE if the buffer is too small; then an empty string is
written to pUtf16 (if utf16BufSize > 0).
*/
BMA_DEF bma_bool_t bma_utf8ToUtf16(wchar_t* pUtf16, size_t utf16BufSize, const char* pUtf8);

/* Convert UTF-8 to UTF-16LE and return copy on heap */
BMA_DEF wchar_t *bma_strWdup_ext(const char *pStr, bma_IMemAlloc *pAlloc);

#define bma_strWdup(pStr) bma_strWdup_ext(pStr, bma_getDfltMemAlloc())

/* Convert UTF-16LE to UTF-8 and return copy on heap */
BMA_DEF char *bma_wStrDup_ext(const wchar_t *pStr, bma_IMemAlloc *pAlloc);

#define bma_wStrDup(pStr) bma_wStrDup_ext(pStr, bma_getDfltMemAlloc())

/*!
\brief Returns size of a Windows double-null-terminated string, as one
returned by the function GetEnvironmentStringsW(),
without counting the final terminating null character
*/
BMA_DEF size_t bma_dblNllTrmStrLen(const wchar_t *p);


#endif /* BMA_IS_WINDOWS */

/*!
\brief Checks if all bytes in a field are zero.
*/
BMA_DEF bma_bool_t bma_isAllZero(const void *pField, size_t fieldSz);

BMA_DEF void *bma_memmem(const void *pHayStack, size_t hayStackSize, const void *pNeedle, size_t needleSize);

BMA_DEF bma_bool_t bma_strtsWth(const char *pStr, const char* pPrefix);
BMA_DEF bma_bool_t bma_endsWth(const char *pStr, const char* pSuffix);

#if BMA_IS_WINDOWS

BMA_DEF bma_bool_t bma_strtsWthUtf16(const wchar_t* pStr, const wchar_t* pPrefix);
BMA_DEF bma_bool_t bma_endsWthUtf16(const wchar_t* pStr, const wchar_t* pSuffix);

#endif

/*!
\brief A string that knows its length and isn't necessarily
null terminated. Useful for hash map keys where null terminated strings
are too limiting.
Initializing is so simple that no specific ctor is provided, but
a dtor for usage inside of containers and hash/compare algos
for usage as hash map key
*/
typedef struct bma_StrN {
	char *p;
	size_t len;
} bma_StrN;

BMA_DEF size_t bma_StrN_hash(const bma_StrN *pSelf);
BMA_DEF bma_bool_t bma_StrN_eq(const bma_StrN *pLhs, const bma_StrN *pRhs);

/*
  Pre-requisite for using this: member "p" is heap-allocad with same pAlloc
*/
BMA_DEF void bma_StrN_dtor(bma_StrN *pSelf, bma_IMemAlloc *pAlloc);


typedef struct bma_Vec {
	void           *pData;
	size_t         elemSz;
	size_t         size;
	size_t         cap;
	bma_dtor_t     pElemDtor;
	bma_IMemAlloc  *pAlloc;
#if BMA_DBG
	const char     *pType;
#endif
} bma_Vec;


BMA_DEF void bma_Vec_ctor_impl(
	bma_Vec *pSelf,
	size_t elemSize, 
	bma_dtor_t pElemDtor,
	bma_IMemAlloc *pAlloc
	BMA_DBG_OPT_PARAM(const char* pType)
);

#define bma_Vec_ctor_ext(pSelf, type, pElemDtor, pAlloc) \
	bma_Vec_ctor_impl( \
		pSelf, \
		sizeof(type), \
		pElemDtor, \
		pAlloc \
		BMA_DBG_OPT_PARAM(#type) \
	)

#define bma_Vec_ctor(pSelf, type, pElemDtor) \
	bma_Vec_ctor_impl( \
		pSelf, \
		sizeof(type), \
		pElemDtor, \
		bma_getDfltMemAlloc() \
		BMA_DBG_OPT_PARAM(#type) \
	)

BMA_DEF void bma_Vec_dtor(bma_Vec *pSelf, bma_IMemAlloc *pAlloc);

BMA_DEF void bma_Vec_rsrv(bma_Vec *pSelf, size_t num);

BMA_DEF void bma_Vec_appnd_impl(
	bma_Vec *pSelf,
	void *pElem
	BMA_DBG_OPT_PARAM(const char* pType)
);

#define bma_Vec_appnd(pSelf, type, pElem) \
	bma_Vec_appnd_impl( \
		pSelf, \
		pElem \
		BMA_DBG_OPT_PARAM(#type) \
	)

#if BMA_DBG
	BMA_DEF void *bma_Vec_at_impl_D(bma_Vec *pSelf, size_t index, size_t elemSz, const char *pType);
	#define bma_Vec_at(pSelf, index, type) \
		((type*)bma_Vec_at_impl_D(pSelf, index, sizeof(type), #type))
	BMA_DEF void *bma_Vec_getData_impl_D(bma_Vec *pSelf, const char *pType);
	#define bma_Vec_getData(pSelf, type) \
		((type*)bma_Vec_getData_impl_D(pSelf, #type))
#else
	#define bma_Vec_at(pSelf, index, type) \
		bma_lndr_cast(type, ((char*)(pSelf)->pData) + (index * (pSelf)->elemSz))
	#define bma_Vec_getData(pSelf, type) \
		bma_lndr_cast(type, (pSelf)->pData)
#endif

#define bma_Vec_getSz(pSelf) ((const size_t)((pSelf)->size))
#define bma_Vec_getCap(pSelf) ((const size_t)((pSelf)->cap))
#define bma_Vec_getAlloc(pSelf) ((bma_IMemAlloc* const)((pSelf)->pAlloc))

BMA_DEF void bma_Vec_each(bma_Vec *pSelf, bma_each_t pFunc, void *pOptUsrDta);

BMA_DEF bma_bool_t bma_Vec_rmv_impl(bma_Vec *pSelf,
                                    size_t index,
                                    void *pOptRmvdElem
                                    BMA_DBG_OPT_PARAM(const char* pType));
#define bma_Vec_rmv(pSelf, index, pOptRmvdElem, type) \
	bma_Vec_rmv_impl(pSelf, index, pOptRmvdElem BMA_DBG_OPT_PARAM(#type))

BMA_DEF void bma_Vec_clear(bma_Vec *pSelf);

/*! \brief Declares and defines a type safe bma_Vec wrapper.
  In very old compilers not supporting inlining, this may generate a small call overhead,
  but for every other compiler, this doesn't have any downside. What it
  offers is a more clean and more type safe API. Otherwise, everything
  is just forwarded to bma_Vec to have exactly one binary implementation of a vec.
  Usage example:
  \code

  #include <bauma/ccal.h>

  BMA_DEF_VEC(mylib_IntVec, int, NULL)

  \endcode

  This declares a new data type "mylib_IntVec" which holds plain "int"
*/
#define BMA_DEF_VEC(name_, datatype_, pDtor_) \
	\
	typedef struct name_ { \
		bma_Vec impl; \
	} name_; \
	\
	BMA_INLINE void name_ ## _ctor_ext(name_ *pSelf, bma_IMemAlloc* pAlloc) { \
		bma_Vec_ctor_ext(&pSelf->impl, datatype_, pDtor_, pAlloc); \
	} \
	\
	BMA_INLINE void name_ ## _ctor(name_ *pSelf) { \
		bma_Vec_ctor(&pSelf->impl, datatype_, pDtor_); \
	} \
	\
	BMA_INLINE void name_ ## _dtor(name_ *pSelf, bma_IMemAlloc *pAlloc) { \
		(void)pAlloc; \
		bma_Vec_dtor(&pSelf->impl, NULL); \
	} \
	\
	BMA_INLINE void name_ ## _rsrv(name_ *pSelf, size_t num) { \
		bma_Vec_rsrv(&pSelf->impl, num); \
	} \
	\
	BMA_INLINE void name_ ## _appnd(name_ *pSelf, datatype_ *pElem) { \
		bma_Vec_appnd(&pSelf->impl, datatype_, pElem); \
	} \
	\
	BMA_INLINE datatype_ *name_ ## _at(name_ *pSelf, size_t index) { \
		return bma_Vec_at(&pSelf->impl, index, datatype_); \
	} \
	\
	BMA_INLINE datatype_ *name_ ## _getData(name_ *pSelf) { \
		return bma_Vec_getData(&pSelf->impl, datatype_); \
	} \
	\
	BMA_INLINE size_t name_ ## _getSz(const name_ *pSelf) { \
		return bma_Vec_getSz(&pSelf->impl); \
	} \
	\
	BMA_INLINE size_t name_ ## _getCap(const name_ *pSelf) { \
		return bma_Vec_getCap(&pSelf->impl); \
	} \
	\
	BMA_INLINE bma_IMemAlloc *name_ ## _getAlloc(name_ *pSelf) { \
		return bma_Vec_getAlloc(&pSelf->impl); \
	} \
	\
	BMA_INLINE void name_ ## _each(name_ *pSelf, bma_each_t pFunc, void *pOptUsrDta) { \
		bma_Vec_each(&pSelf->impl, pFunc, pOptUsrDta); \
	} \
	\
	BMA_INLINE bma_bool_t name_ ## _rmv(name_ *pSelf, size_t index, datatype_ *pOptRmvdElem) { \
		return bma_Vec_rmv(&pSelf->impl, index, pOptRmvdElem, datatype_); \
	} \
	\
	BMA_INLINE void name_ ## _clear(name_ *pSelf) { \
		bma_Vec_clear(&pSelf->impl); \
	}


typedef struct bma_HshMpBcktHdr_ bma_HshMpBcktHdr_;

typedef struct bma_HshMp {
	bma_HshMpBcktHdr_   **pBckts;
	size_t              numBckts;
	size_t              size;
	size_t              keySz;
	size_t              valueSz;
	size_t              keyOffs;
	size_t              valueOffs;
	size_t              bcktSz;
	bma_dtor_t          pKeyDtor;
	bma_dtor_t          pValueDtor;
	bma_hash_t          pKeyHash;
	bma_eq_t            pKeyEq;
	bma_IMemAlloc       *pAlloc;
#if BMA_DBG
	const char          *pKeyType;
	const char          *pValueType;
#endif
} bma_HshMp;

BMA_DEF void bma_HshMp_ctor_impl(
	bma_HshMp *pSelf,
	size_t keySz,
	size_t valueSz,
	bma_dtor_t pKeyDtor,
	bma_dtor_t pValueDtor,
	bma_hash_t pKeyHsh,
	bma_eq_t pKeyEq,
	bma_IMemAlloc *pAlloc
	BMA_DBG_OPT_PARAM(const char* pKeyType)
	BMA_DBG_OPT_PARAM(const char* pValueType)
);

#define bma_HshMp_ctor_ext(pSelf, keyType, valueType, pKeyDtor, pValueDtor, pKeyHsh, pKeyEq, pAlloc) \
	bma_HshMp_ctor_impl( \
		pSelf, \
		sizeof(keyType), \
		sizeof(valueType), \
		pKeyDtor, \
		pValueDtor, \
		pKeyHsh, \
		pKeyEq, \
		pAlloc \
		BMA_DBG_OPT_PARAM(#keyType) \
		BMA_DBG_OPT_PARAM(#valueType) \
	)

#define bma_HshMp_ctor(pSelf, keyType, valueType, pKeyDtor, pValueDtor, pKeyHsh, pKeyEq) \
	bma_HshMp_ctor_impl( \
		pSelf, \
		sizeof(keyType), \
		sizeof(valueType), \
		pKeyDtor, \
		pValueDtor, \
		pKeyHsh, \
		pKeyEq, \
		bma_getDfltMemAlloc() \
		BMA_DBG_OPT_PARAM(#keyType) \
		BMA_DBG_OPT_PARAM(#valueType) \
	)

BMA_DEF void bma_HshMp_dtor(bma_HshMp *pSelf, bma_IMemAlloc *pAlloc);

#define bma_HshMp_getSz(pSelf) ((const size_t)((pSelf)->size))

BMA_DEF bma_bool_t bma_HshMp_put_impl(
	bma_HshMp *pSelf,
	void *pKey,
	void *pValue
	BMA_DBG_OPT_PARAM(const char* pKeyType)
	BMA_DBG_OPT_PARAM(const char* pValueType)
);

#define bma_HshMp_put(pSelf, pKey, pValue, keyType, valueType) \
	bma_HshMp_put_impl(pSelf, \
	                                 pKey, \
	                                 pValue \
	                                 BMA_DBG_OPT_PARAM(#keyType) \
	                                 BMA_DBG_OPT_PARAM(#valueType))

BMA_DEF void* bma_HshMp_get_impl(
	bma_HshMp *pSelf,
	const void *pKey
	BMA_DBG_OPT_PARAM(const char* pKeyType)
	BMA_DBG_OPT_PARAM(const char* pValueType)
);

#define bma_HshMp_get(pSelf, pKey, keyType, valueType) \
	((valueType*)bma_HshMp_get_impl(pSelf, \
	                                              pKey \
	                                              BMA_DBG_OPT_PARAM(#keyType) \
	                                              BMA_DBG_OPT_PARAM(#valueType)))

BMA_DEF bma_bool_t bma_HshMp_rmv_impl(
	bma_HshMp *pSelf,
	const void *pKey,
	void *pOptOutValue
	BMA_DBG_OPT_PARAM(const char* pKeyType)
	BMA_DBG_OPT_PARAM(const char* pValueType)
);

#define bma_HshMp_rmv(pSelf, pKey, keyType, pOptOutValue, valueType) \
	bma_HshMp_rmv_impl(pSelf, \
	                                 pKey, \
	                                 pOptOutValue \
	                                 BMA_DBG_OPT_PARAM(#keyType)\
	                                 BMA_DBG_OPT_PARAM(#valueType))

/* Visits each key in unspecified order. The callback must not modify keys or mutate the map. */
BMA_DEF void bma_HshMp_each(bma_HshMp *pSelf, bma_each_t pFunc, void *pOptUsrDta);
BMA_DEF void bma_HshMp_clear(bma_HshMp* pSelf);

#define BMA_DEF_HSHMP(name_, keyType_, valueType_, pKeyDtor_, pValueDtor_, pKeyHsh_, pKeyEq_) \
	\
	typedef struct name_ { \
		bma_HshMp impl; \
	} name_; \
	\
	BMA_INLINE void name_ ## _ctor_ext(name_ *pSelf, bma_IMemAlloc* pAlloc) { \
		bma_HshMp_ctor_ext(&pSelf->impl, keyType_, valueType_, pKeyDtor_, pValueDtor_, pKeyHsh_, pKeyEq_, pAlloc); \
	} \
	\
	BMA_INLINE void name_ ## _ctor(name_ *pSelf) { \
		bma_HshMp_ctor(&pSelf->impl, keyType_, valueType_, pKeyDtor_, pValueDtor_, pKeyHsh_, pKeyEq_); \
	} \
	\
	BMA_INLINE void name_ ## _dtor(name_ *pSelf, bma_IMemAlloc *pAlloc) { \
		(void)pAlloc; \
		bma_HshMp_dtor(&pSelf->impl, NULL); \
	} \
	\
	BMA_INLINE size_t name_ ## _getSz(const name_ *pSelf) { \
		return bma_HshMp_getSz(&pSelf->impl); \
	} \
	\
	BMA_INLINE bma_bool_t name_ ## _put(name_ *pSelf, keyType_ *pKey, valueType_ *pValue) { \
		return bma_HshMp_put(&pSelf->impl, pKey, pValue, keyType_, valueType_); \
	} \
	\
	BMA_INLINE valueType_ *name_ ## _get(name_ *pSelf, const keyType_ *pKey) { \
		return bma_HshMp_get(&pSelf->impl, pKey, keyType_, valueType_); \
	} \
	\
	BMA_INLINE bma_bool_t name_ ## _rmv(name_ *pSelf, const keyType_ *pKey, valueType_ *pOptOutValue) { \
		return bma_HshMp_rmv(&pSelf->impl, pKey, keyType_, pOptOutValue, valueType_); \
	} \
	\
	BMA_INLINE void name_ ## _each(name_ *pSelf, bma_each_t pFunc, void *pOptUsrDta) { \
		bma_HshMp_each(&pSelf->impl, pFunc, pOptUsrDta); \
	} \
	\
	BMA_INLINE void name_ ## _clear(name_ *pSelf) { \
		bma_HshMp_clear(&pSelf->impl); \
	}

/*
Key-only counterpart of bma_HshMp. put returns true for a new key; for a
duplicate it retains the existing key and destroys the supplied key, just as
the map does. rmv, clear and dtor destroy stored keys. cntns checks whether
a key is present. each visits every key in unspecified order; its callback
must not modify keys or mutate the set.
The key destructor receives the set's allocator. BMA_DEF_HSHST creates a
type-safe wrapper with the same operations.
*/
typedef struct bma_HshStBcktHdr_ bma_HshStBcktHdr_;

typedef struct bma_HshSt {
	bma_HshStBcktHdr_ **pBckts;
	size_t numBckts;
	size_t size;
	size_t keySz;
	size_t keyOffs;
	size_t bcktSz;
	bma_dtor_t pKeyDtor;
	bma_hash_t pKeyHash;
	bma_eq_t pKeyEq;
	bma_IMemAlloc *pAlloc;
#if BMA_DBG
	const char *pKeyType;
#endif
} bma_HshSt;

BMA_DEF void bma_HshSt_ctor_impl(bma_HshSt *pSelf, size_t keySz,
	bma_dtor_t pKeyDtor, bma_hash_t pKeyHsh, bma_eq_t pKeyEq, bma_IMemAlloc *pAlloc
	BMA_DBG_OPT_PARAM(const char *pKeyType));

#define bma_HshSt_ctor_ext(pSelf, keyType, pKeyDtor, pKeyHsh, pKeyEq, pAlloc) \
	bma_HshSt_ctor_impl(pSelf, sizeof(keyType), pKeyDtor, pKeyHsh, pKeyEq, pAlloc \
		BMA_DBG_OPT_PARAM(#keyType))

#define bma_HshSt_ctor(pSelf, keyType, pKeyDtor, pKeyHsh, pKeyEq) \
	bma_HshSt_ctor_impl(pSelf, sizeof(keyType), pKeyDtor, pKeyHsh, pKeyEq, \
		bma_getDfltMemAlloc() BMA_DBG_OPT_PARAM(#keyType))

BMA_DEF void bma_HshSt_dtor(bma_HshSt *pSelf, bma_IMemAlloc *pAlloc);
#define bma_HshSt_getSz(pSelf) ((const size_t)((pSelf)->size))
BMA_DEF bma_bool_t bma_HshSt_put_impl(bma_HshSt *pSelf, void *pKey
	BMA_DBG_OPT_PARAM(const char *pKeyType));
#define bma_HshSt_put(pSelf, pKey, keyType) \
	bma_HshSt_put_impl(pSelf, pKey BMA_DBG_OPT_PARAM(#keyType))
BMA_DEF bma_bool_t bma_HshSt_cntns_impl(bma_HshSt *pSelf, const void *pKey
	BMA_DBG_OPT_PARAM(const char *pKeyType));
#define bma_HshSt_cntns(pSelf, pKey, keyType) \
	bma_HshSt_cntns_impl(pSelf, pKey BMA_DBG_OPT_PARAM(#keyType))
BMA_DEF bma_bool_t bma_HshSt_rmv_impl(bma_HshSt *pSelf, const void *pKey
	BMA_DBG_OPT_PARAM(const char *pKeyType));
#define bma_HshSt_rmv(pSelf, pKey, keyType) \
	bma_HshSt_rmv_impl(pSelf, pKey BMA_DBG_OPT_PARAM(#keyType))
BMA_DEF void bma_HshSt_each(bma_HshSt *pSelf, bma_each_t pFunc, void *pOptUsrDta);
BMA_DEF void bma_HshSt_clear(bma_HshSt *pSelf);

/*
Split two distinct sets into the common keys and the keys unique to each input.
Outputs must be distinct, initialized, empty sets or NULL. All sets must have
compatible key types, hashing and equality. A copier preserves the inputs;
without one, both inputs are emptied and omitted keys are destroyed. In move
mode, the self key is used for common keys and the other key is destroyed.
Moved or copied keys must be compatible with the destination's destructor and
allocator. The copier constructs a key in uninitialized storage using the
destination's allocator.
*/
BMA_DEF void bma_HshSt_split_impl(bma_HshSt *pSelf, bma_HshSt *pOther, bma_HshSt *pCommon, bma_HshSt *pOnlyInSelf, bma_HshSt *pOnlyInOther, bma_cpy_t copier BMA_DBG_OPT_PARAM(const char *pType));
#define bma_HshSt_split(pSelf, pOther, pCommon, pOnlyInSelf, pOnlyInOther, copier, type) \
	bma_HshSt_split_impl(pSelf, pOther, pCommon, pOnlyInSelf, pOnlyInOther, copier BMA_DBG_OPT_PARAM(#type))


#define BMA_DEF_HSHST(name_, keyType_, pKeyDtor_, pKeyHsh_, pKeyEq_) \
	\
	typedef struct name_ { \
		bma_HshSt impl; \
	} name_; \
	\
	BMA_INLINE void name_ ## _ctor_ext(name_ *pSelf, bma_IMemAlloc *pAlloc) { \
		bma_HshSt_ctor_ext(&pSelf->impl, keyType_, pKeyDtor_, pKeyHsh_, pKeyEq_, pAlloc); \
	} \
	\
	BMA_INLINE void name_ ## _ctor(name_ *pSelf) { \
		bma_HshSt_ctor(&pSelf->impl, keyType_, pKeyDtor_, pKeyHsh_, pKeyEq_); \
	} \
	\
	BMA_INLINE void name_ ## _dtor(name_ *pSelf, bma_IMemAlloc *pAlloc) { \
		bma_HshSt_dtor(&pSelf->impl, pAlloc); \
	} \
	\
	BMA_INLINE size_t name_ ## _getSz(const name_ *pSelf) { \
		return bma_HshSt_getSz(&pSelf->impl); \
	} \
	\
	BMA_INLINE bma_bool_t name_ ## _put(name_ *pSelf, keyType_ *pKey) { \
		return bma_HshSt_put(&pSelf->impl, pKey, keyType_); \
	} \
	\
	BMA_INLINE bma_bool_t name_ ## _cntns(name_ *pSelf, keyType_ const *pKey) { \
		return bma_HshSt_cntns(&pSelf->impl, pKey, keyType_); \
	} \
	\
	BMA_INLINE bma_bool_t name_ ## _rmv(name_ *pSelf, keyType_ const *pKey) { \
		return bma_HshSt_rmv(&pSelf->impl, pKey, keyType_); \
	} \
	\
	BMA_INLINE void name_ ## _each(name_ *pSelf, bma_each_t pFunc, void *pOptUsrDta) { \
		bma_HshSt_each(&pSelf->impl, pFunc, pOptUsrDta); \
	} \
	\
	BMA_INLINE void name_ ## _clear(name_ *pSelf) { \
		bma_HshSt_clear(&pSelf->impl); \
	} \
	\
	BMA_INLINE void name_ ## _split(name_ *pSelf, name_ *pOther, name_ *pCommon, name_ *pOnlyInSelf, name_ *pOnlyInOther, bma_cpy_t copier) { \
		bma_HshSt_split(&pSelf->impl, &pOther->impl, pCommon ? &pCommon->impl : NULL, \
			pOnlyInSelf ? &pOnlyInSelf->impl : NULL, pOnlyInOther ? &pOnlyInOther->impl : NULL, copier, keyType_); \
	}


typedef struct bma_StrBldr {
	char   *pStr;
	size_t size; /* not counting the null terminator */
	size_t cap;
	bma_IMemAlloc *pAlloc;
} bma_StrBldr;

BMA_DEF void bma_StrBldr_ctor_ext(bma_StrBldr *pSelf, bma_IMemAlloc *pAlloc);
#define bma_StrBldr_ctor(pSelf) bma_StrBldr_ctor_ext((pSelf), bma_getDfltMemAlloc())
BMA_DEF void bma_StrBldr_dtor(bma_StrBldr *pSelf, bma_IMemAlloc *pAlloc);
#define bma_StrBldr_getStr(pSelf) ((const char* const)((pSelf)->pStr))
#define bma_StrBldr_getAlloc(pSelf) ((bma_IMemAlloc* const)((pSelf)->pAlloc))

#if BMA_DBG
	BMA_DEF char bma_StrBldr_at_impl_D(bma_StrBldr *pSelf, size_t index);
	#define bma_StrBldr_at(pSelf, index) \
		bma_StrBldr_at_impl_D(pSelf, index)
#else
	#define bma_StrBldr_at(pSelf, index) \
		((const char)(pSelf)->pStr[index])
#endif

#define bma_StrBldr_getSz(pSelf) ((const size_t)((pSelf)->size))
BMA_DEF char *bma_StrBldr_rlse(bma_StrBldr *pSelf);
BMA_DEF void bma_StrBldr_rsrv(bma_StrBldr *pSelf, size_t num);
BMA_DEF void bma_StrBldr_rsz(bma_StrBldr *pSelf, size_t newSz);
BMA_DEF void bma_StrBldr_appndPrnt(bma_StrBldr *pSelf, const char *pFmt, ...);
BMA_DEF void bma_StrBldr_appndStr(bma_StrBldr *pSelf, const char *p);
BMA_DEF void bma_StrBldr_appndStrN(bma_StrBldr *pSelf, const char *p, size_t len);
BMA_DEF void bma_StrBldr_appndChr(bma_StrBldr *pSelf, int c, size_t count);
BMA_DEF void bma_StrBldr_appndSgnd(bma_StrBldr *pSelf, bma_intmax_t i);
BMA_DEF void bma_StrBldr_appndUnsgnd(bma_StrBldr *pSelf, bma_uintmax_t i);
BMA_DEF void bma_StrBldr_appndDbl(bma_StrBldr *pSelf, double d);
BMA_DEF void bma_StrBldr_appndBool(bma_StrBldr *pSelf, bma_bool_t b);
BMA_DEF void bma_StrBldr_appndCdPntUtf8(bma_StrBldr *pSelf, unsigned long cdPnt);
#if BMA_IS_WINDOWS
BMA_DEF void bma_StrBldr_appndUtf16(bma_StrBldr *pSelf, const wchar_t *p);
#endif

BMA_DEF void bma_StrBldr_clear(bma_StrBldr *pSelf);
BMA_DEF bma_bool_t bma_StrBldr_strtsWth(bma_StrBldr *pSelf, const char* pStr);
BMA_DEF bma_bool_t bma_StrBldr_endsWth(bma_StrBldr *pSelf, const char* pStr);
BMA_DEF void bma_StrBldr_rplc(bma_StrBldr *pSelf, const char* pFrom, const char *pTo);

#if BMA_IS_WINDOWS

typedef struct bma_Utf16StrBldr {
	wchar_t *pStr;
	size_t size; /* not counting the null terminator */
	size_t cap;
	bma_IMemAlloc *pAlloc;
} bma_Utf16StrBldr;

BMA_DEF void bma_Utf16StrBldr_ctor_ext(bma_Utf16StrBldr *pSelf, bma_IMemAlloc *pAlloc);
#define bma_Utf16StrBldr_ctor(pSelf) bma_Utf16StrBldr_ctor_ext((pSelf), bma_getDfltMemAlloc())
BMA_DEF void bma_Utf16StrBldr_dtor(bma_Utf16StrBldr *pSelf, bma_IMemAlloc *pAlloc);
#define bma_Utf16StrBldr_getUtf16Str(pSelf) ((const wchar_t* const)((pSelf)->pStr))
#define bma_Utf16StrBldr_getAlloc(pSelf) ((bma_IMemAlloc* const)((pSelf)->pAlloc))

#if BMA_DBG
	BMA_DEF wchar_t bma_Utf16StrBldr_at_impl_D(bma_Utf16StrBldr *pSelf, size_t index);
	#define bma_Utf16StrBldr_at(pSelf, index) \
		bma_Utf16StrBldr_at_impl_D(pSelf, index)
#else
	#define bma_Utf16StrBldr_at(pSelf, index) \
		((const wchar_t)(pSelf)->pStr[index])
#endif

#define bma_Utf16StrBldr_getSz(pSelf) ((const size_t)((pSelf)->size))
BMA_DEF wchar_t *bma_Utf16StrBldr_rlse(bma_Utf16StrBldr *pSelf);
BMA_DEF void bma_Utf16StrBldr_rsrv(bma_Utf16StrBldr *pSelf, size_t num);
BMA_DEF void bma_Utf16StrBldr_rsz(bma_Utf16StrBldr *pSelf, size_t newSz);
BMA_DEF void bma_Utf16StrBldr_appndStr(bma_Utf16StrBldr *pSelf, const char *p);
BMA_DEF void bma_Utf16StrBldr_appndUtf16Str(bma_Utf16StrBldr *pSelf, const wchar_t *p);
BMA_DEF void bma_Utf16StrBldr_clear(bma_Utf16StrBldr *pSelf);
BMA_DEF bma_bool_t bma_Utf16StrBldr_strtsWthUtf16(bma_Utf16StrBldr *pSelf, const wchar_t* pStr);
BMA_DEF bma_bool_t bma_Utf16StrBldr_endsWthUtf16(bma_Utf16StrBldr *pSelf, const wchar_t* pStr);

#endif /* BMA_IS_WINDOWS */

typedef struct bma_StrTreeNodeHdr_ bma_StrTreeNodeHdr_;

typedef struct bma_StrTree {
	char sep;
	size_t elemSz;
	bma_dtor_t pElemDtor;
	bma_StrTreeNodeHdr_* pRoot;
#if BMA_DBG
	const char *pType;
#endif
} bma_StrTree;

BMA_DEF void bma_StrTree_ctor_impl(
	bma_StrTree *pSelf,
	char sep,
	size_t elemSz,
	bma_dtor_t pElemDtor,
	bma_IMemAlloc *pAlloc
	BMA_DBG_OPT_PARAM(const char *pType)
);

#define bma_StrTree_ctor_ext(pSelf, sep, type, pElemDtor, pAlloc) \
	bma_StrTree_ctor_impl( \
		pSelf, \
		sep, \
		sizeof(type), \
		pElemDtor, \
		pAlloc \
		BMA_DBG_OPT_PARAM(#type) \
	)

#define bma_StrTree_ctor(pSelf, sep, type, pElemDtor) \
	bma_StrTree_ctor_impl( \
		pSelf, \
		sep, \
		sizeof(type), \
		pElemDtor, \
		bma_getDfltMemAlloc() \
		BMA_DBG_OPT_PARAM(#type) \
	)

BMA_DEF void bma_StrTree_dtor(bma_StrTree *pSelf, bma_IMemAlloc *pAlloc);

BMA_DEF void *bma_StrTree_put_impl(
	bma_StrTree *pSelf,
	const char *pPath,
	void *pValue
	BMA_DBG_OPT_PARAM(const char *pType)
);

#define bma_StrTree_put(pSelf, pPath, type, pValue) \
	(type*)bma_StrTree_put_impl(pSelf, \
	                                          pPath, \
	                                          pValue \
	                                          BMA_DBG_OPT_PARAM(#type))

BMA_DEF void *bma_StrTree_get_impl(
	bma_StrTree *pSelf,
	const char *pPath
	BMA_DBG_OPT_PARAM(const char *pType)
);

#define bma_StrTree_get(pSelf, pPath, type) \
	((type*)bma_StrTree_get_impl(pSelf, pPath BMA_DBG_OPT_PARAM(#type)))

BMA_DEF bma_bool_t bma_StrTree_rmv_impl(
	bma_StrTree *pSelf,
	const char *pPath,
	void *pOptOutValue
	BMA_DBG_OPT_PARAM(const char *pType)
);

#define bma_StrTree_rmv(pSelf, pPath, type, pOptOutValue) \
	bma_StrTree_rmv_impl(pSelf, pPath, pOptOutValue BMA_DBG_OPT_PARAM(#type))

#define BMA_DEF_STRTREE(name_, sep_, type_, pElemDtor_) \
	\
	typedef struct name_ { \
		bma_StrTree impl; \
	} name_; \
	\
	BMA_INLINE void name_ ## _ctor_ext(name_ *pSelf, bma_IMemAlloc* pAlloc) { \
		bma_StrTree_ctor_ext(&pSelf->impl, sep_, type_, pElemDtor_, pAlloc); \
	} \
	\
	BMA_INLINE void name_ ## _ctor(name_ *pSelf) { \
		bma_StrTree_ctor(&pSelf->impl, sep_, type_, pElemDtor_); \
	} \
	\
	BMA_INLINE void name_ ## _dtor(name_ *pSelf, bma_IMemAlloc *pAlloc) { \
		(void)pAlloc; \
		bma_StrTree_dtor(&pSelf->impl, NULL); \
	} \
	\
	BMA_INLINE type_ *name_ ## _put(name_ *pSelf, const char *pPath, type_ *pValue) { \
		return (type_*)bma_StrTree_put(&pSelf->impl, pPath, type_, pValue); \
	} \
	\
	BMA_INLINE type_ *name_ ## _get(name_ *pSelf, const char *pPath) { \
		return bma_StrTree_get(&pSelf->impl, pPath, type_); \
	} \
	\
	BMA_INLINE bma_bool_t name_ ## _rmv(name_ *pSelf, const char *pPath, type_ *pOptOutValue) { \
		return bma_StrTree_rmv(&pSelf->impl, pPath, type_, pOptOutValue); \
	} \


#if BMA_IS_WINDOWS
	/* xlate UTF-16 to UTF-8 to allow special chars in argc/argv on Windows */
	#define BMA_MAIN(argc_, argv_) \
		int bma_main_impl_(int argc_, char *argv_[]); \
		int wmain(int argc, wchar_t **argv) { \
			bma_IMemAlloc *pAlloc; \
			char **argvA; \
			int i; \
			int result; \
			bma_bool_t ok; \
			bma_assert(argv != NULL); \
			bma_assert(argv[argc] == NULL); \
			pAlloc = bma_getDfltMemAlloc(); \
			argvA = (char**)(*pAlloc->pRllc)(pAlloc, NULL, sizeof(char*) * (size_t)(argc + 1U), NULL); \
			for (i=0; i<argc; ++i) { \
				size_t len = bma_utf16ToUtf8Len(argv[i]); \
				argvA[i] = (char*)(*pAlloc->pRllc)(pAlloc, NULL, len + 1U, NULL); \
				ok = bma_utf16ToUtf8(argvA[i], len + 1u, argv[i]); \
				bma_assert(ok); (void)ok; \
			} \
			argvA[argc] = NULL; \
			result = bma_main_impl_(argc, argvA); \
			i = argc; \
			while(i-- > 0) { \
				(*pAlloc->pRllc)(pAlloc, argvA[i], 0, NULL); \
			} \
			(*pAlloc->pRllc)(pAlloc, argvA, 0, NULL); \
			return result; \
		} \
		int bma_main_impl_(int argc_, char *argv_[])
#else
	#define BMA_MAIN(argc_, argv_) \
		int main(int argc_, char *argv_[])
#endif


#ifdef __cplusplus
	} /* extern "C" */
#endif

#if (defined(BMA_CCAL_IMPL) || defined(BMA_IMPL))

#include <ctype.h>
#include <string.h> /* for all kind of memory and string things */
#include <stdarg.h> /* for variadic functions */
#include <stdlib.h>
#include <stdio.h>

#ifdef __cplusplus
	extern "C" {
#endif

BMA_DEF void *bma_realloc_d_impl(bma_IMemAlloc *pAlloc, void *pOld, size_t typeSize, size_t newCnt, size_t *pOptRealNewCnt) {
	size_t realSize = 0;
	void *pNew;
	bma_assert(pAlloc != NULL);
	pNew = (*pAlloc->pRllc)(pAlloc, pOld, typeSize * newCnt, &realSize);
	if (pOptRealNewCnt != NULL) *pOptRealNewCnt = realSize / typeSize;
	return pNew;
}

typedef struct bma_AlgnFindr_ {
	char c;
	bma_max_align_t a;
} bma_AlgnFindr_;

#define BMA_MAX_ALGNMT offsetof(bma_AlgnFindr_, a)

bma_bool_t bma_ispow2(size_t value) {
	return (bma_bool_t)((value > 0) && !(value & (value - 1)));
}

BMA_DEF size_t bma_alignof(size_t typeSz) {
	bma_assert(bma_ispow2(BMA_MAX_ALGNMT));
	bma_assert(typeSz > 0);
	if (typeSz < BMA_MAX_ALGNMT) {
		/* next-power-of-two bit twiddling */
		--typeSz;
		typeSz |= typeSz >> 1;
		typeSz |= typeSz >> 2;
		typeSz |= typeSz >> 4;
		typeSz |= typeSz >> 8;
		typeSz |= typeSz >> 16;
#if BMA_SIZE_MAX > 0xFFFFFFFF
		typeSz |= typeSz >> 32;
#endif
#if BMA_SIZE_MAX > 0xFFFFFFFFFFFFFFFF
		typeSz |= typeSz >> 64;
#endif
		++typeSz;		
		bma_assert(bma_ispow2(typeSz));
		return typeSz;
	}
	return BMA_MAX_ALGNMT;
}

BMA_DEF size_t bma_memgap(size_t offset, size_t typeSize) {
	/* This is a power of two: */
	size_t alignedSize = bma_alignof(typeSize);
	--alignedSize; /* make bit field out of it */
	offset += alignedSize;
	offset &= ~alignedSize;
	return offset;
}

BMA_DEF void bma_exit_err(const char *msg) {
#ifdef bma_cstm_exit_err
	bma_cstm_exit_err(msg);
#else
	fprintf(stderr, "Error: %s. Terminating.\n", msg);
	fflush(stderr);
	abort();
#endif
}

void *bma_dfltMemAllocRllc(void *pSelf,
                                   void *pOld,
                                   size_t newSz,
                                   size_t *pOptRealSz) {
#ifdef bma_cstm_memhndlr
	(void)pSelf;
	bma_cstm_memhndlr(pOld, newSz, pOptRealSz);
#else
	void *p;
	(void)pSelf;
	if (pOptRealSz != NULL) {
		*pOptRealSz = 0;
	}
	if (pOld == NULL) {
		if (newSz == 0) {
			return NULL; /* Null pointer is a legitimate memory block of size zero */
		}
		p = malloc(newSz);
		if (p == NULL) {
			bma_exit_err("Out of memory");
		}
		if (pOptRealSz != NULL) {
			*pOptRealSz = newSz;
		}
		return p;
	}
	if (newSz == 0) {
		free(pOld);
		return NULL;
	}
	p = realloc(pOld, newSz);
	if (p == NULL) {
		bma_exit_err("Out of memory");
	}
	if (pOptRealSz != NULL) {
		*pOptRealSz = newSz;
	}
	return p;
#endif
}

const bma_IMemAlloc bma_dfltMemAlloc = {
	 &bma_dfltMemAllocRllc
};

BMA_DEF void bma_memblck_dtor(void* ppMemBlock, bma_IMemAlloc *pAlloc) {
	bma_assert(ppMemBlock != NULL);
	bma_assert(pAlloc != NULL);
	void* pMemBlock = *(void**)ppMemBlock;
	bma_free_ext(pAlloc, pMemBlock);
}

BMA_DEF size_t bma_strhash(const void *ppStr) {
	const char* p;
	size_t result = 5381u;
	bma_assert(ppStr != NULL);
	p = *(const char**)ppStr;
	bma_assert(p != 0);
	while(*p) {
		result = (result << 5) + result + (size_t)((unsigned char)*p);
		++p;
	}
	return result;
}

BMA_DEF bma_bool_t bma_streq(const void* ppLhs, const void *ppRhs) {
	const char* pLhs;
	const char* pRhs;
	bma_assert(ppLhs != NULL);
	bma_assert(ppRhs != NULL);
	pLhs = *(const char**)ppLhs;
	pRhs = *(const char**)ppRhs;
	return (strcmp(pLhs, pRhs) == 0);
}

BMA_DEF char* bma_strdup_ext(const char* p, bma_IMemAlloc *pAlloc) {
	size_t l;
	char *c;
	bma_assert((p != NULL) && "String must not be NULL");
	bma_assert((pAlloc != NULL) && "Allocator must not be NULL");
	l = strlen(p) + 1u; /* +1 to include the null terminator */
	c = (char*)((pAlloc->pRllc)(pAlloc, NULL, l, NULL));
	memcpy(c, p, l);
	return c;
}

BMA_DEF char* bma_strndup_ext(const char* p, size_t n, bma_IMemAlloc *pAlloc) {
	char *c;
	bma_assert((p != NULL) && "String must not be NULL");
	bma_assert((pAlloc != NULL) && "Allocator must not be NULL");
	c = (char*)((*pAlloc->pRllc)(pAlloc, NULL, n + 1u, NULL));
	memcpy(c, p, n);
	c[n] = '\0';
	return c;
}

BMA_DEF size_t bma_strTok(char *pStr, const char* pDelim) {
	size_t len;
	size_t i;
	bma_assert(pStr != NULL);
	bma_assert(pDelim != NULL);
	len = strlen(pStr);
	for (i = 0; i < len; ++i) {
		if (strchr(pDelim, pStr[i]) != NULL) {
			pStr[i] = '\0';
		}
	}
	while ((len > 0) && (pStr[len - 1] == '\0')) {
		--len;
	}
	return len;
}

BMA_DEF char *bma_strNextTok(char **ppStr, size_t* pLen) {
	char *pRet;
	bma_assert(ppStr != NULL);
	bma_assert(pLen != NULL);
	/* Skip initial nulls */
	while ((*pLen > 0) && (**ppStr == '\0')) {
		++(*ppStr);
		--(*pLen);
	}
	if (*pLen == 0) {
		return NULL;
	}
	pRet = *ppStr;
	/* Skip to the next token, if there is some */
	while ((*pLen > 0) && (**ppStr != '\0')) {
		++(*ppStr);
		--(*pLen);
	}
	return pRet;
}

BMA_DEF bma_bool_t bma_strRplc(char *pStr, const char *pFrom, const char *pTo) {
	size_t len, fromLen, toLen, rest, offs;
	char *pNeedle;
	bma_assert(pStr != NULL);
	bma_assert(pFrom != NULL);
	bma_assert(pTo != NULL);
	fromLen = strlen(pFrom);
	toLen = strlen(pTo);
	if (fromLen == 0) {
		return BMA_TRUE; /* nothing to replace */
	}
	if (toLen > fromLen) {
		return BMA_FALSE;
	}
	len = strlen(pStr);
	if (fromLen > len) {
		return BMA_TRUE;
	}
	rest = fromLen - toLen;
	/* Search for pFrom (needle) in pStr (haystack) */
	while ((pNeedle = (char *)bma_memmem(pStr, len, pFrom, fromLen)) != NULL) {
		memcpy(pNeedle, pTo, toLen); /* replace portion */
		if (rest > 0) {
			/* string must become shorter by the replacement */
			pNeedle += toLen;
			offs = (size_t)(pNeedle - pStr);
			/* need to squeeze. +1: Also move the null term. of the string */
			memmove(pNeedle, pNeedle + rest, len - offs - rest + 1U);
			len -= rest;
		}
		/* jump behind the found substring for the next search */
		offs = (size_t)(((rest > 0) ? pNeedle : (pNeedle + toLen)) - pStr);
		pStr += offs;
		len -= offs;
	}
	return BMA_TRUE;
}

BMA_DEF char *bma_strRplcDup_ext(const char *pStr, const char *pFrom, const char *pTo, bma_IMemAlloc *pAlloc) {
	size_t len, fromLen, toLen, newLen, offs, origLen;
	const char *pNeedle, *pOrig;
	char *pRet, *pRetOrig;
	bma_assert(pStr != NULL);
	bma_assert(pFrom != NULL);
	bma_assert(pTo != NULL);
	bma_assert(pAlloc != NULL);
	len = strlen(pStr);
	fromLen = strlen(pFrom);
	toLen = strlen(pTo);
	if (fromLen == 0) {
		return bma_strndup_ext(pStr, len, pAlloc); /* nothing to replace */
	}
	/* Save initial state */
	pOrig = pStr;
	origLen = len;
	/* calculate how much to allocate */
	newLen = len;
	while ((pNeedle = (const char *)bma_memmem(pStr, len, pFrom, fromLen)) != NULL) {
		if (toLen > fromLen) {
			newLen += (toLen - fromLen);
		}
		else if (toLen < fromLen) {
			newLen -= (fromLen - toLen);
		}
		offs = (size_t)((pNeedle + fromLen) - pStr);
		pStr += offs;
		len -= offs;
	}
	/* Allocate memory for new string, +1: also space for null terminator */
	pRet = (char*)(*pAlloc->pRllc)(pAlloc, NULL, (newLen + 1U), NULL);
	pRetOrig = pRet;
	pStr = pOrig;
	len = origLen;
	while ((pNeedle = (const char *)bma_memmem(pStr, len, pFrom, fromLen)) != NULL) {
		/* copy all up until needle to pRet */
		offs = (size_t)(pNeedle - pStr);
		memcpy(pRet, pStr, offs);
		pRet += offs;
		/* copy replacement */
		memcpy(pRet, pTo, toLen);
		pRet += toLen;
		offs += fromLen;
		/* jump behind to find next replacement */
		pStr += offs;
		len -= offs;
	}
	/* Maybe there is some leftover at the end. Also copy null terminator from it (+1) */
	memcpy(pRet, pStr, len + 1U);
	return pRetOrig;
}

BMA_DEF void bma_trmWhtSpc(char *pStr) {
	size_t len, i;
	bma_assert(pStr != NULL);
	len = strlen(pStr);
	/* Trim trailing whitespace */
	while ((len > 0) && (isspace((unsigned char)pStr[len - 1]))) {
		--len;
	}
	pStr[len] = '\0';
	/* Trim leading whitespace */
	i = 0;
	while ((i < len) && (isspace((unsigned char)pStr[i]))) {
		++i;
	}
	/* Shift the string to the left if necessary.
	   +1: Also move the null term. of the string */
	if (i > 0) {
		memmove(pStr, pStr + i, len - i + 1);
	}
}

BMA_DEF const char *bma_getStr(const char *pStr) {
	if (pStr != NULL) {
		return pStr;
	}
	return "";
}

#if BMA_IS_WINDOWS

BMA_DEF size_t bma_utf16ToUtf8Len(const wchar_t* pUtf16) {
	size_t len = 0;
	unsigned int c;
	bma_assert(pUtf16 != NULL);
	for (; (c = (unsigned int)*pUtf16) != 0u; ++pUtf16) {
		if (c < 0x80u) {
			len += 1u;
		} else if (c < 0x800u) {
			len += 2u;
		} else if (((c - 0xD800u) < 0x400u) &&
		           (((unsigned int)pUtf16[1] - 0xDC00u) < 0x400u)) {
			/* Valid surrogate pair (high followed by low) -> 4 byte sequence.
			   Reading pUtf16[1] is safe, as c != '\0'. */
			len += 4u;
			++pUtf16;
		} else {
			/* BMP code point; unpaired surrogates are counted as 3 bytes,
			   which matches both U+FFFD replacement and WTF-8 encoding */
			len += 3u;
		}
	}
	return len;
}

/* Decodes one code point from a UTF-8 string (*p must not be '\0') and
   returns the number of bytes consumed.
   Validates according to Unicode "Well-Formed UTF-8 Byte Sequences"
   (rejects overlongs, surrogates and code points > U+10FFFF).
   A byte not being the start of a well-formed sequence is decoded as
   U+FFFD and consumes exactly one byte.
   The && chains never read past the terminator, as '\0' is no
   continuation byte. */
size_t bma_utf8DecImpl(const unsigned char* p, unsigned long* pCp) {
	unsigned int c = p[0], lo, hi;
	if (c < 0x80u) {
		*pCp = c;
		return 1u;
	}
	if ((c >= 0xC2u) && (c <= 0xDFu)) {
		if ((p[1] & 0xC0u) == 0x80u) {
			*pCp = ((unsigned long)(c & 0x1Fu) << 6) | (p[1] & 0x3Fu);
			return 2u;
		}
	} else if ((c >= 0xE0u) && (c <= 0xEFu)) {
		lo = (c == 0xE0u) ? 0xA0u : 0x80u;
		hi = (c == 0xEDu) ? 0x9Fu : 0xBFu;
		if ((p[1] >= lo) && (p[1] <= hi) && ((p[2] & 0xC0u) == 0x80u)) {
			*pCp = ((unsigned long)(c & 0x0Fu) << 12) |
			       ((unsigned long)(p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu);
			return 3u;
		}
	} else if ((c >= 0xF0u) && (c <= 0xF4u)) {
		lo = (c == 0xF0u) ? 0x90u : 0x80u;
		hi = (c == 0xF4u) ? 0x8Fu : 0xBFu;
		if ((p[1] >= lo) && (p[1] <= hi) &&
		    ((p[2] & 0xC0u) == 0x80u) && ((p[3] & 0xC0u) == 0x80u)) {
			*pCp = ((unsigned long)(c & 0x07u) << 18) |
			       ((unsigned long)(p[1] & 0x3Fu) << 12) |
			       ((unsigned long)(p[2] & 0x3Fu) << 6) | (p[3] & 0x3Fu);
			return 4u;
		}
	}
	*pCp = 0xFFFDul;
	return 1u;
}

BMA_DEF size_t bma_utf8ToUtf16Len(const char* pUtf8) {
	const unsigned char* p = (const unsigned char*)pUtf8;
	size_t len = 0;
	unsigned long cp;
	bma_assert(pUtf8 != NULL);
	while (*p != 0u) {
		if (*p < 0x80u) {
			len += 1u;
			p += 1;
		} else {
			p += bma_utf8DecImpl(p, &cp);
			/* Supplementary plane -> surrogate pair */
			len += (cp < 0x10000ul) ? 1u : 2u;
		}
	}
	return len;
}

BMA_DEF bma_bool_t bma_utf16ToUtf8(char* pUtf8, size_t utf8BufSize, const wchar_t* pUtf16) {
	unsigned char* q = (unsigned char*)pUtf8;
	size_t rem, n;
	unsigned long cp;
	unsigned int c, c2;
	bma_assert(pUtf8 != NULL);
	bma_assert(pUtf16 != NULL);
	if (utf8BufSize == 0u) {
		return BMA_FALSE;
	}
	rem = utf8BufSize - 1u; /* Reserve space for '\0' */
	for (; (c = (unsigned int)*pUtf16) != 0u; ++pUtf16) {
		cp = c;
		if (c < 0x80u) {
			n = 1u;
		} else if (c < 0x800u) {
			n = 2u;
		} else if ((c - 0xD800u) < 0x800u) {
			c2 = (unsigned int)pUtf16[1];
			if ((c < 0xDC00u) && ((c2 - 0xDC00u) < 0x400u)) {
				cp = 0x10000ul + ((unsigned long)(c - 0xD800u) << 10) + (c2 - 0xDC00u);
				n = 4u;
				++pUtf16;
			} else {
				/* Unpaired surrogate */
				cp = 0xFFFDul;
				n = 3u;
			}
		} else {
			n = 3u;
		}
		if (n > rem) {
			*pUtf8 = '\0';
			return BMA_FALSE;
		}
		rem -= n;
		switch (n) {
		case 1u:
			q[0] = (unsigned char)cp;
			break;
		case 2u:
			q[0] = (unsigned char)(0xC0u | (cp >> 6));
			q[1] = (unsigned char)(0x80u | (cp & 0x3Fu));
			break;
		case 3u:
			q[0] = (unsigned char)(0xE0u | (cp >> 12));
			q[1] = (unsigned char)(0x80u | ((cp >> 6) & 0x3Fu));
			q[2] = (unsigned char)(0x80u | (cp & 0x3Fu));
			break;
		default:
			q[0] = (unsigned char)(0xF0u | (cp >> 18));
			q[1] = (unsigned char)(0x80u | ((cp >> 12) & 0x3Fu));
			q[2] = (unsigned char)(0x80u | ((cp >> 6) & 0x3Fu));
			q[3] = (unsigned char)(0x80u | (cp & 0x3Fu));
			break;
		}
		q += n;
	}
	*q = '\0';
	return BMA_TRUE;
}

BMA_DEF bma_bool_t bma_utf8ToUtf16(wchar_t* pUtf16, size_t utf16BufSize, const char* pUtf8) {
	const unsigned char* p = (const unsigned char*)pUtf8;
	wchar_t* q = pUtf16;
	size_t rem, n;
	unsigned long cp;
	bma_assert(pUtf16 != NULL);
	bma_assert(pUtf8 != NULL);
	if (utf16BufSize == 0u) {
		return BMA_FALSE;
	}
	rem = utf16BufSize - 1u; /* Reserve space for '\0' */
	while (*p != 0u) {
		p += bma_utf8DecImpl(p, &cp);
		n = (cp < 0x10000ul) ? 1u : 2u;
		if (n > rem) {
			*pUtf16 = L'\0';
			return BMA_FALSE;
		}
		rem -= n;
		if (n == 1u) {
			q[0] = (wchar_t)cp;
		} else {
			cp -= 0x10000ul;
			q[0] = (wchar_t)(0xD800ul + (cp >> 10));
			q[1] = (wchar_t)(0xDC00ul + (cp & 0x3FFul));
		}
		q += n;
	}
	*q = L'\0';
	return BMA_TRUE;
}

BMA_DEF wchar_t *bma_strWdup_ext(const char *pStr, bma_IMemAlloc *pAlloc) {
	size_t len;
	wchar_t *pResult;
	bma_bool_t ok;
	bma_assert(pStr != NULL);
	bma_assert(pAlloc != NULL);
	len = bma_utf8ToUtf16Len(pStr);
	pResult = (*pAlloc->pRllc)(pAlloc, NULL, (len + 1U) * sizeof(wchar_t), NULL);
	ok = bma_utf8ToUtf16(pResult, len + 1U, pStr);
	bma_assert(ok); (void)ok;
	return pResult;
}

BMA_DEF char *bma_wStrDup_ext(const wchar_t *pStr, bma_IMemAlloc *pAlloc) {
	size_t len;
	int numChars;
	char *pResult;
	bma_bool_t ok;
	bma_assert(pStr != NULL);
	bma_assert(pAlloc != NULL);
	len = bma_utf16ToUtf8Len(pStr);
	pResult = (*pAlloc->pRllc)(pAlloc, NULL, (len + 1U) * sizeof(char), NULL);
	ok = bma_utf16ToUtf8(pResult, len + 1U, pStr);
	bma_assert(ok); (void)ok;
	return pResult;
}

BMA_DEF size_t bma_dblNllTrmStrLen(const wchar_t *p) {
	size_t len = 0;
	bma_assert(p != NULL);
	for (;;) {
		if ((p[0] == '\0') && (p[1] == '\0')) return len + 1U;
		++p;
		++len;
	}
}

#endif /* BMA_IS_WINDOWS */

BMA_DEF size_t bma_printfSz(const char* pFmt, va_list args) {
#if BMA_MDRN_C
	int result = vsnprintf(NULL, 0, pFmt, args);
	if (result < 0) {
		bma_exit_err("vsnprintf() in bma_printfSz failed");
	}
	return ((size_t)result) + 1u;
#else
	/* vsnprintf not available, so do throw-away formatting to nul device
           using vprintf to determine how many chars are printed */
	#if (BMA_IS_WINDOWS || BMA_IS_DOS)
		#define BMA_PRINTF_NULL_DEVICE "NUL"
	#elif BMA_IS_POSIX
		#define BMA_PRINTF_NULL_DEVICE "/dev/null"
	#else
		#error "Can't determine null device for current platform in bma_printfSz"
	#endif
	int result;
	FILE *pNullDev = fopen(BMA_PRINTF_NULL_DEVICE, "wb");
	if (pNullDev == NULL) {
		bma_exit_err("Failed to open null device in bma_printfSz");
	}
	result = vfprintf(pNullDev, pFmt, args);
	(void)fclose(pNullDev);
	if (result < 0) {
		bma_exit_err("vfprintf() in bma_printfSz failed");
	}
	return ((size_t)result) + 1u;
	#undef BMA_PRINTF_NULL_DEVICE
#endif
}

char* bma_strVPrintf_ext(bma_IMemAlloc *pAlloc, const char* pFmt, va_list args) {
	size_t bufSz;
	char *pBuf;
	int numPrinted;
	bma_assert(pAlloc != NULL);
	bufSz = bma_printfSz(pFmt, args); /* includes null terminator */
	pBuf = (char*)((*pAlloc->pRllc)(pAlloc, NULL, bufSz, NULL));
#if BMA_MDRN_C
	numPrinted = vsnprintf(pBuf, bufSz, pFmt, args);
#else
	numPrinted = vsprintf(pBuf, pFmt, args);
#endif
	if (numPrinted < 0) {
		bma_exit_err("vs(n)printf failed in bma_strPrintf_ext");
	}
	if ((((size_t)numPrinted) + 1U) > bufSz) {
		bma_exit_err("vs(n)printf buffer overflow in bma_strPrintf_ext");
	}
	return pBuf;
}

BMA_DEF char* bma_strPrintf_ext(bma_IMemAlloc *pAlloc, const char* pFmt, ...) {
	size_t bufSz;
	va_list ap;
	char *pBuf;
	int numPrinted;
	bma_assert(pAlloc != NULL);
	va_start(ap, pFmt);
	bufSz = bma_printfSz(pFmt, ap); /* includes null terminator */
	va_end(ap);
	pBuf = (char*)((*pAlloc->pRllc)(pAlloc, NULL, bufSz, NULL));
	va_start(ap, pFmt);
#if BMA_MDRN_C
	numPrinted = vsnprintf(pBuf, bufSz, pFmt, ap);
#else
	numPrinted = vsprintf(pBuf, pFmt, ap);
#endif
	va_end(ap);
	if (numPrinted < 0) {
		bma_exit_err("vs(n)printf failed in bma_strPrintf_ext");
	}
	if ((((size_t)numPrinted) + 1U) > bufSz) {
		bma_exit_err("vs(n)printf buffer overflow in bma_strPrintf_ext");
	}
	return pBuf;
}

BMA_DEF char* bma_strPrintf(const char* pFmt, ...) {
	size_t bufSz;
	va_list ap;
	char *pBuf;
	int numPrinted;
	bma_IMemAlloc* pAlloc = bma_getDfltMemAlloc();
	bma_assert(pAlloc != NULL);
	va_start(ap, pFmt);
	bufSz = bma_printfSz(pFmt, ap); /* includes null terminator */
	va_end(ap);
	pBuf = (char*)((*pAlloc->pRllc)(pAlloc, NULL, bufSz, NULL));
	va_start(ap, pFmt);
#if BMA_MDRN_C
	numPrinted = vsnprintf(pBuf, bufSz, pFmt, ap);
#else
	numPrinted = vsprintf(pBuf, pFmt, ap);
#endif
	va_end(ap);
	if (numPrinted < 0) {
		bma_exit_err("vs(n)printf failed in bma_strPrintf_ext");
	}
	if ((((size_t)numPrinted) + 1U) > bufSz) {
		bma_exit_err("vs(n)printf buffer overflow in bma_strPrintf_ext");
	}
	return pBuf;
}

BMA_DEF bma_bool_t bma_isAllZero(const void *pField, size_t fieldSz) {
	const unsigned char *p = (const unsigned char *)pField;
	size_t i;
	bma_assert(pField != NULL);
	for (i=0; i<fieldSz; ++i) {
		if (p[i] != 0) {
			return BMA_FALSE;
		}
	}
	return BMA_TRUE;
}

BMA_DEF void *bma_memmem(const void *pHayStack, size_t hayStackSize, const void *pNeedle, size_t needleSize) {
	const unsigned char *h = (const unsigned char *)pHayStack;
	const unsigned char *n = (const unsigned char *)pNeedle;
	const unsigned char *p = h;
	const unsigned char *end;
	if (needleSize == 0) return (void *)h;
	if (needleSize > hayStackSize) return NULL;
	end = h + (hayStackSize - needleSize + 1u);
	while ((p = (const unsigned char*)memchr(p, n[0], end - p)) != NULL) {
		if (memcmp(p, n, needleSize) == 0) {
			return (void *)p;
		}
		++p;
	}
	return NULL;
}

BMA_DEF bma_bool_t bma_strtsWth(const char *pStr, const char* pPrefix) {
	size_t strLen, prefixLen;
	bma_assert(pStr != NULL);
	bma_assert(pPrefix != NULL);
	prefixLen = strlen(pPrefix);
	strLen = strlen(pStr);
	if (prefixLen > strLen) {
		return BMA_FALSE;
	}
	return (memcmp(pStr, pPrefix, prefixLen) == 0);
}

BMA_DEF bma_bool_t bma_endsWth(const char *pStr, const char* pSuffix) {
	size_t strLen, suffixLen;
	bma_assert(pStr != NULL);
	bma_assert(pSuffix != NULL);
	suffixLen = strlen(pSuffix);
	strLen = strlen(pStr);
	if (suffixLen > strLen) {
		return BMA_FALSE;
	}
	return (memcmp(pStr + strLen - suffixLen, pSuffix, suffixLen) == 0);
}

#if BMA_IS_WINDOWS

BMA_DEF bma_bool_t bma_strtsWthUtf16(const wchar_t* pStr, const wchar_t* pPrefix) {
	size_t strLen, prefixLen;
	bma_assert(pStr != NULL);
	bma_assert(pPrefix != NULL);
	prefixLen = wcslen(pPrefix);
	strLen = wcslen(pStr);
	if (prefixLen > strLen) {
		return BMA_FALSE;
	}
	return (memcmp(pStr, pPrefix, prefixLen*sizeof(wchar_t)) == 0);
}

BMA_DEF bma_bool_t bma_endsWthUtf16(const wchar_t* pStr, const wchar_t* pSuffix) {
	size_t strLen, suffixLen;
	bma_assert(pStr != NULL);
	bma_assert(pSuffix != NULL);
	suffixLen = wcslen(pSuffix);
	strLen = wcslen(pStr);
	if (suffixLen > strLen) {
		return BMA_FALSE;
	}
	return (memcmp(pStr + strLen - suffixLen, pSuffix, suffixLen*sizeof(wchar_t)) == 0);
}

#endif


BMA_DEF size_t bma_StrN_hash(const bma_StrN *pSelf) {
	size_t result = 5381u;
	size_t i;
	size_t len;
	const char* p;
	bma_assert(pSelf != NULL);
	p = pSelf->p;
	len = pSelf->len;
	bma_assert(p != 0);
	for (i=0; i<len; ++i) {
		result = (result << 5) + result + (size_t)((unsigned char)*p);
		++p;
	}
	return result;
}

BMA_DEF bma_bool_t bma_StrN_eq(const bma_StrN *pLhs, const bma_StrN *pRhs) {
	bma_assert(pLhs != NULL);
	bma_assert(pRhs != NULL);
	return (pLhs->len == pRhs->len) && (memcmp(pLhs->p, pRhs->p, pLhs->len) == 0);
}

/*
  Pre-requisite for using this: member "p" is heap-allocad with same pAlloc
*/
BMA_DEF void bma_StrN_dtor(bma_StrN *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	bma_assert(pAlloc != NULL);
	bma_free_ext(pAlloc, pSelf->p);
}
		
BMA_DEF void bma_Vec_ctor_impl(
	bma_Vec *pSelf,
	size_t elemSize, 
	bma_dtor_t pElemDtor,
	bma_IMemAlloc *pAlloc
	BMA_DBG_OPT_PARAM(const char* pType)
) {
	bma_assert(pSelf != NULL);
	bma_assert(elemSize > 0);
	bma_assert(pAlloc != NULL);
	pSelf->pData = NULL;
	pSelf->elemSz = elemSize;
	pSelf->size = 0;
	pSelf->cap = 0;
	pSelf->pElemDtor = pElemDtor;
	pSelf->pAlloc = pAlloc;
#if BMA_DBG
	bma_assert(pType != NULL);
	pSelf->pType = pType;
#endif
}

BMA_DEF void bma_Vec_dtor(bma_Vec *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	(void)pAlloc; /* vec has its own */
	bma_Vec_clear(pSelf);
	bma_free_ext(pSelf->pAlloc, pSelf->pData);
#if BMA_DBG
	memset(pSelf, 0xFF, sizeof(*pSelf));
#endif
}

BMA_DEF void bma_Vec_rsrv(bma_Vec *pSelf, size_t num) {
	size_t newCap;
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pAlloc != NULL);
	if ((pSelf->size + num) <= (pSelf->cap)) {
		return;
	}
	if (pSelf->cap == 0) {
		newCap = BMA_INIT_CAP;
	}
	else {
		newCap = pSelf->cap;
	}
	while((pSelf->size + num) > newCap) {
		newCap = bma_cap_incr(newCap);
	}
	pSelf->pData = bma_realloc_d_impl(pSelf->pAlloc, pSelf->pData, pSelf->elemSz, newCap, &pSelf->cap);
}

BMA_DEF void bma_Vec_appnd_impl(
	bma_Vec *pSelf,
	void *pElem
	BMA_DBG_OPT_PARAM(const char* pType)
) {
	char* p;
	bma_assert(pSelf != NULL);
	bma_assert(strcmp(pType, pSelf->pType) == 0);
	bma_Vec_rsrv(pSelf, 1u);
	p = ((char*)pSelf->pData) + (pSelf->size * pSelf->elemSz);
	memcpy(p, pElem, pSelf->elemSz);
	++pSelf->size;
}

#if BMA_DBG

BMA_DEF void *bma_Vec_at_impl_D(bma_Vec *pSelf, size_t index, size_t elemSz, const char *pType) {
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pType != NULL);
	bma_assert(pSelf->elemSz == elemSz);
	bma_assert(strcmp(pType, pSelf->pType) == 0);
	bma_assert(index < pSelf->size);
	return ((char*)pSelf->pData) + (index * elemSz);
}

BMA_DEF void *bma_Vec_getData_impl_D(bma_Vec *pSelf, const char *pType) {
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pType != NULL);
	bma_assert(strcmp(pType, pSelf->pType) == 0);
	return pSelf->pData;
}

#endif

BMA_DEF void bma_Vec_each(bma_Vec *pSelf, bma_each_t pFunc, void *pOptUsrDta) {
	size_t i;
	char *p;
	bma_assert(pSelf != NULL);
	bma_assert(pFunc != NULL);
	p = (char*)pSelf->pData;
	for (i=0; i<pSelf->size; ++i) {
		(*pFunc)(p, pOptUsrDta);
		p += pSelf->elemSz;
	}
}

BMA_DEF bma_bool_t bma_Vec_rmv_impl(bma_Vec *pSelf,
                                    size_t index,
                                    void *pOptRmvdElem
                                    BMA_DBG_OPT_PARAM(const char* pType)) {
	bma_assert(pSelf != NULL);
	bma_assert(strcmp(pType, pSelf->pType) == 0);
	bma_assert(index < pSelf->size);
	if (index >= pSelf->size) {
		return BMA_FALSE;
	}
	char *pRmvd = ((char*)pSelf->pData) + (index * pSelf->elemSz);
	if (pOptRmvdElem != NULL) {
		memcpy(pOptRmvdElem, pRmvd, pSelf->elemSz);
	}
	else if (pSelf->pElemDtor != NULL) {
		(*pSelf->pElemDtor)(pRmvd, pSelf->pAlloc);
	}
	if (index < (pSelf->size - 1)) {
		char *pNext = pRmvd + pSelf->elemSz;
		size_t bytesToMove = ((pSelf->size - 1 - index) * pSelf->elemSz);
		memmove(pRmvd, pNext, bytesToMove);
	}
	--pSelf->size;
	return BMA_TRUE;
}

BMA_DEF void bma_Vec_clear(bma_Vec *pSelf) {
	bma_assert(pSelf != NULL);
	if (pSelf->pElemDtor) {
		char *p = ((char*)pSelf->pData) + (pSelf->size * pSelf->elemSz);
		size_t i = pSelf->size;
		while(i-- > 0) {
			p -= pSelf->elemSz;
			(*pSelf->pElemDtor)(p, pSelf->pAlloc);
		}
	}
	pSelf->size = 0;
}


struct bma_HshMpBcktHdr_ {
	size_t size;
	size_t cap;
	/* followed by dynamically allocated array of [hashCode, key, value], [hashCode, key, value], ... */
};

typedef union bma_HshMpBcktHrdSz_ {
	bma_HshMpBcktHdr_ h;
	bma_max_align_t a;
} bma_HshMpBcktHrdSz_;

#define BMA_HSHMP_BCKT_HDR_SZ sizeof(bma_HshMpBcktHrdSz_)

BMA_DEF void bma_HshMp_ctor_impl(
	bma_HshMp *pSelf,
	size_t keySz,
	size_t valueSz,
	bma_dtor_t pKeyDtor,
	bma_dtor_t pValueDtor,
	bma_hash_t pKeyHsh,
	bma_eq_t pKeyEq,
	bma_IMemAlloc *pAlloc
	BMA_DBG_OPT_PARAM(const char* pKeyType)
	BMA_DBG_OPT_PARAM(const char* pValueType)
) {
	bma_assert(pSelf != NULL);
	bma_assert(keySz > 0);
	bma_assert(valueSz > 0);
	bma_assert(pKeyHsh != NULL);
	bma_assert(pKeyEq != NULL);
	bma_assert(pAlloc != NULL);
	pSelf->pBckts = NULL;
	pSelf->numBckts = 0;
	pSelf->size = 0;
	pSelf->keySz = keySz;
	pSelf->valueSz = valueSz;
	/* data structure stored in the buckets: dynamic array of [hashCode, key, value] */
	pSelf->keyOffs = bma_memgap(sizeof(size_t) /* hash code */, pSelf->keySz);
	pSelf->valueOffs = bma_memgap(pSelf->keyOffs + pSelf->keySz, pSelf->valueSz);
	pSelf->bcktSz = bma_memgap(pSelf->valueOffs + pSelf->valueSz, sizeof(bma_max_align_t));
	pSelf->pKeyDtor = pKeyDtor;
	pSelf->pValueDtor = pValueDtor;
	pSelf->pKeyHash = pKeyHsh;
	pSelf->pKeyEq = pKeyEq;
	pSelf->pAlloc = pAlloc;
#if BMA_DBG
	pSelf->pKeyType = pKeyType;
	pSelf->pValueType = pValueType;
#endif
}

BMA_DEF void bma_HshMp_dtor(bma_HshMp *pSelf, bma_IMemAlloc *pAlloc) {
	size_t i;
	bma_assert(pSelf != NULL);
	(void)pAlloc; /* map has its own */
	bma_HshMp_clear(pSelf);
	for(i=0; i<pSelf->numBckts; ++i) {
		bma_HshMpBcktHdr_* pHdr;
		pHdr = pSelf->pBckts[i];
		if (pHdr == NULL) continue;
		(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, pHdr, 0, NULL);
	}
	bma_free_ext(pSelf->pAlloc, pSelf->pBckts);
#if BMA_DBG
	memset(pSelf, 0xFF, sizeof(*pSelf));
#endif
}

BMA_DEF void bma_HshMp_each(bma_HshMp *pSelf, bma_each_t pFunc, void *pOptUsrDta) {
	size_t i;
	bma_assert(pSelf != NULL);
	bma_assert(pFunc != NULL);
	for (i = 0; i < pSelf->numBckts; ++i) {
		bma_HshMpBcktHdr_ *pBucket = pSelf->pBckts[i];
		char *p;
		size_t j;
		if (pBucket == NULL) continue;
		p = ((char*)pBucket) + BMA_HSHMP_BCKT_HDR_SZ;
		for (j = 0; j < pBucket->size; ++j) {
			(*pFunc)(p + pSelf->keyOffs, pOptUsrDta);
			p += pSelf->bcktSz;
		}
	}
}

BMA_DEF void bma_HshMp_clear(bma_HshMp* pSelf) {
	size_t i;
	bma_assert(pSelf != NULL);
	for(i=0; i<pSelf->numBckts; ++i) {
		bma_HshMpBcktHdr_* pHdr;
		pHdr = pSelf->pBckts[i];
		if (pHdr == NULL) continue;
		if ((pSelf->pKeyDtor != NULL) || (pSelf->pValueDtor != NULL)) {
			char* p;
			size_t j;
			p = ((char*)pHdr) + BMA_HSHMP_BCKT_HDR_SZ;
			for (j=0; j<pHdr->size; ++j) {
				if (pSelf->pKeyDtor != NULL) {
					(*pSelf->pKeyDtor)(p + pSelf->keyOffs, pSelf->pAlloc);
				}
				if (pSelf->pValueDtor != NULL) {
					(*pSelf->pValueDtor)(p + pSelf->valueOffs, pSelf->pAlloc);
				}
				p += pSelf->bcktSz;
			}
		}
		pHdr->size = 0;
	}
	pSelf->size = 0;
}

#define BMA_HSHMP_BCKT_CNT 8u

void bma_HshMp_reserve(bma_HshMp *pSelf, size_t num) {
	size_t newNumOfBuckets;
	size_t realSize;
	size_t i;
	bma_HshMpBcktHdr_ **pNewBuckets;
	bma_assert(pSelf != NULL);
	if ((pSelf->size + num) <= (pSelf->numBckts * BMA_HSHMP_BCKT_CNT)) return;
	newNumOfBuckets = (pSelf->numBckts == 0) ? BMA_INIT_CAP : pSelf->numBckts;
	while((pSelf->size + num) > (newNumOfBuckets * BMA_HSHMP_BCKT_CNT)) {
		newNumOfBuckets = bma_cap_incr(newNumOfBuckets);
	}
	pNewBuckets = (bma_HshMpBcktHdr_**)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, newNumOfBuckets * sizeof(bma_HshMpBcktHdr_*), &realSize);
	newNumOfBuckets = realSize / sizeof(bma_HshMpBcktHdr_*);
	memset(pNewBuckets, 0, newNumOfBuckets * sizeof(bma_HshMpBcktHdr_*));
	for (i=0; i<pSelf->numBckts; ++i) {
		bma_HshMpBcktHdr_ *pBucket;
		char *p;
		size_t j;
		pBucket = pSelf->pBckts[i];
		if (pBucket == NULL) continue;
		p = ((char*)pBucket) + BMA_HSHMP_BCKT_HDR_SZ;
		for (j=0; j<pBucket->size; ++j) {
			size_t bucketIdx;
			bma_HshMpBcktHdr_ *pNewBucket;
			size_t hashCode = *bma_lndr_cast(size_t, p);
			char *q;
			bucketIdx = hashCode % newNumOfBuckets;
			pNewBucket = pNewBuckets[bucketIdx];
			if ((pNewBucket == NULL) || (pNewBucket->size >= pNewBucket->cap)) {
				bma_bool_t wasNull = (pNewBucket == NULL);
				size_t newBucketCapacity = wasNull ? BMA_HSHMP_BCKT_CNT : bma_cap_incr(pNewBucket->cap);
				pNewBucket = (bma_HshMpBcktHdr_*)(pSelf->pAlloc->pRllc)(pSelf->pAlloc, pNewBucket, BMA_HSHMP_BCKT_HDR_SZ + (newBucketCapacity * pSelf->bcktSz), &realSize);
				realSize -= BMA_HSHMP_BCKT_HDR_SZ;
				realSize /= pSelf->bcktSz;
				if (wasNull) pNewBucket->size = 0;
				pNewBucket->cap = realSize;
				pNewBuckets[bucketIdx] = pNewBucket;
			}
			q = ((char*)pNewBucket) + BMA_HSHMP_BCKT_HDR_SZ + (pNewBucket->size * pSelf->bcktSz);
			memcpy(q, p, pSelf->bcktSz);
			++pNewBucket->size;
			p += pSelf->bcktSz;
		}
		bma_free_ext(pSelf->pAlloc, pBucket);
	}
	bma_free_ext(pSelf->pAlloc, pSelf->pBckts);
	pSelf->pBckts = pNewBuckets;
	pSelf->numBckts = newNumOfBuckets;
}

BMA_DEF bma_bool_t bma_HshMp_put_impl(
	bma_HshMp *pSelf,
	void *pKey,
	void *pValue
	BMA_DBG_OPT_PARAM(const char* pKeyType)
	BMA_DBG_OPT_PARAM(const char* pValueType)
) {
	size_t hashCode;
	size_t bucketIdx;
	bma_HshMpBcktHdr_ *pBucket;
	char *p;
	size_t i;
	size_t realSize;
	bma_assert(pSelf != NULL);
	bma_assert(pKey != NULL);
	bma_assert(pValue != NULL);
#if BMA_DBG
	bma_assert(strcmp(pKeyType, pSelf->pKeyType) == 0);
	bma_assert(strcmp(pValueType, pSelf->pValueType) == 0);
#endif
	bma_HshMp_reserve(pSelf, 1u);
	hashCode = (*pSelf->pKeyHash)(pKey);
	bucketIdx = hashCode % pSelf->numBckts;
	pBucket = pSelf->pBckts[bucketIdx];
	if (pBucket == NULL) {
		pBucket = (bma_HshMpBcktHdr_*)(pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, BMA_HSHMP_BCKT_HDR_SZ + (BMA_HSHMP_BCKT_CNT * pSelf->bcktSz), &realSize);
		realSize -= BMA_HSHMP_BCKT_HDR_SZ;
		realSize /= pSelf->bcktSz;
		pBucket->size = 0;
		pBucket->cap = realSize;
		pSelf->pBckts[bucketIdx] = pBucket;
	}
	p = ((char*)pBucket) + BMA_HSHMP_BCKT_HDR_SZ;
	for (i = 0; i < pBucket->size; ++i) {
		if ((*bma_lndr_cast(size_t, p) == hashCode) &&
		    (*pSelf->pKeyEq)(p + pSelf->keyOffs, pKey)) {
			/* Key already exists, update value */
			if (pSelf->pKeyDtor != NULL) {
				(*pSelf->pKeyDtor)(pKey, pSelf->pAlloc);
			}
			if (pSelf->pValueDtor != NULL) {
				(*pSelf->pValueDtor)(p + pSelf->valueOffs, pSelf->pAlloc);
			}
			memcpy(p + pSelf->valueOffs, pValue, pSelf->valueSz);
			return BMA_FALSE;
		}
		p += pSelf->bcktSz;
	}
	if (pBucket->size >= pBucket->cap) {
		size_t newCapacity = bma_cap_incr(pBucket->cap);
		pBucket = (bma_HshMpBcktHdr_*)(pSelf->pAlloc->pRllc)(pSelf->pAlloc, pBucket, BMA_HSHMP_BCKT_HDR_SZ + (newCapacity * pSelf->bcktSz), &realSize);
		realSize -= BMA_HSHMP_BCKT_HDR_SZ;
		realSize /= pSelf->bcktSz;
		pBucket->cap = realSize;
		pSelf->pBckts[bucketIdx] = pBucket;
	}
	p = ((char*)pBucket) + BMA_HSHMP_BCKT_HDR_SZ + (pBucket->size * pSelf->bcktSz);
	*bma_lndr_cast(size_t, p) = hashCode;
	memcpy(p + pSelf->keyOffs, pKey, pSelf->keySz);
	memcpy(p + pSelf->valueOffs, pValue, pSelf->valueSz);
	++pBucket->size;
	++pSelf->size;
	return BMA_TRUE;
}
		
BMA_DEF void* bma_HshMp_get_impl(
	bma_HshMp *pSelf,
	const void *pKey
	BMA_DBG_OPT_PARAM(const char* pKeyType)
	BMA_DBG_OPT_PARAM(const char* pValueType)
) {
	size_t hashCode;
	bma_HshMpBcktHdr_ *pBucket;
	char *p;
	size_t i;
	bma_assert(pSelf != NULL);
#if BMA_DBG
	bma_assert(strcmp(pKeyType, pSelf->pKeyType) == 0);
	bma_assert(strcmp(pValueType, pSelf->pValueType) == 0);
#endif
	if (pSelf->numBckts == 0) return NULL;
	hashCode = (*pSelf->pKeyHash)(pKey);
	pBucket = pSelf->pBckts[hashCode % pSelf->numBckts];
	if (pBucket == NULL) return NULL;
	p = ((char*)pBucket) + BMA_HSHMP_BCKT_HDR_SZ;
	for (i=0; i<pBucket->size; ++i) {
		
		if ((*bma_lndr_cast(size_t, p) == hashCode) &&
		    (*pSelf->pKeyEq)(p + pSelf->keyOffs, pKey)) {
			return p + pSelf->valueOffs;
		}
		p += pSelf->bcktSz;
	}
	return NULL;
}

BMA_DEF bma_bool_t bma_HshMp_rmv_impl(
	                        bma_HshMp *pSelf,
	                        const void *pKey,
	                        void *pOptOutValue
	                        BMA_DBG_OPT_PARAM(const char* pKeyType)
	                        BMA_DBG_OPT_PARAM(const char* pValueType)) {
	size_t hashCode;
	bma_HshMpBcktHdr_ *pBucket;
	char *p;
	size_t i;
	bma_assert(pSelf != NULL);
	bma_assert(pKey != NULL);
#if BMA_DBG
	bma_assert(strcmp(pKeyType, pSelf->pKeyType) == 0);
	bma_assert(strcmp(pValueType, pSelf->pValueType) == 0);
#endif
	if (pSelf->numBckts == 0) return BMA_FALSE;
	hashCode = (*pSelf->pKeyHash)(pKey);
	pBucket = pSelf->pBckts[hashCode % pSelf->numBckts];
	if (pBucket == NULL) return BMA_FALSE;
	p = ((char*)pBucket) + BMA_HSHMP_BCKT_HDR_SZ;
	for (i=0; i<pBucket->size; ++i) {
		
		if ((*bma_lndr_cast(size_t, p) == hashCode) &&
		    (*pSelf->pKeyEq)(p + pSelf->keyOffs, pKey)) {
			if (pOptOutValue != NULL) {
				memcpy(pOptOutValue, p + pSelf->valueOffs, pSelf->valueSz);
			}
			else if (pSelf->pValueDtor != NULL) {
				(*pSelf->pValueDtor)(p + pSelf->valueOffs, pSelf->pAlloc);
			}
			if (pSelf->pKeyDtor != NULL) {
				(*pSelf->pKeyDtor)(p + pSelf->keyOffs, pSelf->pAlloc);
			}
			memmove(p, p + pSelf->bcktSz, (pBucket->size - i - 1u) * pSelf->bcktSz);
			--pBucket->size;
			--pSelf->size;
			return BMA_TRUE;
		}
		p += pSelf->bcktSz;
	}
	return BMA_FALSE;
}

struct bma_HshStBcktHdr_ {
	size_t size;
	size_t cap;
};

typedef union bma_HshStBcktHdrSz_ {
	bma_HshStBcktHdr_ h;
	bma_max_align_t a;
} bma_HshStBcktHdrSz_;

#define BMA_HSHST_BCKT_HDR_SZ sizeof(bma_HshStBcktHdrSz_)
#define BMA_HSHST_BCKT_CNT 8u

BMA_DEF void bma_HshSt_ctor_impl(bma_HshSt *pSelf, size_t keySz,
	bma_dtor_t pKeyDtor, bma_hash_t pKeyHsh, bma_eq_t pKeyEq, bma_IMemAlloc *pAlloc
	BMA_DBG_OPT_PARAM(const char *pKeyType)) {
	bma_assert(pSelf != NULL);
	bma_assert(keySz > 0);
	bma_assert(pKeyHsh != NULL);
	bma_assert(pKeyEq != NULL);
	bma_assert(pAlloc != NULL);
	pSelf->pBckts = NULL;
	pSelf->numBckts = 0;
	pSelf->size = 0;
	pSelf->keySz = keySz;
	pSelf->keyOffs = bma_memgap(sizeof(size_t), keySz);
	pSelf->bcktSz = bma_memgap(pSelf->keyOffs + keySz, sizeof(bma_max_align_t));
	pSelf->pKeyDtor = pKeyDtor;
	pSelf->pKeyHash = pKeyHsh;
	pSelf->pKeyEq = pKeyEq;
	pSelf->pAlloc = pAlloc;
#if BMA_DBG
	pSelf->pKeyType = pKeyType;
#endif
}

BMA_DEF void bma_HshSt_each(bma_HshSt *pSelf, bma_each_t pFunc, void *pOptUsrDta) {
	size_t i;
	bma_assert(pSelf != NULL);
	bma_assert(pFunc != NULL);
	for (i = 0; i < pSelf->numBckts; ++i) {
		bma_HshStBcktHdr_ *pBucket = pSelf->pBckts[i];
		char *p;
		size_t j;
		if (pBucket == NULL) continue;
		p = ((char*)pBucket) + BMA_HSHST_BCKT_HDR_SZ;
		for (j = 0; j < pBucket->size; ++j) {
			(*pFunc)(p + pSelf->keyOffs, pOptUsrDta);
			p += pSelf->bcktSz;
		}
	}
}

BMA_DEF void bma_HshSt_clear(bma_HshSt *pSelf) {
	size_t i;
	bma_assert(pSelf != NULL);
	for (i = 0; i < pSelf->numBckts; ++i) {
		bma_HshStBcktHdr_ *pBucket = pSelf->pBckts[i];
		if (pBucket == NULL) continue;
		if (pSelf->pKeyDtor != NULL) {
			char *p = ((char*)pBucket) + BMA_HSHST_BCKT_HDR_SZ;
			size_t j;
			for (j = 0; j < pBucket->size; ++j) {
				(*pSelf->pKeyDtor)(p + pSelf->keyOffs, pSelf->pAlloc);
				p += pSelf->bcktSz;
			}
		}
		pBucket->size = 0;
	}
	pSelf->size = 0;
}

BMA_DEF void bma_HshSt_dtor(bma_HshSt *pSelf, bma_IMemAlloc *pAlloc) {
	size_t i;
	bma_assert(pSelf != NULL);
	(void)pAlloc;
	bma_HshSt_clear(pSelf);
	for (i = 0; i < pSelf->numBckts; ++i) {
		bma_free_ext(pSelf->pAlloc, pSelf->pBckts[i]);
	}
	bma_free_ext(pSelf->pAlloc, pSelf->pBckts);
#if BMA_DBG
	memset(pSelf, 0xFF, sizeof(*pSelf));
#endif
}

static void bma_HshSt_reserve_(bma_HshSt *pSelf, size_t num) {
	size_t newNumOfBuckets, realSize, i;
	bma_HshStBcktHdr_ **pNewBuckets;
	if ((pSelf->size + num) <= (pSelf->numBckts * BMA_HSHST_BCKT_CNT)) return;
	newNumOfBuckets = pSelf->numBckts == 0 ? BMA_INIT_CAP : pSelf->numBckts;
	while ((pSelf->size + num) > (newNumOfBuckets * BMA_HSHST_BCKT_CNT)) {
		newNumOfBuckets = bma_cap_incr(newNumOfBuckets);
	}
	pNewBuckets = (bma_HshStBcktHdr_**)(*pSelf->pAlloc->pRllc)(
		pSelf->pAlloc, NULL, newNumOfBuckets * sizeof(bma_HshStBcktHdr_*), &realSize);
	newNumOfBuckets = realSize / sizeof(bma_HshStBcktHdr_*);
	memset(pNewBuckets, 0, newNumOfBuckets * sizeof(bma_HshStBcktHdr_*));
	for (i = 0; i < pSelf->numBckts; ++i) {
		bma_HshStBcktHdr_ *pBucket = pSelf->pBckts[i];
		char *p;
		size_t j;
		if (pBucket == NULL) continue;
		p = ((char*)pBucket) + BMA_HSHST_BCKT_HDR_SZ;
		for (j = 0; j < pBucket->size; ++j) {
			size_t bucketIdx = *bma_lndr_cast(size_t, p) % newNumOfBuckets;
			bma_HshStBcktHdr_ *pNewBucket = pNewBuckets[bucketIdx];
			char *q;
			if ((pNewBucket == NULL) || (pNewBucket->size >= pNewBucket->cap)) {
				bma_bool_t wasNull = (pNewBucket == NULL);
				size_t cap = wasNull ? BMA_HSHST_BCKT_CNT : bma_cap_incr(pNewBucket->cap);
				pNewBucket = (bma_HshStBcktHdr_*)(*pSelf->pAlloc->pRllc)(
					pSelf->pAlloc, pNewBucket, BMA_HSHST_BCKT_HDR_SZ + cap * pSelf->bcktSz, &realSize);
				if (wasNull) pNewBucket->size = 0;
				pNewBucket->cap = (realSize - BMA_HSHST_BCKT_HDR_SZ) / pSelf->bcktSz;
				pNewBuckets[bucketIdx] = pNewBucket;
			}
			q = ((char*)pNewBucket) + BMA_HSHST_BCKT_HDR_SZ + pNewBucket->size * pSelf->bcktSz;
			memcpy(q, p, pSelf->bcktSz);
			++pNewBucket->size;
			p += pSelf->bcktSz;
		}
		bma_free_ext(pSelf->pAlloc, pBucket);
	}
	bma_free_ext(pSelf->pAlloc, pSelf->pBckts);
	pSelf->pBckts = pNewBuckets;
	pSelf->numBckts = newNumOfBuckets;
}

BMA_DEF bma_bool_t bma_HshSt_put_impl(bma_HshSt *pSelf, void *pKey
	BMA_DBG_OPT_PARAM(const char *pKeyType)) {
	size_t hashCode, bucketIdx, i, realSize;
	bma_HshStBcktHdr_ *pBucket;
	char *p;
	bma_assert(pSelf != NULL);
	bma_assert(pKey != NULL);
#if BMA_DBG
	bma_assert(strcmp(pKeyType, pSelf->pKeyType) == 0);
#endif
	bma_HshSt_reserve_(pSelf, 1u);
	hashCode = (*pSelf->pKeyHash)(pKey);
	bucketIdx = hashCode % pSelf->numBckts;
	pBucket = pSelf->pBckts[bucketIdx];
	if (pBucket == NULL) {
		pBucket = (bma_HshStBcktHdr_*)(*pSelf->pAlloc->pRllc)(
			pSelf->pAlloc, NULL, BMA_HSHST_BCKT_HDR_SZ + BMA_HSHST_BCKT_CNT * pSelf->bcktSz, &realSize);
		pBucket->size = 0;
		pBucket->cap = (realSize - BMA_HSHST_BCKT_HDR_SZ) / pSelf->bcktSz;
		pSelf->pBckts[bucketIdx] = pBucket;
	}
	p = ((char*)pBucket) + BMA_HSHST_BCKT_HDR_SZ;
	for (i = 0; i < pBucket->size; ++i) {
		if ((*bma_lndr_cast(size_t, p) == hashCode) &&
			(*pSelf->pKeyEq)(p + pSelf->keyOffs, pKey)) {
			if (pSelf->pKeyDtor != NULL) (*pSelf->pKeyDtor)(pKey, pSelf->pAlloc);
			return BMA_FALSE;
		}
		p += pSelf->bcktSz;
	}
	if (pBucket->size >= pBucket->cap) {
		size_t cap = bma_cap_incr(pBucket->cap);
		pBucket = (bma_HshStBcktHdr_*)(*pSelf->pAlloc->pRllc)(
			pSelf->pAlloc, pBucket, BMA_HSHST_BCKT_HDR_SZ + cap * pSelf->bcktSz, &realSize);
		pBucket->cap = (realSize - BMA_HSHST_BCKT_HDR_SZ) / pSelf->bcktSz;
		pSelf->pBckts[bucketIdx] = pBucket;
	}
	p = ((char*)pBucket) + BMA_HSHST_BCKT_HDR_SZ + pBucket->size * pSelf->bcktSz;
	*bma_lndr_cast(size_t, p) = hashCode;
	memcpy(p + pSelf->keyOffs, pKey, pSelf->keySz);
	++pBucket->size;
	++pSelf->size;
	return BMA_TRUE;
}

BMA_DEF bma_bool_t bma_HshSt_cntns_impl(bma_HshSt *pSelf, const void *pKey
	BMA_DBG_OPT_PARAM(const char *pKeyType)) {
	size_t hashCode, i;
	bma_HshStBcktHdr_ *pBucket;
	char *p;
	bma_assert(pSelf != NULL);
	bma_assert(pKey != NULL);
#if BMA_DBG
	bma_assert(strcmp(pKeyType, pSelf->pKeyType) == 0);
#endif
	if (pSelf->numBckts == 0) return BMA_FALSE;
	hashCode = (*pSelf->pKeyHash)(pKey);
	pBucket = pSelf->pBckts[hashCode % pSelf->numBckts];
	if (pBucket == NULL) return BMA_FALSE;
	p = ((char*)pBucket) + BMA_HSHST_BCKT_HDR_SZ;
	for (i = 0; i < pBucket->size; ++i) {
		if ((*bma_lndr_cast(size_t, p) == hashCode) &&
			(*pSelf->pKeyEq)(p + pSelf->keyOffs, pKey)) return BMA_TRUE;
		p += pSelf->bcktSz;
	}
	return BMA_FALSE;
}

BMA_DEF bma_bool_t bma_HshSt_rmv_impl(bma_HshSt *pSelf, const void *pKey
	BMA_DBG_OPT_PARAM(const char *pKeyType)) {
	size_t hashCode, i;
	bma_HshStBcktHdr_ *pBucket;
	char *p;
	bma_assert(pSelf != NULL);
	bma_assert(pKey != NULL);
#if BMA_DBG
	bma_assert(strcmp(pKeyType, pSelf->pKeyType) == 0);
#endif
	if (pSelf->numBckts == 0) return BMA_FALSE;
	hashCode = (*pSelf->pKeyHash)(pKey);
	pBucket = pSelf->pBckts[hashCode % pSelf->numBckts];
	if (pBucket == NULL) return BMA_FALSE;
	p = ((char*)pBucket) + BMA_HSHST_BCKT_HDR_SZ;
	for (i = 0; i < pBucket->size; ++i) {
		if ((*bma_lndr_cast(size_t, p) == hashCode) &&
			(*pSelf->pKeyEq)(p + pSelf->keyOffs, pKey)) {
			if (pSelf->pKeyDtor != NULL) (*pSelf->pKeyDtor)(p + pSelf->keyOffs, pSelf->pAlloc);
			memmove(p, p + pSelf->bcktSz, (pBucket->size - i - 1u) * pSelf->bcktSz);
			--pBucket->size;
			--pSelf->size;
			return BMA_TRUE;
		}
		p += pSelf->bcktSz;
	}
	return BMA_FALSE;
}

void bma_HshSt_splitKey_(bma_HshSt *pSrc, bma_HshSt *pDst, void *pKey,
	bma_cpy_t copier, void *pCopy BMA_DBG_OPT_PARAM(const char *pType)) {
	if (pDst != NULL) {
		if (copier != NULL) {
			(*copier)(pCopy, pKey, pDst->pAlloc);
			bma_HshSt_put_impl(pDst, pCopy BMA_DBG_OPT_PARAM(pType));
		} else {
			bma_HshSt_put_impl(pDst, pKey BMA_DBG_OPT_PARAM(pType));
		}
	} else if (copier == NULL && pSrc->pKeyDtor != NULL) {
		(*pSrc->pKeyDtor)(pKey, pSrc->pAlloc);
	}
}

BMA_DEF void bma_HshSt_split_impl(bma_HshSt *pSelf, bma_HshSt *pOther,
	bma_HshSt *pCommon, bma_HshSt *pOnlyInSelf, bma_HshSt *pOnlyInOther,
	bma_cpy_t copier BMA_DBG_OPT_PARAM(const char *pType)) {
	bma_HshSt *sets[5];
	size_t i, j;
	void *pCopy = NULL;
	bma_assert(pSelf != NULL);
	bma_assert(pOther != NULL);
	sets[0] = pSelf;
	sets[1] = pOther;
	sets[2] = pCommon;
	sets[3] = pOnlyInSelf;
	sets[4] = pOnlyInOther;
	for (i = 0; i < bma_ary_sz(sets); ++i) {
		if (sets[i] == NULL) continue;
		bma_assert(sets[i]->keySz == pSelf->keySz);
		bma_assert(i < 2u || sets[i]->size == 0u);
		for (j = 0; j < i; ++j) {
			bma_assert(sets[i] != sets[j]);
		}
#if BMA_DBG
		bma_assert(strcmp(pType, sets[i]->pKeyType) == 0);
#endif
	}
	if (copier != NULL && (pCommon != NULL || pOnlyInSelf != NULL || pOnlyInOther != NULL)) {
		pCopy = (*pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, pSelf->keySz, NULL);
	}

	/* Remove other-only keys first, leaving common keys for the self pass. */
	for (i = 0; i < pOther->numBckts; ++i) {
		bma_HshStBcktHdr_ *pBucket = pOther->pBckts[i];
		if (pBucket == NULL) continue;
		j = 0;
		while (j < pBucket->size) {
			char *p = ((char*)pBucket) + BMA_HSHST_BCKT_HDR_SZ + j * pOther->bcktSz;
			void *pKey = p + pOther->keyOffs;
			if (bma_HshSt_cntns_impl(pSelf, pKey BMA_DBG_OPT_PARAM(pType))) {
				++j;
			} else {
				bma_HshSt_splitKey_(pOther, pOnlyInOther, pKey, copier, pCopy BMA_DBG_OPT_PARAM(pType));
				if (copier != NULL) {
					++j;
				} else {
					memmove(p, p + pOther->bcktSz, (pBucket->size - j - 1u) * pOther->bcktSz);
					--pBucket->size;
					--pOther->size;
				}
			}
		}
	}
	for (i = 0; i < pSelf->numBckts; ++i) {
		bma_HshStBcktHdr_ *pBucket = pSelf->pBckts[i];
		char *p;
		if (pBucket == NULL) continue;
		p = ((char*)pBucket) + BMA_HSHST_BCKT_HDR_SZ;
		for (j = 0; j < pBucket->size; ++j) {
			void *pKey = p + pSelf->keyOffs;
			bma_HshSt *pDst = bma_HshSt_cntns_impl(pOther, pKey BMA_DBG_OPT_PARAM(pType))
				? pCommon : pOnlyInSelf;
			bma_HshSt_splitKey_(pSelf, pDst, pKey, copier, pCopy BMA_DBG_OPT_PARAM(pType));
			p += pSelf->bcktSz;
		}
		if (copier == NULL) pBucket->size = 0;
	}
	if (copier == NULL) {
		pSelf->size = 0;
		bma_HshSt_clear(pOther);
	}
	bma_free_ext(pSelf->pAlloc, pCopy);
}


/*
  An empty StringBuilder shouldn't need to allocate memory; on the other hand,
  the contained string always should point to something valid and
  null-terminated.
  BMA_NULLSTR is used for the case that nothing has been appended yet,
  so that bma_StrBldr_getStr() always returns a valid string.
*/
static const char BMA_NULLSTR_[1] = {'\0'};
#define BMA_NULLSTR ((char*)BMA_NULLSTR_)

BMA_DEF void bma_StrBldr_ctor_ext(bma_StrBldr *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	bma_assert(pAlloc != NULL);
	pSelf->pStr = BMA_NULLSTR;
	pSelf->size = 0;
	pSelf->cap = 0;
	pSelf->pAlloc = pAlloc;
}

BMA_DEF void bma_StrBldr_dtor(bma_StrBldr *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	(void)pAlloc; /* strbldr has its own */
	bma_assert(pSelf->pAlloc != NULL);
	if (pSelf->pStr != BMA_NULLSTR) {
		bma_free_ext(pSelf->pAlloc, pSelf->pStr);
	}
#if BMA_DBG
	memset(pSelf, 0xFF, sizeof(*pSelf));
#endif
}

#if BMA_DBG

BMA_DEF char bma_StrBldr_at_impl_D(bma_StrBldr *pSelf, size_t index) {
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pStr != NULL);
	bma_assert(index < pSelf->size);
	return pSelf->pStr[index];
}

#endif

BMA_DEF char *bma_StrBldr_rlse(bma_StrBldr *pSelf) {
	char *p;
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pStr != NULL);
	bma_assert(pSelf->pStr[pSelf->size] == '\0');
	bma_assert(pSelf->pAlloc != NULL);
	if (pSelf->pStr == BMA_NULLSTR) {
		/* Give client always something on the heap */
		p = (char*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, 1u, NULL);
		p[0] = '\0';
	}
	else {
		p = pSelf->pStr;
		pSelf->pStr = BMA_NULLSTR;
	}
	pSelf->size = 0;
	pSelf->cap = 0;
	return p;
}

BMA_DEF void bma_StrBldr_rsrv(bma_StrBldr *pSelf, size_t num) {
	size_t newCap;
	size_t realNewCap;
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pAlloc != NULL);
	if ((pSelf->size + num) <= (pSelf->cap)) {
		return;
	}
	if (pSelf->cap == 0) {
		newCap = BMA_INIT_CAP;
	}
	else {
		newCap = pSelf->cap;
	}
	while((pSelf->size + num) > newCap) {
		newCap = bma_cap_incr(newCap);
	}
	bma_assert(pSelf->pAlloc != NULL);
	if (pSelf->pStr == BMA_NULLSTR) {
		pSelf->pStr = (char*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, newCap + 1u, &realNewCap);
		pSelf->pStr[0] = '\0';
	}
	else {
		pSelf->pStr = (char*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, pSelf->pStr, newCap + 1u, &realNewCap);
	}
	pSelf->cap = realNewCap - 1u;
}

BMA_DEF void bma_StrBldr_rsz(bma_StrBldr *pSelf, size_t newSz) {
	size_t realNewCap;
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pAlloc != NULL);
	if (newSz == 0) {
		if (pSelf->pStr != BMA_NULLSTR) {
			bma_free_ext(pSelf->pAlloc, pSelf->pStr);
			pSelf->pStr = BMA_NULLSTR;
		}
		pSelf->size = 0;
		pSelf->cap = 0;
		return;
	}
	if (newSz <= pSelf->cap) {
		pSelf->size = newSz;
		pSelf->pStr[newSz] = '\0';
		return;
	}
	if (pSelf->pStr == BMA_NULLSTR) {
		pSelf->pStr = (char*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, newSz + 1u, &realNewCap);
	}
	else {
		pSelf->pStr = (char*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, pSelf->pStr, newSz + 1u, &realNewCap);
	}
	pSelf->pStr[newSz] = '\0';
	pSelf->size = newSz;
	pSelf->cap = realNewCap - 1u;
}

BMA_DEF void bma_StrBldr_appndPrnt(bma_StrBldr *pSelf, const char *pFmt, ...) {
	va_list ap;
	size_t num;
	int numPrinted;
	bma_assert(pSelf != NULL);
	va_start(ap, pFmt);
	num = bma_printfSz(pFmt, ap);
	va_end(ap);
	bma_assert(num >= 1u); /* see doc. of bma_printfSz */
	bma_StrBldr_rsrv(pSelf, (num - 1u)); /* rsrv adds one */
	va_start(ap, pFmt);
#if BMA_MDRN_C
	numPrinted = vsnprintf(pSelf->pStr + pSelf->size, num, pFmt, ap);
#else
	numPrinted = vsprintf(pSelf->pStr + pSelf->size, pFmt, ap);
#endif
	va_end(ap);
	if (numPrinted < 0) {
		bma_exit_err("vs(n)printf returned negative value in bma_StrBldr_appndPrnt");
	}
	bma_assert((size_t)numPrinted < num);
	if ((size_t)numPrinted >= num) {
		bma_exit_err("Too small capIncrease in bma_StrBldr_appndPrnt, memory may be corrupted");
	}
	pSelf->size += (size_t)numPrinted;
}

BMA_DEF void bma_StrBldr_appndStr(bma_StrBldr *pSelf, const char *p) {
	size_t l;
	bma_assert(pSelf != NULL);
	bma_assert(p != NULL);
	l = strlen(p);
	if (l == 0) return;
	bma_StrBldr_rsrv(pSelf, l);
	memcpy(pSelf->pStr + pSelf->size, p, l + 1u);
	pSelf->size += l;
}

BMA_DEF void bma_StrBldr_appndStrN(bma_StrBldr *pSelf, const char *p, size_t len) {
	bma_assert(pSelf != NULL);
	bma_assert(p != NULL);
	if (len == 0) return;
	bma_StrBldr_rsrv(pSelf, len);
	memcpy(pSelf->pStr + pSelf->size, p, len);
	pSelf->size += len;
	pSelf->pStr[pSelf->size] = '\0';
}

BMA_DEF void bma_StrBldr_appndChr(bma_StrBldr *pSelf, int c, size_t count) {
	size_t i;
	char* p;
	bma_assert(pSelf != NULL);
	if (count == 0) return;
	bma_StrBldr_rsrv(pSelf, count);
	p = pSelf->pStr + pSelf->size;
	for (i=0; i<count; ++i) {
		*p++ = (char)((unsigned char)c);
	}
	pSelf->size += count;
	pSelf->pStr[pSelf->size] = '\0';
}

BMA_DEF void bma_StrBldr_appndSgnd(bma_StrBldr *pSelf, bma_intmax_t i) {
	bma_StrBldr_appndPrnt(pSelf, "%" BMA_INTMAX_PRFX "d", i);
}

BMA_DEF void bma_StrBldr_appndUnsgnd(bma_StrBldr *pSelf, bma_uintmax_t i) {
	bma_StrBldr_appndPrnt(pSelf, "%" BMA_INTMAX_PRFX "u", i);
}

BMA_DEF void bma_StrBldr_appndDbl(bma_StrBldr *pSelf, double d) {
	bma_StrBldr_appndPrnt(pSelf, "%." BMA_DBL_DEC_PRECSN_STR "g" , d);
}

BMA_DEF void bma_StrBldr_appndBool(bma_StrBldr *pSelf, bma_bool_t b) {
	if (b) {
		bma_StrBldr_appndStrN(pSelf, "true", 4u);
	}
	else {
		bma_StrBldr_appndStrN(pSelf, "false", 5u);
	}
}

BMA_DEF void bma_StrBldr_appndCdPntUtf8(bma_StrBldr *pSelf, unsigned long cdPnt) {
	unsigned char c[4];
	size_t l;
	bma_assert(cdPnt <= 0x10FFFF);
	if (cdPnt <= 0x7F) {
		c[0] = (unsigned char)(cdPnt);
		l = 1u;
	}
	else if (cdPnt <= 0x7FF) {
		c[0] = (unsigned char)(0xC0 | (cdPnt >> 6));
		c[1] = (unsigned char)(0x80 | (cdPnt & 0x3F));
		l = 2u;
	}
	else if (cdPnt <= 0xFFFF) {
		c[0] = (unsigned char)(0xE0 | (cdPnt >> 12));
		c[1] = (unsigned char)(0x80 | ((cdPnt >> 6) & 0x3F));
		c[2] = (unsigned char)(0x80 | (cdPnt & 0x3F));
		l = 3u;
	}
	else if (cdPnt <= 0x10FFFF) {
		c[0] = (unsigned char)(0xF0 | (cdPnt >> 18));
		c[1] = (unsigned char)(0x80 | ((cdPnt >> 12) & 0x3F));
		c[2] = (unsigned char)(0x80 | ((cdPnt >> 6) & 0x3F));
		c[3] = (unsigned char)(0x80 | (cdPnt & 0x3F));
		l = 4;
	}
	else {
		l = 0;
	}
	bma_StrBldr_appndStrN(pSelf, (const char*)&c[0], l);
}

#if BMA_IS_WINDOWS

BMA_DEF void bma_StrBldr_appndUtf16(bma_StrBldr *pSelf, const wchar_t *p) {
	size_t len;
	bma_bool_t rslt;
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pAlloc != NULL);
	bma_assert(p != NULL);
	if (*p == L'\0') return;
	len = bma_utf16ToUtf8Len(p);
	bma_assert(len > 0);
	bma_StrBldr_rsrv(pSelf, len);
	rslt = bma_utf16ToUtf8(pSelf->pStr + pSelf->size, len + 1u, p);
	bma_assert(rslt); (void)rslt;
	pSelf->size += len;
	pSelf->pStr[pSelf->size] = '\0';
}

#endif /* BMA_IS_WINDOWS */


BMA_DEF void bma_StrBldr_clear(bma_StrBldr *pSelf) {
	bma_assert(pSelf != NULL);
	if (pSelf->cap > 0) {
		pSelf->pStr[0] = '\0';
		pSelf->size = 0;
	}
}

BMA_DEF bma_bool_t bma_StrBldr_strtsWth(bma_StrBldr *pSelf, const char* pStr) {
	size_t l;
	bma_assert(pSelf != NULL);
	bma_assert(pStr != NULL);
	l = strlen(pStr);
	if (l > pSelf->size) return BMA_FALSE;
	return (memcmp(pSelf->pStr, pStr, l) == 0);
}

BMA_DEF bma_bool_t bma_StrBldr_endsWth(bma_StrBldr *pSelf, const char* pStr) {
	size_t l;
	bma_assert(pSelf != NULL);
	bma_assert(pStr != NULL);
	l = strlen(pStr);
	if (l > pSelf->size) return BMA_FALSE;
	return (memcmp(pSelf->pStr + pSelf->size - l, pStr, l) == 0);
}

BMA_DEF void bma_StrBldr_rplc(bma_StrBldr *pSelf, const char* pFrom, const char *pTo) {
	size_t fromLen, toLen, offs, rest, cnt, newSz, realNewCap;
	const char *pSrc, *pNeedle;
	char *pDst, *pNew;
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pAlloc != NULL);
	bma_assert(pFrom != NULL);
	bma_assert(pTo != NULL);
	fromLen = strlen(pFrom);
	toLen = strlen(pTo);
	if (fromLen == 0 || fromLen > pSelf->size) {
		return;
	}
	if (toLen <= fromLen) {
		/* Compact in place: the write position never overtakes the read position */
		pSrc = pSelf->pStr;
		pDst = pSelf->pStr;
		rest = pSelf->size;
		while ((pNeedle = (const char *)bma_memmem(pSrc, rest, pFrom, fromLen)) != NULL) {
			offs = (size_t)(pNeedle - pSrc);
			memmove(pDst, pSrc, offs);
			pDst += offs;
			memcpy(pDst, pTo, toLen);
			pDst += toLen;
			pSrc = pNeedle + fromLen;
			rest -= offs + fromLen;
		}
		memmove(pDst, pSrc, rest);
		pSelf->size = (size_t)(pDst - pSelf->pStr) + rest;
		pSelf->pStr[pSelf->size] = '\0';
		return;
	}
	cnt = 0;
	pSrc = pSelf->pStr;
	rest = pSelf->size;
	while ((pNeedle = (const char *)bma_memmem(pSrc, rest, pFrom, fromLen)) != NULL) {
		++cnt;
		rest -= (size_t)(pNeedle - pSrc) + fromLen;
		pSrc = pNeedle + fromLen;
	}
	if (cnt == 0) {
		return;
	}
	newSz = pSelf->size + cnt * (toLen - fromLen);
	pNew = (char*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, newSz + 1U, &realNewCap);
	pSrc = pSelf->pStr;
	pDst = pNew;
	rest = pSelf->size;
	while ((pNeedle = (const char *)bma_memmem(pSrc, rest, pFrom, fromLen)) != NULL) {
		offs = (size_t)(pNeedle - pSrc);
		memcpy(pDst, pSrc, offs);
		pDst += offs;
		memcpy(pDst, pTo, toLen);
		pDst += toLen;
		pSrc = pNeedle + fromLen;
		rest -= offs + fromLen;
	}
	memcpy(pDst, pSrc, rest);
	bma_free_ext(pSelf->pAlloc, pSelf->pStr);
	pSelf->pStr = pNew;
	pSelf->size = newSz;
	pSelf->cap = realNewCap - 1U;
	pSelf->pStr[pSelf->size] = '\0';
}

#if BMA_IS_WINDOWS

/* Same purpose as BMA_NULLSTR, but for bma_Utf16StrBldr */
static const wchar_t BMA_NULLWSTR_[1] = {L'\0'};
#define BMA_NULLWSTR ((wchar_t*)BMA_NULLWSTR_)

BMA_DEF void bma_Utf16StrBldr_ctor_ext(bma_Utf16StrBldr *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	bma_assert(pAlloc != NULL);
	pSelf->pStr = BMA_NULLWSTR;
	pSelf->size = 0;
	pSelf->cap = 0;
	pSelf->pAlloc = pAlloc;
}

BMA_DEF void bma_Utf16StrBldr_dtor(bma_Utf16StrBldr *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	(void)pAlloc; /* strbldr has its own */
	bma_assert(pSelf->pAlloc != NULL);
	if (pSelf->pStr != BMA_NULLWSTR) {
		bma_free_ext(pSelf->pAlloc, pSelf->pStr);
	}
#if BMA_DBG
	memset(pSelf, 0xFF, sizeof(*pSelf));
#endif
}

#if BMA_DBG

BMA_DEF wchar_t bma_Utf16StrBldr_at_impl_D(bma_Utf16StrBldr *pSelf, size_t index) {
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pStr != NULL);
	bma_assert(index < pSelf->size);
	return pSelf->pStr[index];
}

#endif

BMA_DEF wchar_t *bma_Utf16StrBldr_rlse(bma_Utf16StrBldr *pSelf) {
	wchar_t *p;
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pStr != NULL);
	bma_assert(pSelf->pStr[pSelf->size] == L'\0');
	bma_assert(pSelf->pAlloc != NULL);
	if (pSelf->pStr == BMA_NULLWSTR) {
		/* Give client always something on the heap */
		p = (wchar_t*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, sizeof(wchar_t), NULL);
		p[0] = L'\0';
	}
	else {
		p = pSelf->pStr;
		pSelf->pStr = BMA_NULLWSTR;
	}
	pSelf->size = 0;
	pSelf->cap = 0;
	return p;
}

/* Sizes passed to and returned by the allocator are in bytes, capacities in wchar_t */
BMA_DEF void bma_Utf16StrBldr_rsrv(bma_Utf16StrBldr *pSelf, size_t num) {
	size_t newCap;
	size_t realNewSz;
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pAlloc != NULL);
	if ((pSelf->size + num) <= (pSelf->cap)) {
		return;
	}
	newCap = (pSelf->cap == 0) ? BMA_INIT_CAP : pSelf->cap;
	while((pSelf->size + num) > newCap) {
		newCap = bma_cap_incr(newCap);
	}
	if (pSelf->pStr == BMA_NULLWSTR) {
		pSelf->pStr = (wchar_t*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, (newCap + 1u) * sizeof(wchar_t), &realNewSz);
		pSelf->pStr[0] = L'\0';
	}
	else {
		pSelf->pStr = (wchar_t*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, pSelf->pStr, (newCap + 1u) * sizeof(wchar_t), &realNewSz);
	}
	pSelf->cap = (realNewSz / sizeof(wchar_t)) - 1u;
}

BMA_DEF void bma_Utf16StrBldr_rsz(bma_Utf16StrBldr *pSelf, size_t newSz) {
	size_t realNewSz;
	bma_assert(pSelf != NULL);
	bma_assert(pSelf->pAlloc != NULL);
	if (newSz == 0) {
		if (pSelf->pStr != BMA_NULLWSTR) {
			bma_free_ext(pSelf->pAlloc, pSelf->pStr);
			pSelf->pStr = BMA_NULLWSTR;
		}
		pSelf->size = 0;
		pSelf->cap = 0;
		return;
	}
	if (newSz <= pSelf->cap) {
		pSelf->size = newSz;
		pSelf->pStr[newSz] = L'\0';
		return;
	}
	if (pSelf->pStr == BMA_NULLWSTR) {
		pSelf->pStr = (wchar_t*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, NULL, (newSz + 1u) * sizeof(wchar_t), &realNewSz);
	}
	else {
		pSelf->pStr = (wchar_t*)(*pSelf->pAlloc->pRllc)(pSelf->pAlloc, pSelf->pStr, (newSz + 1u) * sizeof(wchar_t), &realNewSz);
	}
	pSelf->pStr[newSz] = L'\0';
	pSelf->size = newSz;
	pSelf->cap = (realNewSz / sizeof(wchar_t)) - 1u;
}

BMA_DEF void bma_Utf16StrBldr_appndStr(bma_Utf16StrBldr *pSelf, const char *p) {
	size_t len;
	bma_bool_t rslt;
	bma_assert(pSelf != NULL);
	bma_assert(p != NULL);
	if (*p == '\0') return;
	len = bma_utf8ToUtf16Len(p);
	bma_assert(len > 0);
	bma_Utf16StrBldr_rsrv(pSelf, len);
	rslt = bma_utf8ToUtf16(pSelf->pStr + pSelf->size, len + 1u, p);
	bma_assert(rslt); (void)rslt;
	pSelf->size += len;
}

BMA_DEF void bma_Utf16StrBldr_appndUtf16Str(bma_Utf16StrBldr *pSelf, const wchar_t *p) {
	size_t l;
	bma_assert(pSelf != NULL);
	bma_assert(p != NULL);
	l = wcslen(p);
	if (l == 0) return;
	bma_Utf16StrBldr_rsrv(pSelf, l);
	memcpy(pSelf->pStr + pSelf->size, p, (l + 1u) * sizeof(wchar_t));
	pSelf->size += l;
}

BMA_DEF void bma_Utf16StrBldr_clear(bma_Utf16StrBldr *pSelf) {
	bma_assert(pSelf != NULL);
	if (pSelf->cap > 0) {
		pSelf->pStr[0] = L'\0';
		pSelf->size = 0;
	}
}

BMA_DEF bma_bool_t bma_Utf16StrBldr_strtsWthUtf16(bma_Utf16StrBldr *pSelf, const wchar_t* pStr) {
	size_t l;
	bma_assert(pSelf != NULL);
	bma_assert(pStr != NULL);
	l = wcslen(pStr);
	if (l > pSelf->size) return BMA_FALSE;
	return (memcmp(pSelf->pStr, pStr, l * sizeof(wchar_t)) == 0);
}

BMA_DEF bma_bool_t bma_Utf16StrBldr_endsWthUtf16(bma_Utf16StrBldr *pSelf, const wchar_t* pStr) {
	size_t l;
	bma_assert(pSelf != NULL);
	bma_assert(pStr != NULL);
	l = wcslen(pStr);
	if (l > pSelf->size) return BMA_FALSE;
	return (memcmp(pSelf->pStr + pSelf->size - l, pStr, l * sizeof(wchar_t)) == 0);
}

#endif /* BMA_IS_WINDOWS */

struct bma_StrTreeNodeHdr_ {
	bma_StrTreeNodeHdr_ *pParent;
	bma_StrN key;
	bma_bool_t hasValue;
	bma_Vec children; /* Vec of bma_StrTreeNode_* */
	bma_max_align_t valueAligner_;
};

#define BMA_STRTREE_NODE_HDR_SZ (sizeof(bma_StrTreeNodeHdr_) - sizeof(bma_max_align_t))

BMA_DEF void bma_StrTree_ctor_impl(
	bma_StrTree *pSelf,
	char sep,
	size_t elemSz,
	bma_dtor_t pElemDtor,
	bma_IMemAlloc *pAlloc
	BMA_DBG_OPT_PARAM(const char *pType)
) {
	bma_assert(pSelf != NULL);
	bma_assert(pAlloc != NULL);
	pSelf->elemSz = elemSz;
	pSelf->pElemDtor = pElemDtor;
	pSelf->sep = sep;
	pSelf->pRoot = (bma_StrTreeNodeHdr_*)(pAlloc->pRllc)(pAlloc, NULL, BMA_STRTREE_NODE_HDR_SZ + elemSz, NULL);
	pSelf->pRoot->key.p = (char*)"";
	pSelf->pRoot->key.len = 0;
	pSelf->pRoot->hasValue = BMA_FALSE;
	pSelf->pRoot->pParent = NULL;
	bma_Vec_ctor_ext(&pSelf->pRoot->children, bma_StrTreeNodeHdr_*, NULL, pAlloc);
#if BMA_DBG
	pSelf->pType = pType;
#endif
}

void bma_StrTreeNode_del(bma_StrTree *pSelf, bma_StrTreeNodeHdr_* pNode) {
	bma_IMemAlloc *pAlloc;
	size_t i;
	bma_assert(pSelf != NULL);
	bma_assert(pNode != NULL);
	pAlloc = bma_Vec_getAlloc(&pSelf->pRoot->children);
	i = bma_Vec_getSz(&pNode->children);
	while (i-- > 0) {
		bma_StrTreeNodeHdr_* pChild = *bma_Vec_at(&pNode->children, i, bma_StrTreeNodeHdr_*);
		bma_StrTreeNode_del(pSelf, pChild);
	}
	bma_Vec_dtor(&pNode->children, NULL);
	if (pNode->hasValue && (pSelf->pElemDtor != NULL)) {
		(*pSelf->pElemDtor)(((char*)pNode) + BMA_STRTREE_NODE_HDR_SZ, pAlloc);
	}
	if (pNode->key.len > 0) { /* root node has non-heap-allocated, empty key */
		bma_StrN_dtor(&pNode->key, pAlloc);
	}
	bma_free_ext(pAlloc, pNode);
}

BMA_DEF void bma_StrTree_dtor(bma_StrTree *pSelf, bma_IMemAlloc *pAlloc) {
	bma_assert(pSelf != NULL);
	(void)pAlloc;
	bma_StrTreeNode_del(pSelf, pSelf->pRoot);
#if BMA_DBG
	memset(pSelf, 0xFF, sizeof(*pSelf));
#endif
}

bma_StrTreeNodeHdr_ *bma_StrTree_findNode(bma_StrTree *pSelf, const char *pPath) {
	size_t pathLen;
	bma_StrTreeNodeHdr_ *pNode;
	bma_bool_t end = BMA_FALSE;
	bma_assert(pSelf != NULL);
	bma_assert(pPath != NULL);
	pathLen = strlen(pPath);
	pNode = pSelf->pRoot;
	if (pathLen == 0) {
		end = BMA_TRUE;
	}
	while (!end) {
		const char *p;
		size_t l, i;
		bma_bool_t found = BMA_FALSE;

		p = (const char*)memchr(pPath, (unsigned char)pSelf->sep, pathLen);
		if (p != NULL) {
			l = (size_t)(p - pPath);
		}
		else {
			l = pathLen;
			end = BMA_TRUE;
		}
		for (i=0; i<bma_Vec_getSz(&pNode->children); ++i) {
			bma_StrTreeNodeHdr_ *pChild = *bma_Vec_at(&pNode->children, i, bma_StrTreeNodeHdr_*);
			if ((pChild->key.len == l) && (memcmp(pChild->key.p, pPath, l) == 0)) {
				pNode = pChild;
				found = BMA_TRUE;
				break;
			}
		}
		if (!found) {
			return NULL;
		}
		if (!end) {
			pPath += (l + 1u);
			pathLen -= (l + 1u);
		}
	}
	return pNode;
}

BMA_DEF void *bma_StrTree_put_impl(
	bma_StrTree *pSelf,
	const char *pPath,
	void *pValue
	BMA_DBG_OPT_PARAM(const char *pType)
) {
	bma_IMemAlloc *pAlloc;
	size_t pathLen;
	bma_StrTreeNodeHdr_ *pNode;
	bma_bool_t end = BMA_FALSE;
	char *pElem;
	bma_assert(pSelf != NULL);
	bma_assert(pPath != NULL);
	bma_assert(pValue != NULL);
	bma_assert(strcmp(pType, pSelf->pType) == 0);
	pAlloc = bma_Vec_getAlloc(&pSelf->pRoot->children);
	pathLen = strlen(pPath);
	pNode = pSelf->pRoot;
	if (pathLen == 0) {
		end = BMA_TRUE;
	}
	while (!end) {
		const char *p;
		size_t l, i;
		bma_bool_t found = BMA_FALSE;
		p = (const char*)memchr(pPath, (unsigned char)pSelf->sep, pathLen);
		if (p != NULL) {
			l = (size_t)(p - pPath);
		}
		else {
			l = pathLen;
			end = BMA_TRUE;
		}
		for (i=0; i<bma_Vec_getSz(&pNode->children); ++i) {
			bma_StrTreeNodeHdr_ *pChild = *bma_Vec_at(&pNode->children, i, bma_StrTreeNodeHdr_*);
			if ((pChild->key.len == l) && (memcmp(pChild->key.p, pPath, l) == 0)) {
				pNode = pChild;
				found = BMA_TRUE;
				break;
			}
		}
		if (!found) {
			bma_StrTreeNodeHdr_ *pNew;
			pNew = (bma_StrTreeNodeHdr_*)(pAlloc->pRllc)(pAlloc, NULL, BMA_STRTREE_NODE_HDR_SZ + pSelf->elemSz, NULL);
			pNew->key.p = bma_strndup_ext(pPath, l, pAlloc);
			pNew->key.len = l;
			pNew->hasValue = BMA_FALSE;
			pNew->pParent = pNode;
			bma_Vec_ctor_ext(&pNew->children, bma_StrTreeNodeHdr_*, NULL, pAlloc);
			bma_Vec_appnd(&pNode->children, bma_StrTreeNodeHdr_*, &pNew);
			pNode = pNew;
		}
		if (!end) {
			pPath += (l + 1u);
			pathLen -= (l + 1u);
		}
	}
	pElem = ((char*)pNode) + BMA_STRTREE_NODE_HDR_SZ;
	if (pNode->hasValue && (pSelf->pElemDtor != NULL)) {
		(*pSelf->pElemDtor)(pElem, pAlloc);
	}
	memcpy(pElem, pValue, pSelf->elemSz);
	pNode->hasValue = BMA_TRUE;
	return pElem;
}

BMA_DEF void *bma_StrTree_get_impl(
	bma_StrTree *pSelf,
	const char *pPath
	BMA_DBG_OPT_PARAM(const char *pType)
) {
	bma_StrTreeNodeHdr_ *pNode;
	bma_assert(pSelf != NULL);
	bma_assert(pPath != NULL);
	bma_assert(strcmp(pType, pSelf->pType) == 0);
	pNode = bma_StrTree_findNode(pSelf, pPath);
	if ((pNode == NULL) || !pNode->hasValue) {
		return NULL;
	}
	return ((char*)pNode) + BMA_STRTREE_NODE_HDR_SZ;
}

BMA_DEF bma_bool_t bma_StrTree_rmv_impl(
	bma_StrTree *pSelf,
	const char *pPath,
	void *pOptOutValue
	BMA_DBG_OPT_PARAM(const char *pType)
) {
	bma_IMemAlloc *pAlloc;
	bma_StrTreeNodeHdr_ *pNode;
	char *pElem;
	bma_assert(pSelf != NULL);
	bma_assert(pPath != NULL);
	bma_assert(strcmp(pType, pSelf->pType) == 0);
	pAlloc = bma_Vec_getAlloc(&pSelf->pRoot->children);
	pNode = bma_StrTree_findNode(pSelf, pPath);
	if ((pNode == NULL) || !pNode->hasValue) {
		return BMA_FALSE;
	}
	pElem = ((char*)pNode) + BMA_STRTREE_NODE_HDR_SZ;
	if (pOptOutValue != NULL) {
		memcpy(pOptOutValue, pElem, pSelf->elemSz);
	}
	else if (pSelf->pElemDtor != NULL) {
		(*pSelf->pElemDtor)(pElem, pAlloc);
	}
	pNode->hasValue = BMA_FALSE;
	/* Now remove nodes which aren't needed any more*/
	if (bma_Vec_getSz(&pNode->children) == 0) {
		while (pNode->pParent != NULL) {
			bma_StrTreeNodeHdr_ *pParent = pNode->pParent;
			size_t i;
			for (i=0; i<bma_Vec_getSz(&pParent->children); ++i) {
				if (*bma_Vec_at(&pParent->children, i, bma_StrTreeNodeHdr_*) == pNode) {
					bma_Vec_rmv(&pParent->children, i, NULL, bma_StrTreeNodeHdr_*);
					break;
				}
			}
			bma_StrTreeNode_del(pSelf, pNode);
			if (pParent->hasValue || (bma_Vec_getSz(&pParent->children) > 0)) {
				break;
			}
			pNode = pParent;
		}
	}
	return BMA_TRUE;
}

#ifdef __cplusplus
	} /* extern "C" */
#endif

#endif /* BMA_CCAL_IMPL || BMA_IMPL */

#ifdef BMA_CCAL_TEST

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <float.h>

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

void test_strdup(void) {
	char* p;
	p = bma_strdup("Hello");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "Hello") == 0);
	bma_free(p);
}

void test_strPrintf_ext(void) {
	char* p;
	p = bma_strPrintf_ext(bma_getDfltMemAlloc(), "Hello %s %d", "World", 42);
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "Hello World 42") == 0);
	bma_free(p);
}

void test_strPrintf(void) {
	char* p;
	p = bma_strPrintf("Hello %s %d", "World", 42);
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "Hello World 42") == 0);
	bma_free(p);
}

void test_memmem(void) {
	const char *h = "abcabd";
	BMA_EXPECT(bma_memmem(h, 6u, "abd", 3u) == h + 3);
	BMA_EXPECT(bma_memmem(h, 6u, "abc", 3u) == h);
	BMA_EXPECT(bma_memmem(h, 6u, "d", 1u) == h + 5);
	BMA_EXPECT(bma_memmem(h, 6u, "abe", 3u) == NULL);
	BMA_EXPECT(bma_memmem(h, 6u, "", 0u) == h);
	BMA_EXPECT(bma_memmem(h, 6u, "abcabd", 6u) == h);
	BMA_EXPECT(bma_memmem(h, 2u, "abc", 3u) == NULL);
	BMA_EXPECT(bma_memmem(h, 0u, "*/", 2u) == NULL);
	BMA_EXPECT(bma_memmem(h, 5u, "abd", 3u) == NULL);
}

void test_trmWhtSpc(void) {
	char str1[] = " \t\nhello world\r \f";
	char str2[] = "\v  value\n\t";
	char str3[] = "\t \r\n";
	char str4[] = "hello";
	bma_trmWhtSpc(str1);
	BMA_EXPECT(strcmp(str1, "hello world") == 0);
	bma_trmWhtSpc(str2);
	BMA_EXPECT(strcmp(str2, "value") == 0);
	bma_trmWhtSpc(str3);
	BMA_EXPECT(strcmp(str3, "") == 0);
	bma_trmWhtSpc(str4);
	BMA_EXPECT(strcmp(str4, "hello") == 0);
}

void test_strTok(void) {
	char str[] = ":a;b;;:c:";
	size_t len;
	char *pStr, *pTok;
	len = bma_strTok(str, ";:");
	pStr = &str[0];
	pTok = bma_strNextTok(&pStr, &len);
	BMA_EXPECT(pTok != NULL);
	BMA_EXPECT(strcmp(pTok, "a") == 0);
	pTok = bma_strNextTok(&pStr, &len);
	BMA_EXPECT(pTok != NULL);
	BMA_EXPECT(strcmp(pTok, "b") == 0);
	pTok = bma_strNextTok(&pStr, &len);
	BMA_EXPECT(pTok != NULL);
	BMA_EXPECT(strcmp(pTok, "c") == 0);
	pTok = bma_strNextTok(&pStr, &len);
	BMA_EXPECT(pTok == NULL);
	{
		char empty[] = "";
		len = bma_strTok(empty, ";:");
		pStr = empty;
		BMA_EXPECT(len == 0u);
		BMA_EXPECT(bma_strNextTok(&pStr, &len) == NULL);
	}
	{
		char onlyDelimiters[] = ";::;;";
		len = bma_strTok(onlyDelimiters, ";:");
		pStr = onlyDelimiters;
		BMA_EXPECT(len == 0u);
		BMA_EXPECT(bma_strNextTok(&pStr, &len) == NULL);
	}
	{
		char noDelimiters[] = "plain";
		len = bma_strTok(noDelimiters, ";:");
		pStr = noDelimiters;
		pTok = bma_strNextTok(&pStr, &len);
		BMA_EXPECT(len == 0u);
		BMA_EXPECT(pTok == noDelimiters);
		BMA_EXPECT(strcmp(pTok, "plain") == 0);
		BMA_EXPECT(bma_strNextTok(&pStr, &len) == NULL);
	}
	{
		char trailingDelimiters[] = "a;b;;;";
		len = bma_strTok(trailingDelimiters, ";:");
		pStr = trailingDelimiters;
		pTok = bma_strNextTok(&pStr, &len);
		BMA_EXPECT(pTok == trailingDelimiters);
		BMA_EXPECT(strcmp(pTok, "a") == 0);
		pTok = bma_strNextTok(&pStr, &len);
		BMA_EXPECT(pTok != NULL);
		BMA_EXPECT(strcmp(pTok, "b") == 0);
		BMA_EXPECT(len == 0u);
		BMA_EXPECT(bma_strNextTok(&pStr, &len) == NULL);
	}
}

void test_strRplc(void) {
	const char pattern[] = "HelloGoodbyeHelloGoodbyeHello";
	char str[sizeof(pattern)];
	memcpy(str, pattern, sizeof(pattern));
	BMA_EXPECT(!bma_strRplc(str, "Hello", "Goodbye"));
	BMA_EXPECT(bma_strRplc(str, "Goodbye", "Hello"));
	BMA_EXPECT(strcmp(str, "HelloHelloHelloHelloHello") == 0);
	memcpy(str, pattern, sizeof(pattern));
	BMA_EXPECT(bma_strRplc(str, "e", "a"));
	BMA_EXPECT(strcmp(str, "HalloGoodbyaHalloGoodbyaHallo") == 0);
	memcpy(str, pattern, sizeof(pattern));
	BMA_EXPECT(bma_strRplc(str, "e", ""));
	BMA_EXPECT(strcmp(str, "HlloGoodbyHlloGoodbyHllo") == 0);
	memcpy(str, pattern, sizeof(pattern));
	BMA_EXPECT(bma_strRplc(str, "missing", "x"));
	BMA_EXPECT(strcmp(str, pattern) == 0);
	memcpy(str, pattern, sizeof(pattern));
	BMA_EXPECT(bma_strRplc(str, "", "x"));
	BMA_EXPECT(strcmp(str, pattern) == 0);
	{
		char adjacent[] = "aaaaa";
		BMA_EXPECT(bma_strRplc(adjacent, "aa", "b"));
		BMA_EXPECT(strcmp(adjacent, "bba") == 0);
	}
	{
		char wholeString[] = "remove me";
		BMA_EXPECT(bma_strRplc(wholeString, "remove me", ""));
		BMA_EXPECT(strcmp(wholeString, "") == 0);
	}
	{
		char empty[] = "";
		BMA_EXPECT(bma_strRplc(empty, "x", ""));
		BMA_EXPECT(strcmp(empty, "") == 0);
	}
	memcpy(str, pattern, sizeof(pattern));
	BMA_EXPECT(!bma_strRplc(str, "e", "longer"));
	BMA_EXPECT(strcmp(str, pattern) == 0);
}

void test_strRplcDup(void) {
	char *p;
	p = bma_strRplcDup("xxHelloGoodbyeHelloxx", "Hello", "Goodbye");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "xxGoodbyeGoodbyeGoodbyexx") == 0);
	bma_free(p);
	p = bma_strRplcDup("xxHelloGoodbyeHelloxx", "Goodbye", "Hello");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "xxHelloHelloHelloxx") == 0);
	bma_free(p);
	p = bma_strRplcDup("xxHelloGoodbyeHelloxx", "", "Hello");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "xxHelloGoodbyeHelloxx") == 0);
	bma_free(p);
	p = bma_strRplcDup("HelloGoodbyeHello", "o", "ooo");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "HelloooGoooooodbyeHellooo") == 0);
	bma_free(p);
	p = bma_strRplcDup("unchanged", "missing", "replacement");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "unchanged") == 0);
	bma_free(p);
	p = bma_strRplcDup("", "x", "replacement");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "") == 0);
	bma_free(p);
	p = bma_strRplcDup("", "", "replacement");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "") == 0);
	bma_free(p);
	p = bma_strRplcDup("aaaaa", "aa", "b");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "bba") == 0);
	bma_free(p);
	p = bma_strRplcDup("delete all", "delete all", "");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "") == 0);
	bma_free(p);
	p = bma_strRplcDup("xxx", "x", "");
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(strcmp(p, "") == 0);
	bma_free(p);
}

typedef struct Ints {
	int *items;
	size_t size;
	size_t cap;
} Ints;

void test_dummy_int_destruct(int* p, bma_IMemAlloc *pAlloc) {
	(void)p;
	(void)pAlloc;
}

void test_vector_construct(void) {
	bma_Vec v;
	bma_Vec_ctor(&v, int, (bma_dtor_t)&test_dummy_int_destruct);
	BMA_EXPECT(v.pData == NULL);
	BMA_EXPECT(v.elemSz == sizeof(int));
	BMA_EXPECT(v.size == 0);
	BMA_EXPECT(v.cap == 0);
	BMA_EXPECT(v.pElemDtor == (bma_dtor_t)&test_dummy_int_destruct);
	BMA_EXPECT(v.pAlloc == bma_getDfltMemAlloc());
#if BMA_DBG
	BMA_EXPECT(strcmp(v.pType, "int") == 0);
#endif
	bma_Vec_dtor(&v, NULL);
}

void test_vector_append(void) {
	bma_Vec v;
	int x = 42;
	bma_Vec_ctor(&v, int, NULL);
	bma_Vec_appnd(&v, int, &x);
	BMA_EXPECT(v.size == 1u);
	BMA_EXPECT(v.cap == BMA_INIT_CAP);
	BMA_EXPECT(*(int*)v.pData == 42);
	bma_Vec_dtor(&v, NULL);
}

void test_vector_at(void) {
	bma_Vec v;
	int x = 42;
	bma_Vec_ctor(&v, int, NULL);
	bma_Vec_appnd(&v, int, &x);
	x = 43;
	bma_Vec_appnd(&v, int, &x);
	BMA_EXPECT(v.size == 2u);
	BMA_EXPECT(*bma_Vec_at(&v, 0, int) == 42);
	BMA_EXPECT(*bma_Vec_at(&v, 1, int) == 43);
	bma_Vec_dtor(&v, NULL);
}

void test_vector_of_strings(void) {
	bma_Vec v;
	char *p;
	bma_Vec_ctor(&v, char*, &bma_memblck_dtor);
	p = bma_strdup("one");
	bma_Vec_appnd(&v, char*, &p);
	p = bma_strdup("two");
	bma_Vec_appnd(&v, char*, &p);
	p = bma_strdup("three");
	bma_Vec_appnd(&v, char*, &p);
	BMA_EXPECT(strcmp(*bma_Vec_at(&v, 0, char*), "one") == 0);
	BMA_EXPECT(strcmp(*bma_Vec_at(&v, 1, char*), "two") == 0);
	BMA_EXPECT(strcmp(*bma_Vec_at(&v, 2, char*), "three") == 0);
	bma_Vec_dtor(&v, NULL);
}

void test_vector_rmv(void) {
	bma_Vec v;
	char *p;
	bma_Vec_ctor(&v, char*, &bma_memblck_dtor);
	p = bma_strdup("one");
	bma_Vec_appnd(&v, char*, &p);
	p = bma_strdup("two");
	bma_Vec_appnd(&v, char*, &p);
	p = bma_strdup("three");
	bma_Vec_appnd(&v, char*, &p);
	BMA_EXPECT(bma_Vec_getSz(&v) == 3u);
	BMA_EXPECT(bma_Vec_rmv(&v, 0u, &p, char*));
	BMA_EXPECT(strcmp(p, "one") == 0);
	bma_free(p);
	BMA_EXPECT(bma_Vec_getSz(&v) == 2u);
	BMA_EXPECT(bma_Vec_rmv(&v, 1u, &p, char*));
	BMA_EXPECT(strcmp(p, "three") == 0);
	bma_free(p);
	BMA_EXPECT(bma_Vec_getSz(&v) == 1u);
	BMA_EXPECT(bma_Vec_rmv(&v, 0u, &p, char*));
	BMA_EXPECT(strcmp(p, "two") == 0);
	bma_free(p);
	BMA_EXPECT(bma_Vec_getSz(&v) == 0u);
	bma_Vec_dtor(&v, NULL);
}

void test_dummy_forEachCallBack(int* p, bma_Vec* pUserData) {
	bma_Vec_appnd(pUserData, int, p);
}

void test_vector_callForEach(void) {
	bma_Vec v;
	bma_Vec v2;
	int x;
	bma_Vec_ctor(&v, int, NULL);
	bma_Vec_ctor(&v2, int, NULL);
	x = 0;
	bma_Vec_appnd(&v, int, &x);
	x = 1;
	bma_Vec_appnd(&v, int, &x);
	x = 2;
	bma_Vec_appnd(&v, int, &x);
	bma_Vec_each(&v, (bma_each_t)&test_dummy_forEachCallBack, &v2);
	BMA_EXPECT(v2.size == 3);
	BMA_EXPECT(*bma_Vec_at(&v2, 0, int) == 0);
	BMA_EXPECT(*bma_Vec_at(&v2, 1, int) == 1);
	BMA_EXPECT(*bma_Vec_at(&v2, 2, int) == 2);
	bma_Vec_dtor(&v2, NULL);
	bma_Vec_dtor(&v, NULL);
}

void test_stringBuilder_construct(void) {
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	BMA_EXPECT(sb.pStr == BMA_NULLSTR);
	BMA_EXPECT(sb.size == 0);
	BMA_EXPECT(sb.cap == 0);
	BMA_EXPECT(sb.pAlloc = bma_getDfltMemAlloc());
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_release(void) {
	bma_StrBldr sb;
	char *p;
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndStr(&sb, "Hello");
	p = bma_StrBldr_rlse(&sb);
	BMA_EXPECT(strcmp(p, "Hello") == 0);
	bma_free(p);
	/* State after release() should be same as after construction */
	BMA_EXPECT(sb.pStr == BMA_NULLSTR);
	BMA_EXPECT(sb.size == 0);
	BMA_EXPECT(sb.cap == 0);
	BMA_EXPECT(sb.pAlloc = bma_getDfltMemAlloc());
	bma_StrBldr_dtor(&sb, NULL);
	/* Release of empty string should heap-allocate: */
	bma_StrBldr_ctor(&sb);
	p = bma_StrBldr_rlse(&sb);
	bma_StrBldr_dtor(&sb, NULL);
	BMA_EXPECT(strcmp(p, "") == 0);
	bma_free(p);
}

void test_stringBuilder_reserve(void) {
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	BMA_EXPECT(sb.pStr == BMA_NULLSTR);
	BMA_EXPECT(sb.size == 0);
	BMA_EXPECT(sb.cap == 0);
	bma_StrBldr_rsrv(&sb, 1u);
	BMA_EXPECT(sb.pStr != BMA_NULLSTR);
	BMA_EXPECT(sb.pStr[0] == '\0');
	BMA_EXPECT(sb.size == 0);
	BMA_EXPECT(sb.cap == BMA_INIT_CAP);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_appendPrint(void) {
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndPrnt(&sb, "%d", 123);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), "123") == 0);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_appendStr(void) {
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndStr(&sb, "Hello");
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), "Hello") == 0);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_appendStrWithLen(void) {
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndStrN(&sb, "Hello", 3u);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), "Hel") == 0);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_appendChar(void) {
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndChr(&sb, 'A', 3u);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), "AAA") == 0);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_appendSigned(void) {
	bma_StrBldr sb;
	char cmp[BMA_UINTMAX_MAX_DEC_LEN + 1u] = {0};
	/* min */
	sprintf(cmp, "%" BMA_INTMAX_PRFX "d", BMA_INTMAX_MIN);
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndSgnd(&sb, BMA_INTMAX_MIN);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), cmp) == 0);
	bma_StrBldr_dtor(&sb, NULL);
	/* 0 */
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndSgnd(&sb, 0);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), "0") == 0);
	bma_StrBldr_dtor(&sb, NULL);
	/* max */
	memset(cmp, 0, sizeof(cmp));
	sprintf(cmp, "%" BMA_INTMAX_PRFX "d", BMA_INTMAX_MAX);
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndSgnd(&sb, BMA_INTMAX_MAX);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), cmp) == 0);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_appendUnsigned(void) {
	bma_StrBldr sb;
	char cmp[BMA_UINTMAX_MAX_DEC_LEN + 1u] = {0};
	/* 0 */
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndUnsgnd(&sb, 0);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), "0") == 0);
	bma_StrBldr_dtor(&sb, NULL);
	/* max */
	sprintf(cmp, "%" BMA_INTMAX_PRFX "u", BMA_UINTMAX_MAX);
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndUnsgnd(&sb, BMA_UINTMAX_MAX);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), cmp) == 0);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_appendDouble(void) {
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndDbl(&sb, -DBL_MAX);
	bma_StrBldr_appndDbl(&sb, 0.0);
	bma_StrBldr_appndDbl(&sb, DBL_MAX);
	bma_StrBldr_appndDbl(&sb, -DBL_MIN);
	bma_StrBldr_appndDbl(&sb, DBL_MIN);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_appendBool(void) {
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndBool(&sb, BMA_TRUE);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), "true") == 0);
	bma_StrBldr_dtor(&sb, NULL);
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndBool(&sb, BMA_FALSE);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), "false") == 0);
	bma_StrBldr_dtor(&sb, NULL);
}

#if BMA_IS_WINDOWS

void test_stringBuilder_appendUtf16(void) {
	static const wchar_t empty[] = { 0 };
	static const wchar_t mixed[] = { 0x00E4, 0x20AC, 0xD83D, 0xDE00, 0xDE00, 0 };
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndUtf16(&sb, empty);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), "") == 0);
	bma_StrBldr_appndStr(&sb, "a");
	bma_StrBldr_appndUtf16(&sb, mixed);
	bma_StrBldr_appndStr(&sb, "b");
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb),
		"a\xC3\xA4\xE2\x82\xAC\xF0\x9F\x98\x80\xEF\xBF\xBD" "b") == 0);
	BMA_EXPECT(sb.size == 14u);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_utf16StrBldr_ctorRlse(void) {
	bma_Utf16StrBldr sb;
	wchar_t *p;
	bma_Utf16StrBldr_ctor(&sb);
	BMA_EXPECT(sb.pStr == BMA_NULLWSTR);
	BMA_EXPECT(sb.size == 0);
	BMA_EXPECT(sb.cap == 0);
	BMA_EXPECT(wcscmp(bma_Utf16StrBldr_getUtf16Str(&sb), L"") == 0);
	bma_Utf16StrBldr_appndUtf16Str(&sb, L"Hello");
	p = bma_Utf16StrBldr_rlse(&sb);
	BMA_EXPECT(wcscmp(p, L"Hello") == 0);
	bma_free(p);
	BMA_EXPECT(sb.pStr == BMA_NULLWSTR);
	BMA_EXPECT(sb.size == 0);
	BMA_EXPECT(sb.cap == 0);
	/* Release of empty string should heap-allocate: */
	p = bma_Utf16StrBldr_rlse(&sb);
	BMA_EXPECT(p != BMA_NULLWSTR);
	BMA_EXPECT(p[0] == L'\0');
	bma_free(p);
	bma_Utf16StrBldr_dtor(&sb, NULL);
}

void test_utf16StrBldr_rsrvRsz(void) {
	bma_Utf16StrBldr sb;
	bma_Utf16StrBldr_ctor(&sb);
	bma_Utf16StrBldr_rsrv(&sb, 1u);
	BMA_EXPECT(sb.pStr != BMA_NULLWSTR);
	BMA_EXPECT(sb.pStr[0] == L'\0');
	BMA_EXPECT(sb.size == 0);
	BMA_EXPECT(sb.cap >= BMA_INIT_CAP);
	bma_Utf16StrBldr_appndUtf16Str(&sb, L"Hello");
	bma_Utf16StrBldr_rsz(&sb, 2u);
	BMA_EXPECT(wcscmp(bma_Utf16StrBldr_getUtf16Str(&sb), L"He") == 0);
	BMA_EXPECT(bma_Utf16StrBldr_getSz(&sb) == 2u);
	bma_Utf16StrBldr_rsz(&sb, 100u);
	BMA_EXPECT(sb.size == 100u);
	BMA_EXPECT(sb.cap >= 100u);
	BMA_EXPECT(sb.pStr[100] == L'\0');
	BMA_EXPECT(wcsncmp(sb.pStr, L"He", 2u) == 0);
	bma_Utf16StrBldr_rsz(&sb, 0u);
	BMA_EXPECT(sb.pStr == BMA_NULLWSTR);
	BMA_EXPECT(sb.cap == 0);
	bma_Utf16StrBldr_dtor(&sb, NULL);
}

void test_utf16StrBldr_append(void) {
	static const wchar_t exp[] = { 'a', 0x00E4, 0x20AC, 0xD83D, 0xDE00, 0xFFFD, 'b', 'c', 'd', 0 };
	bma_Utf16StrBldr sb;
	size_t i;
	bma_Utf16StrBldr_ctor(&sb);
	bma_Utf16StrBldr_appndStr(&sb, "");
	bma_Utf16StrBldr_appndUtf16Str(&sb, L"");
	BMA_EXPECT(sb.pStr == BMA_NULLWSTR);
	/* UTF-8 input with an invalid byte, which becomes U+FFFD */
	bma_Utf16StrBldr_appndStr(&sb, "a\xC3\xA4\xE2\x82\xAC\xF0\x9F\x98\x80\x80" "b");
	bma_Utf16StrBldr_appndUtf16Str(&sb, L"cd");
	BMA_EXPECT(wcscmp(bma_Utf16StrBldr_getUtf16Str(&sb), exp) == 0);
	BMA_EXPECT(bma_Utf16StrBldr_getSz(&sb) == 9u);
	BMA_EXPECT(bma_Utf16StrBldr_at(&sb, 5) == 0xFFFD);
	/* Grow beyond the initial capacity */
	for (i = 0; i < 100u; ++i) {
		bma_Utf16StrBldr_appndStr(&sb, "x");
	}
	BMA_EXPECT(sb.size == 109u);
	BMA_EXPECT(sb.pStr[109] == L'\0');
	BMA_EXPECT(wcsncmp(sb.pStr, exp, 9u) == 0);
	bma_Utf16StrBldr_clear(&sb);
	BMA_EXPECT(sb.size == 0);
	BMA_EXPECT(wcscmp(bma_Utf16StrBldr_getUtf16Str(&sb), L"") == 0);
	bma_Utf16StrBldr_dtor(&sb, NULL);
}

void test_utf16StrBldr_strtsEndsWth(void) {
	bma_Utf16StrBldr sb;
	bma_Utf16StrBldr_ctor(&sb);
	BMA_EXPECT(bma_Utf16StrBldr_strtsWthUtf16(&sb, L""));
	BMA_EXPECT(bma_Utf16StrBldr_endsWthUtf16(&sb, L""));
	BMA_EXPECT(!bma_Utf16StrBldr_strtsWthUtf16(&sb, L"a"));
	bma_Utf16StrBldr_appndStr(&sb, "Hello World");
	BMA_EXPECT(bma_Utf16StrBldr_strtsWthUtf16(&sb, L"Hello"));
	BMA_EXPECT(!bma_Utf16StrBldr_strtsWthUtf16(&sb, L"World"));
	BMA_EXPECT(bma_Utf16StrBldr_endsWthUtf16(&sb, L"World"));
	BMA_EXPECT(!bma_Utf16StrBldr_endsWthUtf16(&sb, L"Hello"));
	BMA_EXPECT(bma_Utf16StrBldr_strtsWthUtf16(&sb, L"Hello World"));
	BMA_EXPECT(!bma_Utf16StrBldr_endsWthUtf16(&sb, L"xHello World"));
	bma_Utf16StrBldr_dtor(&sb, NULL);
}

#endif /* BMA_IS_WINDOWS */

static void test_stringBuilder_replaceOne(const char *pIn, const char *pFrom, const char *pTo, const char *pExp) {
	bma_StrBldr sb;
	bma_StrBldr_ctor(&sb);
	bma_StrBldr_appndStr(&sb, pIn);
	bma_StrBldr_rplc(&sb, pFrom, pTo);
	BMA_EXPECT(strcmp(bma_StrBldr_getStr(&sb), pExp) == 0);
	BMA_EXPECT(bma_StrBldr_getSz(&sb) == strlen(pExp));
	BMA_EXPECT(sb.pStr[sb.size] == '\0');
	BMA_EXPECT(sb.size <= sb.cap || sb.cap == 0);
	bma_StrBldr_dtor(&sb, NULL);
}

void test_stringBuilder_replace(void) {
	/* empty builder */
	test_stringBuilder_replaceOne("", "a", "b", "");
	/* empty pFrom */
	test_stringBuilder_replaceOne("abc", "", "x", "abc");
	/* no match */
	test_stringBuilder_replaceOne("abc", "x", "yy", "abc");
	test_stringBuilder_replaceOne("abc", "abcd", "y", "abc");
	/* same length */
	test_stringBuilder_replaceOne("abcabc", "b", "x", "axcaxc");
	/* shrinking */
	test_stringBuilder_replaceOne("aXXbXXc", "XX", "y", "aybyc");
	test_stringBuilder_replaceOne("XXaXX", "XX", "", "a");
	test_stringBuilder_replaceOne("XXXX", "XX", "", "");
	/* growing */
	test_stringBuilder_replaceOne("a.b.c", ".", "--", "a--b--c");
	test_stringBuilder_replaceOne(".", ".", "0123456789012345678901234567890123456789",
	                              "0123456789012345678901234567890123456789");
	/* replacement contains pFrom: must not be re-scanned */
	test_stringBuilder_replaceOne("aa", "a", "aa", "aaaa");
	test_stringBuilder_replaceOne("aaa", "aa", "a", "aa");
}

static void test_hash_eachKey(void *pKey, void *pUsrDta) {
	const char *pStr = *(char**)pKey;
	int *pSeen = (int*)pUsrDta;
	int bit = strcmp(pStr, "Hello") == 0 ? 1 : 2;
	BMA_EXPECT(bit == 1 || strcmp(pStr, "Goodbye") == 0);
	BMA_EXPECT((*pSeen & bit) == 0);
	*pSeen |= bit;
}

void test_hashMap_constructDestruct(void) {
	bma_HshMp h;
	bma_HshMp_ctor(&h, char*, char*, &bma_memblck_dtor, &bma_memblck_dtor, &bma_strhash, &bma_streq);
	bma_HshMp_dtor(&h, NULL);
}

void test_hashMap_putGet(void) {
	bma_HshMp h;
	char *pKey;
	char *pValue;
	char** ppFoundValue;
	bma_bool_t isNewValue;
	int seen = 0;
	bma_HshMp_ctor(&h, char*, char*, &bma_memblck_dtor, &bma_memblck_dtor, &bma_strhash, &bma_streq);
	bma_HshMp_each(&h, &test_hash_eachKey, &seen);
	BMA_EXPECT(seen == 0);
	pKey = bma_strdup("Hello");
	pValue = bma_strdup("Hallo");
	isNewValue = bma_HshMp_put(&h, &pKey, &pValue, char*, char*);
	BMA_EXPECT(isNewValue);
	pKey = bma_strdup("Goodbye");
	pValue = bma_strdup("Auf Wiedersehen");
	isNewValue = bma_HshMp_put(&h, &pKey, &pValue, char*, char*);
	BMA_EXPECT(isNewValue);
	pKey = bma_strdup("Hello");
	pValue = bma_strdup("NewValue");
	isNewValue = bma_HshMp_put(&h, &pKey, &pValue, char*, char*);
	BMA_EXPECT(!isNewValue);
	bma_HshMp_each(&h, &test_hash_eachKey, &seen);
	BMA_EXPECT(seen == 3);
	pKey = (char*)"Hello";
	ppFoundValue = bma_HshMp_get(&h, &pKey, char*, char*);
	BMA_EXPECT(ppFoundValue != NULL);
	BMA_EXPECT(strcmp(*ppFoundValue, "NewValue") == 0);
	pKey = (char*)"Goodbye";
	ppFoundValue = bma_HshMp_get(&h, &pKey, char*, char*);
	BMA_EXPECT(ppFoundValue != NULL);
	BMA_EXPECT(strcmp(*ppFoundValue, "Auf Wiedersehen") == 0);
	pKey = (char*)"Something else";
	ppFoundValue = bma_HshMp_get(&h, &pKey, char*, char*);
	BMA_EXPECT(ppFoundValue == NULL);
	bma_HshMp_dtor(&h, NULL);
}

static size_t test_intHasher(const void* p) {
	return (size_t)(*(const int*)p);
}

static bma_bool_t test_intEquals(const void* pLhs, const void* pRhs) {
	return (*(const int*)pLhs) == (*(const int*)pRhs);
}

void test_hashMap_manyElements(void) {
	bma_HshMp h;
	int key, value, *pFoundValue;
	size_t i;
	size_t num = 10000;
	bma_HshMp_ctor(&h, int, int, NULL, NULL, &test_intHasher, &test_intEquals);
	for (i=0; i<num; ++i) {
		key = (int)i;
		value = (int)(i);
		bma_HshMp_put(&h, &key, &value, int, int);
	}
	BMA_EXPECT(bma_HshMp_getSz(&h) == num);
	for (i=0; i<num; ++i) {
		key = (int)i;
		pFoundValue = bma_HshMp_get(&h, &key, int, int);
		BMA_EXPECT(pFoundValue != NULL);
		BMA_EXPECT(*pFoundValue == (int)i);
	}
	bma_HshMp_dtor(&h, NULL);
}

BMA_DEF_HSHST(test_StrHshSt, char*, &bma_memblck_dtor, &bma_strhash, &bma_streq)

void test_hashSet_putCntns(void) {
	test_StrHshSt h;
	char *pKey;
	int seen = 0;
	test_StrHshSt_ctor(&h);
	test_StrHshSt_each(&h, &test_hash_eachKey, &seen);
	BMA_EXPECT(seen == 0);
	pKey = (char*)"Hello";
	BMA_EXPECT(!test_StrHshSt_cntns(&h, &pKey));
	pKey = bma_strdup("Hello");
	BMA_EXPECT(test_StrHshSt_put(&h, &pKey));
	pKey = bma_strdup("Goodbye");
	BMA_EXPECT(test_StrHshSt_put(&h, &pKey));
	pKey = bma_strdup("Hello");
	BMA_EXPECT(!test_StrHshSt_put(&h, &pKey));
	BMA_EXPECT(test_StrHshSt_getSz(&h) == 2u);
	test_StrHshSt_each(&h, &test_hash_eachKey, &seen);
	BMA_EXPECT(seen == 3);
	pKey = (char*)"Hello";
	BMA_EXPECT(test_StrHshSt_cntns(&h, &pKey));
	BMA_EXPECT(test_StrHshSt_rmv(&h, &pKey));
	BMA_EXPECT(!test_StrHshSt_cntns(&h, &pKey));
	pKey = (char*)"Goodbye";
	BMA_EXPECT(test_StrHshSt_cntns(&h, &pKey));
	test_StrHshSt_clear(&h);
	BMA_EXPECT(test_StrHshSt_getSz(&h) == 0u);
	BMA_EXPECT(!test_StrHshSt_cntns(&h, &pKey));
	test_StrHshSt_dtor(&h, NULL);
}

static bma_IMemAlloc *test_copyAlloc[3];

static void test_copySetString(void *pDst, const void *pSrc, bma_IMemAlloc *pAlloc) {
	const char *pStr = *(char* const*)pSrc;
	size_t index = strcmp(pStr, "common") == 0 ? 0u : (strcmp(pStr, "self") == 0 ? 1u : 2u);
	test_copyAlloc[index] = pAlloc;
	*(char**)pDst = bma_strdup_ext(pStr, pAlloc);
}

void test_hashSet_split(void) {
	test_StrHshSt self, other, common, onlySelf, onlyOther;
	bma_IMemAlloc commonAlloc, selfAlloc, otherAlloc;
	char *pKey;
	commonAlloc = selfAlloc = otherAlloc = bma_dfltMemAlloc;
	test_StrHshSt_ctor(&self);
	test_StrHshSt_ctor(&other);
	test_StrHshSt_ctor_ext(&common, &commonAlloc);
	test_StrHshSt_ctor_ext(&onlySelf, &selfAlloc);
	test_StrHshSt_ctor_ext(&onlyOther, &otherAlloc);
	pKey = bma_strdup("common"); test_StrHshSt_put(&self, &pKey);
	pKey = bma_strdup("self"); test_StrHshSt_put(&self, &pKey);
	pKey = bma_strdup("common"); test_StrHshSt_put(&other, &pKey);
	pKey = bma_strdup("other"); test_StrHshSt_put(&other, &pKey);

	test_StrHshSt_split(&self, &other, NULL, NULL, NULL, &test_copySetString);
	test_StrHshSt_split(&self, &other, &common, &onlySelf, &onlyOther, &test_copySetString);
	BMA_EXPECT(test_copyAlloc[0] == &commonAlloc && test_copyAlloc[1] == &selfAlloc && test_copyAlloc[2] == &otherAlloc);
	BMA_EXPECT(test_StrHshSt_getSz(&self) == 2u && test_StrHshSt_getSz(&other) == 2u);
	BMA_EXPECT(test_StrHshSt_getSz(&common) == 1u && test_StrHshSt_getSz(&onlySelf) == 1u && test_StrHshSt_getSz(&onlyOther) == 1u);
	pKey = (char*)"common"; BMA_EXPECT(test_StrHshSt_cntns(&common, &pKey));
	pKey = (char*)"self"; BMA_EXPECT(test_StrHshSt_cntns(&onlySelf, &pKey));
	pKey = (char*)"other"; BMA_EXPECT(test_StrHshSt_cntns(&onlyOther, &pKey));
	test_StrHshSt_clear(&common);
	test_StrHshSt_clear(&onlySelf);
	test_StrHshSt_clear(&onlyOther);

	test_StrHshSt_split(&self, &other, &common, &onlySelf, &onlyOther, NULL);
	BMA_EXPECT(test_StrHshSt_getSz(&self) == 0u && test_StrHshSt_getSz(&other) == 0u);
	BMA_EXPECT(test_StrHshSt_getSz(&common) == 1u && test_StrHshSt_getSz(&onlySelf) == 1u && test_StrHshSt_getSz(&onlyOther) == 1u);
	pKey = (char*)"common"; BMA_EXPECT(test_StrHshSt_cntns(&common, &pKey));
	pKey = (char*)"self"; BMA_EXPECT(test_StrHshSt_cntns(&onlySelf, &pKey));
	pKey = (char*)"other"; BMA_EXPECT(test_StrHshSt_cntns(&onlyOther, &pKey));
	pKey = bma_strdup("self"); test_StrHshSt_put(&self, &pKey);
	pKey = bma_strdup("other"); test_StrHshSt_put(&other, &pKey);
	pKey = bma_strdup("common"); test_StrHshSt_put(&self, &pKey);
	pKey = bma_strdup("common"); test_StrHshSt_put(&other, &pKey);
	test_StrHshSt_split(&self, &other, NULL, NULL, NULL, NULL);
	BMA_EXPECT(test_StrHshSt_getSz(&self) == 0u && test_StrHshSt_getSz(&other) == 0u);
	test_StrHshSt_dtor(&self, NULL);
	test_StrHshSt_dtor(&other, NULL);
	test_StrHshSt_dtor(&common, NULL);
	test_StrHshSt_dtor(&onlySelf, NULL);
	test_StrHshSt_dtor(&onlyOther, NULL);
}

void test_StrTree(void) {
	bma_StrTree t;
	int x, *p;
	bma_StrTree_ctor(&t, '.', int, NULL);
	x = 1;
	bma_StrTree_put(&t, "a.b.c", int, &x);
	x = 2;
	bma_StrTree_put(&t, "a.b.d", int, &x);
	x = 3;
	bma_StrTree_put(&t, "a.e", int, &x);
	x = 4;
	bma_StrTree_put(&t, "f", int, &x);
	x = 5;
	bma_StrTree_put(&t, "", int, &x);
	p = bma_StrTree_get(&t, "a.b.c", int);
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(*p == 1);
	p = bma_StrTree_get(&t, "a.b.d", int);
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(*p == 2);
	p = bma_StrTree_get(&t, "a.e", int);
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(*p == 3);
	p = bma_StrTree_get(&t, "f", int);
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(*p == 4);
	p = bma_StrTree_get(&t, "", int);
	BMA_EXPECT(p != NULL);
	BMA_EXPECT(*p == 5);
	p = bma_StrTree_get(&t, "a.b.x", int);
	BMA_EXPECT(p == NULL);
	BMA_EXPECT(bma_StrTree_rmv(&t, "a.b.c", int, NULL));
	BMA_EXPECT(bma_StrTree_rmv(&t, "a.b.d", int, NULL));
	BMA_EXPECT(bma_StrTree_rmv(&t, "a.e", int, NULL));
	BMA_EXPECT(bma_StrTree_rmv(&t, "f", int, NULL));
	BMA_EXPECT(bma_StrTree_rmv(&t, "", int, NULL));
	BMA_EXPECT(!bma_StrTree_rmv(&t, "", int, NULL));
	bma_StrTree_dtor(&t, NULL);
}

#if BMA_IS_WINDOWS

void test_utf16ToUtf8Len(void) {
	static const wchar_t ascii[] = { 'a', 'b', 0 };
	static const wchar_t twoByte[] = { 0x00E4, 0x07FF, 0 };
	static const wchar_t threeByte[] = { 0x0800, 0x20AC, 0xFFFF, 0 };
	static const wchar_t pair[] = { 0xD83D, 0xDE00, 'x', 0 };
	static const wchar_t loneHigh[] = { 0xD83D, 'x', 0 };
	static const wchar_t loneHighAtEnd[] = { 0xD83D, 0 };
	static const wchar_t loneLow[] = { 0xDE00, 0xD83D, 0 };
	static const wchar_t empty[] = { 0 };
	BMA_EXPECT(bma_utf16ToUtf8Len(empty) == 0u);
	BMA_EXPECT(bma_utf16ToUtf8Len(ascii) == 2u);
	BMA_EXPECT(bma_utf16ToUtf8Len(twoByte) == 4u);
	BMA_EXPECT(bma_utf16ToUtf8Len(threeByte) == 9u);
	BMA_EXPECT(bma_utf16ToUtf8Len(pair) == 5u);
	BMA_EXPECT(bma_utf16ToUtf8Len(loneHigh) == 4u);
	BMA_EXPECT(bma_utf16ToUtf8Len(loneHighAtEnd) == 3u);
	BMA_EXPECT(bma_utf16ToUtf8Len(loneLow) == 6u);
}

void test_utf8ToUtf16Len(void) {
	BMA_EXPECT(bma_utf8ToUtf16Len("") == 0u);
	BMA_EXPECT(bma_utf8ToUtf16Len("ab") == 2u);
	BMA_EXPECT(bma_utf8ToUtf16Len("\xC3\xA4\xDF\xBF") == 2u);        /* U+00E4 U+07FF */
	BMA_EXPECT(bma_utf8ToUtf16Len("\xE0\xA0\x80\xE2\x82\xAC") == 2u); /* U+0800 U+20AC */
	BMA_EXPECT(bma_utf8ToUtf16Len("\xF0\x9F\x98\x80x") == 3u);        /* U+1F600 'x' */
	BMA_EXPECT(bma_utf8ToUtf16Len("\xF4\x8F\xBF\xBF") == 2u);         /* U+10FFFF */
	/* Invalid: each offending byte counts as one code unit */
	BMA_EXPECT(bma_utf8ToUtf16Len("\x80") == 1u);                     /* stray continuation */
	BMA_EXPECT(bma_utf8ToUtf16Len("\xC0\xAF") == 2u);                 /* overlong */
	BMA_EXPECT(bma_utf8ToUtf16Len("\xE0\x80\xAF") == 3u);             /* overlong */
	BMA_EXPECT(bma_utf8ToUtf16Len("\xED\xA0\x80") == 3u);             /* surrogate */
	BMA_EXPECT(bma_utf8ToUtf16Len("\xF4\x90\x80\x80") == 4u);         /* > U+10FFFF */
	BMA_EXPECT(bma_utf8ToUtf16Len("\xF0\x9F\x98") == 3u);             /* truncated at end */
	BMA_EXPECT(bma_utf8ToUtf16Len("\xE2\x82x") == 3u);                /* truncated mid */
}

void test_utf16ToUtf8One(const wchar_t* pIn, const char* pExp) {
	char buf[32];
	size_t len = bma_utf16ToUtf8Len(pIn);
	BMA_EXPECT(len == strlen(pExp));
	BMA_EXPECT(bma_utf16ToUtf8(buf, len + 1u, pIn));
	BMA_EXPECT(strcmp(buf, pExp) == 0);
	buf[0] = 'z';
	BMA_EXPECT(!bma_utf16ToUtf8(buf, len, pIn) || (len == 0u));
	BMA_EXPECT((len == 0u) || (buf[0] == '\0'));
}

void test_utf16ToUtf8(void) {
	static const wchar_t empty[] = { 0 };
	static const wchar_t mixed[] = { 'a', 0x00E4, 0x20AC, 0xD83D, 0xDE00, 0 };
	static const wchar_t loneHigh[] = { 0xD83D, 'x', 0 };
	static const wchar_t loneLow[] = { 0xDE00, 0xD83D, 0 };
	char buf[4];
	test_utf16ToUtf8One(empty, "");
	test_utf16ToUtf8One(mixed, "a\xC3\xA4\xE2\x82\xAC\xF0\x9F\x98\x80");
	test_utf16ToUtf8One(loneHigh, "\xEF\xBF\xBDx");
	test_utf16ToUtf8One(loneLow, "\xEF\xBF\xBD\xEF\xBF\xBD");
	BMA_EXPECT(!bma_utf16ToUtf8(buf, 0u, empty));
}

void test_utf8ToUtf16One(const char* pIn, const wchar_t* pExp) {
	wchar_t buf[32];
	size_t len = bma_utf8ToUtf16Len(pIn);
	BMA_EXPECT(len == wcslen(pExp));
	BMA_EXPECT(bma_utf8ToUtf16(buf, len + 1u, pIn));
	BMA_EXPECT(wcscmp(buf, pExp) == 0);
	buf[0] = 'z';
	BMA_EXPECT(!bma_utf8ToUtf16(buf, len, pIn) || (len == 0u));
	BMA_EXPECT((len == 0u) || (buf[0] == 0));
}

void test_utf8ToUtf16(void) {
	static const wchar_t empty[] = { 0 };
	static const wchar_t mixed[] = { 'a', 0x00E4, 0x20AC, 0xD83D, 0xDE00, 0xDBFF, 0xDFFF, 0 };
	static const wchar_t overlong[] = { 0xFFFD, 0xFFFD, 0 };
	static const wchar_t surrogate[] = { 0xFFFD, 0xFFFD, 0xFFFD, 0 };
	static const wchar_t truncated[] = { 0xFFFD, 0xFFFD, 'x', 0 };
	static const wchar_t stray[] = { 'a', 0xFFFD, 'b', 0 };
	test_utf8ToUtf16One("", empty);
	test_utf8ToUtf16One("a\xC3\xA4\xE2\x82\xAC\xF0\x9F\x98\x80\xF4\x8F\xBF\xBF", mixed);
	test_utf8ToUtf16One("\xC0\xAF", overlong);
	test_utf8ToUtf16One("\xED\xA0\x80", surrogate);
	test_utf8ToUtf16One("\xE2\x82x", truncated);
	test_utf8ToUtf16One("a\x80" "b", stray);
}

#endif /* BMA_IS_WINDOWS */

#ifdef __cplusplus
	} /* extern "C" */
#endif

BMA_MAIN(argc, argv) {
	(void)argc;
	(void)argv;
	BMA_TEST(test_strdup);
	BMA_TEST(test_strPrintf_ext);
	BMA_TEST(test_strPrintf);
	BMA_TEST(test_memmem);
	BMA_TEST(test_trmWhtSpc);
	BMA_TEST(test_strTok);
	BMA_TEST(test_strRplc);
	BMA_TEST(test_strRplcDup);
	BMA_TEST(test_vector_construct);
	BMA_TEST(test_vector_append);
	BMA_TEST(test_vector_at);
	BMA_TEST(test_vector_of_strings);
	BMA_TEST(test_vector_rmv);
	BMA_TEST(test_vector_callForEach);
	BMA_TEST(test_stringBuilder_construct);
	BMA_TEST(test_stringBuilder_release);
	BMA_TEST(test_stringBuilder_reserve);
	BMA_TEST(test_stringBuilder_appendPrint);
	BMA_TEST(test_stringBuilder_appendStr);
	BMA_TEST(test_stringBuilder_appendStrWithLen);
	BMA_TEST(test_stringBuilder_appendChar);
	BMA_TEST(test_stringBuilder_appendSigned);
	BMA_TEST(test_stringBuilder_appendUnsigned);
	BMA_TEST(test_stringBuilder_appendDouble);
	BMA_TEST(test_stringBuilder_appendBool);
#if BMA_IS_WINDOWS
	BMA_TEST(test_stringBuilder_appendUtf16);
	BMA_TEST(test_utf16StrBldr_ctorRlse);
	BMA_TEST(test_utf16StrBldr_rsrvRsz);
	BMA_TEST(test_utf16StrBldr_append);
	BMA_TEST(test_utf16StrBldr_strtsEndsWth);
#endif
	BMA_TEST(test_stringBuilder_replace);
	BMA_TEST(test_hashMap_constructDestruct);
	BMA_TEST(test_hashMap_putGet);
	BMA_TEST(test_hashMap_manyElements);
	BMA_TEST(test_hashSet_putCntns);
	BMA_TEST(test_hashSet_split);
	BMA_TEST(test_StrTree);
#if BMA_IS_WINDOWS
	BMA_TEST(test_utf16ToUtf8Len);
	BMA_TEST(test_utf8ToUtf16Len);
	BMA_TEST(test_utf16ToUtf8);
	BMA_TEST(test_utf8ToUtf16);
#endif

	printf("All tests passed.\n");
	fflush(stdout);
	return 0;
}

#endif /* BMA_CCAL_TEST */

#endif /* BMA_CCAL_H_INCLUDED */
