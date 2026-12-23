// Linux owns sensor clocks, reset, CSI, ISP and capture buffers. The launcher
// loads those drivers; this backend verifies the supported camera before use.
#include "camera/pipeline.h"
#include "camera/aspect.h"
#include "backends/ar9311/camera.h"
#include "camera/image.h"
#include "camera/camlock.h"
#include "platform/platform.h"
#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <stdlib.h>
#include <linux/v4l2-subdev.h>
#include <linux/videodev2.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int capture_w = 1920, capture_h = 1080;   // the mode the pipeline was made for

// The sensor the launcher found (KA_SENSOR, its driver's name): the P1 Air has
// an SC231AI (fpvOS sc231ai) or an NT99235 (ml-kernel nt99235) behind one
// device tree node. Its subdevice is named after its driver, "<driver> <bus>".
const char *camera_sensor_name(void) {
    static const char *name;
    if (!name) {
        const char *e = getenv("KA_SENSOR");
        name = e && *e && !strchr(e, '/') ? e : "sc231ai";
    }
    return name;
}

int ar9311_node(const char *name, char *path, size_t size) {
    DIR *d = opendir("/sys/class/video4linux");
    struct dirent *e;
    int n = 0;
    if (!d) return -1;
    while ((e = readdir(d))) {
        char p[512], v[128];
        snprintf(p, sizeof(p), "/sys/class/video4linux/%s/name", e->d_name);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        if (fgets(v, sizeof(v), f)) {
            v[strcspn(v, "\r\n")] = 0;
            size_t len = strlen(name);
            if (!strcmp(v, name) || (!strcmp(name, camera_sensor_name()) && !strncmp(v, name, len) && v[len] == ' ')) {
                if (snprintf(path, size, "/dev/%s", e->d_name) >= (int)size) n = 2;
                else n++;
            }
        }
        fclose(f);
    }
    closedir(d);
    if (n != 1) fprintf(stderr, "camera: expected one %s node, found %d\n", name, n);
    return n == 1 ? 0 : -1;
}
int camera_sensor_probe(void) { char p[128]; return ar9311_node(camera_sensor_name(), p, sizeof(p)); }

// The sensor's mode is chosen when its driver loads (fpvOS sc231ai's mode
// parameter): the capture chain behind it is brought up once and never torn
// down, so another mode is the camera drivers reloaded with it
// (ar9311-camera-load), with nothing of them open - the encoder stopped and
// the AE and AWB services paused, as app_set_sensor_res does first. The
// ISP's image settings are module and debugfs state: set again after.
static char loaded_mode[16];
// A driver without a mode parameter (nt99235 before 1080p50) has one mode: 1080p60.
static int sensor_mode(char *mode, size_t size) {
    char path[96];
    snprintf(path, sizeof(path), "/sys/module/%s/parameters/mode", camera_sensor_name());
    FILE *f = fopen(path, "r");
    int ok = f && fgets(mode, (int)size, f);
    if (f) fclose(f);
    if (ok) mode[strcspn(mode, "\r\n")] = 0;
    if (!f) {
        snprintf(path, sizeof(path), "/sys/module/%s", camera_sensor_name());
        if (access(path, F_OK) == 0) { snprintf(mode, size, "1080p60"); ok = 1; }
    }
    return ok ? 0 : -1;
}
// Rotate as last asked (camera_set_sensor_angle), for drivers loaded since.
static int sensor_angle;
static void apply_sensor_angle(void);
// 720p60 is the whole 1080p60 picture scaled down (camera_has_scaled_720p):
// the sensor runs 1080p60 and the capture node delivers 1280x720. 720p50 is
// 1080p50's, likewise.
static int scaled;
int ar9311_capture_scaled(void) { return scaled; }
int camera_pipeline_create(char sensor, short w, short h, char rate, int slices) {
    char p[128], want[16], cmd[64];
    (void)sensor; (void)slices;
    if (!((w == 1920 && h == 1080 && (rate == 50 || rate == 60)) ||
          (w == 1280 && h == 720 && (rate == 50 || rate == 60 || rate == 90 || rate == 100)) ||
          aspect_has(camera_modes_4x3(), w, h, rate))) return -1;
    scaled = h == 720 && rate <= 60;
    if (scaled || h == 1056) snprintf(want, sizeof(want), "1080p%d", rate);
    else snprintf(want, sizeof(want), "%dp%d", h, rate);
    if (sensor_mode(loaded_mode, sizeof(loaded_mode))) loaded_mode[0] = 0;
    if (strcmp(loaded_mode, want)) {
        printf("camera: sensor mode %s -> %s, reloading the camera drivers\n",
               loaded_mode[0] ? loaded_mode : "?", want);
        snprintf(cmd, sizeof(cmd), "ar9311-camera-load %s", want);
        if (system(cmd) != 0 || sensor_mode(loaded_mode, sizeof(loaded_mode)) ||
            strcmp(loaded_mode, want)) {
            fprintf(stderr, "camera: could not load the sensor in %s\n", want);
            return -1;
        }
        image_apply_all();
        // The drivers are new, and their mirror and flip with them: Rotate
        // was set before this (camera/pipeline.h), on the ones just unloaded,
        // and a change of mode (1080p60 <-> 720p) turned the picture back
        // the right way up for a camera mounted upside down.
        apply_sensor_angle();
    }
    capture_w = w; capture_h = h;
    if (camera_sensor_probe() || ar9311_node("ar-cvisp", p, sizeof(p)) ||
        ar9311_node("C&M Wave5 VPU encoder", p, sizeof(p)))
        return -1;
    // The camera lock: the sensor runs its mode's own rate again (each
    // stream starts there, sc231ai.c and nt99235), the rate it is held near.
    camlock_nominal_fps(rate);
    return 0;
}
// Heat protection: the camera drivers unloaded (fpvOS's ar9311-camera-unload,
// where the OS has it), the sensor's and the capture chain's clocks with them;
// the next camera_pipeline_create finds no mode loaded and loads them again.
#define CAMERA_UNLOAD "/usr/bin/ar9311-camera-unload"
int platform_camera_can_power_off(void) { return access(CAMERA_UNLOAD, X_OK) == 0; }
int platform_camera_power_off(void) {
    if (system(CAMERA_UNLOAD) != 0) {
        fprintf(stderr, "camera: could not unload the camera drivers\n");
        return -1;
    }
    loaded_mode[0] = 0;
    return 0;
}
void camera_pipeline_destroy(void) { }
void camera_system_deinit(void) { }
// Rotate 180 (the goggle's Camera > Rotate, angle 1): the sensor's mirror and
// flip, fpvOS sc231ai's V4L2 controls, which it applies at each stream start
// too. Its Bayer phase stays in all four (bench 2026-11-04).
void camera_set_sensor_angle(int angle) {
    sensor_angle = angle;
    apply_sensor_angle();
}
static void apply_sensor_angle(void) {
    const int angle = sensor_angle;
    char path[128];
    if (ar9311_node(camera_sensor_name(), path, sizeof(path))) return;
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) { perror(path); return; }
    struct v4l2_ext_control c[2] = {
        { .id = V4L2_CID_HFLIP, .value = angle != 0 }, { .id = V4L2_CID_VFLIP, .value = angle != 0 },
    };
    struct v4l2_ext_controls cs = { .which = V4L2_CTRL_WHICH_CUR_VAL, .count = 2, .controls = c };
    if (ioctl(fd, VIDIOC_S_EXT_CTRLS, &cs)) {
        if (angle) fprintf(stderr, "camera: rotation: %s has no mirror and flip controls here (%m)\n",
                           camera_sensor_name());
    } else {
        printf("camera: sensor at %d degrees\n", angle ? 180 : 0);
    }
    close(fd);
}
void camera_set_low_delay_lines(int lines) { (void)lines; }
int camera_sensor_type(void) { return 0; } // No verified stock protocol sensor ID
int camera_sensor_angle_tuning(void) { return 0; }
void camera_capture_size(int *w, int *h) { *w = capture_w; *h = capture_h; }
int camera_has_864p120(void) { return 0; }
// 1080p shows all of the sensor's 1920 columns, and 720p60 all of them too,
// scaled down (camera_has_scaled_720p). 720p90 and 720p100 are the sensor's
// 720 rows at those rates, of which the encoder codes the centre 1280 columns
// (67%): there the CVISP's output 1 only windows (2026-11-18), and its scaling
// output 3 would squeeze 1920x720 into 1280x720.
int camera_mode_fov(int w, int h, int fps) {
    if (w == 1920 && h == 1080) return 100;
    if (aspect_is_4x3(w, h)) {
        if (!aspect_has(camera_modes_4x3(), w, h, fps)) return 0;
        return h == 1056 ? 73 : fps <= 60 ? 75 : 50;
    }
    if (w != 1280 || h != 720) return 0;
    return fps <= 60 && camera_has_scaled_720p() ? 100 : 67;
}
int camera_has_864p144(void) { return 0; }
int camera_has_1080p120(void) { return 0; }
// 4:3 (camera/aspect.h): the middle of the 1080p60 and 1080p50 pictures and of each 720p one,
// their sides left out by the encoder, which reads its rows and columns out of
// the camera's buffer (encoder.c crop_x, crop_y): any sensor's, no driver of
// it changed. Asked again until the 720p modes have been seen (both are kept).
const char *camera_modes_4x3(void) {
    static char m[128];
    const int at50 = camera_has_50fps();
    snprintf(m, sizeof(m), "1408x1056@60%s%s%s%s%s", camera_has_scaled_720p() ? ",960x720@60" : "",
             camera_has_720p90() ? ",960x720@90" : "", camera_has_720p100() ? ",960x720@100" : "",
             at50 ? ",1408x1056@50" : "", at50 && camera_has_scaled_720p() ? ",960x720@50" : "");
    return m;
}
// The camera lock (camera/camlock.c): the sensor's vertical blanking,
// settable while streaming, sets the frame length a line (14.8 us) at a time
// - the rate's frame in lines, less the rows. The line is the subdevice's
// (width + horizontal blanking at its pixel rate), the shortest frame its
// blanking control's minimum. fpvOS's sc231ai and nt99235 take it; a driver
// whose blanking is read-only (sc231ai before fpvOS 2026.12, nt99235 before
// its ar9311-capture 0013) takes no lock: the camera keeps its mode's rate.
struct sensor_frame { double line_s; int rows, vblank_min, vblank_max; };

static int sensor_frame(int fd, struct sensor_frame *sf) {
    struct v4l2_subdev_format f = { .which = V4L2_SUBDEV_FORMAT_ACTIVE, .pad = 0 };
    struct v4l2_ext_control c[2] = { { .id = V4L2_CID_PIXEL_RATE }, { .id = V4L2_CID_HBLANK } };
    struct v4l2_ext_controls cs = { .which = V4L2_CTRL_WHICH_CUR_VAL, .count = 2, .controls = c };
    struct v4l2_queryctrl q = { .id = V4L2_CID_VBLANK };
    if (ioctl(fd, VIDIOC_SUBDEV_G_FMT, &f) || ioctl(fd, VIDIOC_G_EXT_CTRLS, &cs) ||
        ioctl(fd, VIDIOC_QUERYCTRL, &q) || c[0].value64 <= 0 || c[1].value < 0 || !f.format.height)
        return -1;
    if (q.flags & (V4L2_CTRL_FLAG_READ_ONLY | V4L2_CTRL_FLAG_DISABLED)) return -1;
    sf->line_s = (double)(f.format.width + (uint32_t)c[1].value) / (double)c[0].value64;
    sf->rows = (int)f.format.height;
    sf->vblank_min = q.minimum;
    sf->vblank_max = q.maximum;
    return 0;
}

static int sensor_fd(int flags) {
    char path[128];
    if (ar9311_node(camera_sensor_name(), path, sizeof(path))) return -1;
    return open(path, flags | O_CLOEXEC);
}

int camera_rate_settable(void) {
    static int known = -1;
    if (known < 0) {
        struct sensor_frame sf;
        const int fd = sensor_fd(O_RDONLY);
        if (fd < 0) return 0;   // not there yet: asked again later
        known = !sensor_frame(fd, &sf);
        close(fd);
        printf("camera: frame length %s\n", known ? "settable while streaming (camera lock)"
                                                 : "fixed by this sensor driver (no camera lock)");
    }
    return known;
}

int camera_set_frame_rate(float rate) {
    struct sensor_frame sf;
    const int fd = sensor_fd(O_RDWR);
    if (fd < 0 || rate <= 0) { if (fd >= 0) close(fd); return -1; }
    int r = sensor_frame(fd, &sf);
    if (!r) {
        int vblank = (int)lround(1.0 / ((double)rate * sf.line_s)) - sf.rows;
        if (vblank < sf.vblank_min) vblank = sf.vblank_min;
        if (vblank > sf.vblank_max) vblank = sf.vblank_max;
        struct v4l2_ext_control c = { .id = V4L2_CID_VBLANK, .value = vblank };
        struct v4l2_ext_controls cs = { .which = V4L2_CTRL_WHICH_CUR_VAL, .count = 1, .controls = &c };
        r = ioctl(fd, VIDIOC_S_EXT_CTRLS, &cs);
        if (r) perror("camera: frame length (vertical blanking)");
        static int logged;
        if (!r && logged < 4) {
            printf("camera: %.3f fps: frame length %d lines\n", rate, sf.rows + vblank);
            logged++;
        }
    }
    close(fd);
    return r ? -1 : 0;
}

float camera_fastest_fps(void) {
    struct sensor_frame sf;
    const int fd = sensor_fd(O_RDONLY);
    if (fd < 0) return 0;
    const int r = sensor_frame(fd, &sf);
    close(fd);
    return r ? 0 : (float)(1.0 / ((double)(sf.rows + sf.vblank_min) * sf.line_s));
}
// Whether the sensor's subdevice lists a rate for a size (1920 columns).
static int sensor_lists(unsigned rows, unsigned fps) {
    char path[128];
    if (ar9311_node(camera_sensor_name(), path, sizeof(path))) return 0;
    int fd = open(path, O_RDONLY | O_CLOEXEC), has = 0;
    if (fd < 0) return 0;
    struct v4l2_subdev_format f = { .which = V4L2_SUBDEV_FORMAT_ACTIVE, .pad = 0 };
    if (ioctl(fd, VIDIOC_SUBDEV_G_FMT, &f) == 0) {
        struct v4l2_subdev_frame_interval_enum e = {
            .code = f.format.code, .width = 1920, .height = rows, .which = V4L2_SUBDEV_FORMAT_ACTIVE,
        };
        for (; !has && ioctl(fd, VIDIOC_SUBDEV_ENUM_FRAME_INTERVAL, &e) == 0; e.index++)
            has = e.interval.numerator == 1 && e.interval.denominator == fps;
    }
    close(fd);
    return has;
}
// 50 fps: the whole picture at 1080p50, a longer frame of 1080p60's lines
// (fpvOS sc231ai, and nt99235 from ar9311-capture 0016). Kept once seen, as
// below.
int camera_has_50fps(void) {
    static int seen;
    if (!seen) seen = sensor_lists(1080, 50);
    return seen;
}
// 720p90: fpvOS sc231ai's 720 rows at 90 fps, where the driver has them (its
// subdevice lists the rate; nt99235 has a mode parameter without them). The goggle then names its 1280x720@120
// request 720p90, the rate it runs at, not the Ascent's 720p100. Once seen,
// kept: another mode unloads the driver for a moment (ar9311-camera-load),
// and the info sent then would take the 720p modes off the goggle's menu.
int camera_has_720p90(void) {
    static int seen;
    if (!seen) seen = sensor_lists(720, 90);
    return seen;
}
// Scaled 720p: fpvOS ar-cvisp's output 3 (ar9311-capture 0014), which takes a
// 1280x720 format from a 1920x1080 frame (or 1920x720: either is within its
// halving). Asked of the capture node once it is there, and kept once seen.
int camera_has_scaled_720p(void) {
    static int seen;
    char path[128];
    if (seen || ar9311_node("ar-cvisp", path, sizeof(path))) return seen;
    int fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return 0;
    struct v4l2_format f = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE };
    f.fmt.pix_mp.width = 1280;
    f.fmt.pix_mp.height = 720;
    f.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_YUV420M;
    if (ioctl(fd, VIDIOC_TRY_FMT, &f) == 0)
        seen = f.fmt.pix_mp.width == 1280 && f.fmt.pix_mp.height == 720;
    close(fd);
    return seen;
}
// 720p100: the same rows at 100, on the sensor's faster clock (fpvOS sc231ai
// 2026.12, where the board's device tree lists its link frequency): its
// subdevice then lists 100 among the 720 rows' rates. Kept once seen, as above.
int camera_has_720p100(void) {
    static int seen;
    if (!seen) seen = sensor_lists(720, 100);
    return seen;
}

// A line is the active width and the horizontal blanking at the pixel rate
// (SC231AI: 2240 / 151.2 MHz, 14.8 us), all read from the sensor's subdevice
// with the exposure the AE service last set.
static uint32_t frame_lines;   // rows + vertical blanking, as last read

int ar9311_sensor_timing(uint32_t *line_ps, uint32_t *rows, uint32_t *exposure_lines) {
    char path[128];
    if (ar9311_node(camera_sensor_name(), path, sizeof(path))) return -1;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    struct v4l2_subdev_format f = { .which = V4L2_SUBDEV_FORMAT_ACTIVE, .pad = 0 };
    struct v4l2_ext_control c[4] = {
        { .id = V4L2_CID_PIXEL_RATE }, { .id = V4L2_CID_HBLANK }, { .id = V4L2_CID_EXPOSURE },
        { .id = V4L2_CID_VBLANK },
    };
    struct v4l2_ext_controls cs = { .which = V4L2_CTRL_WHICH_CUR_VAL, .count = 4, .controls = c };
    int ok = !ioctl(fd, VIDIOC_SUBDEV_G_FMT, &f) && !ioctl(fd, VIDIOC_G_EXT_CTRLS, &cs) &&
             c[0].value64 > 0 && c[1].value >= 0 && c[2].value > 0 && f.format.height > 0;
    close(fd);
    if (!ok) return -1;
    *line_ps = (uint32_t)((f.format.width + (uint64_t)c[1].value) * 1000000000000ull / (uint64_t)c[0].value64);
    *rows = f.format.height;
    *exposure_lines = (uint32_t)c[2].value;
    frame_lines = f.format.height + (uint32_t)(c[3].value > 0 ? c[3].value : 0);
    return 0;
}

// The capture driver (fpvOS ar-cvisp) completes a buffer `depth` ticks after
// arming it and stamps it then. Measured (rows marked before each queue and
// timed as they were overwritten, 2026-11-04): at depth 1 the stamp comes as
// the frame starts landing - row 0 0.1 ms before it, row 1079 15.6 ms after,
// a row every 14.6 us; at depth 2 every row is in place, the last 1 ms before
// it. So row 0 is (depth - 1) frames and 0.1 ms before the stamp: 16.8 ms at
// 1080p60 with depth 2. (The time the ISP takes before a row lands is not in
// it: it is not measured, and short against a frame.)
uint32_t ar9311_capture_lag_us(void) {
    uint32_t line, rows, exp, depth = 0;
    FILE *f = fopen("/sys/module/ar_cvisp/parameters/depth", "r");
    if (f) { if (fscanf(f, "%u", &depth) != 1) depth = 0; fclose(f); }
    if (!depth || ar9311_sensor_timing(&line, &rows, &exp)) return 0;
    return (uint32_t)(((uint64_t)line * (depth - 1) * frame_lines + 500000) / 1000000) + 100;
}
// The sensor reading out the picture's rows, top to bottom: 16.0 ms at 1080p60.
uint32_t camera_readout_us(void) {
    uint32_t line, rows, exp;
    return ar9311_sensor_timing(&line, &rows, &exp) ? 0 : (uint32_t)(((uint64_t)line * rows + 500000) / 1000000);
}
