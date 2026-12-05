#pragma once

#include "ps2/memory.hpp"
#include <charconv>

namespace shox_wallet {
// SLES-51144, executable CRC 78FFA39F. The original setpts command at
// 0x24795C stores the career's 32-bit miNumPoints at 0x0035B9E0. The
// garage uses a signed decimal formatter. Nine nines fit in that field.
inline constexpr std::uint32_t address = 0x0035B9E0u;
inline constexpr std::uint32_t full_balance = 999999999u;

// The original wallet view (0x25F198) assigns its own signed-decimal
// text to slot 47. Each slot holds 32 UTF-16 code units. Only refresh it
// if its registered pointer and entire text still describe the old balance.
inline void refresh_wallet_text(std::uint32_t previous) {
    constexpr std::uint32_t buffer = 0x005843D0u + 47u * 64u;
    constexpr std::uint32_t slot = 0x00358900u + 0x174u + 47u * 4u;
    if (ps2::ld32(slot) != buffer) return;
    char decimal[16];
    auto formatted = std::to_chars(decimal, decimal + sizeof(decimal),
                                   static_cast<std::int32_t>(previous));
    std::uint32_t end = buffer;
    for (const char *p = decimal; p != formatted.ptr; ++p, end += 2)
        if (ps2::ld16(end) != static_cast<unsigned char>(*p)) return;
    if (ps2::ld16(end) != 0) return;
    constexpr char full_text[] = "999999999";
    for (std::uint32_t i = 0; i < sizeof(full_text); ++i)
        ps2::st16(buffer + i * 2, static_cast<unsigned char>(full_text[i]));
}

// Call on the EE thread at a frame boundary, including after snapshot loads.
inline void apply(bool enabled) {
    if (!enabled) return;
    if (ps2::ld32(0x0024795Cu) != 0xAC82B9E0u ||
        ps2::ld32(0x0025F1A4u) != 0x8C46B9E0u) return;
    const std::uint32_t previous = ps2::ld32(address);
    if (previous != full_balance) {
        ps2::st32(address, full_balance);
        refresh_wallet_text(previous);
    }
}
}  // namespace shox_wallet
