#!/usr/bin/env python3
"""Assemble the deployable site from a Qt wasm build, with hashed file names.

GitHub Pages serves everything with Cache-Control: max-age=600, so a browser
can keep using the previous Snowflake3D.js/.wasm for ten minutes after a
deploy. Putting the content hash in the file name makes every new build a new
URL, so only index.html (the entry point, which cannot be renamed) can be
served stale, and it always points at assets that match it.

    python3 wasm/make-dist.py <build-dir> <out-dir>
"""

import hashlib
import re
import sys
from pathlib import Path

APP = "Snowflake3D"


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()[:8]


def replace_required(text: str, pattern: str, replacement: str, label: str) -> str:
    new_text, count = re.subn(pattern, replacement, text)
    if count == 0:
        raise RuntimeError(f"failed to patch {label}")
    return new_text


def main(build_dir: str, out_dir: str) -> int:
    build = Path(build_dir).resolve()
    out = Path(out_dir).resolve()

    if build == out:
        print("error: build-dir and out-dir must be different directories", file=sys.stderr)
        return 1

    missing = [f for f in (f"{APP}.js", f"{APP}.wasm", "qtloader.js", "index.html")
               if not (build / f).is_file()]
    if missing:
        print(f"error: missing build output: {', '.join(missing)}", file=sys.stderr)
        return 1

    # ── wasm ───────────────────────────────────────────────────────────────
    wasm = (build / f"{APP}.wasm").read_bytes()
    wasm_name = f"{APP}.{digest(wasm)}.wasm"

    # ── emscripten glue: it loads the wasm by name, so patch before hashing ─
    js = (build / f"{APP}.js").read_text(encoding="utf-8")
    try:
        js = replace_required(
            js,
            rf"""(['"]){re.escape(APP)}\.wasm\1""",
            lambda m: f"{m.group(1)}{wasm_name}{m.group(1)}",
            f"{APP}.js -> {APP}.wasm",
        )
    except RuntimeError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    js_name = f"{APP}.{digest(js.encode('utf-8'))}.js"

    # ── Qt loader ──────────────────────────────────────────────────────────
    loader = (build / "qtloader.js").read_bytes()
    loader_name = f"qtloader.{digest(loader)}.js"

    # ── page shell ─────────────────────────────────────────────────────────
    html = (build / "index.html").read_text(encoding="utf-8")
    try:
        html = replace_required(
            html,
            rf"""src=(['"]){re.escape(APP)}\.js\1""",
            lambda m: f"src={m.group(1)}{js_name}{m.group(1)}",
            f"index.html -> {APP}.js",
        )
        html = replace_required(
            html,
            r"""src=(['"])qtloader\.js\1""",
            lambda m: f"src={m.group(1)}{loader_name}{m.group(1)}",
            "index.html -> qtloader.js",
        )
    except RuntimeError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1

    # Remove stale outputs of earlier runs, and only those: out-dir may be any
    # directory, so never delete files this script did not write.
    out.mkdir(parents=True, exist_ok=True)
    generated = re.compile(
        rf"(?:{re.escape(APP)}\.[0-9a-f]{{8}}\.(?:wasm|js)|qtloader\.[0-9a-f]{{8}}\.js|index\.html)"
    )
    for f in out.iterdir():
        if f.is_file() and generated.fullmatch(f.name):
            f.unlink()

    (out / wasm_name).write_bytes(wasm)
    (out / js_name).write_text(js, encoding="utf-8")
    (out / loader_name).write_bytes(loader)
    (out / "index.html").write_text(html, encoding="utf-8")

    for f in sorted(out.iterdir()):
        print(f"{f.stat().st_size / 1024:10.1f} KiB  {f.name}")
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    sys.exit(main(sys.argv[1], sys.argv[2]))
