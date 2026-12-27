// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See rate2.c, which is First Light's (tanmatsu-first-light src/rate2.c).
#pragma once
#include "plat.h"
void rate2(const int16_t* in, int16_t* out, int frames);    // reads 6 samples before `in` and 8 after its end
