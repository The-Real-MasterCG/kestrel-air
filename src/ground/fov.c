#include "ground/fov.h"
#include "camera/pipeline.h"
#include <stdio.h>
#include <string.h>

int fov_list(char *out, size_t size, const char *modes) {
    size_t n = 0;
    if (!size) return 0;
    out[0] = 0;
    for (const char *p = modes; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
        int w, h, f;
        if (sscanf(p, "%dx%d@%d", &w, &h, &f) != 3) continue;
        const int fov = camera_mode_fov(w, h, f);
        if (fov <= 0) continue;
        const int k = snprintf(out + n, size - n, "%s%dx%d@%d:%d", n ? "," : "", w, h, f, fov);
        if (k < 0 || (size_t)k >= size - n) { out[n] = 0; break; }   // whole entries only
        n += (size_t)k;
    }
    return (int)n;
}

const char *fov_default_modes(void) {
    static char m[224];
    snprintf(m, sizeof(m), "1280x720@60,1280x720@120,1920x1080@60,1920x1080@120%s%s%s%s",
             camera_has_864p120() ? ",1536x864@120" : "", camera_has_864p144() ? ",1536x864@144" : "",
             camera_has_1080p120() ? ",1856x1044@120" : "",
             camera_has_50fps() ? ",1280x720@50,1920x1080@50" : "");
    return m;
}
