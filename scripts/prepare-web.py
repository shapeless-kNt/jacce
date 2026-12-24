#!/usr/bin/env python3
"""Stage a standalone USB site from a verified local release, without a CDN."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import shutil

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
VENDOR = {
    # Published browser distributions, unchanged. See web/vendor/NOTICES.txt.
    "esptool-0.7.1.mjs": "d6a4b0b7c9b747a7370cfa976164a962f56332d5faa7c3b45cdb95a2a8b1d456",
    "md5-0.8.3.js": "6164d009d3fcf65edd5c47c4b76a0d0580dea4bce929eec89bec744fdec10e15",
}


def stage(destination):
    target = destination.resolve()
    if target.exists() or WEB in target.parents:
        raise SystemExit("Pass a new directory outside web/")
    for name, sha in VENDOR.items():
        data = (WEB / "vendor" / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != sha:
            raise SystemExit(f"Unverified USB library: {name}")
    checked = runpy.run_path(str(ROOT / "scripts/verify-release.py"))
    updater = runpy.run_path(str(ROOT / "scripts/update-app.py"))
    app = updater["load_app"](ROOT / "release")
    full = checked["full"]
    version = updater["TARGET"].decode("ascii")
    if app != checked["app"] or f'data-release="{version}"' not in (WEB / "index.html").read_text("utf8"):
        raise SystemExit("Firmware and web page must refer to the same MAX release")
    manifest = {
        "version": version,
        "table": updater["TABLE_SHA"],
        "full": updater["digest"](full),
        "apps": [
            [v.decode("ascii"), size, digest]
            for v, (size, digest) in updater["ORIGINALS"].items()
        ] + [
            # The original and the artwork revision share the ESP app version.
            ["0.5c-2", 4187920, "36516cfe56ed5043584da816567e97d04c0785de1835e55b4e889ad177bc804f"],
            [version, len(app), updater["digest"](app)],
        ],
    }
    shutil.copytree(WEB, target)
    (target / f"max-{version}.bin").write_bytes(full)
    (target / f"max-{version}.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="ascii")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    stage(parser.parse_args().destination)
