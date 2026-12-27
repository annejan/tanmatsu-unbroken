# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
"""Looks at the song without playing it: tools/wavcheck.py song.wav [spectrogram.png]"""
import sys, wave
import numpy as np
w = wave.open(sys.argv[1]); r = w.getframerate(); a = np.frombuffer(w.readframes(10**9), '<i2').reshape(-1, 2) / 32768
B = r * 240 / 110; bands = [(20, 120), (120, 300), (300, 1000), (1000, 3000), (3000, 10000)]
print('bar  peak   rms dB | dB in ' + ' '.join('%d-%d' % b for b in bands) + ' | side/mid dB')
for b in range(0, 82):
    s = a[int(b * B):int((b + 1) * B)]
    if len(s) < 1000: break
    f = np.abs(np.fft.rfft(s.mean(1) * np.hanning(len(s)))) ** 2 / len(s) ** 2 * 8 / 3 * 2; hz = np.fft.rfftfreq(len(s), 1 / r); db = lambda x: 10 * np.log10(x + 1e-10)
    print('%3d %6.3f %6.1f |' % (b, abs(s).max(), db((s ** 2).mean())), ' '.join('%6.1f' % db(f[(hz >= lo) & (hz < hi)].sum()) for lo, hi in bands), '| %5.1f' % db(((s[:, 0] - s[:, 1]) ** 2).mean() / max((s.sum(1) ** 2).mean(), 1e-9)))
print('peak %.3f, samples at the limit %d, DC %.4f %.4f, largest step between samples %.3f' % (abs(a).max(), (abs(a) > .97).sum(), *a.mean(0), abs(np.diff(a, axis=0)).max()))
if len(sys.argv) > 2:
    from PIL import Image
    n, hop = 2048, int(len(a) / 1600); m = a.mean(1); q = np.array([np.abs(np.fft.rfft(m[i:i + n] * np.hanning(n))) for i in range(0, len(m) - n, hop)]).T
    rows = (np.geomspace(40, 10000, 500) / (r / n)); im = 20 * np.log10(q[np.clip(rows.astype(int), 1, n // 2)] + 1e-3)[::-1]; Image.fromarray(np.uint8(np.clip((im + 30) * 4, 0, 255))).save(sys.argv[2])
