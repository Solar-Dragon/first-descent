/* The order of the worlds by sector, see worlddef.h */
#include "worlddef.h"

const tWorldDef *const g_pWorlds[] = {&g_sVeridie};
const uint8_t g_ubWorldCount = sizeof(g_pWorlds) / sizeof(g_pWorlds[0]);

_Static_assert(
	sizeof(g_pWorlds) / sizeof(g_pWorlds[0]) <= WORLD_MAX, "raise WORLD_MAX"
);
