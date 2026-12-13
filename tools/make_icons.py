#!/usr/bin/env python3
"""Derive the platform icons from packaging/Snowflake3D.png (256x256 RGBA).

  resources/icons/Snowflake3D.ico  Windows exe icon (16-256 px), via Snowflake3D.rc
  wasm/index.html                  64 px favicon, inlined as a data URI so the
                                   WebAssembly dist needs no extra file

The PNG itself is used as is: the AppImage and the window icon (Qt resource
:/icons/Snowflake3D.png) take it directly.

Run this after changing packaging/Snowflake3D.png:

    python tools/make_icons.py

Requires Pillow (pip install pillow).
"""

import base64
import io
import re
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "packaging" / "Snowflake3D.png"
ICO = ROOT / "resources" / "icons" / "Snowflake3D.ico"
INDEX = ROOT / "wasm" / "index.html"
ICO_SIZES = [(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)]
FAVICON_SIZE = 64
FAVICON_RE = re.compile(r'<link rel="icon"[^>]*>')


def main() -> int:
    src = Image.open(SOURCE).convert("RGBA")
    if src.size != (256, 256):
        print(f"error: {SOURCE.name} must be 256x256, got {src.size}", file=sys.stderr)
        return 1

    ICO.parent.mkdir(parents=True, exist_ok=True)
    src.save(ICO, format="ICO", sizes=ICO_SIZES)
    print(f"{ICO.relative_to(ROOT).as_posix()}: {ICO.stat().st_size / 1024:.1f} KiB")

    buf = io.BytesIO()
    src.resize((FAVICON_SIZE, FAVICON_SIZE), Image.LANCZOS).save(buf, format="PNG", optimize=True)
    link = ('<link rel="icon" type="image/png" href="data:image/png;base64,'
            + base64.b64encode(buf.getvalue()).decode("ascii") + '">')
    html = INDEX.read_text(encoding="utf-8")
    if FAVICON_RE.search(html):
        html = FAVICON_RE.sub(lambda _: link, html, count=1)
    else:
        html, n = re.subn(r"</head>", lambda _: link + "\n</head>", html, count=1)
        if n != 1:
            print(f"error: no </head> in {INDEX.name} to put the favicon before", file=sys.stderr)
            return 1
    INDEX.write_text(html, encoding="utf-8", newline="\n")
    print(f"{INDEX.relative_to(ROOT).as_posix()}: favicon {len(buf.getvalue()) / 1024:.1f} KiB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
