#include "drivers/servo_bench.h"

constexpr servo::Calibration normal{80, 90, 100, 1400, 1500, 1600, 1};
constexpr servo::Calibration reversed{80, 90, 100, 1400, 1500, 1600, -1};
constexpr servo::Calibration unsafe{50, 90, 100, 900, 1500, 1600, 1};
static_assert(servo::valid(normal), "valid calibration rejected");
static_assert(servo::pulseFor(normal, 80) == 1400 && servo::pulseFor(normal, 95) == 1550,
              "normal direction or interpolation incorrect");
static_assert(servo::pulseFor(reversed, 80) == 1600 && servo::pulseFor(reversed, 100) == 1400,
              "reverse direction incorrect");
static_assert(servo::pulseFor(normal, 90) == 1500, "neutral changed");
static_assert(!servo::pulseFor(normal, 79) && !servo::pulseFor(normal, 101),
              "out-of-range angles must never produce a pulse");
static_assert(!servo::valid(unsafe), "unsafe limits accepted");
static_assert(!hardware::peripheralPin(19) && !hardware::peripheralPin(35) &&
              !hardware::peripheralPin(43) && hardware::peripheralPin(hardware::mic),
              "reserved GPIO handling regressed");

#ifdef ARDUINO
void setup() {}
void loop() {}
#else
#include <cassert>

int main() {
    assert(hardware::validPins(false));
    assert(!hardware::validPins(true));  // Default profile has no confirmed OE pin.
    assert(!hardware::servoWiringConfirmed);
}
#endif
