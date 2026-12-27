# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
"""The panel's own picture from a test run, turned upright: tools/rle2png.py shot.rle out.png [upright.ppm to compare with]"""
import sys
import numpy as np
from PIL import Image
a = np.fromfile(sys.argv[1], '<u2').reshape(-1, 2); p = np.repeat(a[:, 1], a[:, 0]); assert len(p) == 480 * 800, len(p)
p = p.reshape(800, 480)[:, ::-1].T; im = np.stack([(p >> 11) * 255 // 31, (p >> 5 & 63) * 255 // 63, (p & 31) * 255 // 31], -1).astype(np.uint8); Image.fromarray(im).save(sys.argv[2])
if len(sys.argv) > 3: b = np.asarray(Image.open(sys.argv[3])).astype(int); print('mean difference %.2f of 255' % abs(b - im).mean())
