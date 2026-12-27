# Notes

Made in the night of 2026-12-27, from 04:54. The whole film is one polyline, so there is one renderer
(`src/line.c`) and a scene is a function that gives points (`src/scenes.c`). `src/film.c` has the plan, the
morphs between scenes, the colours and the words; `src/song.c` the score and the synthesiser.

## How a picture is made

- A scene gives up to some thousands of points: place, radius, brightness, colour. A morph mixes the points of
  two scenes, from one end of the line to the other.
- `line_add()` makes segments, half on each core, and lists them per strip of 16 columns of the picture.
- Both cores take strips. A strip is 16 x 480 pixels of 16 bits in internal RAM: 7 bits of cover, 7 of colour.
  A pixel's cover comes from its distance to the segment; the larger value stays. The two fields together are
  the index in a table of 16384 colours, so a pixel is one lookup.
- The finished strip goes turned into one of the panel's own three framebuffers. Cells of 16 x 32 with
  nothing in them, now and before, are left alone. No PPA, no second copy.
- A segment ends on the line that halves the corner with the next one. So glow and edge meet without beads.
- The picture is made for the refresh on which it will be seen: `film_pace()` has 1, 2 or 3 refreshes a picture.
- The clock is the codec's place in the song. The song is made ahead by a task of low priority on core 1.

Turned: picture (x, y) is panel word `x * 480 + 479 - y`, as the PPA does with 270 degrees.

## Measured on the badge

The whole film, the silent test build of 2026-12-27 06:02, song made in the background, 179.5 s:

| Scene | Pictures | Pictures a second | Late | Mean ms | of which points | Worst ms |
|---|---|---|---|---|---|---|
| wave | 1042 | 60 | 1 | 5.57 | 0.39 | 61.00 |
| title | 262 | 30 | 0 | 17.85 | 1.71 | 27.14 |
| walk | 785 | 30 | 0 | 21.17 | 1.23 | 26.93 |
| record | 523 | 30 | 0 | 20.02 | 2.51 | 31.47 |
| spring | 785 | 30 | 0 | 22.08 | 3.34 | 33.49 |
| jumper | 784 | 30 | 1 | 21.96 | 3.70 | 33.37 |
| fill | 523 | 30 | 2 | 20.18 | 1.82 | 36.42 |
| eye | 774 | 30, and 20 in its first 1.1 s | 0 | 30.90 | 7.86 | 40.17 |
| out | 399 | 30, and 20 for 1.2 s of its morph | 0 | 11.67 | 1.62 | 40.76 |

5877 pictures, 4 late, 0 gaps in the sound. The one of 61 ms in the wave was not there in two earlier runs
(worst 12.3 ms); its cause is not known. Internal RAM 156 KB free (147 KB at the least), PSRAM 6.6 MB free.
The song takes 27 s of core 1 by itself and was whole after 55 s beside the film.

The first run, with floats per pixel row and 32-column strips, had 26.9 pictures a second and 4.8 in its slowest
second. Vectors (PIE), narrower strips and the points on both cores came first and were not measured apart. What
helped after that, at the bar given (whole picture, ms):

| Change | Bar | Before | After |
|---|---|---|---|
| segments cut on the corner's own line, no round caps at every joint | 51, jumper | 109.4 | 62.6 |
| the same | 63, fill | 138.5 | 61.5 |
| straight runs as one segment, narrower glow | 63, fill | 61.5 | 39.9 |
| cover and colour as one table index (7 + 7 bits, no dither) | 65, eye, colours only | 10.6 | 7.6 |
| limits of a column stepped in integers, not worked out in floats | 63, fill | 35.9 | 33.1 |

Checked: the vector code gives the same as the C code in 256000 random pixels (`line_test()`, at the start of
every test build). The panel's own framebuffer was read back at bars 14.3, 34.5, 45, 51, 63 and 78.2 and is the
PC's picture. A test build that hangs is back in the launcher after 30 s, with the tasks in the log.
The address and undefined-behaviour sanitizers find nothing in `desktop/film cost`.

Sound, from the WAV on the PC: peak 0.92, no sample at the limit, no DC (0.0003), -13 to -17 dB RMS from bar 3 on.
Doubled to 44100 Hz by `rate2()` in the same blocks as on the badge: no clipping, images 35 dB down.

The release settings (no console, `sdkconfigs/release`) ran once as a silent test build, from start to end and back
to the launcher. On the badge since 06:16: the release build, 365232 bytes, 6 AppFS pages, crc32 5a43e954.

## Not tested

- The sound by ear, on the badge or anywhere: the owner slept. The release build was never started.
- Leaving by a key or the power button: nobody was there to press one.
- The panel by eye or camera: the turn is from the framebuffer and the PPA's rule, not from a photo.
- The Konsool, headphones, and a badge with a card in it.

## Lessons for the skill

- A software renderer can go straight into the panel's own framebuffers, turned, from strips in internal RAM: all
  750 cells of 800x480 cost 7.6 ms on both cores with a table lookup for each pixel. No PPA and no picture in PSRAM.
  Source: `colours()` in src/line.c. Badge: yes. Belongs: port-game display.md.
- PIE paid here, unlike in PonyCamp's lighting: the pixel is arithmetic only (distance, clamp, multiply, maximum), 8 at
  a time with no texel fetch. `esp.vmax.u16` of cover above colour in one 16-bit word is a blend that needs no
  order. Source: `FULL` and `BARE` in src/line.c. Badge: yes. Belongs: port-game measuring.md.
- After the vectors, the set-up of a column cost more than its pixels: short segments, 1 to 3 vectors a column. Fewer
  segments and no overdraw at joints took it from 109 to 63 ms, with the same vectors. Source: the table above.
  Badge: yes. Belongs: port-game symptoms.
- Choose the refresh for which a picture is made, draw it for that time, and hold it until then. 1, 2 or 3 refreshes
  by scene is steady; as fast as possible is not. Source: main/panel.c and `film_pace()`. Badge: yes, 4 of 5877
  late. Belongs: port-game display.md.
- For a silent run at night the codec still gets zeros, so its place is the film's clock as with sound. Source:
  `sound_task()` in main/main.c. Badge: yes. Belongs: tanmatsu unattended.md.
- An app without a card can keep test pictures in `/int`, but the BSP does not mount it: mount `locfd` with
  `esp_vfs_fat_spiflash_mount_rw_wl()` and never let it format. Three pictures packed as runs take 0.7 MB; nine
  filled the partition. Delete the last run's at the start. Badge: yes. Belongs: tanmatsu unattended.md.
- Install after a failed build put the old binary on the badge, and its numbers looked like a change that did not
  help. Delete the .bin before a build. Source: this session, 05:28. Badge: yes. Belongs: tanmatsu unattended.md.
- Frame differences of the PC's video, against the median of their neighbours, found four faults that contact sheets
  did not show: a trigger that slipped, a camera that raced, a fade in 32 steps, and points that jumped at the
  start of a morph. Source: this session. Badge: no. Belongs: port-game diagnostics.md.
- A picture of an oscillator stands still when it starts where the oscillator's phase wraps, stored beside the
  samples. A zero crossing slips as soon as the wave has two. Source: `scene_wave()`. Badge: yes. Belongs:
  port-game other-ports.md.
