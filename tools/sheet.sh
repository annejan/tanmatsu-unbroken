#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
# A contact sheet: tools/sheet.sh out.png COLUMNS WIDTH BAR...
cd "$(dirname "$0")/.." || exit 1; out=$1; cols=$2; wide=$3; shift 3; d=$(mktemp -d "${TMPDIR:-/tmp}/sheet.XXXX")
nice -n 19 desktop/film stills "$d" "$@" 2>/dev/null
python3 - "$out" "$cols" "$wide" "$d"/*.ppm <<'P'
import sys, os
from PIL import Image, ImageDraw
out, cols, w = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); fs = sorted(sys.argv[4:]); h = w * 480 // 800
im = Image.new('RGB', (cols * (w + 4), -(-len(fs) // cols) * (h + 4)), (60, 60, 60)); d = ImageDraw.Draw(im)
for i, f in enumerate(fs):
    x, y = i % cols * (w + 4), i // cols * (h + 4); im.paste(Image.open(f).resize((w, h), Image.LANCZOS), (x, y)); d.text((x + 4, y + 2), os.path.basename(f)[:-4], fill=(255, 255, 0))
im.save(out)
P
rm -r "$d"
