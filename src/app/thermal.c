// Heat protection's decision, apart from what carries it out (app/app.c), so
// that it is tested on the host (tests/test_thermal.c).
#include "app/thermal.h"

#include <limits.h>

enum thermal_action thermal_decide(const thermal_inputs *in) {
    const int t = in->temp_x100;
    // Armed, or no reading: nothing off, and a camera off for heat back on.
    if (in->armed || t == INT_MIN) return in->camera_off ? THERMAL_CAMERA_ON : THERMAL_NONE;
    if (in->can_radio && in->radio_c > 0 && t >= in->radio_c * 100) return THERMAL_RADIO_OFF;
    if (in->camera_off)
        return in->camera_c <= 0 || t < (in->camera_c - THERMAL_HYSTERESIS_C) * 100 ? THERMAL_CAMERA_ON
                                                                                    : THERMAL_NONE;
    if (in->can_camera && in->camera_c > 0 && t >= in->camera_c * 100) return THERMAL_CAMERA_OFF;
    return THERMAL_NONE;
}

enum thermal_wait thermal_wait_step(int t, int resume_c, int unread_s) {
    // No reading to wait on: back after a while, so that the unit can still be found.
    if (t == INT_MIN) return unread_s >= THERMAL_WAIT_UNREAD_S ? THERMAL_RESUME : THERMAL_WAIT;
    if (t >= THERMAL_REBOOT_X100) return THERMAL_REBOOT;
    return t < resume_c * 100 ? THERMAL_RESUME : THERMAL_WAIT;
}
