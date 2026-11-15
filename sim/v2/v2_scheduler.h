#pragma once
#include "v2_step_timer.h"
#include <functional>
#include <vector>

// Deterministic callback scheduler; timer interrupts precede callbacks at ties.
class V2Scheduler {
public:
    explicit V2Scheduler(V2StepTimer &timer) : timer_(timer) {}
    int attach(unsigned frequency, std::function<void()> callback);
    int attach_period(double period_us, std::function<void()> callback);
    void detach(int id);
    void advance_to(double time_us);
private:
    struct Event {
        bool active;
        double period, next;
        std::function<void()> callback;
    };
    V2StepTimer &timer_;
    std::vector<Event> events_;
};

V2Scheduler &sim_v2_scheduler();
