#ifndef BMA_CMDLN_H_INCLUDED
#define BMA_CMDLN_H_INCLUDED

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

Bau 'ma's command line parser.

A command line is defined by a set of sub-commands or sub-sub commands (optional).
For each ((sub-)sub) command, there can be a set of arguments to that command.

The syntax is:

programName [subCommand [subSubCommand ...]] [arguments]

An argument is either started with a double-dash for the long version or a single dash for the short version.
The argument name is followed by a value, except for "flag" arguments which don't have a value.
No equals/assignment sign is permitted, so "--argName value" is valid, but "--argName=value" is not.

Arguments of list type can be repeated multiple times, so "--argName value1 --argName value2" is valid and will result in a list of two values.
The order or arguments doesn't matter, so "--argName1 value1 --argName2 value2" is the same as "--argName2 value2 --argName1 value1".
Also, list arguments can be intermixed.

A definition is done by a const in-memory chain of descriptors. The parser will read
that descriptor and attempt to parse the command line according to that. The descriptor
knows the offsets and types which should be stored and uses that information to fill
an output structure. In case of an error, it will print a help message.

The pre-defined option "--help" or "-h" will be supported by default and can't be changed
by the user.

Descriptor verification is done only by a limited set of checks, so, for instance, double argument definitions/names
are not detected. The user is responsible for providing a valid descriptor chain.

The parser can also construct vectors in the output structure if it is just zero-initialized,
so a simple "memset(&output, 0, sizeof(output))" is enough to prepare the output structure for parsing.

*/
#include "ccal.h"

#ifdef __cplusplus
	extern "C" {
#endif

/* Vector type for parsed integer-vector arguments */
BMA_DEF_VEC(bma_CmdLnIntVec, int, NULL)
/* Vector type for parsed size_t-vector arguments */
BMA_DEF_VEC(bma_CmdLnSizeTVec, size_t, NULL)
/* Vector type for parsed string-vector arguments. Holds ownership of the strings. */
BMA_DEF_VEC(bma_CmdLnStrVec, char*, &bma_memblck_dtor)

/*! \brief Type of command line argument */
typedef unsigned int bma_CmdLineArgType;

/*! \brief Optional "flag" type of argument without value such as "--verbose" or "-v" */
#define BMA_CMDLN_ARG_TYPE_FLAG       ((bma_CmdLineArgType)0)
/*! \brief Boolean argument with true/false value following the argument name, like "--boolParam false" */
#define BMA_CMDLN_ARG_TYPE_BOOL       ((bma_CmdLineArgType)1)
/*! \brief Integer argument with an integer value following the argument name, like "--intParam 42" */
#define BMA_CMDLN_ARG_TYPE_INT        ((bma_CmdLineArgType)2)
/*! \brief Vector of integers (bma_CmdLnIntVec). If "reqred" flag is set,
         minimum one occurence is requird. Example "--intVec 1 --intVec 2"
	   If the target field isn't initialized (all bytes zero),
	   it will be constructed using bma_CmdLnIntVec_ctor */
#define BMA_CMDLN_ARG_TYPE_INT_VEC    ((bma_CmdLineArgType)3)
/*! \brief Same as BMA_CMDLN_ARG_TYPE_INT but targetting size_t values */
#define BMA_CMDLN_ARG_TYPE_SIZE_T     ((bma_CmdLineArgType)4)
/*! \brief Same as BMA_CMDLN_ARG_TYPE_INT_VEC but targetting size_t values */
#define BMA_CMDLN_ARG_TYPE_SIZE_T_VEC ((bma_CmdLineArgType)5)
/*! \brief String argument. The target string pointer will be freed and afterwards willed with a heap-allocated copy of the argument */
#define BMA_CMDLN_ARG_TYPE_STR        ((bma_CmdLineArgType)6)
/*! \brief Vector of string arguments */
#define BMA_CMDLN_ARG_TYPE_STR_VEC    ((bma_CmdLineArgType)7)

#define BMA_CMDLN_OPT_NUM_TYPES       ((bma_CmdLineArgType)8)


/*!
\brief Definition of a single argument (of a command or sub-(sub-)command)
*/
typedef struct bma_CmdLnArgDef {
	bma_CmdLineArgType type; /*!< \brief Type of the argument, see BMA_CMDLN_ARG_TYPE_* */
	const char *pShort;      /*!< \brief Short argument name (invoked with a single dash)
	                                     or NULL/empty string when no short variant is used */
	const char *pLong;       /*!< \brief Long argument name (invoked with a double dash) */
	const char *pDesc;       /*!< \brief Human readable description of the argument printed by --help */
	bma_bool_t reqred;       /*!< \brief Whether the argument is required or optional */
	size_t memOffs;          /*!< \brief Offset in the output structure where to put the parsed value */
} bma_CmdLnArgDef;

/*!
\brief Definition of a command. A command can be stand-alone
       or have any number of sub-(sub-) commands. This way, a command line can be structured hierarchically.
       The root commnd must have an empty string as name. If it has an enumOffs which is not BMA_SIZE_MAX, this
       means that the root command can be called without any sub command. If it is BMA_SIZE_MAX, this means that the
       root command is just a container for sub-commands and can't be called directly.
       If it is meant to be only a container, definition of pArgs and numArgs is not required since it won't be
       used anyway.
*/
typedef struct bma_CmdLnCmdDef bma_CmdLnCmdDef;
struct bma_CmdLnCmdDef {
	const char *pName;               /*!< \brief Name of the command, must be [A-Za-z_-][A-Za-z0-9_-]*
	                                             In case of root command, use an empty string */
	const char *pDesc;               /*!< \brief Human readable description of the command */
	size_t enumOffs;                 /*!< \brief Offset in the output structure of type int or unsigned int
	                                             where a specific value is to be set when the command is detected. Use BMA_SIZE_MAX when not needed */
	unsigned int enumVal;            /*!< \brief What value to be put at that offset when that commmand is detected */
	const bma_CmdLnCmdDef *pSubCmds; /*!< \brief Pointer to an array of sub-command definitions, NULL if no sub-commands */
	size_t numSubCmds;               /*!< \brief Number of sub-command definitions in the array or 0 if no sub-commands */
	const bma_CmdLnArgDef *pArgs;    /*!< \brief Pointer to an array of argument definitions, NULL if no arguments */
	size_t numArgs;                  /*!< \brief Number of array elements of pArgs or 0 if no arguments */
};

/*! \brief Type for the result of command line parsing */
typedef unsigned int bma_CmdLnPrseRslt;

#define BMA_CMDLN_PRSE_RSLT_OK           ((bma_CmdLnPrseRslt)0) /*!< \brief Parsing went well */
#define BMA_CMDLN_PRSE_RSLT_HELP_PRINTED ((bma_CmdLnPrseRslt)1) /*!< \brief Nothing parsed but help output printed */	
#define BMA_CMDLN_PRSE_RSLT_ERR          ((bma_CmdLnPrseRslt)2) /*!< \brief Nothing parsed but help output printed */
#define BMA_CMDLN_NUM_PRSE_RSLTS         ((bma_CmdLnPrseRslt)3) /*!< \brief Number of possible parsing results */

/*!
\brief Parses the command line according to the passed definition and fills the output structure with the parsed values.
       For more convenience, use bma_CmdLn_prseOrExit() which does the error handling by itself.
       IMPORTANT: The function can automatically call constructor of vector types (bma_CmdLnIntVec, bma_CmdLnSizeTVec, bma_CmdLnStrVec)
       if the target field is initialized to all bytes zero. This way, using a memset() call on the output structure before
       calling this function is everything needed to prepare the output structure. But of course, having pre-constructed
       vector fields is also possible.
       Calling vector destructors is in the responsibility of the caller.

\param argc Number of command line arguments from main() (including program name)
\param argv Array of command line arguments from main() (including program name)
\param pDef Pointer to the declarative command line definition structure
\param pOutStruct Pointer to the output structure where parsed values are to be stored
\return BMA_CMDLN_PRSE_RSLT_OK on success,
        BMA_CMDLN_PRSE_RSLT_HELP_PRINTED if help was requested and printed,
        BMA_CMDLN_PRSE_RSLT_ERR on error
*/
BMA_DEF bma_CmdLnPrseRslt bma_CmdLn_prse(int argc, char **argv, const bma_CmdLnCmdDef *pDef, void *pOutStruct);

typedef void (*bma_CmdLn_clnup)(void*);


/*!
\brief Calls bma_CmdLn_prse and then does:
       - When BMA_CMDLN_PRSE_RSLT_OK is returned, returns normally
       - When BMA_CMDLN_PRSE_RSLT_HELP_PRINTED is returned, exits the program with exit code 0 (success)
       - When BMA_CMDLN_PRSE_RSLT_ERR is returned, exits the program with exit code 1 (error)
This means that when the function returns, one can be sure that the arguments were parsed successfully, so no other
error handling is needed in the main function.
Example:
\code
typedef struct ParsedArgs { ... } ParsedArgs;
static const bma_CmdLnCmdDef kMainCmdDef = { ... };

BMA_MAIN(argc, argv) {
        ParsedArgs parsedArgs;
	void parsedArgs_dtor(ParsedArgs *pSelf, bma_IMemAlloc *pAlloc) { ... }
        memset(&parsedArgs, 0, sizeof(parsedArgs));
        bma_CmdLn_prseOrExit(argc, argv, &kMainCmdDef, &parsedArgs, &parsedArgs_dtor, NULL, NULL);
        ... and go on working with parsedArgs content
        ... cleanup parsedArgs
        return 0;
}
\endcode
*/
BMA_DEF void bma_CmdLn_prseOrExit(int argc, char **argv, const bma_CmdLnCmdDef *pDef, void *pOutStruct, bma_dtor_t pOutStructDtor, bma_CmdLn_clnup pClnUpFnc, void *pClnUpFncUsrData);

#ifdef __cplusplus
	} /* extern "C" */
#endif

#if (defined(BMA_CMDLN_IMPL) || defined(BMA_IMPL))

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>

#ifdef __cplusplus
	extern "C" {
#endif

/* Vector for holding strings without taking ownership */
BMA_DEF_VEC(bma_CmdLnStrRefVec, const char*, NULL)

bma_bool_t bma_CmdLn_strCaseEq(const char *pStr1, const char *pStr2) {
	size_t len1 = strlen(pStr1);
	size_t len2 = strlen(pStr2);
	size_t i;
	if (len1 != len2) return BMA_FALSE;
	for (i=0; i<len1; ++i) {
		if (tolower((unsigned char)pStr1[i]) != tolower((unsigned char)pStr2[i])) {
			return BMA_FALSE;
		}
	}
	return BMA_TRUE;
}

bma_bool_t bma_CmdLn_vecHasStr(bma_CmdLnStrRefVec *pVec, const char *pStr) {
	size_t i;
	for (i=0; i<bma_CmdLnStrRefVec_getSz(pVec); ++i) {
		const char *pExisting = *bma_CmdLnStrRefVec_at(pVec, i);
		if (strcmp(pExisting, pStr) == 0) {
			return BMA_TRUE;
		}
	}
	return BMA_FALSE;
}

void bma_CmdLn_addStrToVec(bma_CmdLnStrRefVec *pVec, const char *pStr) {
	if (bma_CmdLn_vecHasStr(pVec, pStr)) return;
	bma_CmdLnStrRefVec_appnd(pVec, &pStr);
}

void bma_CmdLn_prntHlp(int argc, char **argv, const bma_CmdLnCmdDef *pDef) {
	static const char* const typeNames[] = {
		/* BMA_CMDLN_ARG_TYPE_FLAG       */ "bool"
		/* BMA_CMDLN_ARG_TYPE_BOOL       */,"bool"
		/* BMA_CMDLN_ARG_TYPE_INT        */,"int"
		/* BMA_CMDLN_ARG_TYPE_INT_VEC    */,"list of ints"
		/* BMA_CMDLN_ARG_TYPE_SIZE_T     */,"size"
		/* BMA_CMDLN_ARG_TYPE_SIZE_T_VEC */,"list of sizes"
		/* BMA_CMDLN_ARG_TYPE_STR        */,"string"
		/* BMA_CMDLN_ARG_TYPE_STR_VEC    */,"list of strings"
	};
	BMA_STATIC_ASSERT(bma_ary_sz(typeNames) == BMA_CMDLN_OPT_NUM_TYPES);
	int i;
	size_t j;
	bma_assert(pDef != NULL);
	bma_assert(argc >= 1);
	bma_assert(argv != NULL);
	if ((pDef->pDesc != NULL) && (pDef->pDesc[0] != '\0')) {
		printf("Description: '%s'\n", pDef->pDesc);
	}
	printf("Usage:");
	for (i=0; i<(argc-1); ++i) { /* -1: Skip the "--help" */
		printf(" %s", argv[i]);
	}
	if (pDef->numSubCmds > 0) {
		printf(" [sub-command]");
	}
	if (pDef->numArgs > 0) {
		printf(" [arguments]");
	}
	printf("\n");
	if ((strcmp(pDef->pName, "") == 0) &&
	    (pDef->enumOffs != BMA_SIZE_MAX)) {
		/* Allowed: root command without any arguments */
		printf("  or without any arguments: %s\n", argv[0]);
	}
	if (pDef->numSubCmds > 0) {
		printf("Possible sub-commands:\n");
	}
	for (j = 0; j<pDef->numSubCmds; ++j) {
		const bma_CmdLnCmdDef *pSubCmd = &pDef->pSubCmds[j];
		printf("  %s: '%s'\n", pSubCmd->pName, pSubCmd->pDesc);
	}
	if (pDef->numArgs > 0) {
		printf("Possible arguments:\n");
	}
	for (j=0; j<pDef->numArgs; ++j) {
		const bma_CmdLnArgDef *pArg = &pDef->pArgs[j];
		const char* pTypeName = NULL;
		if (pArg->type < BMA_CMDLN_OPT_NUM_TYPES) {
			pTypeName = typeNames[pArg->type];
		}
		if ((pArg->pShort != NULL) && (pArg->pShort[0] != '\0')) {
			printf("  --%s / -%s: '%s'", pArg->pLong, pArg->pShort, pArg->pDesc);
		}
		else {
			printf("  --%s: '%s'", pArg->pLong, pArg->pDesc);
		}
		if (pTypeName != NULL) {
			printf(" (type: %s)", pTypeName);
		}
		if (pArg->reqred) {
			printf(" (mandatory)");
		}
		printf("\n");
	}
}

BMA_DEF bma_CmdLnPrseRslt bma_CmdLn_prse(int argc, char **argv, const bma_CmdLnCmdDef *pDef, void *pOutStruct) {
	int i;
	int frstArg;
	size_t j;
	bma_CmdLnPrseRslt rslt = BMA_CMDLN_PRSE_RSLT_ERR;
	const bma_CmdLnCmdDef *pCurrDef;
	bma_CmdLnStrRefVec dtctedArgs;
	bma_bool_t hlpReqsted = BMA_FALSE;
	bma_assert(argc > 0);
	bma_assert(argv != NULL);
	bma_assert(pDef != NULL);
	bma_assert(pOutStruct != NULL);
	bma_CmdLnStrRefVec_ctor(&dtctedArgs);
	if (argc < 1) {
		fprintf(stderr, "argc must be greater than 0: Need at least the program name");
		goto out;
	}
	if ((strcmp(argv[argc-1], "-h") == 0) ||
	    (strcmp(argv[argc-1], "--help") == 0)) {
		hlpReqsted = BMA_TRUE;
	}
	pCurrDef = pDef; /* root command */
	if ((argc == 1) &&
	    (pCurrDef->enumOffs != BMA_SIZE_MAX) &&
	    (pCurrDef->numArgs == 0)) {
		/* specification allows empty root command without arguments
		   and no sub command was specified on command line */
		unsigned int *pEnumField = bma_lndr_cast(unsigned int, ((char*)pOutStruct) + pCurrDef->enumOffs);
		*pEnumField = pCurrDef->enumVal;
		goto emptyRootCmd; /* skip arg scanning */
	}
	if ((argc == 2) && hlpReqsted) {
		/* help requested on root command */
		bma_CmdLn_prntHlp(argc, argv, pCurrDef);
		rslt = BMA_CMDLN_PRSE_RSLT_HELP_PRINTED;
		goto out;
	}
	/* Find the correct sub-command, if any. */
	i = 1; /* skip program name */
	while(pCurrDef->numSubCmds > 0) {
		if (hlpReqsted && i == argc - 1) {
			bma_CmdLn_prntHlp(argc, argv, pCurrDef);
			rslt = BMA_CMDLN_PRSE_RSLT_HELP_PRINTED;
			goto out;
		}
		if (i >= argc) {
			fprintf(stderr, "Expected sub-command after '%s'\n", argv[i - 1]);
			goto out;
		}
		const char *pArg = argv[i++];
		size_t j;
		bma_bool_t foundSubCmd = BMA_FALSE;
		for (j=0; j<pCurrDef->numSubCmds; ++j) {
			const bma_CmdLnCmdDef *pSubCmdDef = &pCurrDef->pSubCmds[j];
			if (strcmp(pArg, pSubCmdDef->pName) == 0) {
				pCurrDef = pSubCmdDef;
				if ((!hlpReqsted) && (pCurrDef->enumOffs != BMA_SIZE_MAX)) {
					unsigned int *pEnumField = bma_lndr_cast(unsigned int, ((char*)pOutStruct) + pCurrDef->enumOffs);
					*pEnumField = pCurrDef->enumVal;
				}
				foundSubCmd = BMA_TRUE;
				break;
			}
		}
		if (!foundSubCmd) {
			fprintf(stderr, "Unknown sub-command '%s'\n", pArg);
			goto out;
		}
	}
	if (hlpReqsted) {
		/* help requested on root command */
		bma_CmdLn_prntHlp(argc, argv, pCurrDef);
		rslt = BMA_CMDLN_PRSE_RSLT_HELP_PRINTED;
		goto out;
	}
	/* Scan arguments */
	frstArg = i;
	for (i=frstArg; i<argc; i++) {
		const char *pArgKey = argv[i];
		bma_bool_t isLong = bma_strtsWth(pArgKey, "--");
		bma_bool_t isShort = bma_strtsWth(pArgKey, "-") && !isLong;
		const char *pArgValue = NULL;
		if (!isLong && !isShort) {
			fprintf(stderr, "Expected argument starting with '-' or '--', got '%s'\n", pArgKey);
			goto out;
		}
		if (isLong) {
			pArgKey += 2; /* Skip the "--" prefix */
		}
		else {
			pArgKey += 1; /* Skip the "-" prefix */
		}
		const bma_CmdLnArgDef *pFoundArgDef = NULL;
		for (j=0; j<pCurrDef->numArgs; ++j) {
			const bma_CmdLnArgDef *pArgDef = &pCurrDef->pArgs[j];
			if ((isLong && (strcmp(pArgKey, pArgDef->pLong) == 0)) ||
			    (isShort && (pArgDef->pShort != NULL) && (strcmp(pArgKey, pArgDef->pShort) == 0))) {
				pFoundArgDef = pArgDef;
				break;
			}
		}
		if (pFoundArgDef == NULL) {
			fprintf(stderr, "Unknown argument '%s'\n", argv[i]);
			goto out;
		}
		bma_CmdLn_addStrToVec(&dtctedArgs, pFoundArgDef->pLong);
		if (pFoundArgDef->type != BMA_CMDLN_ARG_TYPE_FLAG) { /* Flags have no value, each other type has a value*/
			if ((i + 1) >= argc) {
				fprintf(stderr, "Expected value for argument '%s'\n", pFoundArgDef->pDesc);
				goto out;
			}
			pArgValue = argv[i + 1];
		}
		switch(pFoundArgDef->type) {
			case BMA_CMDLN_ARG_TYPE_FLAG: {
				bma_bool_t *pField = bma_lndr_cast(bma_bool_t, ((char*)pOutStruct) + pFoundArgDef->memOffs);
				*pField = BMA_TRUE;
				break;
			}
			case BMA_CMDLN_ARG_TYPE_BOOL: {
				bma_bool_t isTrue = BMA_FALSE;
				bma_bool_t isFalse = BMA_FALSE;
				isTrue = bma_CmdLn_strCaseEq(pArgValue, "true");
				if (!isTrue) isFalse = bma_CmdLn_strCaseEq(pArgValue, "false");
				if ((!isTrue) && (!isFalse)) {
					fprintf(stderr, "Expected boolean value for argument '%s', got '%s'\n", pFoundArgDef->pDesc, pArgValue);
					goto out;
				}
				bma_bool_t *pField = bma_lndr_cast(bma_bool_t, ((char*)pOutStruct) + pFoundArgDef->memOffs);
				*pField = isTrue;
				break;
			}
			case BMA_CMDLN_ARG_TYPE_INT: {
				char *endPtr;
				errno = 0;
				long l = strtol(pArgValue, &endPtr, 10);
				if ((*endPtr != '\0') || (errno == ERANGE) || (l < INT_MIN) || (l > INT_MAX)) {
					fprintf(stderr, "Expected integer value for argument '%s', got '%s'\n", pFoundArgDef->pDesc, pArgValue);
					goto out;
				}
				int *pField = bma_lndr_cast(int, ((char*)pOutStruct) + pFoundArgDef->memOffs);
				*pField = (int)l;
				break;
			}
			case BMA_CMDLN_ARG_TYPE_INT_VEC: {
				char *endPtr;
				errno = 0;
				long l = strtol(pArgValue, &endPtr, 10);
				int k;
				if ((*endPtr != '\0') || (errno == ERANGE) || (l < INT_MIN) || (l > INT_MAX)) {
					fprintf(stderr, "Expected integer value for argument '%s', got '%s'\n", pFoundArgDef->pDesc, pArgValue);
					goto out;
				}
				k = (int)l;
				bma_CmdLnIntVec *pField = bma_lndr_cast(bma_CmdLnIntVec, ((char*)pOutStruct) + pFoundArgDef->memOffs);
				if (bma_isAllZero(pField, sizeof(*pField))) {
					bma_CmdLnIntVec_ctor(pField);
				}
				bma_CmdLnIntVec_appnd(pField, &k);
				break;
			}
			case BMA_CMDLN_ARG_TYPE_SIZE_T: {
				char *endPtr;
				errno = 0;
				#ifdef ULLONG_MAX
					unsigned long long l = strtoull(pArgValue, &endPtr, 10);
				#else
					unsigned long l = strtoul(pArgValue, &endPtr, 10);
				#endif
				if ((*endPtr != '\0') || (errno == ERANGE) || (l > BMA_SIZE_MAX)) {
					fprintf(stderr, "Expected size_t value for argument '%s', got '%s'\n", pFoundArgDef->pDesc, pArgValue);
					goto out;
				}
				size_t *pField = bma_lndr_cast(size_t, ((char*)pOutStruct) + pFoundArgDef->memOffs);
				*pField = (size_t)l;
				break;
			}
			case BMA_CMDLN_ARG_TYPE_SIZE_T_VEC: {
				char *endPtr;
				errno = 0;
				#ifdef ULLONG_MAX
					unsigned long long l = strtoull(pArgValue, &endPtr, 10);
				#else
					unsigned long l = strtoul(pArgValue, &endPtr, 10);
				#endif
				size_t k;
				if ((*endPtr != '\0') || (errno == ERANGE) || (l > BMA_SIZE_MAX)) {
					fprintf(stderr, "Expected size_t value for argument '%s', got '%s'\n", pFoundArgDef->pDesc, pArgValue);
					goto out;
				}
				k = (size_t)l;
				bma_CmdLnSizeTVec *pField = bma_lndr_cast(bma_CmdLnSizeTVec, ((char*)pOutStruct) + pFoundArgDef->memOffs);
				if (bma_isAllZero(pField, sizeof(*pField))) {
					bma_CmdLnSizeTVec_ctor(pField);
				}
				bma_CmdLnSizeTVec_appnd(pField, &k);
				break;
			}
			case BMA_CMDLN_ARG_TYPE_STR: {
				char **pField = bma_lndr_cast(char*, ((char*)pOutStruct) + pFoundArgDef->memOffs);
				bma_free(*pField);
				*pField = bma_strdup(pArgValue);
				break;
			}
			case BMA_CMDLN_ARG_TYPE_STR_VEC: {
				bma_CmdLnStrVec *pField = bma_lndr_cast(bma_CmdLnStrVec, ((char*)pOutStruct) + pFoundArgDef->memOffs);
				char *pStr;
				if (bma_isAllZero(pField, sizeof(*pField))) {
					bma_CmdLnStrVec_ctor(pField);
				}
				pStr = bma_strdup(pArgValue);
				bma_CmdLnStrVec_appnd(pField, &pStr);
				break;
			}
			default: {
				fprintf(stderr, "'%s': only types INT, SIZE_T and STR are supported for positional arguments, no vectors\n", pFoundArgDef->pDesc);
				goto out;
			}
		}
		if (pArgValue != NULL) {
			++i; /* Skip the value argument */
		}
	}
	for (j=0; j<pCurrDef->numArgs; ++j) {
		const bma_CmdLnArgDef *pArgDef = &pCurrDef->pArgs[j];
		if (pArgDef->reqred &&
		    (!bma_CmdLn_vecHasStr(&dtctedArgs, pArgDef->pLong))) {
			fprintf(stderr, "Mandatory argument '%s' not found.\n", pArgDef->pDesc);
			goto out;
		}
	}
emptyRootCmd:
	rslt = BMA_CMDLN_PRSE_RSLT_OK;
out:
	bma_CmdLnStrRefVec_dtor(&dtctedArgs, NULL);
	return rslt;
}

BMA_DEF void bma_CmdLn_prseOrExit(int argc, char **argv, const bma_CmdLnCmdDef *pDef, void *pOutStruct, bma_dtor_t pOutStructDtor, bma_CmdLn_clnup pClnUpFnc, void *pClnUpFncUsrData) {
	int exitCode = 0;
	bma_CmdLnPrseRslt parseResult = bma_CmdLn_prse(argc, argv, pDef, pOutStruct);
	BMA_STATIC_ASSERT(BMA_CMDLN_NUM_PRSE_RSLTS == 3U); /* to verify switch is complete */
	switch(parseResult) {
		case BMA_CMDLN_PRSE_RSLT_OK: return;
		default: /* BMA_CMDLN_PRSE_RSLT_ERR */ exitCode = 1; /* NOLINT: fall through */
		/* fall through */
		case BMA_CMDLN_PRSE_RSLT_HELP_PRINTED: {
			if (pClnUpFnc != NULL) {
				(*pClnUpFnc)(pClnUpFncUsrData);
			}
			if (pOutStructDtor != NULL) {
				(*pOutStructDtor)(pOutStruct, bma_getDfltMemAlloc());
			}
			exit(exitCode);
		}
	}
}

#ifdef __cplusplus
	} /* extern "C" */
#endif

#endif /* BMA_CMDLN_IMPL || BMA_IMPL */

#ifdef BMA_CMDLN_TEST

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

/* Simple use case: No sub-(sub-) commands, only positional arguments */

typedef struct SimpleArgs {
	bma_bool_t f; /* Flag argument */
	bma_bool_t b;
	int i;
	size_t s;
	char *pStr;
} SimpleArgs;

void SimpleArgs_dtor(SimpleArgs *p, bma_IMemAlloc *pAlloc) {
	(void)pAlloc;
	bma_free(p->pStr);
}

static const bma_CmdLnArgDef kSimpleArgs[] = {
	{
		 /* type    */ BMA_CMDLN_ARG_TYPE_FLAG
		,/* pShort  */ "f"
		,/* pLong   */ "flag"
		,/* pDesc   */ "Flag argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(SimpleArgs, f)
	}
	,{
		 /* type    */ BMA_CMDLN_ARG_TYPE_BOOL
		,/* pShort  */ "b"
		,/* pLong   */ "bool"
		,/* pDesc   */ "Boolean argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(SimpleArgs, b)
	}
	,{
		 /* type    */ BMA_CMDLN_ARG_TYPE_INT
		,/* pShort  */ "i"
		,/* pLong   */ "int"
		,/* pDesc   */ "Integer argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(SimpleArgs, i)
	}
	,{
		 /* type    */ BMA_CMDLN_ARG_TYPE_SIZE_T
		,/* pShort  */ "z"
		,/* pLong   */ "size"
		,/* pDesc   */ "Size_t argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(SimpleArgs, s)
	}
	,{
		 /* type    */ BMA_CMDLN_ARG_TYPE_STR
		,/* pShort  */ "s"
		,/* pLong   */ "str"
		,/* pDesc   */ "String argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(SimpleArgs, pStr)
	}
};

static const bma_CmdLnCmdDef kSimpleArgsDef = {
	 /* pName      */ ""
	,/* pDesc      */ "The command"
	,/* enumOffs   */ BMA_SIZE_MAX /* no tagged enum in output struct */
	,/* enumVal    */ 0 /* not used */
	,/* pSubCmds   */ NULL /* no sub-commands*/
	,/* numSubCmds */ 0
	,/* pArgs      */ kSimpleArgs
	,/* numArgs    */ bma_ary_sz(kSimpleArgs)
};

void test_simpleArgsShort(void) {
	bma_CmdLnPrseRslt parseResult;
	SimpleArgs target;
	char *argv[] = {
		 "prog"
		,"-f"
		,"-b"
		,"TrUe"
		,"-i"
		,"42"
		,"-z"
		,"43"
		,"-s"
		,"Hello"
		,NULL
	};
	memset(&target, 0, sizeof(target));
	parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kSimpleArgsDef, &target);
	BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_OK);
	BMA_EXPECT(target.b);
	BMA_EXPECT(target.i == 42);
	BMA_EXPECT(target.s == 43);
	BMA_EXPECT(strcmp(bma_getStr(target.pStr), "Hello") == 0);
	SimpleArgs_dtor(&target, NULL);
}

void test_simpleArgsLong(void) {
	bma_CmdLnPrseRslt parseResult;
	SimpleArgs target;
	char *argv[] = {
		 "prog"
		,"--bool"
		,"TrUe"
		,"--str"
		,"Hello"
		,"--flag"
		,"--size"
		,"43"
		,"--int"
		,"42"
		,NULL
	};
	memset(&target, 0, sizeof(target));
	parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kSimpleArgsDef, &target);
	BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_OK);
	BMA_EXPECT(target.b);
	BMA_EXPECT(target.i == 42);
	BMA_EXPECT(target.s == 43);
	BMA_EXPECT(strcmp(bma_getStr(target.pStr), "Hello") == 0);
	SimpleArgs_dtor(&target, NULL);
}

typedef struct VecArgs {
	bma_CmdLnIntVec   iv; /* Vector of integers */
	bma_CmdLnSizeTVec zv; /* Vector of size_t   */
	bma_CmdLnStrVec   sv; /* Vector of strings  */
} VecArgs;

void VecArgs_dtor(VecArgs *p, bma_IMemAlloc *pAlloc) {
	(void)pAlloc;
	bma_CmdLnStrVec_dtor(&p->sv, NULL);
	bma_CmdLnSizeTVec_dtor(&p->zv, NULL);
	bma_CmdLnIntVec_dtor(&p->iv, NULL);
}

static const bma_CmdLnArgDef kVecArgs[] = {
	{
		 /* type    */ BMA_CMDLN_ARG_TYPE_INT_VEC
		,/* pShort  */ "i"
		,/* pLong   */ "int"
		,/* pDesc   */ "Integer vector argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(VecArgs, iv)
	}
	,{
		 /* type    */ BMA_CMDLN_ARG_TYPE_SIZE_T_VEC
		,/* pShort  */ "z"
		,/* pLong   */ "size"
		,/* pDesc   */ "Size_t vector argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(VecArgs, zv)
	}
	,{
		 /* type    */ BMA_CMDLN_ARG_TYPE_STR_VEC
		,/* pShort  */ "s"
		,/* pLong   */ "str"
		,/* pDesc   */ "String vector argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(VecArgs, sv)
	}
};

static const bma_CmdLnCmdDef kVecArgsDef = {
	 /* pName      */ ""
	,/* pDesc      */ "The command"
	,/* enumOffs   */ BMA_SIZE_MAX /* no tagged enum in output struct */
	,/* enumVal    */ 0 /* not used */
	,/* pSubCmds   */ NULL /* no sub-commands*/
	,/* numSubCmds */ 0
	,/* pArgs      */ kVecArgs
	,/* numArgs    */ bma_ary_sz(kVecArgs)
};

void test_vecArgsShort(void) {
	bma_CmdLnPrseRslt parseResult;
	VecArgs target;
	char *argv[] = {
		 "prog" 
		,"-i"
		,"1"
		,"-i"
		,"2"
		,"-i"
		,"3"
		,"-z"
		,"4"
		,"-z"
		,"5"
		,"-z"
		,"6"
		,"-s"
		,"Hello"
		,"-s"
		,"World"
		,NULL
	};
	memset(&target, 0, sizeof(target));
	parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kVecArgsDef, &target);
	BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_OK);
	BMA_EXPECT(bma_CmdLnIntVec_getSz(&target.iv) == 3u);
	BMA_EXPECT(*bma_CmdLnIntVec_at(&target.iv, 0) == 1);
	BMA_EXPECT(*bma_CmdLnIntVec_at(&target.iv, 1) == 2);
	BMA_EXPECT(*bma_CmdLnIntVec_at(&target.iv, 2) == 3);
	BMA_EXPECT(bma_CmdLnSizeTVec_getSz(&target.zv) == 3u);
	BMA_EXPECT(*bma_CmdLnSizeTVec_at(&target.zv, 0) == 4);
	BMA_EXPECT(*bma_CmdLnSizeTVec_at(&target.zv, 1) == 5);
	BMA_EXPECT(*bma_CmdLnSizeTVec_at(&target.zv, 2) == 6);
	BMA_EXPECT(bma_CmdLnStrVec_getSz(&target.sv) == 2u);
	BMA_EXPECT(strcmp(*bma_CmdLnStrVec_at(&target.sv, 0), "Hello") == 0);
	BMA_EXPECT(strcmp(*bma_CmdLnStrVec_at(&target.sv, 1), "World") == 0);
	VecArgs_dtor(&target, NULL);
}

void test_vecArgsLong(void) {
	bma_CmdLnPrseRslt parseResult;
	VecArgs target;
	char *argv[] = {
		 "prog" 
		,"--int"
		,"1"
		,"--size"
		,"4"
		,"--str"
		,"Hello"
		,"--int"
		,"2"
		,"--size"
		,"5"
		,"--int"
		,"3"
		,"--size"
		,"6"
		,"--str"
		,"World"
		,NULL
	};
	memset(&target, 0, sizeof(target));
	parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kVecArgsDef, &target);
	BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_OK);
	BMA_EXPECT(bma_CmdLnIntVec_getSz(&target.iv) == 3u);
	BMA_EXPECT(*bma_CmdLnIntVec_at(&target.iv, 0) == 1);
	BMA_EXPECT(*bma_CmdLnIntVec_at(&target.iv, 1) == 2);
	BMA_EXPECT(*bma_CmdLnIntVec_at(&target.iv, 2) == 3);
	BMA_EXPECT(bma_CmdLnSizeTVec_getSz(&target.zv) == 3u);
	BMA_EXPECT(*bma_CmdLnSizeTVec_at(&target.zv, 0) == 4);
	BMA_EXPECT(*bma_CmdLnSizeTVec_at(&target.zv, 1) == 5);
	BMA_EXPECT(*bma_CmdLnSizeTVec_at(&target.zv, 2) == 6);
	BMA_EXPECT(bma_CmdLnStrVec_getSz(&target.sv) == 2u);
	BMA_EXPECT(strcmp(*bma_CmdLnStrVec_at(&target.sv, 0), "Hello") == 0);
	BMA_EXPECT(strcmp(*bma_CmdLnStrVec_at(&target.sv, 1), "World") == 0);
	VecArgs_dtor(&target, NULL);
}

#define ROOT_CMD  1
#define SUB_CMD_1 2
#define SUB_CMD_3 3

typedef struct SubCmdArgs
{
	unsigned int subCmd;
	int value;
} SubCmdArgs;

static const bma_CmdLnArgDef kSubCmd1Args[] = {
	{
		 /* type    */ BMA_CMDLN_ARG_TYPE_INT
		,/* pShort  */ ""
		,/* pLong   */ "value1"
		,/* pDesc   */ "argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(SubCmdArgs, value)
	}
};

static const bma_CmdLnArgDef kSubCmd3Args[] = {
	{
		 /* type    */ BMA_CMDLN_ARG_TYPE_INT
		,/* pShort  */ ""
		,/* pLong   */ "value3"
		,/* pDesc   */ "argument"
		,/* reqred  */ BMA_TRUE
		,/* memOffs */ offsetof(SubCmdArgs, value)
	}
};

static const bma_CmdLnCmdDef kSub2CmdSubCmds[] = {
	{
		 /* pName      */ "sub3"
		,/* pDesc      */ "Sub-command nr. 3"
		,/* enumOffs   */ offsetof(SubCmdArgs, subCmd)
		,/* enumVal    */ SUB_CMD_3
		,/* pSubCmds   */ NULL /* no sub-commands*/
		,/* numSubCmds */ 0
		,/* pArgs      */ kSubCmd3Args
		,/* numArgs    */ bma_ary_sz(kSubCmd3Args)
	}
};

static const bma_CmdLnCmdDef kRootSubCmds[] =
{
	 {
		 /* pName      */ "sub1"
		,/* pDesc      */ "Sub-command nr. 1"
		,/* enumOffs   */ offsetof(SubCmdArgs, subCmd)
		,/* enumVal    */ SUB_CMD_1
		,/* pSubCmds   */ NULL /* no sub-commands */
		,/* numSubCmds */ 0 /* no sub-commands */
		,/* pArgs      */ kSubCmd1Args
		,/* numArgs    */ bma_ary_sz(kSubCmd1Args)
	}
	,{
		 /* pName      */ "sub2"
		,/* pDesc      */ "Sub-command nr. 2"
		,/* enumOffs   */ BMA_SIZE_MAX /* not used */
		,/* enumVal    */ 0 /* not used */
		,/* pSubCmds   */ kSub2CmdSubCmds
		,/* numSubCmds */ bma_ary_sz(kSub2CmdSubCmds)
		,/* pArgs      */ NULL
		,/* numArgs    */ 0
	}
};
		
static const bma_CmdLnCmdDef kSubCmdArgsDef = {
	 /* pName      */ ""
	,/* pDesc      */ "Root command"
	,/* enumOffs   */ offsetof(SubCmdArgs, subCmd)
	,/* enumVal    */ ROOT_CMD
	,/* pSubCmds   */ kRootSubCmds
	,/* numSubCmds */ bma_ary_sz(kRootSubCmds)
	,/* pArgs      */ NULL
	,/* numArgs    */ 0
};

void test_subCmdNesting(void) {
	bma_CmdLnPrseRslt parseResult;
	SubCmdArgs target;
	{
		char *argv[] = {
			 "prog" 
			,"sub1"
			,"--value1"
			,"42"
			,NULL
		};
		memset(&target, 0, sizeof(target));
		parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kSubCmdArgsDef, &target);
		BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_OK);
		BMA_EXPECT(target.subCmd == SUB_CMD_1);
		BMA_EXPECT(target.value == 42);
	}
	{
		char *argv[] = {
			 "prog" 
			,"sub2"
			,"sub3"
			,"--value3"
			,"43"
			,NULL
		};
		memset(&target, 0, sizeof(target));
		parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kSubCmdArgsDef, &target);
		BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_OK);
		BMA_EXPECT(target.subCmd == SUB_CMD_3);
		BMA_EXPECT(target.value == 43);
	}
	{
		/* root command without arguments should work */
		char *argv[] = {
			 "prog" 
			,NULL
		};
		memset(&target, 0, sizeof(target));
		parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kSubCmdArgsDef, &target);
		BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_OK);
		BMA_EXPECT(target.subCmd == ROOT_CMD);
	}
}

void test_help(void) {
	bma_CmdLnPrseRslt parseResult;
	SubCmdArgs target;
	{
		char *argv[] = {
			 "prog" 
			,"sub1"
			,"--help"
			,NULL
		};
		memset(&target, 0, sizeof(target));
		parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kSubCmdArgsDef, &target);
		BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_HELP_PRINTED);
		BMA_EXPECT(bma_isAllZero(&target, sizeof(target)));
	}
	{
		char *argv[] = {
			 "prog" 
			,"sub2"
			,"sub3"
			,"--help"
			,NULL
		};
		memset(&target, 0, sizeof(target));
		parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kSubCmdArgsDef, &target);
		BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_HELP_PRINTED);
		BMA_EXPECT(bma_isAllZero(&target, sizeof(target)));
	}
	{
		/* root command without arguments should work */
		char *argv[] = {
			 "prog" 
			,"--help" 
			,NULL
		};
		memset(&target, 0, sizeof(target));
		parseResult = bma_CmdLn_prse((int)(bma_ary_sz(argv) - 1u), argv, &kSubCmdArgsDef, &target);
		BMA_EXPECT(parseResult == BMA_CMDLN_PRSE_RSLT_HELP_PRINTED);
		BMA_EXPECT(bma_isAllZero(&target, sizeof(target)));
	}
}

#ifdef __cplusplus
	} /* extern "C" */
#endif

BMA_MAIN(argc, argv) {
	(void)argc;
	(void)argv;
	BMA_TEST(test_simpleArgsShort);
	BMA_TEST(test_simpleArgsLong);
	BMA_TEST(test_vecArgsShort);
	BMA_TEST(test_vecArgsLong);
	BMA_TEST(test_subCmdNesting);
	BMA_TEST(test_help);

	printf("All tests passed.\n");
	fflush(stdout);
	return 0;
}

#endif /* BMA_CMDSL_TEST */

#endif /* BMA_CMDSL_H_INCLUDED */
