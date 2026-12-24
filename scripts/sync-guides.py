#!/usr/bin/env python3
"""Keep the chapter links in each README in sync with its full guide."""
import argparse
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
START = "<!-- guide:start -->"
END = "<!-- guide:end -->"
TITLES = {
    "it": ("README.md", "Apri questo capitolo nella guida", "Comunicare", "App e strumenti", "Dispositivo e reti"),
    "en": ("README.en.md", "Open this chapter in the guide", "Communication", "Apps and tools", "Device and networks"),
    "es": ("README.es.md", "Abrir este capítulo en la guía", "Comunicación", "Aplicaciones y herramientas", "Dispositivo y redes"),
}


def chapters(lang, guide):
    """Build a compact, single-click index instead of copying the entire guide."""
    _, _, communication, tools, device = TITLES[lang]
    groups = {1: communication, 5: tools, 9: device}
    sections = re.findall(r"^## (\d+)\. (.+)$", guide, re.M)
    if [int(n) for n, _ in sections] != list(range(1, 14)):
        raise ValueError(f"{lang}: expected 13 consecutive chapters")
    output = [START]
    for number, name in sections:
        if int(number) in groups:
            output.append(f"\n**{groups[int(number)]}**\n")
        slug = re.sub(r"[^\w -]", "", f"{number} {name.lower()}").replace(" ", "-")
        output.append(f"- [{int(number):02} · {name}](docs/guide.{lang}.md#{slug})")
    return "\n".join(output + ["", END])


def update(lang, home, guide):
    before, start, tail = home.partition(START)
    _, end, after = tail.partition(END)
    if not start or not end or START in tail or END in after:
        raise ValueError(f"{lang}: missing or duplicate guide markers")
    return before + chapters(lang, guide) + after


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Fail if any chapters are out of date")
    check = parser.parse_args().check
    stale = []
    for lang, (name, *_) in TITLES.items():
        path = ROOT / name
        home = path.read_text(encoding="utf-8")
        guide = (ROOT / f"docs/guide.{lang}.md").read_text(encoding="utf-8")
        expected = update(lang, home, guide)
        if expected != home:
            if check:
                stale.append(name)
            else:
                path.write_bytes(expected.encode("utf-8"))
    if stale:
        raise SystemExit("Run scripts/sync-guides.py to refresh " + ", ".join(stale))


if __name__ == "__main__":
    main()
