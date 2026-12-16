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
