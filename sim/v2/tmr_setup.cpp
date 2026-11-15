// SmoothieV2 HAL timer entry points backed by the host's deterministic clock.
#include "v2_step_timer.h"
#include "v2_scheduler.h"

namespace {
V2StepTimer& timer()
{
    static V2StepTimer instance;
    return instance;
}
using Handler = void (*)();
V2Scheduler& scheduler()
{
    static V2Scheduler instance(timer());
    return instance;
}
int fast_id = -1;
Handler fast_handler = nullptr;
}

V2Scheduler &sim_v2_scheduler() { return scheduler(); }

extern "C" int steptimer_setup(uint32_t frequency, uint32_t delay, void *step, void *unstep)
{
    return timer().start(frequency, delay, reinterpret_cast<Handler>(step),
                         reinterpret_cast<Handler>(unstep)) ? 1 : 0;
}

extern "C" void unsteptimer_start() { timer().start_unstep(); }
extern "C" void steptimer_stop() { timer().stop(); }
extern "C" void steptimer_change_frequency(uint32_t frequency) { timer().change_frequency(frequency); }
extern "C" uint32_t steptimer_get_frequency() { return timer().frequency(); }
extern "C" void sim_v2_timer_advance_to(double time_us) { scheduler().advance_to(time_us); }
extern "C" double sim_v2_timer_now_us() { return timer().now_us(); }
extern "C" bool sim_v2_timer_force_step() { return timer().force_step_interrupt(); }
extern "C" bool sim_v2_timer_step_within(double window_us) { return timer().preempt_step_within(window_us); }

extern "C" int fasttick_setup(uint32_t frequency, void *handler)
{
    if (fast_id >= 0 || !frequency || !handler) return 0;
    fast_handler = reinterpret_cast<Handler>(handler);
    fast_id = scheduler().attach(frequency, fast_handler);
    return fast_id >= 0;
}
extern "C" void fasttick_stop()
{
    scheduler().detach(fast_id);
    fast_id = -1;
    fast_handler = nullptr;
}
extern "C" int fasttick_set_frequency(uint32_t frequency)
{
    if (fast_id < 0 || !frequency) return 0;
    scheduler().detach(fast_id);
    fast_id = scheduler().attach(frequency, fast_handler);
    return fast_id >= 0;
}

extern "C" uint32_t get_microseconds() { return static_cast<uint32_t>(timer().now_us()); }
extern "C" uint32_t get_delta_microseconds(uint32_t last) { return get_microseconds() - last; }
