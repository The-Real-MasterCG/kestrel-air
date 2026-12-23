#include "camera/aspect.h"
#include "check.h"

// What a request runs as with a list: "w x h @ fps", and whether it is 4:3.
static int run(const char *list, int w, int h, int fps, int rw, int rh, int rf) {
    const int r = aspect_pick(list, &w, &h, &fps);
    return w == rw && h == rh && fps == rf && r == (w * 3 == h * 4);
}

void test_aspect(void) {
    const char *lp = "1408x1056@100,1408x1056@120,1152x864@120,960x720@120";   // the Lite+
    const char *cv = "1408x1056@100,1152x864@120,960x720@100";                 // the Lite
    CHECK(aspect_is_4x3(1408, 1056) && aspect_is_4x3(1152, 864) && aspect_is_4x3(960, 720));
    CHECK(!aspect_is_4x3(1920, 1080) && !aspect_is_4x3(1536, 864) && !aspect_is_4x3(1280, 720));
    CHECK(aspect_has(lp, 1408, 1056, 120) && !aspect_has(cv, 1408, 1056, 120) && !aspect_has("", 1408, 1056, 60));
    // As asked where it has it; no faster than asked, else its slowest.
    CHECK(run(lp, 1408, 1056, 120, 1408, 1056, 120) && run(lp, 1408, 1056, 100, 1408, 1056, 100));
    CHECK(run(cv, 1408, 1056, 120, 1408, 1056, 100) && run(cv, 960, 720, 120, 960, 720, 100));
    CHECK(run(lp, 960, 720, 60, 960, 720, 120));
    // A size it has not: its first. No 4:3 at all: the 16:9 of that size.
    // 50 and 60 listed after: each rate itself, another size still the first.
    const char *all = "1408x1056@100,1408x1056@120,1152x864@120,960x720@120,1408x1056@60,960x720@60,1408x1056@50,960x720@50";
    CHECK(run(all, 1408, 1056, 50, 1408, 1056, 50) && run(all, 1408, 1056, 60, 1408, 1056, 60));
    CHECK(run(all, 960, 720, 50, 960, 720, 50) && run(all, 1408, 1056, 120, 1408, 1056, 120));
    CHECK(run(lp, 1408, 1056, 50, 1408, 1056, 100));   // an older driver
    CHECK(run("1408x1056@60,960x720@60", 1152, 864, 120, 1408, 1056, 60));
    CHECK(run("", 1408, 1056, 120, 1920, 1080, 120) && run("", 1152, 864, 120, 1536, 864, 120));
    CHECK(run("", 960, 720, 60, 1280, 720, 60));
}
