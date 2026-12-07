"""Extend the Shoxwave's travel time between course gates (European SLES-51144)."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from garage import block_edit


HELPER = """
// The wave builds up to six timed legs from the track's driving line on its
// stack. The final entry includes the wrap across the start/finish line.
static std::uint32_t shoxwave_step(std::uint32_t step, std::uint32_t wave,
                                   std::uint32_t stack, std::uint32_t last_leg) {
    if (!shox_cheats::zones()) return step;
    const auto leg = ps2::ld32(wave + 0x3d4);
    if (last_leg >= 6 || leg > last_leg) return step;
    const auto leg_times = ps2::ld32(stack + 0x164);
    const float duration = std::bit_cast<float>(ps2::ld32(leg_times + 4 * leg));
    const float cruise = std::bit_cast<float>(ps2::ld32(wave + 0x3e0));
    if (!(duration > 0 && cruise > 0)) return step;
    // The original cruise time is duration / cruise. The scripted boost
    // keeps its duration; scale both ordinary and boosted forward movement.
    const float ratio = duration / (duration + 5.0f * cruise);
    return std::bit_cast<std::uint32_t>(std::bit_cast<float>(step) * ratio);
}
"""


def install(directory):
    edits = (
        ("0024", "00193E14", "c.f[1] = ld32((c.r[20].w[0] + 1000u));"),
        ("0025", "001942F4", "c.f[0] = fp::ee::mul(c.fcr31, c.f[0], c.f[23]);"),
    )
    outputs = {}
    for unit, label, line in edits:
        path = directory / f"unit_{unit}.cpp"
        source = path.read_text()
        if HELPER not in source:
            marker = "using namespace ps2;"
            if source.count(marker) != 1 or '#include "shox_cheats.hpp"' not in source:
                raise ValueError(f"Expected the zone-time overlay in {path}")
            source = source.replace(marker, marker + "\n" + HELPER)
        hook = "c.f[0] = shoxwave_step(c.f[0], c.r[20].w[0], c.r[29].w[0], c.r[30].w[0]);"
        outputs[path] = block_edit(source, label, line, hook + "\n    " + line)
    for path, source in outputs.items():
        if source != path.read_text():
            path.write_text(source)


if __name__ == "__main__":
    install(Path(sys.argv[1]))
