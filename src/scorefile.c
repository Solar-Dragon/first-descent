#include "scorefile.h"
#include <ace/managers/system.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <proto/dos.h>
#include <proto/exec.h>

#define FILE_NAME "scores.dat"
/* The new table is written here first, then renamed */
#define FILE_NEW "scores.new"
/* 1/50 s */
#define FLUSH_TICKS 150

static APTR disableRequesters(void) {
	struct Process *pProcess = (struct Process *)FindTask(0);
	APTR pOld = pProcess->pr_WindowPtr;
	pProcess->pr_WindowPtr = (APTR)-1;
	return pOld;
}

static void restoreRequesters(APTR pWindow) {
	((struct Process *)FindTask(0))->pr_WindowPtr = pWindow;
}

static UBYTE readTable(const char *szFile, tScores *pScores) {
	BPTR pFile = Open((CONST_STRPTR)szFile, MODE_OLDFILE);
	if(!pFile) {
		return 0;
	}
	/* A byte more, so that a longer file is seen as one */
	static UBYTE s_pData[SCORES_FILE_SIZE + 1];
	LONG lSize = Read(pFile, s_pData, sizeof(s_pData));
	Close(pFile);
	return lSize > 0 && scoresUnpack(pScores, s_pData, lSize);
}

void scoreFileLoad(tScores *pScores) {
	/* The floppy needs the blitter, which the game holds */
	systemReleaseBlitterToOs();
	APTR pWindow = disableRequesters();
	/* The new one is left alone on the disk if a save stopped half way */
	if(!readTable(FILE_NAME, pScores) && !readTable(FILE_NEW, pScores)) {
		scoresReset(pScores);
	}
	restoreRequesters(pWindow);
	systemGetBlitterFromOs();
}

static UBYTE writeTable(const tScores *pScores) {
	static UBYTE s_pData[SCORES_FILE_SIZE];
	scoresPack(pScores, s_pData);
	BPTR pFile = Open((CONST_STRPTR)FILE_NEW, MODE_NEWFILE);
	if(!pFile) {
		return 0;
	}
	UBYTE isWritten = Write(pFile, s_pData, sizeof(s_pData)) == sizeof(s_pData);
	isWritten = Close(pFile) && isWritten;
	/* Read back: a full disk may show only now */
	tScores sRead;
	if(!isWritten || !readTable(FILE_NEW, &sRead)) {
		DeleteFile((CONST_STRPTR)FILE_NEW);
		return 0;
	}
	if(!DeleteFile((CONST_STRPTR)FILE_NAME) && IoErr() != ERROR_OBJECT_NOT_FOUND) {
		return 0;
	}
	return Rename((CONST_STRPTR)FILE_NEW, (CONST_STRPTR)FILE_NAME) != 0;
}

UBYTE scoreFileSave(const tScores *pScores) {
	/* The floppy needs the blitter */
	systemUse();
	systemReleaseBlitterToOs();
	APTR pWindow = disableRequesters();
	UBYTE isSaved = writeTable(pScores);
	/*
	 * The file system of a floppy writes its directory later, on a timer of the
	 * system, which stands still once the system is unused
	 */
	Delay(FLUSH_TICKS);
	restoreRequesters(pWindow);
	systemGetBlitterFromOs();
	systemUnuse();
	return isSaved;
}
