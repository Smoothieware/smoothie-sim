#include "v2_scheduler.h"
#include "v2_callback_context.h"
#include <algorithm>
#include <stdexcept>
#include <cmath>
#include <utility>

int V2Scheduler::attach(unsigned frequency, std::function<void()> callback)
{
    if (!frequency || !callback) return -1;
    return attach_period(1000000.0 / frequency, std::move(callback));
}

int V2Scheduler::attach_period(double period, std::function<void()> callback)
{
    if (!std::isfinite(period) || period <= 0 || !callback) return -1;
    for (std::size_t i = 0; i < events_.size(); ++i) {
        if (!events_[i].active) {
            events_[i] = {true, period, timer_.now_us() + period, std::move(callback)};
            return static_cast<int>(i);
        }
    }
    events_.push_back({true, period, timer_.now_us() + period, std::move(callback)});
    return static_cast<int>(events_.size() - 1);
}

void V2Scheduler::detach(int id)
{
    if (id >= 0 && static_cast<std::size_t>(id) < events_.size()) {
        events_[id].active = false;
        events_[id].callback = nullptr;
    }
}

void V2Scheduler::advance_to(double time_us)
{
    if (time_us < timer_.now_us()) throw std::invalid_argument("simulation time cannot move backwards");
    for (;;) {
        std::size_t selected = events_.size();
        double next = time_us;
        for (std::size_t i = 0; i < events_.size(); ++i) {
            if (events_[i].active && events_[i].next <= next &&
                (selected == events_.size() || events_[i].next < next)) {
                next = events_[i].next;
                selected = i;
            }
        }
        if (selected == events_.size()) break;
        timer_.advance_to(std::max(next, timer_.now_us()));
        // A step interrupt may run the scheduler recursively, detach this event,
        // or replace it while the step timer advances to the selected deadline.
        if (timer_.now_us() > time_us) return;
        if (selected >= events_.size() || !events_[selected].active || events_[selected].next != next) continue;
        auto callback = events_[selected].callback;
        events_[selected].next += events_[selected].period;
        { SimV2CallbackScope scope; callback(); }
        // A callback can advance the same scheduler past this invocation's deadline.
        if (timer_.now_us() > time_us) return;
    }
    timer_.advance_to(time_us);
}
