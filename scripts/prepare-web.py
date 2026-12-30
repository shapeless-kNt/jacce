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
            for v in updater["ORIGINALS"]
            for size, digest in updater["supported_images"](v)
        ] + [
            # Match both image length and digest. The version
            # string alone must never authorize a firmware replacement.
            ["0.5d", 4055344, "460c0c29ef0e6521cd9bad3f4cb7b7923f6227fe62e5b409e678241f14b3d81a"],
            ["0.5d", 4067936, "62a5fc9066bf74bbdc0a8c0d739d8f001cfdf809b5e2e563ab91d13708d0906d"],
            ["0.5d", 4076432, "8db867a11819fa5c15abe6f8a0c3f403cfe38a43cd0ad5fa3c477e21c1d5d017"],
            ["0.5d", 4095520, "296c2e7a06620475e8d2d17bbeaf336ebbd99910f4f1071247ddc71a138b4895"],
            ["0.5d", 4104688, "65ca0afd045f4fab75af744ddea0125f0cc2610e0ea71fca78849473cb703093"],
            ["0.5d", 4114992, "ce0632bcbb64cc5d0decdacb836e05956a05024e100c89cd247d0fb9d13071be"],
            ["0.5d", 4143744, "cadf9082bc8671266d23f8dc1b5f3c18ec7f0888e98e15ef3b9123f665d20a11"],
            ["0.5d", 4153696, "3d87ef25701bdf0235c3fabb9c5a04f7724d4a0f3fda83dd630bf11b54fd1034"],
            ["0.5d", 4156800, "c74d7ef6c73e7696739cf7d180f798298646699ab6ffa4a66b9bdb1c5d841468"],
            ["0.5d", 4157504, "17cb895b3ed00f27090dc321737d2a26ab81ad855d1663f81e38b3c7e65d580c"],
            ["0.5d", 4158480, "8d155cda59c36858c4360dae8c9a6ed88b7c0e80c087d661c16977987d908b4a"],
            ["0.5d", 4165024, "cd7fa0edae5bdcaeba89f5464ef4accfdbe2ede2c665bb63a96a62528b81feb0"],
            ["0.5d", 4166512, "88401f1929a22839d0d22ded6be3296004518b09bcc68b52888da9ada379477f"],
            ["0.5d", 4167776, "47d03780523bb08d3251ca6afda74432bbbbd3430ff032ef10a001d7a6af8bdf"],
            ["0.5d", 4172736, "3b4cf2324fea0e2319bc7e35fbb1f19e0369a5eeb4bf71937383c30cce09eadc"],
            ["0.5d", 4137840, "11433cf499b92b3cc69f8564e8f01b17ad0f5bffbd6aba7030b388cd24be9c37"],
            ["0.5d", 4143776, "6577b94fcdf4bc3cd8faef8c34db69959e9dd9f517a83b79ba9322fe9e337c03"],
            ["0.5d", 4146496, "db843ead2af690c7c411ed599cb3fb55155e583b55d00479bad6d833c49f5262"],
            ["0.5d", 4146704, "1dd5ffe2a98e20bf8c41a4a8ae109dee6cd1e3382562d581629db8332311d742"],
            ["0.5d", 4153712, "bf78e466245d72f480f4555e629ff41b4c00c1435cedcbe9277d66784558a63c"],
            ["0.5d", 4155808, "5e8252a9db76246c4c12a69f0ac1fffc2e398f5c9db24b2ca9e241bb603b3cfb"],
            ["0.5d", 4156208, "463b115b4e2ff9262c258c0b71d1f2e858c686a1d85a450c4c44ebe85e0f8db1"],
            ["0.5d", 4156752, "5118565faf195441bed978cf9c350a49aaebafc8e46870edd1792bea0c85ddfe"],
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
