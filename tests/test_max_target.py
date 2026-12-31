#!/usr/bin/env python3
"""Offline consistency checks for the MAX board, application, documentation and USB page."""
import hashlib
import json
from pathlib import Path
import re
import runpy
import struct
import unittest

ROOT = Path(__file__).resolve().parents[1]
BOARD = ROOT / "src/boards/tdeckmax"
REL = ROOT / "release"
HOMES = {"README.md": "en", "README.it.md": "it", "README.es.md": "es"}
OLD = re.compile(rb"t[-_ ]?deck[-_ ]?pr[o]", re.I)


def text(name):
    return (ROOT / name).read_text(encoding="utf-8")


class CheckMax(unittest.TestCase):
    def test_build(self):
        env = text("platformio.ini")
        self.assertIn("default_envs = tdeckmax", env)
        self.assertIn("board = lilygo_tdeck_max", env)
        cfg = json.loads(text("boards/lilygo_tdeck_max.json"))
        self.assertEqual(cfg["build"]["mcu"], "esp32s3")
        self.assertEqual(cfg["build"]["arduino"]["memory_type"], "qio_qspi")
        self.assertEqual(cfg["upload"]["flash_size"], "16MB")
        for file in ("scripts/build-local-idf.py", "platformio.ini"):
            self.assertIn("JACCE_TDECKMAX=1", text(file))
            self.assertIn("JACCE_TARGET=tdeckmax", text(file))
        self.assertIn('JACCE_TARGET STREQUAL "tdeckmax"', text("src/CMakeLists.txt"))
        self.assertIn("JACCE:TDECKMAX:A7682E:V1", text(BOARD / "config/BoardConfig.h"))
        self.assertIn("CONFIG_SPIRAM_MODE_QUAD=y", text("config/sdkconfig.defaults"))
        self.assertIn("CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y", text("config/sdkconfig.defaults"))

    def test_release(self):
        upd = runpy.run_path(str(ROOT / "scripts/update-app.py"))
        app = upd["load_app"](REL)
        self.assertIn(upd["BOARD_ID"], app)
        self.assertEqual(upd["TARGET"], b"0.5e")
        self.assertIn('PROJECT_VER "0.5e"', text("CMakeLists.txt"))
        self.assertIn('RSDECK_VERSION_STRING "0.5e"', text("src/core/config/FirmwareVersion.h"))
        self.assertEqual({p.name for p in REL.glob("*.bin")},
                         {"jacce-0.5e-T-Deck-MAX-" + img + ".bin" for img in ("app", "full")})
        self.assertIn("0.5e", text(".github/workflows/release.yml"))

    def test_target_names(self):
        for name in (".gitignore", "platformio.ini", *HOMES, "CMakeLists.txt",
                     "THIRD_PARTY_NOTICES.md", "web", "docs", "scripts", "boards", "release", "src",
                     "sim", "tests", ".github", "config"):
            item = ROOT / name
            nodes = item.rglob("*") if item.is_dir() else [item]
            for file in nodes:
                rel = file.relative_to(ROOT)
                if any(c in {"__pycache__", "build", ".git"} for c in rel.parts):
                    continue
                self.assertIsNone(OLD.search(rel.as_posix().encode()), rel)
                if file.is_file() and file.suffix not in (".xz", ".png", ".pyc"):
                    self.assertIsNone(OLD.search(file.read_bytes()), rel)

    def test_docs(self):
        for name in (*HOMES, "docs/T-Deck-MAX.md", "release/NOTES.md"):
            doc = ROOT / name
            data = text(doc)
            self.assertIn("T-Deck MAX", data)
            if name.startswith("README"):
                language = HOMES[name]
                banner = "](docs/jacceos-0.5e.svg)"
                button = f"](web/configure-{language}.svg)](https://shapeless-knt.github.io/jacce/#{language})"
                intro = data.split("## ", 1)[0]
                self.assertIn(banner, intro)
                self.assertIn(button, intro)
                self.assertLess(intro.index(banner), intro.index(button))
                story, caution, warning = intro.partition("> [!CAUTION]")
                self.assertTrue(caution, name)
                self.assertIn("112", warning)
                self.assertNotIn("<img ", warning)
                gallery = re.findall(r'<img src="([^"]+)"[^>]* alt="([^"]+)">', story)
                self.assertEqual(len(gallery), story.count("<img "))
                self.assertGreaterEqual(len({src for src, _ in gallery}), 8, name)
                self.assertLess(story.index(button), story.index("<img "))
                self.assertIn("[Bothy](https://github.com/Metro-Olografix/bothy)", story.split("<img ", 1)[0])
                for src, alt in gallery:
                    self.assertTrue(alt.strip() and src.startswith(f"docs/screens/{language}/"), (name, src))
                for home in HOMES:
                    self.assertIn(f"]({home})", data.splitlines()[0])
                sections = {re.sub(r"[^\w -]", "", h.lower()).replace(" ", "-")
                            for h in re.findall(r"^## (.+)$", data, re.M)}
                for anchor in re.findall(r"\]\(#([^)]+)\)", data.splitlines()[0]):
                    self.assertIn(anchor, sections, name)
            self.assertNotIn("releases/tag/0.5a)", data)
            links = re.findall(r'\]\(([^)]+)\)|src="([^"]+)"', data)
            for pair in links:
                path = (pair[0] or pair[1]).split("#", 1)[0]
                if not path or "://" in path or path.startswith("mailto:"):
                    continue
                self.assertTrue((doc.parent / path).exists(), (name, path))
        notices = text("THIRD_PARTY_NOTICES.md")
        self.assertIn("release/jacce-0.5e-library-sources.tar.xz", notices)
        self.assertTrue((ROOT / "web/configure-es.svg").is_file())
        web = text("web/index.html")
        self.assertIn("T-Deck MAX", web)
        self.assertIn("/jacce/tree/main/release", web)
        self.assertIn("0.5e", web)
        card = (ROOT / "web/jacce-social.png").read_bytes()
        self.assertEqual(card[:8], b"\x89PNG\r\n\x1a\n")
        self.assertEqual(struct.unpack(">II", card[16:24]), (1280, 640))
        self.assertLess(len(card), 1000000)
        self.assertIn('property="og:image" content="https://shapeless-knt.github.io/jacce/jacce-social.png"', web)
        self.assertIn('name="twitter:card" content="summary_large_image"', web)

    def test_localized_screens(self):
        sync = runpy.run_path(str(ROOT / "scripts/sync-guides.py"))
        expected = None
        by_language = {}
        self.assertEqual({name: lang for lang, (name, *_) in sync["TITLES"].items()}, HOMES)
        for lang, (name, *_) in sync["TITLES"].items():
            home = text(name)
            guide = text(f"docs/guide.{lang}.md")
            self.assertEqual(home, sync["update"](lang, home, guide), "Run scripts/sync-guides.py")
            for page in (home, guide):
                self.assertIn("> [!CAUTION]", page.split("## ", 1)[0])
                self.assertIn("112", page.split("## ", 1)[0])
                self.assertEqual(page.count("<details>"), page.count("</details>"))
                for section in re.findall(r"<details>(.*?)</details>", page, re.S):
                    self.assertNotRegex(section, r"(?m)^> \[![A-Z]+\]")
            self.assertGreaterEqual(guide.count("> [!CAUTION]"), 2)
            index = home.split(sync["START"], 1)[1].split(sync["END"], 1)[0]
            self.assertEqual(re.findall(r"^- \[(\d{2}) · ", index, re.M), [f"{i:02}" for i in range(1, 14)])
            self.assertEqual(index.count(f"](docs/guide.{lang}.md#"), 13)
            base = f"screens/{lang}/"
            pictures = re.findall(r'<img src="([^"]+)"[^>]* alt="([^"]+)">', guide)
            self.assertEqual(len(pictures), guide.count("<img "))
            self.assertTrue(pictures)
            sequence = []
            digests = set()
            for src, alt in pictures:
                self.assertTrue(src.startswith(base) and alt.strip(), (lang, src))
                image = ROOT / "docs" / src
                self.assertEqual(image.resolve().parent, (ROOT / "docs" / base).resolve())
                data = image.read_bytes()
                self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n", src)
                self.assertEqual(struct.unpack(">II", data[16:24]), (240, 320), src)
                digests.add(hashlib.sha256(data).digest())
                sequence.append(image.name)
            for other, previous in by_language.items():
                self.assertFalse(digests & previous, f"Shared screens: {lang}, {other}")
            by_language[lang] = digests
            self.assertEqual(set(sequence), {f.name for f in (ROOT / "docs" / base).glob("*.png")})
            for src in re.findall(r'<img src="([^"]+)"', home):
                self.assertTrue(src.startswith("docs/" + base), src)
                self.assertIn(Path(src).name, sequence)
            if expected is None:
                expected = sequence
            self.assertEqual(sequence, expected, lang)

    def test_illustrated_guides(self):
        chapters = set()
        anchor_cache = {}
        for home, lang in HOMES.items():
            guide = f"docs/guide.{lang}.md"
            self.assertIn(f"]({guide})", text(home))
            self.assertIn(f"](../{home})", text(guide))
            chapters.add(tuple(re.findall(r"^## (\d+)\. ", text(guide), re.M)))
            pages = [home, guide]
            if lang == "it":
                pages.extend(str(p.relative_to(ROOT)) for p in (ROOT / "docs").glob("*.md")
                             if not p.name.startswith("guide."))
            for name in pages:
                doc = ROOT / name
                for url in re.findall(r'\]\(([^)]+)\)|(?:src|href)="([^"]+)"', text(doc)):
                    path, _, anchor = (url[0] or url[1]).partition("#")
                    if "://" in path or path.startswith("mailto:"):
                        continue
                    target = (doc.parent / path).resolve() if path else doc
                    self.assertTrue(target.is_relative_to(ROOT) and target.exists(), (name, path))
                    if anchor and target.suffix == ".md":
                        if target not in anchor_cache:
                            content = text(target)
                            headings = re.findall(r"^#{1,6} (.+)$", content, re.M)
                            ids = {re.sub(r"[^\w -]", "", h.lower()).replace(" ", "-") for h in headings}
                            ids.update(re.findall(r'(?:id|name)="([^"]+)"', content))
                            anchor_cache[target] = ids
                        ids = anchor_cache[target]
                        self.assertIn(anchor, ids, (name, path, anchor))
        self.assertEqual(chapters, {tuple(str(n) for n in range(1,14))})


if __name__ == "__main__":
    unittest.main()
