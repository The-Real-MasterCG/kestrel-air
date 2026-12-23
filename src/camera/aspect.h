// 4:3 live views (VIDEO > Aspect Ratio): the middle of the camera's picture, in
// three sizes beside the 16:9 ones. Every air unit's camera says which of them
// it runs and how fast (camera_modes_4x3, sent to the goggle as the info's
// 4x3=), the same way: "1408x1056@120,960x720@120".
//
// 1408x1056 and not 1440x1080: the AR9311 receivers' display takes lines whose
// length is a multiple of 64 only.
#pragma once
#include <stdio.h>
#include <string.h>

static inline int aspect_is_4x3(int w, int h) {
    return (w == 1408 && h == 1056) || (w == 1152 && h == 864) || (w == 960 && h == 720);
}

// Whether `list` has w x h at fps.
static inline int aspect_has(const char *list, int w, int h, int fps) {
    int lw, lh, lf;
    for (const char *p = list; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL)
        if (sscanf(p, "%dx%d@%d", &lw, &lh, &lf) == 3 && lw == w && lh == h && lf == fps) return 1;
    return 0;
}

// What a 4:3 request runs as: its size at the fastest rate of the list up to
// the one asked for (its slowest when all are faster); a size the list has not,
// the list's first; with no list, its 16:9 like, 0 returned.
static inline int aspect_pick(const char *list, int *w, int *h, int *fps) {
    int lw, lh, lf, best = 0, slowest = 0, fw = 0, fh = 0, ff = 0;
    for (const char *p = list; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
        if (sscanf(p, "%dx%d@%d", &lw, &lh, &lf) != 3) continue;
        if (!fw) { fw = lw; fh = lh; ff = lf; }
        if (lw != *w || lh != *h) continue;
        if (lf <= *fps && lf > best) best = lf;
        if (!slowest || lf < slowest) slowest = lf;
    }
    if (slowest) { *fps = best ? best : slowest; return 1; }
    if (fw) { *w = fw; *h = fh; *fps = ff; return 1; }
    if (*h == 720) *w = 1280;
    else if (*h == 864) *w = 1536;
    else { *w = 1920; *h = 1080; }
    return 0;
}
