cmake_minimum_required(VERSION 3.14)
project(first-descent C)

if(NOT AMIGA)
	message(SEND_ERROR "This project only compiles for Amiga")
endif()

option(AUTOPILOT "Unattended test build which flies by itself" OFF)

# ACE settings: AGA, vertical scrolling only
set(ACE_USE_AGA_FEATURES ON CACHE BOOL "" FORCE)
set(ACE_SCROLLBUFFER_ENABLE_SCROLL_X OFF CACHE BOOL "" FORCE)
set(ACE_SCROLLBUFFER_X_MARGIN_SIZE 0 CACHE STRING "" FORCE)
set(ACE_SCROLLBUFFER_POT_BITMAP_HEIGHT OFF CACHE BOOL "" FORCE)
# The toolchain is configured for the 68000, which picks startup code and C
# library that run everywhere; those of the 68020 crash a 68000 before main().
# The game and ACE themselves are compiled for the 68020.
add_compile_options(-m68020)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -DAMIGA -Wall -Wextra -fomit-frame-pointer")

# The map holds the tunnel's 255 pictures and those of the gates: more than the
# byte ACE takes for a tile by default. The define reaches ACE and the game.
set(ACE_TILEBUFFER_TILE_TYPE UWORD CACHE STRING "" FORCE)

# The ACE submodule; build.sh points elsewhere when ACE_DIR is set
set(ACE_PATH ${CMAKE_CURRENT_LIST_DIR}/ACE CACHE PATH "Sources of ACE")
add_subdirectory(${ACE_PATH} ace)

file(GLOB SOURCES ${CMAKE_CURRENT_LIST_DIR}/src/*.c)
add_executable(first-descent ${SOURCES})
target_link_libraries(first-descent ace)
# main.c checks the machine, so it must run on any Amiga
set_source_files_properties(src/main.c PROPERTIES COMPILE_OPTIONS -m68000)
# The table of best results runs outside play: small, for the floppy's sake
set_source_files_properties(
	src/hiscore.c src/nameentry.c src/scorefile.c src/scores.c src/story.c src/storygfx.c src/textgfx.c src/unpack.c
	PROPERTIES COMPILE_OPTIONS -Os
)
if(AUTOPILOT)
	target_compile_definitions(first-descent PRIVATE AUTOPILOT)
endif()

set(RES_DIR ${CMAKE_CURRENT_LIST_DIR}/res)
set(DATA_DIR ${CMAKE_CURRENT_BINARY_DIR}/data)
set(GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/gen)
file(MAKE_DIRECTORY ${DATA_DIR} ${GEN_DIR})

# The three looks of the tunnel, 16 colours each
foreach(look tiles mines hive)
	convertPalette(first-descent ${RES_DIR}/${look}.gpl ${DATA_DIR}/${look}.plt AGA_COLORS)
	convertBitmaps(
		TARGET first-descent PALETTE ${RES_DIR}/${look}.gpl INTERLEAVED
		SOURCES ${RES_DIR}/${look}.png
		DESTINATIONS ${DATA_DIR}/${look}.bm
	)
endforeach()
convertPalette(first-descent ${RES_DIR}/drones.gpl ${DATA_DIR}/drones.plt AGA_COLORS)
convertPalette(first-descent ${RES_DIR}/module.gpl ${DATA_DIR}/module.plt AGA_COLORS)
# The HUD is shown with the drones' colours, see src/display.c
convertBitmaps(
	TARGET first-descent PALETTE ${RES_DIR}/drones.gpl INTERLEAVED
	SOURCES ${RES_DIR}/hud.png ${RES_DIR}/drones.png
	DESTINATIONS ${DATA_DIR}/hud.bm ${DATA_DIR}/drones.bm
)
# The bosses, in the drones' playfield: what they share, then each one's sheet
# and its layout
convertBitmaps(
	TARGET first-descent PALETTE ${RES_DIR}/drones.gpl INTERLEAVED
	SOURCES ${RES_DIR}/flame.png ${RES_DIR}/boss_ui.png ${RES_DIR}/boom.png
	DESTINATIONS ${DATA_DIR}/flame.bm ${DATA_DIR}/boss_ui.bm ${DATA_DIR}/boom.bm
)
foreach(boss bulwark matriarch mantis)
	convertBitmaps(
		TARGET first-descent PALETTE ${RES_DIR}/drones.gpl INTERLEAVED
		SOURCES ${RES_DIR}/${boss}.png
		DESTINATIONS ${DATA_DIR}/${boss}.bm
	)
	configure_file(${RES_DIR}/${boss}.lay ${DATA_DIR}/${boss}.lay COPYONLY)
endforeach()

# The title picture, 256 colours of its own
convertPalette(first-descent ${RES_DIR}/title.gpl ${DATA_DIR}/title.plt AGA_COLORS)
convertBitmaps(
	TARGET first-descent PALETTE ${RES_DIR}/title.gpl INTERLEAVED
	SOURCES ${RES_DIR}/title.png ${RES_DIR}/title_fire.png
	DESTINATIONS ${DATA_DIR}/title.bm ${DATA_DIR}/title_fire.bm
)

# The Game Over picture, likewise
convertPalette(first-descent ${RES_DIR}/gameover.gpl ${DATA_DIR}/gameover.plt AGA_COLORS)
convertBitmaps(
	TARGET first-descent PALETTE ${RES_DIR}/gameover.gpl INTERLEAVED
	SOURCES ${RES_DIR}/gameover.png ${RES_DIR}/gameover_fire.png
	DESTINATIONS ${DATA_DIR}/gameover.bm ${DATA_DIR}/gameover_fire.bm
)

# Sound effects, see tools/gen_sfx.py
file(MAKE_DIRECTORY ${DATA_DIR}/sfx)
foreach(sound
	shot1 shot2 shot3 hit boom1 boom2 mech_boom cell capsule bonus charge
	dark_shot low_energy start game_over
	boss_warning bounce core_hit flame boss_boom checkpoint
)
	convertAudio(
		TARGET first-descent PTPLAYER STRICT
		SOURCE ${RES_DIR}/sfx/${sound}.wav
		DESTINATION ${DATA_DIR}/sfx/${sound}.sfx
	)
endforeach()

# The pictures of the story, 32 colours each
foreach(story RANGE 1 4)
	convertPalette(first-descent ${RES_DIR}/story${story}.gpl ${DATA_DIR}/story${story}.plt AGA_COLORS)
	# The picture itself is packed by tools/gen_art.py, see src/unpack.h
	configure_file(${RES_DIR}/story${story}.pk ${DATA_DIR}/story${story}.pk COPYONLY)
endforeach()

# The songs and their instruments, see tools/music/gen_music.py
foreach(file title.mod flight.mod music.samplepack)
	configure_file(${RES_DIR}/music/${file} ${DATA_DIR}/music/${file} COPYONLY)
endforeach()

# The module sheet has seven 32x44 frames; each becomes an attached sprite pair.
foreach(frame RANGE 6)
	math(EXPR y "44 * ${frame}")
	extractBitmaps(
		TARGET first-descent SOURCE ${RES_DIR}/module.png
		DESTINATIONS ${GEN_DIR}/module${frame}.png 0 ${y} 32 44
	)
	convertSprite(
		TARGET first-descent PALETTE ${RES_DIR}/module.gpl
		SOURCE ${GEN_DIR}/module${frame}.png
		ATTACHED PAD
		LO ${DATA_DIR}/module${frame}_lo.bm
		HI ${DATA_DIR}/module${frame}_hi.bm
	)
endforeach()

# The files are read from one disk file, data.pak beside the program, packed with
# ACE's pak_tool (LZSS); tools/data_order.txt keeps them in the order of loading.
# Every build, so that no change of a file is missed.
get_filename_component(ACE_ROOT ${ACE_PATH} ABSOLUTE)
add_custom_target(datapak ALL
	COMMAND ${ACE_ROOT}/tools/bin/pak_tool ${DATA_DIR} ${CMAKE_CURRENT_BINARY_DIR}/data.pak
		-c -r ${CMAKE_CURRENT_LIST_DIR}/tools/data_order.txt
)
add_dependencies(datapak first-descent)
