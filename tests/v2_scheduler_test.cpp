#include "v2_scheduler.h"
#include <cassert>
#include <vector>

int main()
{
    V2StepTimer timer;
    std::vector<int> events;
    assert(timer.start(1000, 10, [&] { events.push_back(1); }, [&] { events.push_back(2); }));
    V2Scheduler scheduler(timer);
    int id = scheduler.attach(500, [&] { events.push_back(3); });
    assert(id >= 0);
    scheduler.advance_to(2000);
    assert((events == std::vector<int>{1, 1, 3}));
    scheduler.detach(id);
    scheduler.advance_to(4000);
    assert((events == std::vector<int>{1, 1, 3, 1, 1}));
    assert(scheduler.attach(0, [] {}) < 0);
    int self = -1;
    self = scheduler.attach(1000, [&] { events.push_back(4); scheduler.detach(self); });
    scheduler.advance_to(6000);
    assert((events == std::vector<int>{1, 1, 3, 1, 1, 1, 4, 1}));
    int replacement = scheduler.attach(1000, [&] { events.push_back(5); });
    assert(replacement < 2);
    scheduler.advance_to(7000);
    assert((events == std::vector<int>{1, 1, 3, 1, 1, 1, 4, 1, 1, 5}));
    scheduler.detach(replacement);
    int delayed = -1;
    delayed = scheduler.attach(1000, [&] {
        scheduler.detach(delayed);
        scheduler.advance_to(timer.now_us() + 5000);
    });
    scheduler.advance_to(8000);
    assert(timer.now_us() == 13000);

    V2StepTimer preempting_timer;
    V2Scheduler preempted_scheduler(preempting_timer);
    std::vector<double> callback_times;
    bool advanced = false;
    assert(preempting_timer.start(1000, 10, [&] {
        if (!advanced) {
            advanced = true;
            preempted_scheduler.advance_to(preempting_timer.now_us() + 5000);
        }
    }, [] {}));
    assert(preempted_scheduler.attach(500, [&] { callback_times.push_back(preempting_timer.now_us()); }) >= 0);
    preempted_scheduler.advance_to(2000);
    assert((callback_times == std::vector<double>{2000, 4000, 6000}));
}
