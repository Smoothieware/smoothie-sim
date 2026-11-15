#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>

// Host representation of the two STM32 PWM timers and their four channels.
class Pwm {
public:
    explicit Pwm(const char *name) : name_(name ? name : "") {
        if (name_.size() != 6 || std::toupper(static_cast<unsigned char>(name_[0])) != 'P' ||
            std::toupper(static_cast<unsigned char>(name_[1])) != 'W' ||
            std::toupper(static_cast<unsigned char>(name_[2])) != 'M' || name_[4] != '_' ||
            name_[3] < '1' || name_[3] > '2' || name_[5] < '1' || name_[5] > '4') return;
        timer_ = name_[3] - '1';
        channel_ = name_[5] - '1';
        if (!frequencies()[timer_] || allocations()[timer_ * 4 + channel_]) return;
        allocations()[timer_ * 4 + channel_] = this;
        valid_ = true;
    }
    ~Pwm() { if (valid_) allocations()[timer_ * 4 + channel_] = nullptr; }
    Pwm(const Pwm &) = delete;
    Pwm &operator=(const Pwm &) = delete;
    bool is_valid() const { return valid_; }
    uint32_t get_frequency() const { return valid_ ? frequencies()[timer_] : 0; }
    void set_frequency(uint32_t frequency) { if (valid_ && frequency) frequencies()[timer_] = frequency; }
    void set_pullup(bool enabled) { pullup_ = enabled; }
    void set_od(bool enabled) { open_drain_ = enabled; }
    void set(float value) { if (valid_) value_ = std::max(0.0f, std::min(1.0f, value)); }
    float set_microseconds(float value) {
        if (!valid_ || !frequencies()[timer_]) return 0;
        float duty = std::max(0.0f, std::min(1.0f, value * frequencies()[timer_] / 1000000.0f));
        set(duty);
        return duty;
    }
    float get() const { return value_; }
    std::string to_string() const { return name_; }
    static bool setup(int timer, uint32_t frequency) {
        if (timer < 0 || timer >= 2 || !frequency) return false;
        frequencies()[timer] = frequency;
        return true;
    }
    static Pwm *get_allocation(int timer, int channel) {
        if (timer < 0 || timer >= 2 || channel < 0 || channel >= 4) return nullptr;
        return allocations()[timer * 4 + channel];
    }
private:
    static std::array<uint32_t, 2> &frequencies() { static std::array<uint32_t, 2> a{}; return a; }
    static std::array<Pwm *, 8> &allocations() { static std::array<Pwm *, 8> a{}; return a; }
    std::string name_;
    float value_ = 0;
    int timer_ = 0, channel_ = 0;
    bool valid_ = false, pullup_ = false, open_drain_ = false;
};
