#include "Pwm.h"
#include <cassert>
#include <cmath>
int main()
{
    assert(Pwm::setup(0, 1000));
    Pwm pin("PWM1_1");
    assert(pin.is_valid());
    assert(pin.get_frequency() == 1000);
    pin.set_frequency(2000);
    assert(pin.get_frequency() == 2000);
    pin.set_frequency(1000);
    pin.set_pullup(true);
    pin.set_od(true);
    Pwm duplicate("PWM1_1");
    assert(!duplicate.is_valid());
    Pwm invalid("PWM3_1");
    assert(!invalid.is_valid());
    pin.set(0.5f);
    assert(std::fabs(pin.get() - 0.5f) < 0.0001f);
    assert(std::fabs(pin.set_microseconds(250) - 0.25f) < 0.0001f);
    pin.set(2);
    assert(pin.get() == 1);
}
