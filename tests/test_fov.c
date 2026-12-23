#include "ground/fov.h"
#include "camera/pipeline.h"
#include "check.h"
#include <string.h>

// The camera as each backend has it (camera_mode_fov): a P1 Air (AR9311, its
// 720p60 the whole picture scaled, 720p90/100 the centre 1280 columns) or an
// Ascent with an OS02K10 (864p windows).
static int ascent, has120, has144, has1080p120, has50;
int camera_has_864p120(void) { return has120; }
int camera_has_864p144(void) { return has144; }
int camera_has_1080p120(void) { return has1080p120; }
int camera_has_50fps(void) { return has50; }
int camera_mode_fov(int w, int h, int fps) {
    if (!ascent) return w == 1920 && h == 1080 ? 100 : w == 1280 && h == 720 ? (fps <= 60 ? 100 : 67) : 0;
    if (w == 1536 && h == 864) return ((fps >= 144 ? 1536 : 1856) * 100 + 960) / 1920;
    if (w == KA_1080P120_W && h == KA_1080P120_H) return 97;
    return (w == 1920 && h == 1080) || (w == 1280 && h == 720) ? 100 : 0;
}

void test_fov(void) {
    char b[288];
    // The P1 Air: its list, each mode's share of the sensor's width.
    CHECK(fov_list(b, sizeof(b), "1920x1080@60,1280x720@60,1280x720@90,1280x720@120") > 0);
    CHECK(!strcmp(b, "1920x1080@60:100,1280x720@60:100,1280x720@90:67,1280x720@120:67"));
    // What is not a mode, or a mode the camera does not know, is left out.
    CHECK(fov_list(b, sizeof(b), "junk,,2560x1440@30,1920x1080@60") > 0 && !strcmp(b, "1920x1080@60:100"));
    CHECK(fov_list(b, sizeof(b), "") == 0 && !b[0]);
    CHECK(fov_list(b, sizeof(b), NULL) == 0 && !b[0]);
    // Too small a buffer: whole entries only.
    CHECK(fov_list(b, 20, "1920x1080@60,1280x720@90") == 16 && !strcmp(b, "1920x1080@60:100"));
    // An Ascent (no modes=): the stock four and its 864p ones.
    ascent = 1;
    CHECK(!strcmp(fov_default_modes(), "1280x720@60,1280x720@120,1920x1080@60,1920x1080@120"));
    has120 = has144 = 1;
    CHECK(fov_list(b, sizeof(b), fov_default_modes()) > 0);
    CHECK(!strcmp(b, "1280x720@60:100,1280x720@120:100,1920x1080@60:100,1920x1080@120:100,"
                     "1536x864@120:97,1536x864@144:80"));
    // The Lite+: 1080p120 too, and the whole list fits the info's (reports.c).
    has1080p120 = 1;
    CHECK(fov_list(b, sizeof(b) - 5, fov_default_modes()) > 0);
    CHECK(!strcmp(b, "1280x720@60:100,1280x720@120:100,1920x1080@60:100,1920x1080@120:100,"
                     "1536x864@120:97,1536x864@144:80,1856x1044@120:97"));
    // And 50 fps: the longest list there is.
    has50 = 1;
    CHECK(fov_list(b, sizeof(b) - 5, fov_default_modes()) > 0);
    CHECK(!strcmp(b, "1280x720@60:100,1280x720@120:100,1920x1080@60:100,1920x1080@120:100,"
                     "1536x864@120:97,1536x864@144:80,1856x1044@120:97,"
                     "1280x720@50:100,1920x1080@50:100"));
    // A CV2004 (Lite): no 1080p120.
    has144 = has1080p120 = 0;
    CHECK(!strcmp(fov_default_modes(), "1280x720@60,1280x720@120,1920x1080@60,1920x1080@120,"
                                       "1536x864@120,1280x720@50,1920x1080@50"));
    ascent = has120 = has50 = 0;
}
