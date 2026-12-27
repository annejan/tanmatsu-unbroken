// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Every scene is a function that says where the line runs at time t. It returns the number of points.
#pragma once
#include "film.h"
typedef int (*scene_fn)(float t, pt* p);
int scene_wave(float t, pt* p);
int scene_title(float t, pt* p);
int scene_walk(float t, pt* p);
int scene_record(float t, pt* p);
int scene_spring(float t, pt* p);
int scene_knit(float t, pt* p);
int scene_fill(float t, pt* p);
int scene_eye(float t, pt* p);
int scene_out(float t, pt* p);
bool scenes_init(void);
INLINE pt at(float x, float y, float r, float b, float c) { return (pt){x, y, r, b, c, 0}; }
// a smooth way through n places, `each` points for a piece; returns the points written
int spline(const float (*v)[2], int n, int each, pt* out);
extern float scene_reach;       // a scene can ask for a narrower glow than its plan says; 0 when it does not
void walk_wet(float t, float x[2], float* push);      // where wheels or feet touch the water in scene_walk(), and how hard
