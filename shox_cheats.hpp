#pragma once

#include <atomic>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace shox_cheats {

// The UI is the only writer. The EE thread reads these between simulation steps.
struct Settings {
    std::atomic<int> pace{100};
    std::atomic<bool> money{false}, cars{false};
    std::filesystem::path path;

    Settings() {
        if (const char *file = std::getenv("SHOX_CHEATS_FILE")) path = file;
        if (path.empty()) return;
        std::ifstream in(path);
        std::string key;
        int value;
        while (in >> key >> value) {
            if (key == "pace" && valid_pace(value)) pace = value;
            if (key == "money" && (value == 0 || value == 1)) money = value != 0;
            if (key == "cars" && (value == 0 || value == 1)) cars = value != 0;
        }
    }

    static bool valid_pace(int value) {
        return value >= 50 && value <= 100 && value % 5 == 0;
    }

    bool store(int speed, bool cash, bool garage) {
        if (path.empty() || !valid_pace(speed)) return false;
        auto tmp = path;
        tmp += ".tmp";
        std::ofstream out(tmp, std::ios::trunc);
        out << "pace " << speed << "\nmoney " << cash << "\ncars " << garage << '\n';
        out.close();
        if (!out || std::rename(tmp.c_str(), path.c_str()) != 0) {
            std::perror("Shox: writing cheat settings");
            std::remove(tmp.c_str());
            return false;
        }
        pace.store(speed, std::memory_order_relaxed);
        money.store(cash, std::memory_order_relaxed);
        cars.store(garage, std::memory_order_relaxed);
        return true;
    }
};

inline Settings &settings() { static Settings s; return s; }
inline int pace() { return settings().pace.load(std::memory_order_relaxed); }
inline bool money() { return settings().money.load(std::memory_order_relaxed); }
inline bool cars() { return settings().cars.load(std::memory_order_relaxed); }
inline bool set_pace(int v) { return settings().store(v, money(), cars()); }
inline bool set_money(bool v) { return settings().store(pace(), v, cars()); }
inline bool set_cars(bool v) { return settings().store(pace(), money(), v); }

// Rounded IEEE binary32 factors, including an exact 1.0 for stock pace.
inline std::uint32_t pace_bits() {
    constexpr float factors[] = {.50f, .55f, .60f, .65f, .70f, .75f, .80f, .85f, .90f, .95f, 1.f};
    return std::bit_cast<std::uint32_t>(factors[(pace() - 50) / 5]);
}
} // namespace shox_cheats
