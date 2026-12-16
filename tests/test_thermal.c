#include "check.h"
#include "app/thermal.h"

#include <limits.h>

static enum thermal_action at(int c_x100, int armed, int camera_off) {
    thermal_inputs in = { c_x100, armed, camera_off, 95, 100, 1, 1 };
    return thermal_decide(&in);
}

// Heat protection: the camera off at 95 C, the radio at 100 C, each back 8 C
// below, never while armed.
void test_thermal(void) {
    CHECK(at(9499, 0, 0) == THERMAL_NONE);
    CHECK(at(9500, 0, 0) == THERMAL_CAMERA_OFF);
    CHECK(at(9999, 0, 1) == THERMAL_NONE);
    CHECK(at(10000, 0, 1) == THERMAL_RADIO_OFF);
    CHECK(at(10000, 0, 0) == THERMAL_RADIO_OFF);       // straight past the camera's
    // Back on below 87 C, not before.
    CHECK(at(8700, 0, 1) == THERMAL_NONE);
    CHECK(at(8699, 0, 1) == THERMAL_CAMERA_ON);
    CHECK(at(8000, 0, 0) == THERMAL_NONE);

    // Armed: nothing off, however hot, and a camera off for heat back on.
    CHECK(at(10500, 1, 0) == THERMAL_NONE);
    CHECK(at(10500, 1, 1) == THERMAL_CAMERA_ON);
    // No reading: the same.
    CHECK(at(INT_MIN, 0, 0) == THERMAL_NONE);
    CHECK(at(INT_MIN, 0, 1) == THERMAL_CAMERA_ON);

    // A board that cannot switch one off skips that stage.
    thermal_inputs in = { 9600, 0, 0, 95, 100, 0, 1 };
    CHECK(thermal_decide(&in) == THERMAL_NONE);
    in.temp_x100 = 10100;
    CHECK(thermal_decide(&in) == THERMAL_RADIO_OFF);
    in.can_radio = 0;
    CHECK(thermal_decide(&in) == THERMAL_NONE);
    in.can_camera = 1;
    CHECK(thermal_decide(&in) == THERMAL_CAMERA_OFF);

    // 0: that stage never; a camera off for heat then comes back.
    thermal_inputs never = { 10500, 0, 0, 0, 0, 1, 1 };
    CHECK(thermal_decide(&never) == THERMAL_NONE);
    never.camera_off = 1;
    CHECK(thermal_decide(&never) == THERMAL_CAMERA_ON);

    // --thermal-wait 92: below 92 C the radio back, at 110 C a reboot, and
    // with no reading, back after 120 s of none.
    CHECK(thermal_wait_step(9200, 92, 0) == THERMAL_WAIT);
    CHECK(thermal_wait_step(9199, 92, 0) == THERMAL_RESUME);
    CHECK(thermal_wait_step(11000, 92, 0) == THERMAL_REBOOT);
    CHECK(thermal_wait_step(INT_MIN, 92, 119) == THERMAL_WAIT);
    CHECK(thermal_wait_step(INT_MIN, 92, 120) == THERMAL_RESUME);
}
