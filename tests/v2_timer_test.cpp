#include "v2_step_timer.h"
#include <cassert>
#include <vector>

int main() {
    V2StepTimer timer;
    std::vector<double> steps, unsteps;
    assert(!timer.start(0, 2, [] {}, [] {}));
    assert(!timer.start(100000, 0, [] {}, [] {}));
    assert(timer.start(100000, 2, [&] {
        steps.push_back(timer.now_us());
        timer.start_unstep();
    }, [&] { unsteps.push_back(timer.now_us()); }));
    timer.advance_to(25);
    assert((steps == std::vector<double>{10, 20}));
    assert((unsteps == std::vector<double>{12, 22}));
    assert(timer.change_frequency(50000));
    timer.advance_to(51);
    assert((steps == std::vector<double>{10, 20, 30, 50}));
    assert((unsteps == std::vector<double>{12, 22, 32}));
    timer.stop();
    timer.advance_to(100);
    assert(steps.size() == 4 && unsteps.size() == 3);
    assert(!timer.change_frequency(0));
    V2StepTimer nested;
    assert(nested.start(100000, 2, [&] {
        nested.stop();
        nested.advance_to(nested.now_us() + 1000);
    }, [] {}));
    nested.advance_to(10);
    assert(nested.now_us() == 1010);
    V2StepTimer window;
    int window_steps = 0, window_unsteps = 0;
    assert(window.start(100000, 2, [&] { ++window_steps; window.start_unstep(); }, [&] { ++window_unsteps; }));
    assert(!window.preempt_step_within(9));
    assert(window.preempt_step_within(10));
    assert(window_steps == 1 && window.now_us() == 0);
    assert(!window.preempt_step_within(20)); // the pending pulse clear precedes the next step
    window.advance_to(10);
    assert(window_steps == 1 && window_unsteps == 1);
    window.advance_to(20);
    assert(window_steps == 2);
    window.stop();
    assert(!window.preempt_step_within(100));
}

// The same C interface is called by the firmware's StepTicker.
extern "C" int steptimer_setup(uint32_t, uint32_t, void *, void *);
extern "C" void unsteptimer_start();
extern "C" void steptimer_stop();
extern "C" uint32_t steptimer_get_frequency();
extern "C" void sim_v2_timer_advance_to(double);
static int c_steps, c_unsteps;
static void c_step() { ++c_steps; unsteptimer_start(); }
static void c_unstep() { ++c_unsteps; }
struct FirmwareTimerTest {
    FirmwareTimerTest() {
        assert(steptimer_setup(100000, 2, reinterpret_cast<void *>(c_step), reinterpret_cast<void *>(c_unstep)) == 1);
        assert(steptimer_get_frequency() == 100000);
        sim_v2_timer_advance_to(22);
        assert(c_steps == 2 && c_unsteps == 2);
        steptimer_stop();
    }
} firmware_timer_test;
