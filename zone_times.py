"""Extend the medal deadlines at their read sites in the SLES-51144 translation."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from garage import block_edit


# These basic blocks read 20-byte sections.txt rows. Offsets 8, 12 and 16
# hold the gold, silver and bronze limits in milliseconds.
READS = {
    "0024": {
        "001932BC": (2, (16, 12, 8)),  # HUD thresholds
        "00193448": (3, (16, 8)),      # countdown and medal colour
        "001934BC": (3, (12,)),
        "001934E0": (2, (16,)),        # remaining percentage
        "00193550": (2, (16,)),        # time left at the exit
        "001935E0": (4, (16, 8)),      # final medal
        "00193630": (4, (12,)),
    },
    "0025": {"00194E10": (3, (16, 8, 12))},  # payout
}


def install(directory):
    outputs = {}
    for unit, blocks in READS.items():
        path = directory / f"unit_{unit}.cpp"
        source = path.read_text()
        for label, (register, offsets) in blocks.items():
            for offset in offsets:
                read = f"ld32((c.r[{register}].w[0] + {offset}u))"
                source = block_edit(source, label, read, f"shox_cheats::zone_deadline({read})")
        if unit == "0024":
            # A pause toggle can make an expired, unfinished zone eligible again.
            # Here the native exit path already checked positive remaining time.
            original = "set32(c.r[2], ld32((c.r[19].w[0])));"
            source = block_edit(source, "001935E0", original,
                                "if (shox_cheats::zones()) st32(c.r[19].w[0], 0u);\n    " + original)
        if '#include "shox_cheats.hpp"' not in source:
            source = '#include "shox_cheats.hpp"\n' + source
        outputs[path] = source
    for path, source in outputs.items():
        if path.read_text() != source:
            path.write_text(source)


if __name__ == "__main__":
    install(Path(sys.argv[1]))

