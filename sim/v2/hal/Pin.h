#pragma once
#include "../v2_callback_context.h"
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <string>
#include <utility>
#include <vector>

// Copies share the physical port state, just like copies of the firmware Pin.
class Pin {
public:
    enum TYPE_T { AS_INPUT, AS_OUTPUT, AS_OUTPUT_ON, AS_OUTPUT_OFF };
    enum INT_TYPE_T { RISING, FALLING, CHANGE };
    Pin() = default;
    explicit Pin(const char *name) { from_string(name ? name : ""); }
    Pin(const char *name, TYPE_T type) : Pin(name) {
        if (!valid_) return;
        switch (type) {
        case AS_INPUT: as_input(); break;
        case AS_OUTPUT: as_output(); break;
        case AS_OUTPUT_ON: set(true); as_output(); break;
        case AS_OUTPUT_OFF: set(false); as_output(); break;
        }
    }
    bool from_string(const std::string &name) {
        valid_ = false;
        inverted_ = false;
        pull_ = 1;
        if (name.size() < 3 || std::toupper(static_cast<unsigned char>(name[0])) != 'P') return false;
        int port = std::toupper(static_cast<unsigned char>(name[1])) - 'A';
        if (port < 0 || port > 10) return false;
        std::size_t pos = 2;
        if (name[pos] == '.' || name[pos] == '_') ++pos;
        if (pos >= name.size() || !std::isdigit(static_cast<unsigned char>(name[pos]))) return false;
        char *end = nullptr;
        long pin = std::strtol(name.c_str() + pos, &end, 10);
        if (pin < 0 || pin > 15) return false;
        for (const char *p = end; *p; ++p) {
            if (*p == '!') inverted_ = true;
            else if (*p == '^') pull_ = 1;
            else if (*p == 'v') pull_ = -1;
            else if (*p == '-') pull_ = 0;
            else if (*p != 'o') return false;
        }
        auto &slot = slots()[port * 16 + pin];
        if (slot.allocated) return false;
        slot.allocated = true;
        index_ = port * 16 + static_cast<int>(pin);
        valid_ = true;
        return true;
    }
    bool connected() const { return valid_; }
    void set(bool value) {
        if (!valid_) return;
        auto &slot = slots()[index_];
        const bool next = value ^ inverted_;
        if (slot.value == next) return;
        slot.value = next;
        for (const auto &callback : observers()) callback(index_, next);
    }
    static void add_observer(std::function<void(int, bool)> callback) { observers().push_back(std::move(callback)); }
    static void set_input_provider(std::function<bool(int, bool &)> callback) { input_provider() = std::move(callback); }
    bool get() const {
        if (!valid_) return false;
        bool value = slots()[index_].value;
        if (slots()[index_].input && input_provider()) input_provider()(index_, value);
        return value ^ inverted_;
    }
    bool physical_level() const { return valid_ && slots()[index_].value; }
    bool is_inverting() const { return inverted_; }
    static bool has_external_pin(const std::string &name) {
        int index = external_pin_index(name);
        return index >= 0 && slots()[index].allocated;
    }
    static bool can_address_external(const std::string &name) { return external_index(name) >= 0; }
    static int external_pin_index(const std::string &name) {
        std::string physical = name;
        while (!physical.empty() && std::string("!o^v-").find(physical.back()) != std::string::npos) physical.pop_back();
        return external_index(physical);
    }
    static bool external_level(const std::string &name, bool &value) {
        int index = external_index(name);
        if (index < 0 || !slots()[index].allocated) return false;
        value = slots()[index].value;
        return true;
    }
    static bool emit_external_pulses(const std::string &name, int count) {
        int index = external_index(name);
        if (index < 0 || count < 0 || !slots()[index].allocated) return false;
        auto valid_interrupt = [index] {
            const auto &irq = interrupts()[index % 16];
            return irq.index == index && irq.callback && (irq.edge == RISING || irq.edge == CHANGE);
        };
        if (!valid_interrupt()) return false;
        for (int i = 0; i < count; ++i) {
            if (!valid_interrupt()) return false;
            auto callback = interrupts()[index % 16].callback;
            SimV2CallbackScope scope;
            callback();
        }
        return true;
    }
    static bool set_external_level(const std::string &name, bool value) {
        int index = external_index(name);
        if (index < 0 || !slots()[index].allocated) return false;
        auto &slot = slots()[index];
        const bool previous = slot.value;
        slot.external = true;
        slot.value = value;
        auto &irq = interrupts()[index % 16];
        if (irq.index == index && irq.callback && previous != value &&
            (irq.edge == CHANGE || (value && irq.edge == RISING) || (!value && irq.edge == FALLING))) {
            auto callback = irq.callback;
            SimV2CallbackScope scope;
            callback();
        }
        return true;
    }
private:
    static std::vector<std::function<void(int, bool)>> &observers() {
        static std::vector<std::function<void(int, bool)>> callbacks;
        return callbacks;
    }
    static std::function<bool(int, bool &)> &input_provider() {
        static std::function<bool(int, bool &)> callback;
        return callback;
    }
    static int external_index(const std::string &name) {
        if (name.size() < 3 || std::toupper(static_cast<unsigned char>(name[0])) != 'P') return -1;
        int port = std::toupper(static_cast<unsigned char>(name[1])) - 'A';
        if (port < 0 || port > 10) return -1;
        std::size_t pos = 2;
        if (name[pos] == '.' || name[pos] == '_') ++pos;
        if (pos >= name.size() || !std::isdigit(static_cast<unsigned char>(name[pos]))) return -1;
        char *end = nullptr;
        long pin = std::strtol(name.c_str() + pos, &end, 10);
        if (*end || pin < 0 || pin > 15) return -1;
        return port * 16 + static_cast<int>(pin);
    }
public:
    void set_inverting(bool value) { inverted_ = value; }
    bool as_output() {
        if (!valid_) return false;
        slots()[index_].input = false;
        pull_ = 0;
        return true;
    }
    bool as_input() {
        if (!valid_) return false;
        auto &slot = slots()[index_];
        slot.input = true;
        if (!slot.external && pull_ != 0) slot.value = pull_ > 0;
        return true;
    }
    bool as_interrupt(std::function<void()> callback, INT_TYPE_T edge = RISING, uint32_t = 0x0f) {
        if (!valid_ || !callback) return false;
        auto &irq = interrupts()[index_ % 16];
        if (irq.callback) { valid_ = false; return false; }
        irq.index = index_;
        irq.edge = edge;
        irq.callback = std::move(callback);
        as_input();
        return true;
    }
    bool deinit() {
        if (!valid_) return false;
        auto &irq = interrupts()[index_ % 16];
        if (irq.index == index_) { irq.callback = nullptr; irq.index = -1; }
        slots()[index_].allocated = false;
        valid_ = false;
        return true;
    }
    std::string to_string() const {
        if (!valid_) return "nc";
        return std::string("P") + static_cast<char>('A' + index_ / 16) +
               std::to_string(index_ % 16) + (inverted_ ? "!" : "");
    }
private:
    struct Slot { bool value = false; bool allocated = false; bool input = false; bool external = false; };
    static std::array<Slot, 176> &slots() {
        static std::array<Slot, 176> state{};
        return state;
    }
    struct Interrupt { int index = -1; INT_TYPE_T edge = RISING; std::function<void()> callback; };
    static std::array<Interrupt, 16> &interrupts() {
        static std::array<Interrupt, 16> state{};
        return state;
    }
    int index_ = 0;
    int8_t pull_ = 1;
    bool valid_ = false;
    bool inverted_ = false;
};
