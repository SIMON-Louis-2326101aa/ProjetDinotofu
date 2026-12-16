#!/usr/bin/env python3
"""
Extract frequent French UI menu titles, subtitles, and option labels from src/
into assets/lang/template.lang so new community/external language packs
(es.lang, de.lang, etc.) can be created without recompiling Dinotofu.
"""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC_DIR = ROOT / "src"
OUT_PATH = ROOT / "assets" / "lang" / "template.lang"

PATTERNS = [
    re.compile(r'MenuScreen\s+\w+\s*\(\s*"([^"\n]{3,90})"'),
    re.compile(r'\.addSubtitle\s*\(\s*"([^"\n]{3,90})"'),
    re.compile(r'\.addOption\s*\(\s*[^,\n]+,\s*"([^"\n]{3,90})"'),
    re.compile(r'\.addBackOption\s*\(\s*"([^"\n]{2,50})"'),
    re.compile(r'MessageScreen::show\s*\(\s*"([^"\n]{3,90})"'),
]

EXCLUDE_SUBSTRINGS = ("\\n", "\\t", " = ", "http", ".json", ".hpp", ".cpp")


def main() -> int:
    counts: dict[str, int] = {}
    for cpp in sorted(SRC_DIR.rglob("*.cpp")):
        if "interface/qt" in str(cpp):
            continue
        text = cpp.read_text(encoding="utf-8", errors="replace")
        for rx in PATTERNS:
            for m in rx.finditer(text):
                raw = m.group(1).strip()
                if not raw or any(bad in raw for bad in EXCLUDE_SUBSTRINGS):
                    continue
                if raw.isascii() and raw.replace("_", "").replace(".", "").isdigit():
                    continue
                counts[raw] = counts.get(raw, 0) + 1

    # Prioritize frequently reused UI strings, then alphabetical
    ordered = sorted(counts.items(), key=lambda kv: (-kv[1], kv[0]))
    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    lines = [
        "# Dinotofu external UI language pack template",
        "# Copy this file to assets/lang/<code>.lang (e.g. es.lang, de.lang) and translate the right-hand side.",
        "# Format: Exact French UI text = Translated text",
        "# Prefix entries ending with ': ' or ' — ' also translate dynamic lines automatically.",
        f"# Extracted {len(ordered)} unique menu titles/labels from src/.",
        "",
    ]
    for text, freq in ordered:
        if freq >= 2 or text.isupper() or len(text) <= 45:
            lines.append(f"{text} = {text}")

    OUT_PATH.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Wrote {OUT_PATH} ({len(lines) - 6} entries).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
