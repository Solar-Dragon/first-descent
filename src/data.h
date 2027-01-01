/*
 * The game's files, packed into data.pak beside the program in ACE's format,
 * see CMakeLists.txt. Everything is loaded while the program starts.
 */
#ifndef DATA_H
#define DATA_H

#include <ace/utils/file.h>

/*
 * Whether data.pak in the current directory is there and whole: its list of
 * files and its length. Uses only AmigaDOS, so that it can run before ACE.
 */
UBYTE dataCheck(void);

/* Call with the system in use, before anything is loaded */
void dataCreate(void);
void dataDestroy(void);

/*
 * A file by its path "data/...", as the build made it; 0 if there is none.
 * Whoever reads it closes it, as ACE's loaders do. Only between dataCreate()
 * and dataDestroy().
 */
tFile *dataOpen(const char *szPath);

#endif
