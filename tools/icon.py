# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
"""The app's icons: the cat from the film, in one line."""
from PIL import Image, ImageDraw
v = [(-40, 0), (-20, 0), (0, 0), (-3, 16), (3, 34), (12, 46), (8, 56), (8, 70), (15, 63), (23, 63), (30, 70), (30, 56), (26, 46), (35, 34), (41, 16), (38, 0), (52, 2), (64, 10), (70, 24)]
def spline(p, n=12):
    o = []
    for i in range(len(p) - 1):
        a, b, c, d = p[max(i - 1, 0)], p[i], p[i + 1], p[min(i + 2, len(p) - 1)]
        for k in range(n):
            t = k / n; o.append(tuple(.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in (0, 1)))
    return o + [p[-1]]
S = 1024; stops = [(255, 196, 120), (255, 120, 110), (190, 110, 255), (90, 170, 255)]
for size, thick in ((16, 92), (32, 66), (64, 52)):
    im = Image.new('RGB', (S, S), (3, 4, 12)); d = ImageDraw.Draw(im); pts = spline(v); k = S / 92
    for i, (x, y) in enumerate(pts):
        f = i / len(pts) * 2.999; a, b = stops[int(f)], stops[int(f) + 1]; c = tuple(int(a[j] + (b[j] - a[j]) * (f % 1)) for j in range(3)); X, Y = (x + 27) * k, S * .87 - y * k
        d.ellipse((X - thick / 2, Y - thick / 2, X + thick / 2, Y + thick / 2), fill=c)
    im.resize((size, size), Image.LANCZOS).save(f'metadata/icon{size}.png')
