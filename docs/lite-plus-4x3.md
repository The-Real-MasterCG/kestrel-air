# 4:3 on the Lite+ (OS02K10)

(Its `KA_4X3_1440`, `KA_FAST_ENC` and `KA_1080P120` rows were run with the bench
build of branch `lite-aspect-4x3`; this one has none of those switches.)

State, 2026-12-23: **run on a Lite+ (OS02K10) with a VRX Pro**: full rate at 100 and
120 fps in the encoder's normal mode. Not run with an AR9311 receiver, nor flown.

4:3 is the middle of the camera's picture at (nearly) full height, the sides cut:
the same detail per degree, a quarter less to encode. The goggle asks for it with
VIDEO > Aspect Ratio, listed only for an air unit whose info lists 4:3 modes
(`4x3=`, [4x3.md](4x3.md)): here with a sensor driver that has the 4:3 windows (it
exports `os02k10_4x3`).
With an older driver, camera, air unit or goggle everything stays 16:9.

## The modes
| Asked for | Sensor window | Line x frame | Sensor's most | Encoded | Mpx/s |
|---|---|---|---|---|---|
| 1408x1056@100 | 1456x1064 | HTS 831, VTS 1298 | 109.5 fps | 1408x1056 | 149 |
| 1408x1056@120 | 1456x1064 | HTS 805, VTS 1118 | 120.32 fps | 1408x1056 | 178 |
| the same, `KA_4X3_1440=1` | 1456x1088 | HTS 790, VTS 1139 | 120.32 fps | 1440x1080 | 187 |

- Encoded at the size the sensor puts out, never enlarged (VPSS online cannot).
- The sensor reads columns 240 to 1695 for both sizes; 1408 is the middle of them.
  Read from column 256, as first built, every 256 columns had 8 pixels twice, at
  100 and 120 fps. The speed figures do not show that: look at the picture.
- 1408x1056 and not 1440x1080 by default: the AR9311 receivers' display takes
  lines whose length is a multiple of 64 only. 1440x1080 is for a comparison on a
  VRX Pro.
- The windows are centred on the same point as the 16:9 ones. Field of view: 73%
  of the sensor's 16:9 width (75% at 1440).
- The size says 4:3. Stock's settings have an aspect field, but its only value is
  1 = 16:9 and the stock air app does nothing with it: it is sent as before.
- The headroom above 120 is what the goggle's Refresh Sync LEAD needs. It is
  0.27%, as 864p120's. LEAD held 1856x1044 at 120.19 fps on the Lite+
  (2026-12-23), within it.
- HTS 790 with VTS 1139, the 1440x1080 mode's timing, gave complete pictures at
  1920x1080 and 120 fps the same day (a patched `ot_vi.ko`, the ISP at 297 MHz):
  the sensor's side of it works.
- Focus Mode does nothing in 4:3, as at 864p.

## Does it help 120 fps?
Yes. Measured on the Lite+ 2026-12-23 (25.8 Mbps, 128 lines, 2 slices), a minute
a row, a mostly still bench scene:

| Mode | Mpx/s | Pictures/s | Skipped | Last slice, mean (worst) | QP |
|---|---|---|---|---|---|
| 1080p100 | 207 | 100 | 0 | 11.6 (14.9) ms | 31.0 |
| 864p120 | 159 | 120 | 0 | 8.6 (9.4) ms | 30.4 |
| 1408x1056@100 | 149 | 100 | 0 | 9.0 (9.8) ms | 29.0 |
| **1408x1056@120** | **178** | **120** | **0** | **8.9 (10.6) ms** | **31.9** |
| 1440x1080@120, `KA_4X3_1440=1` (45 s) | 187 | 120 | 0 | 9.5 (12.5) ms | 32.0 |
| 1856x1044@120, another run | 233 asked, about 218 done | 112.4 | 8 a second | 24.3 ms, queueing | |
| 1856x1044@120, `KA_FAST_ENC=1`, another run | 233 | 120 | 0 | 10.1 ms | 33 |

1408x1056@120 then ran 10 minutes with the corrected window: 120 pictures a second
in all 596 lines, 0 skipped, last slice 8.8 ms (worst 11.2), QP 31.6, 52 to 54 C,
`over_load` 0, nothing new in dmesg. The five short rows were with the first window
(and 1440x1080, whose window did not change); the columns read do not change the rate.

Also seen working, on a VRX Pro: Aspect Ratio to 16:9 and back from the menu, Rotate
180, the saved 4:3 back after a restart of the goggle, Refresh Sync holding at 120 Hz,
an FPV and a screen recording, the installed goggle build with this air unit (16:9),
and this goggle with 4:3 saved and an air unit without it (back to 16:9 by itself).
Not checked: a round object measured, Picture Size 80%, Calibrate Screen, the gallery's
live tile, the web view, and step 8 (AR9311).

The encoder's speed depends on the bitrate too: 1920x1080 in fast mode did 117
pictures a second at 26 Mbps and 120 at 9 Mbps and below. The 218 Mpx/s is from
about 26 Mbps, so 4:3 was measured at the full bitrate.

So the encoder's normal mode has about 18% to spare (14% at 1440x1080),
where 16:9 at this height needs the fast mode and its coarser picture. Against
864p120: 22% more rows (1056 for 864) for 27% less width.

## Test
Lite+ with a VRX Pro, both on their test builds; the goggle's Debug on; a moving
scene; a fan on the air unit; Max Bitrate AUTO and a strong link, so that the
stream runs at about 26 Mbps (a row measured lower does not count). The installed files stay beside the test ones.

1. Air unit: network mode, then a shell (`node net-live-lite.mjs` on the bench
   PC, `ssh root@192.168.2.1`). Note
   `sha256sum /usrdata/fpv/air/kestrel-air /usrdata/fpv/air/lib/libsns_os02k10.so`
   (the driver's own place if it is elsewhere: `find / -name 'libsns_os02k10*'`).
2. Copy the test binary to `/usrdata/fpv/air/kestrel-air.test` and the test
   driver to `/usrdata/fpv/air/lib-test/libsns_os02k10.so`. Rename the file
   `kestrel-air` to `kestrel-air.before-4x3`, and put the `test.once` wrapper of
   `lite-plus-1080p120.md` step 2 in its place, mode 755, with
   `kestrel-air.before-4x3` for `kestrel-air.installed` in its last line.
   `kestrel-air` may itself be another trial's wrapper: list the folder first, and
   never write over a `kestrel-air.installed` that is there (it is the original).
3. Receiver: note its hash, copy the test kestrel-gnd beside the installed one,
   stop the installed one and start the test one with the same arguments.
4. For each row write `test.once`, `reboot`, network mode again, pick the mode
   **on the goggle** (it sends its own at link-up), wait for the picture,
   `printf 'latlog=1\nirlog=1\n' > /tmp/ka-tune`, 60 s, and keep `/tmp/air.log`,
   `dmesg`, and `/proc/umap/{vi,vpss,venc,h265e}` before and after.
   - a. 1080p100, then 864p120: the references. They must be as in the table above.
   - b. Aspect Ratio 4:3 from 1080p100: 1408x1056 at 100
   - c. Aspect Ratio 4:3 from 864p120: 1408x1056 at 120
   - d. `export KA_4X3_1440=1` in `test.once`, the mode of c: 1440x1080 at 120
   - e. the better of c and d for 10 minutes, the temperature every 10 s
5. A row passes with its 100 or 120 pictures a second in every `latlog` line, 0
   skipped, no growth of venc's `over_load`, nothing new in dmesg, the QP no more
   than 1 above 1080p100's, and below 95 C. If c passes with the last slice within
   1 ms of 864p120's, 4:3 is worth its width at 120. If d does too, 1440x1080 is
   possible, on a VRX Pro.
6. On the goggle, in b and c: a round object is round; black at both sides; the
   HUD where it was; Picture Size 80% and Calibrate Screen; a recording with the
   screen as its source and one with FPV; the gallery's live tile; the web view;
   Rotate; Refresh Sync LEAD holding at 120. Aspect Ratio back to 16:9, then a
   restart of both: each unit's last choice comes back.
7. The old ways: the installed goggle build with the test air unit (16:9 only, no
   row), and the test goggle with the installed air unit (the same). A goggle that
   saved 4:3 for this unit must come back to 16:9 by itself with the latter.
8. The same on an AR9311 receiver, 1080p60 and 720p100 or 120: the picture is 4:3,
   97% of the height (93% on a 720p100 or 720p120 screen).
9. Put back: `mv kestrel-air.before-4x3 kestrel-air`, remove `kestrel-air.test`,
   `lib-test` and `test.once`, `sync`, `reboot`, compare the hashes with step 1's;
   the receiver likewise. Nothing is flashed: stock on the other bank is not touched.
