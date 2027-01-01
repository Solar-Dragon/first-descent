#!/bin/sh
# Host tests of the pause, Amika's messages, the tunnel generator, the enemies, the capsule, the score, the boss, the gates
# the worlds and the energy cells, run side by side; a number sets the seeds.
set -e
cd "$(dirname "$0")"
FLAGS="-std=c11 -O2 -Wall -Wextra"
ENEMIES="../src/veridie.c ../src/tunnel.c ../src/wave.c ../src/enemy.c ../src/capsule.c ../src/score.c ../src/pickup.c"
BOSS="../src/boss.c ../src/veridie.c ../src/tunnel.c ../src/arena.c ../src/wave.c ../src/enemy.c ../src/capsule.c ../src/score.c ../src/pickup.c"
TURRET="../src/turret.c ../src/mapdirty.c"
GATE="../src/gate.c $TURRET ../src/shot.c ../src/world.c $BOSS"
WORLD="../src/worlds.c $GATE"
OUT=$PWD/../build/test-logs
rm -rf "$OUT"
mkdir -p "$OUT"
trap 'rm -rf "$OUT"' EXIT

run() {
	name=$1
	shift
	(gcc $FLAGS $STUB -o $name $name.c $SOURCES && ./$name "$@") >"$OUT/$name" 2>&1
}

# The table of best results takes no time: on its own, ahead of the others
SOURCES="../src/scores.c ../src/nameentry.c" run test_scores || { cat "$OUT/test_scores"; exit 1; }
cat "$OUT/test_scores"
SOURCES=../src/lzss.c run test_lzss || { cat "$OUT/test_lzss"; exit 1; }
cat "$OUT/test_lzss"
# The pause and Amika's messages neither
SOURCES=../src/pause.c run test_pause || { cat "$OUT/test_pause"; exit 1; }
cat "$OUT/test_pause"
SOURCES=../src/amika.c run test_amika || { cat "$OUT/test_amika"; exit 1; }
cat "$OUT/test_amika"
STUB=-Istub SOURCES="../src/story.c ../src/unpack.c" run test_story || { cat "$OUT/test_story"; exit 1; }
cat "$OUT/test_story"

SOURCES="../src/tunnel.c ../src/veridie.c" run test_tunnel "$@" & tunnel=$!
SOURCES=$ENEMIES run test_waves "$@" & waves=$!
SOURCES=$ENEMIES run test_capsule "$@" & capsule=$!
# One run for each boss
(gcc $FLAGS -o test_boss test_boss.c $BOSS) >"$OUT/test_boss" 2>&1 || { cat "$OUT/test_boss"; exit 1; }
./test_boss 0 >"$OUT/test_boss" 2>&1 & boss=$!
./test_boss 1 >"$OUT/test_boss1" 2>&1 & boss1=$!
./test_boss 2 >"$OUT/test_boss2" 2>&1 & boss2=$!
STUB=-Istub SOURCES=$GATE run test_gate "$@" & gate=$!
STUB=-Istub SOURCES=$WORLD run test_world & world=$!
STUB=-Istub SOURCES=$WORLD run test_cells "$@" & cells=$!
STUB=-Istub SOURCES=$GATE run test_turret "$@" & turret=$!
status=0
wait $tunnel || status=1
wait $waves || status=1
wait $capsule || status=1
wait $boss || status=1
wait $boss1 || status=1
wait $boss2 || status=1
wait $gate || status=1
wait $world || status=1
wait $cells || status=1
wait $turret || status=1
cat "$OUT/test_tunnel" "$OUT/test_waves" "$OUT/test_capsule" "$OUT/test_boss" "$OUT/test_boss1" \
	"$OUT/test_boss2" "$OUT/test_gate" \
	"$OUT/test_world" "$OUT/test_cells" "$OUT/test_turret"
exit $status
