/* Tuning values of the game. Speeds and positions are 8.8 fixed point. */
#ifndef CONFIG_H
#define CONFIG_H

/* Each of the two playfields has 4 bitplanes, see display.h */
#define PLAYFIELD_BPP 4
#define PLAYFIELD_COLORS (1 << PLAYFIELD_BPP)
/* 64-bit bitplane fetch (bits 0-1) and 32 px wide sprites (bit 2) */
#define GAME_FMODE 7
/* Sprites take their 16 colours from the last palette bank */
#define SPRITE_COLOR_BASE 240
/*
 * Palette indices, see tools/gen_art.py. The glow ramp of the tunnel is pulsed
 * by the game; its step 0 is never drawn and its index holds another colour. The HUD's indices are within the drones' colours 16-31.
 */
#define COLOR_GLOW 2
#define GLOW_STEPS 6
#define COLOR_BAR_BG 13
#define COLOR_BAR_FILL 14
#define COLOR_BAR_LOW 15
#define HUD_HEIGHT 16
#define PLAY_HEIGHT (256 - HUD_HEIGHT)

/*
 * One sector of the tunnel. At its end it widens into the boss's cavern (see
 * arena.h); after the fight the next seed continues the flight.
 */
#define SECTOR_ROWS 1500

/* Worlds whose pictures and songs can be loaded at once, see worlds.c */
#define WORLD_MAX 4
/* Looks of one world, likewise loaded at once */
#define LOOK_MAX 3

/*
 * Voidborn gates: they split a sector into GATE_COUNT + 1 parts and close the
 * whole passage until the lock in their middle is shot through, see gate.h. A
 * destroyed gate is the place to restart from after a lost life.
 */
#define GATE_COUNT 3
#define GATE_ROWS 2
/* The widest gate; where the passage is wider, it narrows towards the gate */
#define GATE_WIDTH_MAX 14
/* First (lower) flight row of gate i: 375, 750 and 1125 */
#define GATE_ROW(i) (SECTOR_ROWS * ((i) + 1) / (GATE_COUNT + 1))
/* The passage is straight this many rows before a gate and after it */
#define GATE_STRAIGHT_BEFORE 8
#define GATE_STRAIGHT_AFTER 4
/*
 * A world gives the health of its gates in the first, second and any later
 * sector, see worlddef.h
 */
#define GATE_HP_STEPS 3
/* Half width of the lock for hits, its picture is 32 or 48 px wide */
#define GATE_LOCK_HALF 24
/* Rows of a gate's lower tile which are solid, its teeth below are not */
#define GATE_SOLID_LOW 12
#define GATE_FLASH_FRAMES 6
#define GATE_BLAST_PERIOD 3 /* frames between the explosions across it */
#define GATE_REDRAW_TILES 4 /* of changed gate tiles drawn in one frame */
#define SCORE_GATE 500
#define GATE_ENERGY (ENERGY_MAX / 4)
#define CHECKPOINT_FRAMES 75 /* of the text, 1.5 s */
/* After a restart past a gate no formation appears for this much flight */
#define RESTART_CALM 300
/* No formation is around from this long before a gate shows, at any speed */
#define GATE_CALM_BEFORE 16

/*
 * Voidborn turrets on the walls, see turret.h. How many a sector has and their
 * health are a world's numbers (worlddef.h).
 */
#define TURRET_MAX 8
#define TURRET_ROWS 2
#define TURRET_TILES 4        /* base and head, two rows */
#define TURRET_COUNT_STEPS 4
/* Flight rows: the first one, those before the cavern and around a gate */
#define TURRET_FIRST_ROW 100
#define TURRET_END_ROWS 60
#define TURRET_GATE_CLEAR 20  /* a gate and a turret are never seen together */
#define TURRET_SPACING 40     /* the least rows between two turrets */
#define TURRET_BELOW 10        /* rows below it open to the module's shots */
/* The warning before its one shot, 0.72 s; Dark Drone: 0.6 s */
#define TURRET_CHARGE_FRAMES 36
/* Screen rows of its top within which it starts to charge */
#define TURRET_SEEN_Y (-8)
#define TURRET_START_Y 40
/* The shot leaves this far from the wall and below the turret's top... */
#define TURRET_MUZZLE_X 8
#define TURRET_MUZZLE_Y 11
/* ...and not below this screen row: too near the module by then */
#define TURRET_SHOT_Y_MAX 128
#define TURRET_FLASH_FRAMES 4
/*
 * A charged turret looks ahead only in a frame which has used less than this
 * many raster lines, the look itself takes up to some 150
 */
#define TURRET_LOOK_LINES 130
#define SCORE_TURRET 400

/* Module sprite, position within the playfield */
#define MODULE_SIZE 32
#define MODULE_SCREEN_Y (PLAY_HEIGHT - MODULE_SIZE - 20)

/* Hitbox inside the sprite: the mech's hull without barrels and toe tips */
#define HIT_LEFT 6
#define HIT_RIGHT 25
#define HIT_TOP 5
#define HIT_BOTTOM 25

/* Forward speed, pixels per frame */
#define SPEED_MIN 0x100
#define SPEED_CRUISE 0x200
#define SPEED_MAX 0x400
#define SPEED_STEP 0x18

/* Sideways speed */
#define SIDE_MAX 0x300
#define SIDE_ACCEL 0x80
#define SIDE_BRAKE 0xC0

/* Energy: one unit is drained each frame */
#define ENERGY_MAX 1280
#define ENERGY_CELL 320
#define ENERGY_LOW 320
#define ENERGY_BAR_WIDTH 96

/*
 * An energy cell of the tunnel can be shot: this many hits of any shot level
 * destroy it, for points instead of its energy. It cracks at once and dims
 * halfway.
 */
#define CELL_HITS 6
#define SCORE_CELL 200
/*
 * Shots hit cells only below this line of the screen, in its lower two thirds,
 * and pass those higher up: everybody fires all the time, so a cell lost must
 * be one the player has kept on shooting
 */
#define CELL_SHOT_TOP (PLAY_HEIGHT / 3)
/* The crystal within its tile, what stops a shot, see tools/gen_art.py */
#define CELL_LEFT 2
#define CELL_RIGHT 13
#define CELL_TOP 1
#define CELL_BOTTOM 14
/* Frames of each of the two pictures of the mech short of energy */
#define LOW_FRAME_SHIFT 3

/* In the cavern the flight slows to this, up and down do nothing there */
#define SPEED_ARENA 0x100
#define SPEED_ARENA_STEP 4 /* how gently it slows down */
/* After the fight the cavern narrows and the flight speeds up again */
#define SPEED_EXIT_STEP 8

/* Every crash and running out of energy costs one */
#define LIVES 3
/* Label of the result on the Game Over screen, six characters */
#define RESULT_LABEL "SCORE "

/*
 * Points. Distance counts only for tunnel reached for the first time in the
 * game: SCORE_DISTANCE per 16 px for every whole pixel a frame of speed, so
 * slow, cruise and top speed give about 190, 750 and 3000 points a minute.
 * Drones count every time they are shot down, those which crash or get away
 * not at all.
 */
#define SCORE_COLLECTOR 100
#define SCORE_DARK 300
#define SCORE_FORMATION 500 /* bonus, the same formations as for a capsule */
#define SCORE_DISTANCE 1
/* The bonus number at the place of the last drone; gen_art.py draws it */
#define BONUS_FRAMES 50 /* 1 s */
#define BONUS_HEIGHT 9
#define BONUS_GAP 24    /* its centre above that of the drone or the capsule */

/*
 * The boss fight. The rounds are the bosses beaten so far; up to
 * BOSS_ROUND_MAX each one is harder. Numbers of BULWARK: src/boss.c.
 */
#define BOSS_ROUND_MAX 4
/* Points for the victory, and for each unit of energy left */
#define SCORE_BOSS 5000
#define SCORE_BOSS_ENERGY 2
/*
 * Every second minion shot down leaves an energy cell. After this many groups
 * of minions in one fight, lost lives included, their energy runs out, so that
 * it cannot be drawn out for points forever.
 */
#define BOSS_DROP_GROUPS 22
/* What such a cell gives: more than one of the tunnel */
#define PICKUP_ENERGY 480

#define CRASH_FRAMES 30
/* The sting of Game Over waits for the mech's explosion to die away */
#define OVER_STING_FRAME 30
/* The alarm sounds again while the energy stays low */
#define ALARM_PERIOD 50

/* Shots: pairs from the two barrels, offsets within the module sprite */
#define SHOT_PAIRS 4
#define SHOT_PERIOD 8 /* frames between pairs while fire is held */
#define SHOT_SPEED 7  /* pixels per frame on the screen, above SPEED_MAX */
#define SHOT_WIDTH 4
#define SHOT_LENGTH 10
#define SHOT_LEFT_X 2
#define SHOT_RIGHT_X 26
#define SHOT_MUZZLE_Y 2
#define SPARK_FRAMES 4
/*
 * Shot levels, lowest first: damage of one hit, and whether the shot flies on
 * through drones. A Collector takes 1, a Dark Drone 3. Look: shotgfx.c.
 */
#define SHOT_LEVELS 3
#define SHOT_LEVEL_TABLE { \
	/* power, pierce */ \
	{1, 0}, \
	{2, 0}, \
	{2, 1}, \
}
/* Each pair is one sprite; channels 0-1 are the module, 6-7 stay free */
#define SHOT_SPRITE_CHANNEL 2
/* Holds a flying shot together with the spark of the other one */
#define SHOT_SPRITE_HEIGHT 64

/* The capsule of a formation of at least this many, shot down completely */
#define CAPSULE_MIN_FORMATION 3
#define CAPSULE_FRAMES 250 /* 5 s, at most 255 */
#define CAPSULE_BLINK 50   /* of them at the end */
#define CAPSULE_FALL 192   /* share of the tunnel's speed, of 256 */
#define CAPSULE_SIZE 24    /* kept clear of rock */
#define CAPSULE_SIDE 2     /* sideways pixels per frame */
#define CAPSULE_ENERGY (ENERGY_CELL / 4) /* at the highest level instead */

#endif
