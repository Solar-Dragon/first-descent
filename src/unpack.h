/*
 * The packing of the story's pictures, which stay packed in memory until they
 * are shown: tools/gen_art.py makes it. A token holds the number of literals in
 * its high and the length of a copy less 4 in its low four bits, 15 meaning that
 * bytes follow which add to it, the last one below 255. After the literals comes
 * the copy's distance back, high byte first. The data end after the literals or
 * the copy which fills the output.
 */
#ifndef UNPACK_H
#define UNPACK_H

#include <stdint.h>

/* Fills pOut, returns the number of bytes of pPacked used */
uint32_t unpack(const uint8_t *pPacked, uint8_t *pOut, uint32_t ulOutSize);

#endif
