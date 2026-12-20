#!/usr/bin/env bash
# Build the host preview tool and render PNG previews of every keyboard state.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$ROOT/build/host"
OUT="$ROOT/build/preview"
mkdir -p "$BUILD" "$OUT"

CXX="${CXX:-g++}"
PKG_CFLAGS="$(pkg-config --cflags cairo freetype2)"
PKG_LIBS="$(pkg-config --libs cairo freetype2)"

CORE_SRCS=("$ROOT"/core/src/*.cpp)
"$CXX" -std=c++17 -O2 -Wall -Wextra -I"$ROOT/core/include" $PKG_CFLAGS \
  "${CORE_SRCS[@]}" "$ROOT/core/tests/preview_main.cpp" -o "$BUILD/wb_preview" $PKG_LIBS

EMOJI="${WRISTBOARD_EMOJI_FONT:-}"
if [ -z "$EMOJI" ]; then
  for candidate in \
    "$ROOT/tizen-app/res/fonts/Emoji.ttf" \
    "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf" \
    "/usr/share/fonts/noto/NotoColorEmoji.ttf" \
    "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf" \
    "/tmp/opencode/wb-research/fonts/BreezeColorEmoji.ttf"; do
    if [ -f "$candidate" ]; then EMOJI="$candidate"; break; fi
  done
fi

"$BUILD/wb_preview" --fonts "$ROOT/tizen-app/res/fonts" --emoji "$EMOJI" --out "$OUT"

# Optional contact sheet when Pillow is available.
if python3 -c "import PIL" >/dev/null 2>&1; then
  python3 - "$OUT" <<'PY'
import glob, os, sys
from PIL import Image, ImageDraw
out = sys.argv[1]
files = sorted(glob.glob(os.path.join(out, "*.png")))
files = [f for f in files if not f.endswith("contact-sheet.png")]
if files:
    cols = 4
    rows = (len(files) + cols - 1) // cols
    cell_w, cell_h, label_h = 372, 372, 22
    sheet = Image.new("RGB", (cols * cell_w, rows * (cell_h + label_h)), (24, 24, 28))
    draw = ImageDraw.Draw(sheet)
    for i, f in enumerate(files):
        im = Image.open(f).convert("RGB")
        x = (i % cols) * cell_w + 6
        y = (i // cols) * (cell_h + label_h) + 6
        sheet.paste(im, (x, y))
        draw.text((x + 4, y + 362), os.path.basename(f), fill=(220, 220, 230))
    sheet.save(os.path.join(out, "contact-sheet.png"))
    print("wrote", os.path.join(out, "contact-sheet.png"))
PY
fi
