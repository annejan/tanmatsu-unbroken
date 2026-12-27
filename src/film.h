// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The film: one line, from the first dot to the last.
#pragma once
#include "line.h"
#include "song.h"
typedef struct { uint8_t led[6][3]; uint8_t keys; } lights_t;
bool film_init(void);
void film_frame(float t, uint16_t* panel, drawn_t* had, lights_t* lights);  // the picture at t seconds
int  film_scene(float t);
int  film_pace(float t);          // refreshes of the panel for each picture, so that the motion is steady: 60, 30 or 20 pictures a second
enum { SCENES = 9 };
extern const char* const film_names[SCENES];
extern uint32_t film_us_points;     // the time the last picture's points took
