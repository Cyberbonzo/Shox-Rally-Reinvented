#!/usr/bin/env bash
set -eu
cd -- "$(dirname -- "$0")/recomp"
export SHOX_GS_LIBRARY="$PWD/../gs-shox/lib/libshoxgs.so"
export PS2_GS=cpu
export PS2_DEPTH_TRIP=0
export SHOX_PEDALS=1
export SHOX_SSAA=8
export SHOX_HD=1
export SHOX_FULLHD=1
mkdir -p ../save
export SHOX_CHEATS_FILE="$PWD/../save/cheats.ini"
exec 9>../save/session.lock
flock -n 9 || { echo "Shox is already using this save folder." >&2; exit 1; }
export SHOX_AUTOSAVE=1
exec ./build/native-shox/ps2run games/shox/patched/SLES_511.44 --disc games/shox/disc.iso --window --fullscreen --widescreen --patches games/shox/patches.txt --game-dir games/shox --memcard ../save/shox.ps2 "$@"
