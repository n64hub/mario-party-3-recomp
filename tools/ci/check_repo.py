"""Repo checks CI runs without the ROM.

1. No ROM or ROM-derived data is tracked: ROM extensions, the generated RecompiledFuncs/ and rsp/
   output, roms/ and extracted/, any file starting with an N64 ROM header in any byte order, and
   any file big enough to be a RAM or ROM dump.
2. Every tracked .toml parses.
3. Every tracked Python file compiles (most tools read the ROM at import, so they can't be run).
4. docs/minigames.md's Widescreen column agrees with patches/widescreen.c: a row says "4:3" exactly when its overlay
   is in overlays_4x3, "narrower: N" exactly when it is in short_scenes at N, and "zoomed to N" exactly when it is in
   zoomed_scenes at N, and "curtains" exactly when it is in curtain_scenes, so a change to any of the lists is a change to the doc's row in the same commit. Every cell is one of the forms the doc's head explains, an overlay has
   one row, and one nobody has played (Played "none") isn't said to fill.

    py -3 -I tools/ci/check_repo.py
"""
import re
import subprocess
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

ROM_EXTENSIONS = {".z64", ".n64", ".v64", ".rom"}
# Generated from the ROM by N64Recomp / RSPRecomp, or the ROM itself (see .gitignore).
ROM_DERIVED_DIRS = ("roms/", "extracted/", "RecompiledFuncs/", "rsp/")
# The first word of an N64 ROM in .z64, .v64 and .n64 byte order.
ROM_MAGICS = (b"\x80\x37\x12\x40", b"\x37\x80\x40\x12", b"\x40\x12\x37\x80")
# RDRAM dumps are 4 or 8 MB and ROMs larger. The launcher's fonts (assets/, RecompFrontend's Chiaro at up to 6 MB) are
# the only tracked files near that size, so they are left out of the size check by their extension.
MAX_FILE_SIZE = 4 * 1024 * 1024
FONT_EXTENSIONS = {".otf", ".ttf"}
# docs/minigames.md's Widescreen cells, as its head explains them.
WIDESCREEN_CELL = re.compile(r"fills|fills to \d\.\d+: \S.*|narrower: \d\.\d+|zoomed to \d\.\d+: \S.*|curtains: \S.*|4:3: \S.*|not seen: \S.*")


def tracked_files() -> list[str]:
    out = subprocess.run(["git", "ls-files", "-z"], cwd=ROOT, check=True, capture_output=True).stdout
    return [p for p in out.decode().split("\0") if p]


def minigames_doc_errors() -> list[str]:
    widescreen = (ROOT / "patches/widescreen.c").read_text(encoding="utf-8")
    held = re.search(r"overlays_4x3\[\] = \{([^}]*)\}", widescreen)
    short = re.search(r"short_scenes\[\] = \{(.*?)^\};", widescreen, re.S | re.M)
    zoomed = re.search(r"zoomed_scenes\[\] = \{(.*?)^\};", widescreen, re.S | re.M)
    curtains = re.search(r"curtain_scenes\[\] = \{([^}]*)\}", widescreen)
    if not held or not short or not zoomed or not curtains:
        return ["patches/widescreen.c: overlays_4x3, short_scenes, zoomed_scenes or curtain_scenes not found, so "
                "docs/minigames.md can't be checked"]
    held = {int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]+", held.group(1))}
    curtains = {int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]+", curtains.group(1))}
    pairs = r"\{\s*(0x[0-9A-Fa-f]+),\s*([0-9.]+)f\s*\}"
    short = {int(o, 16): float(a) for o, a in re.findall(pairs, short.group(1))}
    zoomed = {int(o, 16): float(a) for o, a in re.findall(pairs, zoomed.group(1))}
    errors = []
    doc = (ROOT / "docs/minigames.md").read_text(encoding="utf-8")
    rows = re.findall(r"^\| [^|]*\((0x[0-9A-Fa-f]+)\) \| ([^|]*?) \| ([^|]*?) \|", doc, re.M)
    if not rows:
        return ["docs/minigames.md: no minigame rows found"]
    seen = set()
    for overlay, cell, played in rows:
        overlay = int(overlay, 16)
        where = f"docs/minigames.md: overlay 0x{overlay:02X}"
        if overlay in seen:
            errors.append(f"{where} has two rows")
        seen.add(overlay)
        if not WIDESCREEN_CELL.fullmatch(cell):
            errors.append(f"{where} says {cell!r}, which is none of the forms the doc's head explains")
        if cell.startswith("fills") and played == "none":
            errors.append(f"{where} says {cell!r}, but nobody has played it: say \"not seen: why\"")
        cap = re.match(r"narrower: ([0-9.]+)", cell)
        if cell.startswith("4:3") != (overlay in held):
            errors.append(f"{where} says {cell!r}, but it is {'' if overlay in held else 'not '}in overlays_4x3")
        if cell.startswith("curtains") != (overlay in curtains):
            errors.append(f"{where} says {cell!r}, but it is {'' if overlay in curtains else 'not '}in curtain_scenes")
        if overlay in short and (not cap or float(cap.group(1)) != short[overlay]):
            errors.append(f"{where} says {cell!r}, but short_scenes draws it to {short[overlay]}")
        if cap and overlay not in short:
            errors.append(f"{where} says {cell!r}, but it is not in short_scenes")
        zoom = re.match(r"zoomed to ([0-9.]+):", cell)
        if overlay in zoomed and (not zoom or float(zoom.group(1)) != zoomed[overlay]):
            errors.append(f"{where} says {cell!r}, but zoomed_scenes zooms it to {zoomed[overlay]}")
        if zoom and overlay not in zoomed:
            errors.append(f"{where} says {cell!r}, but it is not in zoomed_scenes")
    return errors


def main() -> int:
    errors = []
    for rel in tracked_files():
        path = ROOT / rel
        if not path.is_file():  # submodules
            continue
        if path.suffix.lower() in ROM_EXTENSIONS:
            errors.append(f"{rel}: ROM file extension")
        if rel.startswith(ROM_DERIVED_DIRS):
            errors.append(f"{rel}: generated from the ROM")
        with path.open("rb") as f:
            if f.read(4) in ROM_MAGICS:
                errors.append(f"{rel}: starts with an N64 ROM header")
        if path.stat().st_size > MAX_FILE_SIZE and path.suffix.lower() not in FONT_EXTENSIONS:
            errors.append(f"{rel}: {path.stat().st_size} bytes, larger than any source file should be (a dump?)")
        if path.suffix == ".toml":
            try:
                tomllib.loads(path.read_text(encoding="utf-8"))
            except (tomllib.TOMLDecodeError, UnicodeDecodeError) as e:
                errors.append(f"{rel}: invalid TOML: {e}")
        if path.suffix == ".py":
            try:
                compile(path.read_bytes(), rel, "exec")
            except SyntaxError as e:
                errors.append(f"{rel}:{e.lineno}: {e.msg}")
    errors += minigames_doc_errors()
    for e in errors:
        print(e, file=sys.stderr)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
