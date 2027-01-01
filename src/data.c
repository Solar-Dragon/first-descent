/*
 * ACE's pak_file.c reads data.pak a few bytes at a time and unpacks between the
 * reads, which takes more than a minute from a floppy. This one reads it in
 * large pieces, in the order in which tools/data_order.txt keeps the files, and
 * unpacks from memory. The format is ACE's, and so are the paths' hashes.
 */
#include "data.h"
#include <string.h>
#include <exec/memory.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <ace/managers/log.h>
#include <ace/managers/memory.h>
#include <ace/managers/system.h>
#include <ace/utils/pak_file.h>
#include "lzss.h"

#define DATA_FILE "data.pak"
#define DATA_PREFIX "data/"
#define DATA_MAX_FILES 200
/*
 * Read at once, from a block's boundary: whole blocks go straight from the
 * drive into the cache. Large pieces are what makes a floppy quick. Before the
 * last of the loading, when the memory fills up, the cache gets small: nothing
 * of loading may add to the most the game takes.
 */
#define CACHE_LARGE 65536
#define CACHE_SMALL 8192
#define BLOCK_SIZE 512
/*
 * The first file read through the small cache. What is loaded from it on takes
 * more memory than the large cache does (tools/data_order.txt: it and all
 * behind it).
 */
#define SMALL_CACHE_FROM "music/title.mod"
/* From the top of the memory, so that freeing it leaves no hole below */
#define MEMORY_TEMPORARY (MEMF_ANY | MEMF_REVERSE)

/* As in the file, which is big endian too */
typedef struct tEntry {
	ULONG ulPathChecksum;
	ULONG ulOffs;
	ULONG ulSizeUncompressed;
	ULONG ulSizeData; /* equal to the above if not compressed */
} tEntry;

typedef struct tSubfile {
	const tEntry *pEntry;
	ULONG ulPos;      /* in the unpacked file */
	ULONG ulDataPos;  /* in the packed data, as far as handed out */
	tLzss sLzss;    /* not set up if not compressed */
} tSubfile;

static BPTR s_pFile;
static UWORD s_uwCount;
static tEntry *s_pEntries;
static UBYTE *s_pCache;
static ULONG s_ulCacheSize;
static ULONG s_ulSmallFrom; /* in the file */
static ULONG s_ulCacheStart, s_ulCacheLength;
static ULONG s_ulFilePos; /* where the next Read() starts */

static UBYTE readIndexSize(BPTR pFile, UWORD *pCount) {
	return Read(pFile, pCount, sizeof(*pCount)) == sizeof(*pCount) &&
		*pCount && *pCount <= DATA_MAX_FILES;
}

UBYTE dataCheck(void) {
	BPTR pFile = Open((CONST_STRPTR)DATA_FILE, MODE_OLDFILE);
	if(!pFile) {
		return 0;
	}
	UBYTE isOk = 0;
	UWORD uwCount;
	/*
	 * The length from the directory: seeking to the end would read the whole
	 * chain of the file's blocks, seconds from a floppy
	 */
	struct FileInfoBlock *pInfo = AllocDosObject(DOS_FIB, 0);
	if(pInfo && ExamineFH(pFile, pInfo) && readIndexSize(pFile, &uwCount)) {
		ULONG ulSize = pInfo->fib_Size;
		ULONG ulIndexEnd = sizeof(uwCount) + uwCount * (ULONG)sizeof(tEntry);
		isOk = ulIndexEnd <= ulSize;
		for(UWORD i = 0; isOk && i < uwCount; ++i) {
			tEntry sEntry;
			isOk = Read(pFile, &sEntry, sizeof(sEntry)) == sizeof(sEntry) &&
				sEntry.ulOffs >= ulIndexEnd && sEntry.ulOffs <= ulSize &&
				sEntry.ulSizeData <= ulSize - sEntry.ulOffs;
		}
	}
	if(pInfo) {
		FreeDosObject(DOS_FIB, pInfo);
	}
	Close(pFile);
	return isOk;
}

/*
 * The bytes of the file from ulOffs on which are in the cache, at most ulMax;
 * reads further if there are none.
 */
static ULONG cacheGet(ULONG ulOffs, ULONG ulMax, const UBYTE **ppData) {
	if(ulOffs < s_ulCacheStart || ulOffs >= s_ulCacheStart + s_ulCacheLength) {
		systemReleaseBlitterToOs();
		ULONG ulStart = ulOffs & ~(ULONG)(BLOCK_SIZE - 1);
		if(ulStart != s_ulFilePos) {
			Seek(s_pFile, ulStart, OFFSET_BEGINNING);
		}
		/* The large pieces end there, so that none is read twice */
		ULONG ulSize = s_ulCacheSize;
		if(ulStart < s_ulSmallFrom && s_ulSmallFrom - ulStart < ulSize) {
			ulSize = (s_ulSmallFrom - ulStart + BLOCK_SIZE - 1) &
				~(ULONG)(BLOCK_SIZE - 1);
		}
		LONG lRead = Read(s_pFile, s_pCache, ulSize);
		systemGetBlitterFromOs();
		s_ulCacheStart = ulStart;
		s_ulCacheLength = lRead > 0 ? lRead : 0;
		s_ulFilePos = ulStart + s_ulCacheLength;
	}
	ULONG ulSkip = ulOffs - s_ulCacheStart;
	*ppData = s_pCache + ulSkip;
	return ulSkip < s_ulCacheLength ? MIN(ulMax, s_ulCacheLength - ulSkip) : 0;
}

/* The next piece of the subfile's data as they are on the disk */
static uint32_t refill(void *pContext, const uint8_t **ppData) {
	tSubfile *pSubfile = pContext;
	const tEntry *pEntry = pSubfile->pEntry;
	ULONG ulLength = cacheGet(
		pEntry->ulOffs + pSubfile->ulDataPos,
		pEntry->ulSizeData - pSubfile->ulDataPos, ppData
	);
	pSubfile->ulDataPos += ulLength;
	return ulLength;
}

static UBYTE isPacked(const tSubfile *pSubfile) {
	return pSubfile->pEntry->ulSizeData != pSubfile->pEntry->ulSizeUncompressed;
}

static void restart(tSubfile *pSubfile) {
	pSubfile->ulPos = 0;
	pSubfile->ulDataPos = 0;
	lzssInit(&pSubfile->sLzss, refill, pSubfile);
}

static ULONG subfileRead(void *pData, void *pDest, ULONG ulSize) {
	tSubfile *pSubfile = pData;
	ULONG ulLeft = pSubfile->pEntry->ulSizeUncompressed - pSubfile->ulPos;
	ulSize = MIN(ulSize, ulLeft);
	ULONG ulRead = 0;
	if(isPacked(pSubfile)) {
		ulRead = lzssRead(&pSubfile->sLzss, pDest, ulSize);
	}
	else {
		while(ulRead < ulSize) {
			const UBYTE *pPiece;
			pSubfile->ulDataPos = pSubfile->ulPos + ulRead;
			ULONG ulLength = refill(pSubfile, &pPiece);
			if(!ulLength) {
				break;
			}
			ulLength = MIN(ulLength, ulSize - ulRead);
			memcpy((UBYTE *)pDest + ulRead, pPiece, ulLength);
			ulRead += ulLength;
		}
	}
	pSubfile->ulPos += ulRead;
	return ulRead;
}

static ULONG subfileWrite(
	UNUSED_ARG void *pData, UNUSED_ARG const void *pSrc, UNUSED_ARG ULONG ulSize
) {
	return 0;
}

/* Returns 1 if the place exists. Forward reads over, backward starts anew. */
static ULONG subfileSeek(void *pData, LONG lPos, WORD wMode) {
	tSubfile *pSubfile = pData;
	ULONG ulSize = pSubfile->pEntry->ulSizeUncompressed;
	ULONG ulTarget = lPos + (
		wMode == FILE_SEEK_CURRENT ? pSubfile->ulPos :
		wMode == FILE_SEEK_END ? ulSize : 0
	);
	if(ulTarget > ulSize) {
		return 0;
	}
	if(!isPacked(pSubfile)) {
		pSubfile->ulPos = ulTarget;
		return 1;
	}
	if(ulTarget < pSubfile->ulPos) {
		restart(pSubfile);
	}
	while(pSubfile->ulPos < ulTarget) {
		UBYTE pSkipped[64];
		if(!subfileRead(pSubfile, pSkipped, MIN(ulTarget - pSubfile->ulPos, sizeof(pSkipped)))) {
			return 0;
		}
	}
	return 1;
}

static ULONG subfileGetPos(void *pData) {
	return ((tSubfile *)pData)->ulPos;
}

static ULONG subfileGetSize(void *pData) {
	return ((tSubfile *)pData)->pEntry->ulSizeUncompressed;
}

static UBYTE subfileIsEof(void *pData) {
	return subfileGetPos(pData) >= subfileGetSize(pData);
}

static void subfileFlush(UNUSED_ARG void *pData) {
}

static void subfileClose(void *pData) {
	FreeMem(pData, sizeof(tSubfile));
}

static const tFileCallbacks s_sCallbacks = {
	.cbFileClose = subfileClose,
	.cbFileRead = subfileRead,
	.cbFileWrite = subfileWrite,
	.cbFileSeek = subfileSeek,
	.cbFileGetPos = subfileGetPos,
	.cbFileGetSize = subfileGetSize,
	.cbFileIsEof = subfileIsEof,
	.cbFileFlush = subfileFlush,
};

static const tEntry *findEntry(const char *szName) {
	ULONG ulHash = pakFileGetPathHash(szName);
	for(UWORD i = 0; i < s_uwCount; ++i) {
		if(s_pEntries[i].ulPathChecksum == ulHash) {
			return &s_pEntries[i];
		}
	}
	return 0;
}

void dataCreate(void) {
	/* Trackdisk may want the blitter, which the game holds */
	systemReleaseBlitterToOs();
	s_pFile = Open((CONST_STRPTR)DATA_FILE, MODE_OLDFILE);
	if(!s_pFile || !readIndexSize(s_pFile, &s_uwCount)) {
		logWrite("ERR: Can't read " DATA_FILE "\n");
		s_uwCount = 0;
		systemGetBlitterFromOs();
		return;
	}
	s_pEntries = AllocMem(s_uwCount * sizeof(tEntry), MEMORY_TEMPORARY);
	s_ulCacheSize = CACHE_LARGE;
	s_pCache = AllocMem(s_ulCacheSize, MEMORY_TEMPORARY);
	if(!s_pEntries || !s_pCache) {
		logWrite("ERR: No memory for " DATA_FILE "\n");
		dataDestroy();
		systemGetBlitterFromOs();
		return;
	}
	Read(s_pFile, s_pEntries, s_uwCount * sizeof(tEntry));
	s_ulFilePos = sizeof(s_uwCount) + s_uwCount * sizeof(tEntry);
	s_ulCacheStart = s_ulCacheLength = 0;
	s_ulSmallFrom = 0xFFFFFFFF;
	const tEntry *pSmall = findEntry(SMALL_CACHE_FROM);
	if(pSmall) {
		s_ulSmallFrom = pSmall->ulOffs;
	}
	systemGetBlitterFromOs();
}

static void shrinkCache(void) {
	FreeMem(s_pCache, s_ulCacheSize);
	s_ulCacheSize = CACHE_SMALL;
	s_pCache = AllocMem(s_ulCacheSize, MEMORY_TEMPORARY);
	s_ulCacheLength = 0;
}

void dataDestroy(void) {
	if(s_pCache) {
		FreeMem(s_pCache, s_ulCacheSize);
		s_pCache = 0;
	}
	if(s_pEntries) {
		FreeMem(s_pEntries, s_uwCount * sizeof(tEntry));
		s_pEntries = 0;
	}
	if(s_pFile) {
		Close(s_pFile);
		s_pFile = 0;
	}
}

tFile *dataOpen(const char *szPath) {
	if(s_pEntries && !strncmp(szPath, DATA_PREFIX, sizeof(DATA_PREFIX) - 1)) {
		const tEntry *pEntry = findEntry(szPath + sizeof(DATA_PREFIX) - 1);
		if(pEntry) {
			if(pEntry->ulOffs >= s_ulSmallFrom && s_ulCacheSize != CACHE_SMALL) {
				shrinkCache();
			}
			/* Both freed by fileClose(), the tFile by ACE itself */
			tFile *pFile = memAllocFast(sizeof(*pFile));
			tSubfile *pSubfile = AllocMem(sizeof(*pSubfile), MEMORY_TEMPORARY);
			if(pFile && pSubfile && s_pCache) {
				pSubfile->pEntry = pEntry;
				restart(pSubfile);
				pFile->pCallbacks = &s_sCallbacks;
				pFile->pData = pSubfile;
				return pFile;
			}
		}
	}
	logWrite("ERR: No data file '%s'\n", szPath);
	return 0;
}
