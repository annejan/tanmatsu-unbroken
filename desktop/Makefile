# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
film: main.c $(wildcard ../src/*.c ../src/*.h)
	nice -n 19 gcc -std=gnu17 -O2 -g -ffast-math -Wall -Wextra -Wno-misleading-indentation -Wno-parentheses $(SAN) -o $@ main.c ../src/*.c -lm
