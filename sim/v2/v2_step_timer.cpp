#include "v2_step_timer.h"
#include "v2_callback_context.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {
constexpr uint32_t timer_hz = 20000000;
}

double V2StepTimer::period_us(uint32_t frequency)
{
    uint32_t ticks = std::max(1u, std::min(65536u, timer_hz / frequency));
    return ticks * (1000000.0 / timer_hz);
}

bool V2StepTimer::start(uint32_t frequency, uint32_t pulse_us, Callback step, Callback unstep)
{
    if (!frequency || !pulse_us || !step || !unstep || running_) return false;
    period_ = period_us(frequency);
    pulse_us_ = pulse_us;
    step_ = std::move(step);
    unstep_ = std::move(unstep);
    next_step_ = now_ + period_;
    unstep_pending_ = false;
    running_ = true;
    return true;
}

bool V2StepTimer::change_frequency(uint32_t frequency)
{
    if (!running_ || !frequency) return false;
    // The STM32 auto-reload preload changes the following period, not the current one.
    period_ = period_us(frequency);
    return true;
}

void V2StepTimer::start_unstep()
{
    if (!running_) return;
    next_unstep_ = now_ + pulse_us_;
    unstep_pending_ = true;
}

void V2StepTimer::stop()
{
    running_ = false;
    unstep_pending_ = false;
}

bool V2StepTimer::force_step_interrupt()
{
    if (!running_) return false;
    { SimV2CallbackScope scope; step_(); }
    return true;
}

bool V2StepTimer::preempt_step_within(double window_us)
{
    if (!running_ || window_us <= 0 || next_step_ > now_ + window_us ||
        (unstep_pending_ && next_unstep_ < next_step_)) return false;
    next_step_ += period_;
    { SimV2CallbackScope scope; step_(); }
    return true;
}

void V2StepTimer::advance_to(double time_us)
{
    if (time_us < now_) throw std::invalid_argument("simulation time cannot move backwards");
    while (running_) {
        bool step_due = next_step_ <= time_us;
        bool unstep_due = unstep_pending_ && next_unstep_ <= time_us;
        if (!step_due && !unstep_due) break;
        // The firmware assigns the step interrupt higher priority on ties.
        if (step_due && (!unstep_due || next_step_ <= next_unstep_)) {
            now_ = next_step_;
            next_step_ += period_;
            { SimV2CallbackScope scope; step_(); }
        } else {
            now_ = next_unstep_;
            unstep_pending_ = false;
            { SimV2CallbackScope scope; unstep_(); }
        }
        // Nested callbacks may have advanced this clock beyond our deadline.
        if (now_ > time_us) return;
    }
    now_ = time_us;
}

uint32_t V2StepTimer::frequency() const
{
    return period_ ? static_cast<uint32_t>(1000000.0 / period_) : 0;
}
