#!/usr/bin/env python3
"""Verify an app-only build and its rollback through the in-memory MAX updater."""
import argparse
from pathlib import Path

from test_update_app import OFFSET, UpdateTest, u


def transition(flash, target, original):
    # Each invocation uses the real updater with a mock serial API. Keep the
    # whole simulated device, including trailing bytes in the larger slot.
    test = UpdateTest()
    try:
        test.setUp()
        test.flash = flash
        version = u["image"](target, exact=True)
        before = bytes(test.flash)
        test.run_update(app=target)
        test.api.write_flash.assert_called_once()
        test.assertEqual(test.flash[:OFFSET], before[:OFFSET])
        test.assertEqual(test.flash[OFFSET:OFFSET + len(target)], target)
        end = OFFSET + u["SLOT"]
        test.assertEqual(test.flash[end:], before[end:])
        test.assertEqual(u["check_flash"](test.flash), version)
        source = u["image"](original, exact=True)
        if source in u["ORIGINALS"]:
            [saved] = test.folder.glob("*.bin")
            test.assertEqual(u["previous_app"](saved, source), original)
    finally:
        test.doCleanups()


def roundtrip(old, new):
    test = UpdateTest()
    try:
        test.setUp()
        test.assertEqual(u["image"](new, exact=True), u["TARGET"])
        u["image"](old, exact=True)
        slot = u["SLOT"]
        flash = test.flash
        flash[OFFSET:OFFSET + slot] = old.ljust(slot, b"\xff")
        flash[OFFSET + slot:OFFSET + 2 * slot] = b"\xa5" * slot
        end = OFFSET + 2 * slot
        flash[end:] = b"\x5a" * (len(flash) - end)
        transition(flash, new, old)
        transition(flash, old, new)
    finally:
        test.doCleanups()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("references", type=Path, nargs="+")
    args = parser.parse_args()
    new = args.candidate.read_bytes()
    for path in args.references:
        old = path.read_bytes()
        roundtrip(old, new)
        print(f"PASS {path.name} -> {args.candidate.name} -> {path.name} (mock flash)")
