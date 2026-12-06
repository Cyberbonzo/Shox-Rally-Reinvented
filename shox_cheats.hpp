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
    std::atomic<bool> zone_time{false};
    std::atomic<bool> dynamic{false};
    std::atomic<unsigned> generation{0};
    std::atomic<int> dynamic_percent{100};
    std::filesystem::path path;

    Settings() {
        if (const char *file = std::getenv("SHOX_CHEATS_FILE")) path = file;
        if (path.empty()) return;
        std::ifstream in(path);
        std::string key;
        int value;
        while (in >> key >> value) {
            if (key == "pace" && valid_pace(value)) pace = value;
            if (key == "dynamic" && (value == 0 || value == 1)) dynamic = value != 0;
            if (key == "zone_time" && (value == 0 || value == 1)) zone_time = value != 0;
            if (key == "money" && (value == 0 || value == 1)) money = value != 0;
            if (key == "cars" && (value == 0 || value == 1)) cars = value != 0;
        }
    }

    static bool valid_pace(int value) {
        return value >= 50 && value <= 100 && value % 5 == 0;
    }

    bool store(int speed, bool cash, bool garage, bool adaptive, bool extra_time) {
        if (path.empty() || !valid_pace(speed)) return false;
        auto tmp = path;
        tmp += ".tmp";
        std::ofstream out(tmp, std::ios::trunc);
        out << "pace " << speed << "\nmoney " << cash << "\ncars " << garage << "\ndynamic " << adaptive << "\nzone_time " << extra_time << '\n';
        out.close();
        if (!out || std::rename(tmp.c_str(), path.c_str()) != 0) {
            std::perror("Shox: writing cheat settings");
            std::remove(tmp.c_str());
            return false;
        }
        pace.store(speed, std::memory_order_relaxed);
        money.store(cash, std::memory_order_relaxed);
        cars.store(garage, std::memory_order_relaxed);
        zone_time.store(extra_time);
        if (adaptive != dynamic.load()) {
            dynamic_percent.store(100);
            generation.fetch_add(1);
            dynamic.store(adaptive);
        }
        return true;
    }
};

inline Settings &settings() { static Settings s; return s; }
inline int pace() { return settings().pace.load(std::memory_order_relaxed); }
inline bool money() { return settings().money.load(std::memory_order_relaxed); }
inline bool cars() { return settings().cars.load(std::memory_order_relaxed); }
inline bool dynamic() { return settings().dynamic.load(); }
inline bool zones() { return settings().zone_time.load(); }
inline std::uint32_t zone_deadline(std::uint32_t milliseconds) {
    return milliseconds + (zones() ? 5000u : 0u);
}
inline bool set_zones(bool v) { return settings().store(pace(), money(), cars(), dynamic(), v); }
inline int effective_pace() { return dynamic() ? settings().dynamic_percent.load() : pace(); }
inline bool set_dynamic(bool v) { return settings().store(pace(), money(), cars(), v, zones()); }
inline bool set_pace(int v) { return settings().store(v, money(), cars(), dynamic(), zones()); }
inline bool set_money(bool v) { return settings().store(pace(), v, cars(), dynamic(), zones()); }
inline bool set_cars(bool v) { return settings().store(pace(), money(), v, dynamic(), zones()); }

inline std::uint32_t pace_bits() {
    return std::bit_cast<std::uint32_t>(static_cast<float>(effective_pace()) / 100.0f);
}
} // namespace shox_cheats
