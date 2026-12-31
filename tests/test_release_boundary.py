"""Verify that the release gate rejects a private image before packaging."""
from pathlib import Path
import runpy
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


class ProductionOnly(unittest.TestCase):
    def test_artifacts(self):
        release = runpy.run_path(str(ROOT / "scripts/verify-release.py"))
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "scripts").mkdir()
            (root / "release").mkdir()
            checker = root / "scripts/verify-release.py"
            checker.write_bytes((ROOT / "scripts/verify-release.py").read_bytes())
            for kind in ("app", "full"):
                image = root / "release" / (release["prefix"] + kind + ".bin")
                image.write_bytes(b"fixture")
            for kind in ("app", "full"):
                image = root / "release" / (release["prefix"] + kind + ".bin")
                for token in release["blocked"]:
                    with self.subTest(kind=kind, token=token):
                        image.write_bytes(b"prefix" + token + b"suffix")
                        with self.assertRaisesRegex(SystemExit, "Non-production"):
                            runpy.run_path(str(checker))
                image.write_bytes(b"fixture")
            source = root / "src/extra.cpp"
            source.parent.mkdir()
            source.write_bytes(b"JACCE_ENABLE_DEV_CONSOLE")
            with self.assertRaisesRegex(SystemExit, "Non-production code in"):
                runpy.run_path(str(checker))
            source.write_bytes(b"")
            (root / "release/nested").mkdir()
            (root / "release/nested/extra.BIN").touch()
            with self.assertRaisesRegex(SystemExit, "Unexpected firmware"):
                runpy.run_path(str(checker))


if __name__ == "__main__":
    unittest.main()
