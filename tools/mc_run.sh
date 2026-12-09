#!/usr/bin/env bash
# Runs the Monte Carlo playtest experiments (test/montecarlo.cpp) in parallel
# and writes build/mc/report.md and report.json (tools/mc_report.py).
#
#   tools/mc_run.sh              full set (a few minutes on 4 cores)
#   RUNS=200 tools/mc_run.sh     quicker, smaller samples
#
# Variants are builds of the game code with tuning knobs (config.h TUNE_*,
# boss.h BOSS_STAGGER) set by -D; "base" is the game as it ships.
# Output files are named EXPERIMENT__VARIANT__BOT__BUILD__POLICY.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$ROOT/build/mc
BIN=$OUT/bin
RUNS=${RUNS:-1000}
JOBS=${JOBS:-$(nproc)}
G=$ROOT/Emberdeep
SRC="$G/dungeon.cpp $G/game.cpp $G/hero.cpp $G/enemies.cpp $G/boss.cpp $ROOT/test/stub_feedback.cpp $ROOT/test/montecarlo.cpp"

mkdir -p "$OUT" "$BIN"
rm -f "$OUT"/*.csv

# Variants: name and compiler flags.
declare -A VARIANT=(
  [base]=""
  [old]="-DTUNE_ENEMY_HP=200 -DTUNE_BOSS_HP=200 -DTUNE_EXTRA_ENEMIES=-2 -DMAX_ENEMIES=8 -DTUNE_ENEMY_DMG=133"
  [fewer1]="-DTUNE_EXTRA_ENEMIES=-1"
  [more1]="-DTUNE_EXTRA_ENEMIES=1"
  [more2]="-DTUNE_EXTRA_ENEMIES=2"
  [cap8]="-DMAX_ENEMIES=8"
  [dmg75]="-DTUNE_ENEMY_DMG=75"
  [dmg133]="-DTUNE_ENEMY_DMG=133"
  [boss150]="-DTUNE_BOSS_HP=150"
  [stagger150]="-DBOSS_STAGGER=150"
)
for v in "${!VARIANT[@]}"; do
  ${CXX:-g++} -std=c++11 -O2 ${VARIANT[$v]} $SRC -o "$BIN/mc_$v" &
done
wait

{
  # A: the difficulty curve per bot, as shipped and as the previous build
  # (enemies and Warden at double HP, one fewer enemy per room, 8 at most).
  for v in base old; do
    for bot in novice average expert; do
      echo "$BIN/mc_$v --runs $RUNS --bot $bot --out $OUT/A__${v}__${bot}__even__clear"
    done
  done
  # B: how many enemies, and how hard they hit (average bot).
  for v in fewer1 more1 more2 cap8 dmg75 dmg133; do
    echo "$BIN/mc_$v --runs $RUNS --bot average --out $OUT/B__${v}__average__even__clear"
  done
  # C: stat builds (average bot).
  for b in even str dex vit grd tank bruiser nodex random; do
    echo "$BIN/mc_base --runs $RUNS --bot average --build $b --out $OUT/C__base__average__${b}__clear"
  done
  # D: rush to the boss instead of clearing every room.
  echo "$BIN/mc_base --runs $RUNS --bot average --rush --out $OUT/D__base__average__even__rush"
  # E: the Warden: more HP, or a longer daze.
  for v in boss150 stagger150; do
    echo "$BIN/mc_$v --runs $RUNS --bot average --out $OUT/E__${v}__average__even__clear"
  done
  # F: maps and pacing: an unkillable expert, 20 dungeons.
  echo "$BIN/mc_base --runs $(( RUNS / 2 )) --bot expert --immortal --max-depth 20 --out $OUT/F__base__expert__even__immortal"
} | xargs -P "$JOBS" -I{} sh -c "{}"

python3 "$ROOT/tools/mc_report.py" "$OUT"
python3 "$ROOT/tools/mc_dashboard.py" "$OUT"
