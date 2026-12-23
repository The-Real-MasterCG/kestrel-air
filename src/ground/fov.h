#pragma once
#include <stddef.h>

// The info's fov=: for each mode of a list ("WxH@fps" comma-separated, as
// SET_CHN_RES asks for them), the share of the sensor's width its picture
// shows, in percent (camera_mode_fov): "WxH@fps:P", comma-separated. A mode
// the camera does not know (0) is left out. The length written, 0 for none.
int fov_list(char *out, size_t size, const char *modes);

// The modes a ground offers where the air unit sends no modes=: the stock
// four, and the ones the camera has (camera_has_864p120/144, camera_has_1080p120,
// camera_has_50fps). The 4:3 ones are camera_modes_4x3's.
const char *fov_default_modes(void);
