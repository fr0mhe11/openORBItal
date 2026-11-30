#!/usr/bin/env python3
"""Generate a complete binary Qt resource (breeze-icons.rcc) from a breeze-icons checkout.

All symlinks are dereferenced into Qt resource aliases so every icon name
(including -symbolic variants and fallback aliases) resolves cleanly on Android
at :/icons/breeze/... with zero AssetManager I/O overhead.
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
from pathlib import Path
from xml.sax.saxutils import escape


CATEGORIES = (
    "actions",
    "animations",
    "applets",
    "apps",
    "categories",
    "devices",
    "emblems",
    "emotes",
    "mimetypes",
    "places",
    "preferences",
    "status",
)


def main() -> int:
    parser = argparse.ArgumentParser(description="Build breeze-icons.rcc")
    parser.add_argument("--icons-dir", required=True, help="Path to breeze-icons/icons directory")
    parser.add_argument("--rcc", required=True, help="Path to Qt rcc executable")
    parser.add_argument("--output", required=True, help="Output .rcc file path")
    parser.add_argument("--work-dir", required=True, help="Working directory for generated files")
    args = parser.parse_args()

    icons_dir = Path(args.icons_dir).resolve()
    work_dir = Path(args.work_dir).resolve()
    output_rcc = Path(args.output).resolve()
    work_dir.mkdir(parents=True, exist_ok=True)
    output_rcc.parent.mkdir(parents=True, exist_ok=True)

    # 1. Build index.theme from breeze.theme.in + commonthemeinfo.theme.in
    theme_header = (icons_dir / "breeze.theme.in").read_text(encoding="utf-8")
    theme_common = (icons_dir / "commonthemeinfo.theme.in").read_text(encoding="utf-8")
    index_theme = work_dir / "index.theme"
    index_theme.write_text(theme_header + "\n" + theme_common, encoding="utf-8")

    # 2. Collect all SVG icons (resolving symlinks to their real target file)
    entries: list[tuple[str, str]] = [("index.theme", str(index_theme))]
    seen_aliases: set[str] = {"index.theme"}

    for category in CATEGORIES:
        cat_dir = icons_dir / category
        if not cat_dir.is_dir():
            continue
        for dirpath, _dirnames, filenames in os.walk(cat_dir):
            for fname in sorted(filenames):
                if not fname.endswith(".svg"):
                    continue
                full = Path(dirpath) / fname
                try:
                    real = full.resolve(strict=True)
                except OSError:
                    continue
                if not real.is_file():
                    continue
                rel = full.relative_to(icons_dir).as_posix()
                if rel in seen_aliases:
                    continue
                seen_aliases.add(rel)
                entries.append((rel, str(real)))

    qrc_path = work_dir / "breeze-icons.qrc"
    with qrc_path.open("w", encoding="utf-8") as f:
        f.write('<!DOCTYPE RCC><RCC version="1.0">\n')
        f.write('  <qresource prefix="/icons/breeze">\n')
        for alias, target in entries:
            f.write(f'    <file alias="{escape(alias)}">{escape(target)}</file>\n')
        f.write("  </qresource>\n")
        f.write("</RCC>\n")

    print(f"[build-breeze-rcc] Packaging {len(entries)} Breeze icon entries into {output_rcc}...")
    cmd = [args.rcc, "--binary", "--compress-algo", "zlib", "-o", str(output_rcc), str(qrc_path)]
    subprocess.run(cmd, check=True)
    size_mb = output_rcc.stat().st_size / (1024 * 1024)
    print(f"[build-breeze-rcc] Done: {output_rcc} ({size_mb:.1f} MB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

