#pragma once

#include <cstdint>
#include <functional>

// Host model of the STM32 step timer and its one-shot pulse-clear timer.
// Time is advanced by the simulation driver, never by wall-clock threads.
class V2StepTimer {
public:
    using Callback = std::function<void()>;
    bool start(uint32_t frequency, uint32_t pulse_us, Callback step, Callback unstep);
    bool change_frequency(uint32_t frequency);
    void start_unstep();
    void stop();
    void advance_to(double time_us);
    bool force_step_interrupt();
    bool preempt_step_within(double window_us);
    double now_us() const { return now_; }
    uint32_t frequency() const;

private:
    static double period_us(uint32_t frequency);
    double now_ = 0;
    double next_step_ = 0;
    double next_unstep_ = 0;
    double period_ = 0;
    uint32_t pulse_us_ = 0;
    bool running_ = false;
    bool unstep_pending_ = false;
    Callback step_;
    Callback unstep_;
};
