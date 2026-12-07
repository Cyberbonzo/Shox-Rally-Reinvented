#pragma once

#include "ps2/memory.hpp"
#include "shox_cheats.hpp"
#include <algorithm>

namespace shox_rank {
// SLES-51144, CRC 78FFA39F. The HUD gets the one-based position from
// 0x130918. Use the same per-car standing and the HUD clock in milliseconds.
constexpr std::uint32_t ai_world = 0x002e02a0;
constexpr std::uint32_t hud = 0x00527da0;
constexpr std::uint32_t car_stride = 0x1b0;

struct Interval {
    static constexpr int interval_ms = 5000;
    int percent = 100;
    int previous_ms = -1;
    int accumulated_ms = 0;
    bool leading = false;

    void sample(int ms, bool first) {
        if (previous_ms < 0 || ms < previous_ms || ms - previous_ms > 1000) {
            *this = {};
            leading = first;
        } else if (leading != first) {
            accumulated_ms = 0;
            leading = first;
        } else {
            accumulated_ms += ms - previous_ms;
            if (accumulated_ms >= interval_ms) {
                percent = std::clamp(percent + (first ? 1 : -1), 50, 150);
                accumulated_ms -= interval_ms;
            }
        }
        previous_ms = ms;
    }
};

inline void tick() {
    static Interval run;
    static unsigned generation = 0;
    if (!shox_cheats::dynamic()) return;
    auto &settings = shox_cheats::settings();
    const unsigned current = settings.generation.load();
    if (generation != current) {
        run = {};
        generation = current;
    }
    const int before = run.percent;
    // Single-player competitive race. A solo event or post-finish screen
    // can retain the last clock/standing even after the drivers are removed.
    const int ms = static_cast<int>(ps2::ld32(hud + 0xba0));
    int place = 0;
    const unsigned humans = ps2::ld8(0x0035b987);
    const unsigned rivals = ps2::ld8(0x0035b988);
    if (humans == 1 && rivals >= 1 && rivals <= 5 && ms > 0 &&
        ps2::ld32(hud + 0xb9c) == 0x4507a0 && ps2::ld32(ai_world + 0x1ed28)) {
        for (unsigned car = 0; car < humans + rivals; ++car) {
            const auto entry = ai_world + car * car_stride;
            if (ps2::ld32(entry + 0x12d0) != 1 || ps2::ld32(hud + 0xbc4 + 4 * car)) continue;
            const auto zero_based = ps2::ld32(entry + 0x12dc);
            if (zero_based < humans + rivals) place = static_cast<int>(zero_based + 1);
            break;
        }
    }
    if (place) run.sample(ms, place == 1);
    else run = {};
    settings.dynamic_percent.store(run.percent, std::memory_order_relaxed);
    static const bool trace = std::getenv("SHOX_RANK_TRACE") != nullptr;
    if (trace && before != run.percent)
        std::fprintf(stderr, "[rank] race_ms=%d position=%d opponent_pace=%d%%\n", ms, place, run.percent);
}
} // namespace shox_rank
