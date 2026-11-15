#pragma once
#include "sim_runtime.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>

// Raw workload values use the simulator's 12-bit convention; the V2 HAL
// exposes 16-bit ADC readings to thermistor code.
class Adc {
public:
    explicit Adc(const char *name) : name_(name ? name : "") {
        channel_ = parse_channel(name_);
        if (channel_ < 0) return;
        if (allocated()[channel_]) { channel_ = -1; return; }
        allocated()[channel_] = true;
    }
    ~Adc() {
        if (channel_ >= 0) { allocated()[channel_] = false; values()[channel_] = -1; }
    }
    Adc(const Adc &) = delete;
    Adc &operator=(const Adc &) = delete;
    bool is_valid() const { return channel_ >= 0; }
    uint32_t read() {
        int value = channel_ >= 0 && values()[channel_] >= 0 ? values()[channel_] : SIM.adc_value;
        return static_cast<uint32_t>(std::max(0, std::min(4095, value))) * 65535u / 4095u;
    }
    uint16_t read_raw() { return static_cast<uint16_t>(read()); }
    uint32_t get_errors() const { return 0; }
    std::string to_string() const { return name_; }
    static int get_max_value() { return 65535; }
    static bool set_external_value(const std::string &name, int value) {
        int channel = parse_channel(name);
        if (channel < 0 || !allocated()[channel] || value < 0 || value > 4095) return false;
        values()[channel] = value;
        return true;
    }
    static void clear_external_values() { values().fill(-1); }
private:
    static int parse_channel(const std::string &name) {
        if (name.size() != 6 || std::toupper(static_cast<unsigned char>(name[0])) != 'A' ||
            std::toupper(static_cast<unsigned char>(name[1])) != 'D' ||
            std::toupper(static_cast<unsigned char>(name[2])) != 'C' || name[3] != '1' ||
            name[4] != '_' || name[5] < '0' || name[5] > '6') return -1;
        return name[5] - '0';
    }
    static std::array<bool, 7> &allocated() { static std::array<bool, 7> channels{}; return channels; }
    static std::array<int, 7> &values() { static std::array<int, 7> readings{{-1, -1, -1, -1, -1, -1, -1}}; return readings; }
    std::string name_;
    int channel_ = -1;
};
