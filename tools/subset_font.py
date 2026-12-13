#!/usr/bin/env python3
"""Regenerate resources/fonts/NotoSansJP-subset.ttf.

Qt for WebAssembly only ships DejaVu, so the Japanese UI would render as tofu. Shipping the full variable Noto Sans JP would add ~9.6 MB to
the download, so the build embeds a static Regular instance subset to exactly
the characters the UI source files use (~540 glyphs, ~114 KiB).

Run this after adding new Japanese strings to the UI:

    python -m pip install fonttools
    python tools/subset_font.py path/to/NotoSansJP.ttf

The source font is the variable Noto Sans JP (wght 100–900) from Google Fonts;
it is instanced at wght=400 first, because its default instance is Thin.
"""

import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "resources" / "fonts" / "NotoSansJP-subset.ttf"
SOURCE_DIRS = (
    (ROOT / "qml", "*.qml"),
    (ROOT / "src", "*.cpp"),
    (ROOT / "src", "*.h"),
)


def used_characters() -> str:
    chars = set()
    for base, pattern in SOURCE_DIRS:
        if not base.is_dir():
            continue
        for path in sorted(base.rglob(pattern)):
            chars.update(path.read_text(encoding="utf-8"))
    # printable ASCII plus every non-ASCII character appearing in the sources
    keep = {chr(c) for c in range(0x20, 0x7F)} | {c for c in chars if ord(c) > 0x7F}
    keep.discard("\ufeff")
    return "".join(sorted(keep))


def main(source_font: str) -> int:
    src_path = Path(source_font)
    if not src_path.is_file():
        print(f"error: source font not found: {src_path}", file=sys.stderr)
        return 1

    from fontTools.ttLib import TTFont

    chars = used_characters()
    print(f"{len(chars)} characters kept")

    OUT.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)
        charfile = tmp_dir / "chars.txt"
        charfile.write_text(chars, encoding="utf-8")

        with TTFont(src_path) as src_tt:
            is_variable = "fvar" in src_tt

        subset_input = src_path
        if is_variable:
            static = tmp_dir / "regular.ttf"
            subprocess.run([sys.executable, "-m", "fontTools.varLib.instancer",
                            str(src_path), "wght=400", "-o", str(static)], check=True)
            subset_input = static

        subprocess.run([sys.executable, "-m", "fontTools.subset", str(subset_input),
                        f"--text-file={charfile}", f"--output-file={OUT}",
                        "--layout-features=", "--no-hinting",
                        "--name-IDs=0,1,2,3,4,5,6,13,14"], check=True)

    # instancing leaves the variable font's "Thin" name records behind
    with TTFont(OUT) as font:
        for nid, value in ((1, "Noto Sans JP"), (2, "Regular"),
                           (3, "NotoSansJP-Regular"),
                           (4, "Noto Sans JP Regular"), (6, "NotoSansJP-Regular")):
            font["name"].setName(value, nid, 3, 1, 0x409)
            font["name"].setName(value, nid, 1, 0, 0)
        cmap = font.getBestCmap() or {}
        missing = [ch for ch in chars if ord(ch) not in cmap]
        if missing:
            preview = " ".join(f"{ch!r}(U+{ord(ch):04X})" for ch in missing[:20])
            print(f"warning: {len(missing)} character(s) missing from font: {preview}",
                  file=sys.stderr)
        font.save(OUT)

    print(f"{OUT.relative_to(ROOT).as_posix()}: {OUT.stat().st_size / 1024:.0f} KiB")
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    sys.exit(main(sys.argv[1]))
