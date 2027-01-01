/* Controls of one frame, from the player or the autopilot. */
#ifndef INPUT_H
#define INPUT_H

#include <ace/types.h>

typedef struct tInput {
	UBYTE isLeft;
	UBYTE isRight;
	UBYTE isUp;
	UBYTE isDown;
	UBYTE isFire; /* held */
} tInput;

#endif
