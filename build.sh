#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 1 || ! -f $1 ]]; then
    echo 'Usage: ./build.sh "/path/to/Shox (Europe).cue"  (.iso and .bin also work)' >&2
    exit 2
fi
disc=$(realpath -- "$1")
cd -- "$(dirname -- "$0")"
root=$PWD
mkdir -p .build
exec 9>.build/build.lock
flock -n 9 || { echo 'Another Shox build is active here.' >&2; exit 1; }

checkout() {
    local dir=$1 url=$2 rev=$3
    if [[ ! -d "$dir/.git" ]]; then
        git clone --no-checkout "$url" "$dir"
        git -C "$dir" checkout --detach "$rev"
    fi
    [[ $(git -C "$dir" rev-parse HEAD) == "$rev" ]] || { echo "Unexpected revision in $dir" >&2; return 1; }
}
apply_overlay() {
    local tree=$1 patch=$2
    if git -C "$tree" apply --reverse --check "$patch" 2>/dev/null; then return; fi
    git -C "$tree" apply --check "$patch"
    git -C "$tree" apply "$patch"
}
checkout recomp https://github.com/exoteric33/ps2-native-recomp.git 119179593a43ce7b003f2808dcfa5ac9de4587ac
work=$(mktemp -d "$root/.build/disc.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
python3 -I recomp/scripts/disc.py iso "$disc" "$work/disc.iso"
python3 -I recomp/scripts/disc.py extract "$work/disc.iso" "$work" SYSTEM.CNF SLES_511.44 >/dev/null
grep -Fqi 'SLES_511.44' "$work/SYSTEM.CNF" &&
    [[ -f "$work/SLES_511.44" && $(python3 -I recomp/scripts/pnach.py crc "$work/SLES_511.44") == 78FFA39F ]] || {
    echo 'Expected the European PS2 disc SLES-51144, executable CRC 78FFA39F.' >&2
    exit 1
}
checkout parallel-gs https://github.com/Arntzen-Software/parallel-gs.git cc6184af7e0c03da603045ca371ffa5dae9b0655
git -C parallel-gs submodule update --init --recursive --depth 1
# Upgrade an existing checkout with the previous zone-only menu caption.
if grep -Fq 'Shox Zones +5s   < ' recomp/host/quickmenu.cpp; then
    sed 's/Zones \& Shoxwave +5s/Shox Zones +5s/g' "$root/patches/zone-time-menu.patch" > "$work/previous-zone-menu.patch"
    git -C recomp apply --reverse "$work/previous-zone-menu.patch"
fi
apply_overlay recomp "$root/patches/recomp.patch"
apply_overlay recomp "$root/patches/autosave.patch"
apply_overlay recomp "$root/patches/cheats-menu.patch"
apply_overlay recomp "$root/patches/cheats-wallet.patch"
apply_overlay recomp "$root/patches/dynamic-rank.patch"
apply_overlay recomp "$root/patches/zone-time-menu.patch"
apply_overlay parallel-gs "$root/patches/renderer-1080p.patch"
install -m644 gs-shox/shox_gs.hpp recomp/runtime/src/gs/
install -m644 shox_cheats.hpp recomp/runtime/include/
install -m644 shox_rank.hpp recomp/runtime/include/
install -m644 shox_wallet.hpp recomp/runtime/include/
install -m644 gs-shox/shox1080_spv.hpp parallel-gs/gs/
install -m644 gs-shox/shox1080.frag parallel-gs/gs/shaders/

pnach=SLES-51144_78FFA39F.pnach
curl --fail --location --silent --show-error --retry 3 "https://raw.githubusercontent.com/PCSX2/pcsx2_patches/9da5986f561469f12616b52c0afdfb577aba4f0d/patches/$pnach" -o "$work/$pnach"
echo "84049151b3c878194921a7ae310f72aa54d3c3c119731a193c5d7fd8db39e8dc  $work/$pnach" | sha256sum --check --status
mkdir -p recomp/games/shox gs-shox/lib save
mv -f -- "$work/disc.iso" recomp/games/shox/disc.iso
cmake -G Ninja -S gs-shox -B gs-shox/build -DCMAKE_BUILD_TYPE=Release -DGRANITE_POSITION_INDEPENDENT=ON
cmake --build gs-shox/build --target shoxgs --parallel "${PS2_JOBS:-4}"
install -m755 gs-shox/build/libshoxgs.so gs-shox/lib/libshoxgs.so
# The discovery runs record vector programs from the user's own disc.
export PS2_JOBS=${PS2_JOBS:-4}
cd recomp
PS2_GS=cpu bash scripts/port.sh shox "$root/recomp/games/shox/disc.iso" --native-only --pnach "$work/$pnach" --pnach-section 'Widescreen 16:9' --widescreen --frames 1800 --rounds 2
python3 -I "$root/rival_speed.py" generated/shox/unit_000A.cpp
python3 -I "$root/garage.py" generated/shox
python3 -I "$root/zone_times.py" generated/shox
python3 -I "$root/shoxwave.py" generated/shox
python3 -I "$root/wallet.py" generated/shox
# port.sh caches a separate runtime archive. Rebuild its dependencies as
# well when updating an existing build after changing a wallet header.
runtime_lib=$(sed -n 's/^PS2_RUNTIME_LIB:FILEPATH=//p' build/native-shox/CMakeCache.txt)
if [[ -n "$runtime_lib" ]]; then
    cmake --build "$(dirname -- "$runtime_lib")" --target ps2runtime --parallel "$PS2_JOBS"
fi
cmake --build build/native-shox --target ps2run --parallel "$PS2_JOBS"
echo "Ready: $root/jogar.sh"
