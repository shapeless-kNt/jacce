#!/usr/bin/env python3
"""Keep the expandable chapters in each README in sync with its full guide."""
import argparse
from html import escape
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


def link_from_root(match):
    url = match.group(1)
    if "://" in url or url.startswith(("mailto:", "#")):
        return match.group(0)
    return "](" + (url[3:] if url.startswith("../") else "docs/" + url) + ")"


def chapters(lang, guide):
    _, link, communication, tools, device = TITLES[lang]
    groups = {1: communication, 5: tools, 9: device}
    sections = re.findall(r"^## (\d+)\. (.+?)\n\n([\s\S]*?)(?=^## |\Z)", guide, re.M)
    if [int(s[0]) for s in sections] != list(range(1, 14)):
        raise ValueError(f"{lang}: expected 13 consecutive chapters")
    output = [START]
    for number, name, content in sections:
        if int(number) in groups:
            output.append("### " + groups[int(number)])
        slug = re.sub(r"[^\w -]", "", f"{number} {name.lower()}").replace(" ", "-")
        body = content.split("\n[↑ ", 1)[0].strip()
        body = re.sub(r"\]\(([^)]+)\)", link_from_root, body)
        body = body.replace('src="screens/', 'src="docs/screens/')
        # GitHub only renders alert markers at the top level, outside details.
        body = re.sub(r"^> \[!(?:WARNING|CAUTION)\]\n", "", body, flags=re.M)
        body = re.sub(r"^### ", "#### ", body, flags=re.M)
        body = re.sub(r"\]\(#", f"](docs/guide.{lang}.md#", body)
        output.extend([
            f"<details>\n<summary><strong>{int(number):02} · {escape(name)}</strong></summary>",
            f"[{link}](docs/guide.{lang}.md#{slug})",
            body,
            "</details>",
        ])
    return "\n\n".join(output + [END])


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
