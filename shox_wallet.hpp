#pragma once

#include "ps2/memory.hpp"
#include "shox_cheats.hpp"
#include <charconv>
#include <string_view>

namespace shox_wallet {
// European SLES-51144, CRC 78FFA39F. The real career bank is signed 32 bit.
inline constexpr std::uint32_t address = 0x0035B9E0u;
inline constexpr std::uint32_t full_balance = 999999999u;

// Only the career UI, transaction and prize paths call these functions. Save
// serializers and native career loads always use the original backing store.
inline std::uint32_t read(std::uint32_t addr) {
    return addr == address && shox_cheats::money() ? full_balance : ps2::ld32(addr);
}
inline void write(std::uint32_t addr, std::uint32_t value) {
    if (addr != address || !shox_cheats::money()) ps2::st32(addr, value);
}

// The original wallet view (0x25F198) registers its signed decimal text
// in slot 47. Refresh it when the player toggles the option in that view.
inline void apply(bool enabled) {
    constexpr std::uint32_t buffer = 0x005843D0u + 47u * 64u;
    constexpr std::uint32_t slot = 0x00358900u + 0x174u + 47u * 4u;
    if (ps2::ld32(slot) != buffer) return;
    if (ps2::ld32(0x0024795Cu) != 0xAC82B9E0u ||
        ps2::ld32(0x0025F1A4u) != 0x8C46B9E0u) return;

    char real[16];
    const auto number = static_cast<std::int32_t>(ps2::ld32(address));
    const auto formatted = std::to_chars(real, real + sizeof(real), number);
    const std::string_view original(real, formatted.ptr - real);
    constexpr std::string_view maximum = "999999999";
    const auto previous = enabled ? original : maximum;
    const auto next = enabled ? maximum : original;
    if (previous == next) return;
    for (std::size_t i = 0; i < previous.size(); ++i)
        if (ps2::ld16(buffer + 2 * i) != static_cast<unsigned char>(previous[i])) return;
    if (ps2::ld16(buffer + 2 * previous.size()) != 0) return;
    for (std::size_t i = 0; i < next.size(); ++i)
        ps2::st16(buffer + 2 * i, static_cast<unsigned char>(next[i]));
    ps2::st16(buffer + 2 * next.size(), 0);
}
} // namespace shox_wallet
