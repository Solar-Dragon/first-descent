/*
 * This file is compiled for the 68000, so that the machine check below can run
 * anywhere. The rest of the game needs a 68020 and the AGA chip set.
 */
#include <stdio.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#define main aceMain
#include <ace/generic/main.h>
#undef main
#include <ace/utils/custom.h>
#include "data.h"
#include "game.h"

/* Kickstart 3.0 */
#define OS_VERSION_MIN 39
/* Alice, the AGA display controller, in the chip ID bits of VPOSR */
#define VPOSR_ALICE 0x2200
/*
 * Free memory the game takes after it is loaded, and the part of it which has to
 * be chip memory: measured, with some to spare. Running out later would not end
 * with a message.
 */
#define MEMORY_NEEDED (1435 * 1024UL)
#define CHIP_NEEDED (1249 * 1024UL)

#define MEMORY_BLOCK 1024UL

/*
 * Takes the memory and gives it back. AvailMem() is not asked: it leaves out
 * what the system frees only when a request does not fit, which is a lot on a
 * loaded Workbench.
 */
static int canAllocate(ULONG ulSize, ULONG ulFlags) {
	typedef struct tBlock {
		struct tBlock *pNext;
	} tBlock;
	tBlock *pFirst = 0, *pBlock;
	ULONG ulGot = 0;
	while(ulGot < ulSize && (pBlock = AllocMem(MEMORY_BLOCK, ulFlags))) {
		pBlock->pNext = pFirst;
		pFirst = pBlock;
		ulGot += MEMORY_BLOCK;
	}
	while(pFirst) {
		pBlock = pFirst->pNext;
		FreeMem(pFirst, MEMORY_BLOCK);
		pFirst = pBlock;
	}
	return ulGot >= ulSize;
}

/* Of whoever started the program */
static BPTR s_pCallerDir;

static void restoreDir(void) {
	CurrentDir(s_pCallerDir);
}

/* Of this file only: ACE's system manager has none of its own to share */
struct IntuitionBase *IntuitionBase;

/*
 * Says why the game will not start: as text to the Shell, or in a window when
 * Workbench started it and there is no Shell to read. EasyRequest needs Intuition
 * 36; an older system stays silent then.
 */
static void showMessage(int isWorkbench, char *szText) {
	if(!isWorkbench) {
		puts(szText);
		return;
	}
	IntuitionBase = (struct IntuitionBase*)OpenLibrary("intuition.library", 36);
	if(IntuitionBase) {
		struct EasyStruct sEasy = {
			sizeof(struct EasyStruct), 0, (CONST_STRPTR)"First Descent",
			(CONST_STRPTR)szText, (CONST_STRPTR)"OK"
		};
		EasyRequestArgs(0, &sEasy, 0, 0);
		CloseLibrary((struct Library*)IntuitionBase);
	}
}

int main(int argc, __attribute__((unused)) char *argv[]) {
	/* The C library's startup code passes no arguments from Workbench */
	int isWorkbench = !argc;
	const struct ExecBase *pExec = *((struct ExecBase**)4UL);
	if(
		pExec->LibNode.lib_Version < OS_VERSION_MIN ||
		(g_pCustom->vposr & VPOSR_ALICE) != VPOSR_ALICE
	) {
		showMessage(
			isWorkbench, "First Descent needs AGA (A1200) and Kickstart 3.0 or newer."
		);
		return EXIT_FAILURE;
	}
	/*
	 * data.pak and scores.dat are beside the program, however it was started.
	 * The lock is the system's; ACE may exit() without returning here.
	 */
	BPTR pProgramDir = GetProgramDir();
	if(pProgramDir) {
		s_pCallerDir = CurrentDir(pProgramDir);
		atexit(restoreDir);
	}
	if(!dataCheck()) {
		showMessage(
			isWorkbench,
			"First Descent: data.pak is missing or damaged.\n"
			"It has to be in the same drawer as the program."
		);
		return EXIT_FAILURE;
	}
	if(
		!canAllocate(CHIP_NEEDED, MEMF_CHIP) || !canAllocate(MEMORY_NEEDED, MEMF_ANY)
	) {
		showMessage(
			isWorkbench,
			"First Descent: not enough free memory. Close other programs or\n"
			"boot from the game's disk."
		);
		return EXIT_FAILURE;
	}
	return aceMain();
}

void genericCreate(void) {
	gameCreate();
}

void genericProcess(void) {
	gameLoop();
}

void genericDestroy(void) {
	gameDestroy();
}
