"""Apply Shox EU's per-opponent pace adjustment after EE translation."""
import sys
from pathlib import Path

def install(unit):
    source = unit.read_text()
    # Both reads are branch delay slots. The guest has already tested whether
    # the current driver is CPU-controlled, including after a driver change.
    read = "c.f[20] = ld32((c.r[16].w[0] + 400u));"
    multiply = " if (t) c.f[20] = fp::ee::mul(c.fcr31, c.f[20], {});"
    current = read + " if (t) { const auto factor = shox_cheats::pace_bits(); if (factor != 0x3f800000u) c.f[20] = fp::ee::mul(c.fcr31, c.f[20], factor); }"
    for destination in ("L_0012A790", "L_0012AA28"):
        tail = "  if (t) { goto " + destination + "; }"
        before = "const bool t = c.r[2].d[0] == 0ull; "
        original = before + read + tail
        adjusted = before + current + tail
        if source.count(adjusted) == 1:
            continue
        candidates = [original] + [
            before + read + multiply.format(word) + tail
            for word in ("0x3f4ccccdu", "0x3f666666u")
        ]
        matches = [x for x in candidates if source.count(x) == 1]
        if len(matches) != 1:
            raise ValueError("Unrecognized AI pace calculation at " + destination)
        source = source.replace(matches[0], adjusted)
    if '#include "shox_cheats.hpp"' not in source:
        source = '#include "shox_cheats.hpp"\n' + source
    if unit.read_text() != source:
        unit.write_text(source)

if __name__ == "__main__":
    install(Path(sys.argv[1]))
