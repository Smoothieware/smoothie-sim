#pragma once
#include <cstdint>
#include <cmath>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include "Pin.h"

// Simulated SPI devices share the firmware bus and use physical chip-select levels.
class SPI {
public:
    static int get_n_channels() { return 2; }
    static SPI *getInstance(int channel) {
        static SPI buses[2] = {SPI(0), SPI(1)};
        return channel >= 0 && channel < 2 ? &buses[channel] : nullptr;
    }
    static bool register_thermocouple(int channel, const std::string &pin) {
        if (channel < 0 || channel >= get_n_channels() || !Pin::can_address_external(pin) || devices().count(pin) || motors().count(pin)) return false;
        devices().emplace(pin, Device{channel, 25.0, 0});
        return true;
    }
    static bool set_thermocouple(const std::string &pin, double temperature) {
        auto device = devices().find(pin);
        if (device == devices().end() || !std::isfinite(temperature) || temperature < -2048 || temperature > 2047.75) return false;
        device->second.temperature = temperature;
        device->second.fault = 0;
        return true;
    }
    static bool set_thermocouple_fault(const std::string &pin, const std::string &fault) {
        auto device = devices().find(pin);
        if (device == devices().end()) return false;
        if (fault == "open") device->second.fault = 1;
        else if (fault == "short-gnd") device->second.fault = 2;
        else if (fault == "short-vcc") device->second.fault = 4;
        else return false;
        return true;
    }
    static bool register_motor(int channel, const std::string &pin) {
        if (channel < 0 || channel >= get_n_channels() || !Pin::can_address_external(pin) || devices().count(pin) || motors().count(pin)) return false;
        motors().emplace(pin, Motor{channel, {}});
        return true;
    }
    static void enable_trace() { tracing() = true; }
    static bool write_trace(const std::string &path) {
        std::ofstream out(path);
        if (!out) return false;
        out << '[';
        bool first = true;
        for (const auto &event : trace()) {
            if (!first) out << ',';
            first = false;
            out << "{\"channel\":" << event.channel << ",\"pin\":\"" << event.pin
                << "\",\"word\":" << event.word << '}';
        }
        out << "]\n";
        out.close();
        return static_cast<bool>(out);
    }
    bool init(int bits, int mode, int frequency) {
        if (frequency <= 0 || !((bits == 16 && mode == 0) || (bits == 8 && mode == 3))) return false;
        if (bits_ && (bits_ != bits || mode_ != mode)) return false;
        bits_ = bits;
        mode_ = mode;
        return true;
    }
    int get_channel() const { return channel_; }
    bool begin_transaction() { return true; }
    void end_transaction() {}
    bool write_read(uint16_t *, uint16_t *output, int count) {
        if (!output || (count != 1 && count != 2)) return false;
        const Device *selected = nullptr;
        for (const auto &entry : devices()) {
            bool level;
            if (entry.second.channel == channel_ && Pin::external_level(entry.first, level) && !level) {
                if (selected) return false;
                selected = &entry.second;
            }
        }
        if (!selected) return false;
        if (selected->fault) {
            output[0] = 1;
            if (count == 2) output[1] = selected->fault;
            return true;
        }
        const int16_t quarter_degrees = static_cast<int16_t>(std::lround(selected->temperature * 4));
        output[0] = static_cast<uint16_t>(static_cast<uint16_t>(quarter_degrees) << 2);
        if (count == 2) output[1] = 25u * 16u * 16u;
        return true;
    }
    bool write_read(void *input, void *output, int count) {
        if (bits_ != 8 || !input || !output || count != 3) return false;
        Motor *selected = nullptr;
        std::string selected_pin;
        for (auto &entry : motors()) {
            bool level;
            if (entry.second.channel == channel_ && Pin::external_level(entry.first, level) && !level) {
                if (selected) return false;
                selected = &entry.second;
                selected_pin = entry.first;
            }
        }
        if (!selected) return false;
        const auto *bytes = static_cast<const uint8_t *>(input);
        const uint32_t datagram = (uint32_t(bytes[0]) << 16 | uint32_t(bytes[1]) << 8 | bytes[2]) & 0xfffff;
        selected->registers[(datagram >> 17) & 7] = datagram;
        if (tracing()) trace().push_back({channel_, selected_pin, datagram});
        auto *response = static_cast<uint8_t *>(output);
        response[0] = response[1] = response[2] = 0;
        return true;
    }
private:
    explicit SPI(int channel) : channel_(channel) {}
    struct Device { int channel; double temperature; uint16_t fault; };
    struct Motor { int channel; std::map<unsigned, uint32_t> registers; };
    struct TraceEvent { int channel; std::string pin; uint32_t word; };
    static std::map<std::string, Device> &devices() { static std::map<std::string, Device> state; return state; }
    static std::map<std::string, Motor> &motors() { static std::map<std::string, Motor> state; return state; }
    static bool &tracing() { static bool enabled = false; return enabled; }
    static std::vector<TraceEvent> &trace() { static std::vector<TraceEvent> events; return events; }
    int channel_;
    int bits_ = 0, mode_ = -1;
};
