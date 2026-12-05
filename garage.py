"""Install reversible garage views in the SLES-51144 generated translation."""

import argparse
from pathlib import Path
import re


HELPERS = """
// SLES-51144. The career garage and the temporary multiplayer garage use
// different values for ownership. Leave both backing arrays untouched.
static inline std::uint8_t shox_garage_byte(std::uint32_t address) {
    if (!shox_cheats::cars()) return ps2::ld8(address);
    std::uint32_t slot = address - 0x35B9AFu;
    std::uint8_t owned = 2;
    if (slot >= 49) {
        slot = address - 0x58A1DFu;
        if (slot >= 49) return ps2::ld8(address);
        owned = 3;
    }
    switch (slot) {
    // Unpopulated NONE records in the vehicle descriptor table.
    case 6: case 8: case 10: case 18: case 20: case 23:
    case 31: case 34: case 35:
        return 0;
    default:
        return owned;
    }
}

static inline bool shox_owned_car_screen(std::uint32_t mode) {
    // Keep starter purchases and gamble challenges on the real garage.
    return mode == 0x21 || mode == 0x35;
}

static inline std::uint8_t shox_select_car_byte(std::uint32_t address, std::uint32_t mode) {
    return shox_owned_car_screen(mode) ? shox_garage_byte(address) : ps2::ld8(address);
}
"""


def read(register, offset=""):
    return f"ld8((c.r[{register}].w[0]{offset}))"


def block_edit(source, label, original, replacement):
    pattern = rf"^L_{label}:\n.*?(?=^L_[0-9A-F]+:|\Z)"
    match = re.search(pattern, source, re.M | re.S)
    if not match:
        raise ValueError(f"Missing guest PC {label}")
    block = match.group()
    if block.count(replacement) == 1:
        return source
    if block.count(original) != 1:
        raise ValueError(f"Unexpected translation at guest PC {label}")
    return source[:match.start()] + block.replace(original, replacement) + source[match.end():]


def patch(directory):
    count_read = read(2)
    predicate = read(5, " + 23u")
    carousel = read(2, " + 23u")
    select = read(18)
    first_limit = "c.r[22].d[0] = c.r[9].d[0] + 0ull;"
    edits = {
        "unit_0052.cpp": [
            (label, count_read, count_read.replace("ld8", "shox_garage_byte"))
            for label in ("00249370", "00249450")
        ] + [
            # The multiplayer initializer must copy genuine ownership only.
            ("002494D0", predicate,
             "(c.r[31].w[0] == 0x257C28u ? " + predicate + " : "
             + predicate.replace("ld8", "shox_garage_byte") + ")"),
        ],
        "unit_0056.cpp": [
            ("0025A630", first_limit, first_limit
             + "\n    if (shox_cheats::cars() && shox_owned_car_screen(ld32(c.r[29].w[0] + 64u))"
             + " && c.r[9].w[0] == 48u && (c.r[8].w[0] == 0u || c.r[8].w[0] == 36u))"
             + " c.r[22].d[0] = 49u;"),
            ("0025A7A4", carousel, "shox_select_car_byte(c.r[2].w[0] + 23u, ld32(c.r[29].w[0] + 64u))"),
            ("0025AD30", count_read, count_read.replace("ld8", "shox_garage_byte")),
            ("0025AFE8", select, "shox_select_car_byte(c.r[18].w[0], c.r[16].w[0])"),
            ("0025B898", read(8), read(8).replace("ld8", "shox_garage_byte")),
        ],
    }
    results = []
    for name, changes in edits.items():
        path = directory / name
        original = path.read_text(encoding="utf-8")
        source = original
        if '#include "shox_cheats.hpp"' not in source:
            anchor = '#include "units.hpp"'
            if source.count(anchor) != 1:
                raise ValueError(f"Unexpected includes in {name}")
            source = source.replace(anchor, anchor + '\n#include "shox_cheats.hpp"')
        if HELPERS not in source:
            anchor = "using namespace ps2;"
            if source.count(anchor) != 1:
                raise ValueError(f"Unexpected namespace in {name}")
            source = source.replace(anchor, anchor + "\n" + HELPERS)
        for change in changes:
            source = block_edit(source, *change)
        if source != original:
            results.append((path, source))
    for path, source in results:
        path.write_text(source, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    patch(parser.parse_args().directory)
