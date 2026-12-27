# Unbroken, on the Tanmatsu

A demo of three minutes for the Tanmatsu badge (ESP32-P4, no GPU). From the first second to the last it is
**one line**: a single polyline that is never lifted from the paper. No card, no files: picture and
music are made by the program.

| | |
|---|---|
| ![The walk along the water](docs/still-1.png) | ![The record: its groove is the music that plays](docs/still-2.png) |
| ![Inside a spring](docs/still-3.png) | ![The jumper](docs/still-4.png) |
| ![The curve that fills everything](docs/still-5.png) | ![The eye, after Claude Mellan](docs/still-6.png) |

Pictures made on a PC by the same code.

| Bar | Second | Picture |
|---|---|---|
| 0 | 0 | a dot, a line, and the lead voice as its wave |
| 8 | 17 | the line writes the title |
| 12 | 26 | it goes for a walk along the water, then takes the bicycle |
| 24 | 52 | the front wheel is a record; the groove is cut from the music |
| 32 | 70 | through a spring |
| 44 | 96 | a jumper is knitted, and pulled out again |
| 56 | 122 | a Hilbert curve fills the picture, finer with every step of the music |
| 64 | 140 | an eye as one spiral, thick where it is dark, as Claude Mellan engraved a face in 1649 |
| 76 | 166 | the lid is the line again; the rider winds it up and goes home to the dot |

Any key leaves, the volume keys work. NOTES.md has what was measured, and what was not tested.

## Build and run

- `make build DEVICE=tanmatsu RELEASE=1` (ESP-IDF v6.0.2), then `make install DEVICE=tanmatsu RELEASE=1` and `make run DEVICE=tanmatsu`.
- `TEST=1` is a silent build for a badge with nobody at it: see the top of `main/main.c`.
- `make -C desktop`: the same code on a PC. `desktop/film stills DIR BAR...`, `desktop/film video FPS FROMBAR TOBAR` (raw rgb565le, 800x480), `desktop/film wav OUT.wav`, `desktop/film cost`.
- `tools/sheet.sh OUT.png COLUMNS WIDTH BAR...` makes a contact sheet.

## Licence

MIT. The letters are unscii-16 by Viznut, public domain (CC0-1.0). `tpk_crashlog` is from tanmatsu-port-kit, MIT.
