// Heat protection while the craft is not armed (crashed somewhere hard to
// reach, or left powered on the bench): the camera off from
// sys_thermal_camera_c, the radio off as well from sys_thermal_radio_c, each
// back on THERMAL_HYSTERESIS_C below. Armed, neither: the radio's power cap
// (radio/power.c) is all, a link to fly home on. The 110 C reboot (radio/adc.c)
// stays above both.
//
// What a board can switch off is its own: the camera through the backend
// (platform_camera_can_power_off), the radio through the launcher, which says
// so with KA_THERMAL_HOLD (docs/architecture.md). A board with neither keeps
// running as before.
#pragma once

#define THERMAL_HYSTERESIS_C 8   // as the power back-off's (radio/power.c)
// kestrel-air's exit status for "switch the radio off": the launcher holds it
// off and starts kestrel-air again once the SoC is below the temperature
// written to KA_THERMAL_HOLD.
#define THERMAL_EXIT_RADIO 75    // EX_TEMPFAIL

enum thermal_action { THERMAL_NONE, THERMAL_CAMERA_OFF, THERMAL_CAMERA_ON, THERMAL_RADIO_OFF };

typedef struct {
    int temp_x100;     // the SoC's temperature, C x 100, INT_MIN unread
    int armed;         // the flight controller says armed
    int camera_off;    // the camera is off for heat now
    int camera_c;      // sys_thermal_camera_c, 0: never
    int radio_c;       // sys_thermal_radio_c, 0: never
    int can_camera;    // the board can switch its camera off
    int can_radio;     // the launcher can hold the radio off
} thermal_inputs;

enum thermal_action thermal_decide(const thermal_inputs *in);

// The radio stage's wait, where the launcher has no way of its own to read
// the SoC (the Lite's sensor is a register: backends/hisilicon/platform.c):
// kestrel-air --thermal-wait C, once a second, until the SoC is below C.
#define THERMAL_REBOOT_X100 11000    // radio/adc.c's reboot, as stock's
#define THERMAL_WAIT_UNREAD_S 120    // no reading this long: the radio back anyway
enum thermal_wait { THERMAL_WAIT, THERMAL_RESUME, THERMAL_REBOOT };
// unread_s: seconds without a reading, in a row.
enum thermal_wait thermal_wait_step(int temp_x100, int resume_c, int unread_s);
