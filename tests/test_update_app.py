#!/usr/bin/env python3
"""Prove in memoria dell'aggiornamento. Nessun accesso a porte seriali."""
from contextlib import nullcontext, redirect_stdout
import hashlib
import io
from pathlib import Path
import runpy
import struct
import tempfile
import unittest
from unittest.mock import Mock, patch
import zlib

ROOT = Path(__file__).resolve().parents[1]
u = runpy.run_path(str(ROOT / "scripts" / "update-app.py"))
OFFSET = u["OFFSET"]
APP = (ROOT / "release" / u["APP"]).read_bytes()
FULL = (ROOT / "release" / u["APP"].replace("-app.", "-full.")).read_bytes()


def make_entry(seq, state=2):
    crc = zlib.crc32(struct.pack("<I", seq), 0xffffffff)
    return struct.pack("<I20sII", seq, b"\xff" * 20, state, crc)


def simulated_app(revision=None, hide=(), *, version=None):
    # Modifica in RAM i metadati mantenendo validi checksum e digest IDF.
    # Le immagini risultanti sono usate solo sul simulatore della flash.
    app = bytearray(APP)
    if revision is not None:
        version = b"0.5a-e" + revision
    if version is not None:
        # Azzerare tutti i byte residui di esp_app_desc_t.version.
        assert len(version) < 32
        for i, value in enumerate(version.ljust(32, b"\0"), start=48):
            app[-33] ^= app[i] ^ value
            app[i] = value
    for token in hide:
        assert token in app
        while token in app:
            app[app.index(token)] ^= 1
            app[-33] ^= 1
    app[-32:] = hashlib.sha256(app[:-32]).digest()
    return app


def simulated_old(revision=b"2"):
    hide = () if int(revision) >= 5 else (u["BOARD_ID"], b"T-Deck MAX")
    return simulated_app(revision, hide)


def other_build(marker=b"x"):
    # Stessa versione e stesso modello, metadati differenti.
    candidate = bytearray(APP)
    for i, value in enumerate(marker, start=112):
        candidate[-33] ^= candidate[i] ^ value
        candidate[i] = value
    candidate[-32:] = hashlib.sha256(candidate[:-32]).digest()
    return bytes(candidate)


class UpdateTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name)
        self.flash = bytearray(FULL.ljust(u["FLASH"], b"\xff"))
        self.flash[0x9000:0x9004] = b"TEST"
        self.flash[0xe000:0xe020] = make_entry(1)
        self.rom = Mock(CHIP_NAME="ESP32-S3", secure_download_mode=False)
        self.info = dict(chip_id=9, flash_crypt_cnt=0,
                         parsed_flags=dict(SECURE_BOOT_EN=False, SECURE_DOWNLOAD_ENABLE=False))
        self.rom.get_security_info.return_value = self.info
        self.rom.get_chip_revision.return_value = 2
        self.rom.get_secure_boot_enabled.return_value = 0
        self.rom.get_flash_encryption_enabled.return_value = False
        self.api = Mock()
        self.api.detect_chip.return_value = nullcontext(self.rom)
        self.api.detect_flash_size.return_value = "16MB"
        self.api.read_flash.side_effect = lambda esp, start, size: bytes(self.flash[start:start + size])
        self.api.write_flash.side_effect = self.write

    def write(self, esp, pairs):
        [(address, data)] = pairs
        self.assertEqual(address, OFFSET)
        [saved] = self.folder.glob("*.bin")
        self.assertEqual(saved.read_bytes(), self.flash)
        self.flash[address:address + len(data)] = data

    def run_update(self, write=True, app=APP):
        with redirect_stdout(io.StringIO()):
            u["update"](self.api, app, "COM7", self.folder, write)

    def install_previous_fixture(self, revision=b"2"):
        candidate = simulated_old(revision)
        # La lista delle app note è sostituita soltanto nel test interessato.
        original = (len(candidate), u["digest"](candidate))
        hashes = patch.dict(u["ORIGINALS"], {b"0.5a-e" + revision: original})
        hashes.start()
        self.addCleanup(hashes.stop)
        self.flash[OFFSET:OFFSET + len(APP)] = candidate

    def rejected(self):
        with self.assertRaises(ValueError):
            self.run_update()
        self.api.write_flash.assert_not_called()

    def test_release(self):
        self.assertEqual(u["load_app"](ROOT / "release"), APP)
        self.assertEqual(FULL[OFFSET:], APP)

    def test_backup_only_twice(self):
        self.run_update(False)
        self.run_update(False)
        self.api.write_flash.assert_not_called()
        self.assertEqual(len(list(self.folder.glob("*.bin"))), 2)
        self.assertEqual(self.api.reset_chip.call_count, 2)

    def daily_setup(self):
        self.rom.read_mac.return_value = (1, 2, 3, 4, 5, 6)
        self.initial = self.folder / "jacce-backup-original.bin"
        self.initial.write_bytes(self.flash)
        self.slot = self.folder / "jacce-daily-010203040506.bin"
        self.slot.write_bytes(self.flash)

    def test_daily_rotation(self):
        self.daily_setup()
        original = self.initial.read_bytes()
        with patch("os.replace", wraps=u["os"].replace) as replace:
            self.run_update(False)
            replace.assert_not_called()
            for i in range(3):
                self.flash[0x9000] = i
                self.run_update(False)
                self.assertEqual(self.slot.read_bytes(), self.flash)
            self.assertEqual(replace.call_count, 3)
        self.assertEqual(self.initial.read_bytes(), original)
        self.assertEqual(set(self.folder.iterdir()), {self.slot, self.initial})

    def test_daily_failed_replace(self):
        self.daily_setup()
        self.flash[0x9000] = 123
        with patch("os.replace", side_effect=OSError("disk")):
            with self.assertRaises(OSError):
                self.run_update()
        self.api.write_flash.assert_not_called()
        self.assertEqual(self.slot.read_bytes(), self.initial.read_bytes())
        self.assertEqual(set(self.folder.iterdir()), {self.slot, self.initial})

    def test_daily_reject_unknown_same_version(self):
        self.daily_setup()
        candidate = bytearray(self.flash)
        candidate[OFFSET:OFFSET + len(APP)] = other_build()
        self.slot.write_bytes(candidate)
        self.rejected()
        self.assertEqual(self.slot.read_bytes(), candidate)
        self.assertEqual(set(self.folder.iterdir()), {self.slot, self.initial})

    def test_daily_reject_invalid(self):
        self.daily_setup()
        self.slot.write_bytes(b"short")
        self.rejected()
        self.assertEqual(self.slot.read_bytes(), b"short")

    def test_daily_other_board(self):
        self.daily_setup()
        self.rom.read_mac.return_value = (1, 2, 3, 4, 5, 7)
        self.flash[0x9000] = 64
        self.run_update(False)
        self.assertEqual(self.slot.read_bytes(), self.initial.read_bytes())
        self.assertEqual(len(list(self.folder.glob("*.bin"))), 3)

    def test_same_app(self):
        self.run_update()
        self.api.write_flash.assert_not_called()
        [saved] = self.folder.glob("jacce-backup-0.5e-*.bin")
        self.assertEqual(saved.stat().st_size, u["FLASH"])

    def test_current_version_requires_approved_identity(self):
        version = u["TARGET"]
        self.assertEqual(u["supported_images"](version), (
            (4179648, "8f58e41750707be6fc1ca0f1b4b17cb55d4d13d11a6cc22f936310d9444d4bbb"),))
        candidate = other_build()
        self.assertEqual(u["build_image"](candidate), version)
        with self.assertRaisesRegex(ValueError, "ufficiale"):
            u["image"](candidate, exact=True)
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            self.run_update(app=candidate)
        self.api.detect_chip.assert_not_called()
        self.flash[OFFSET:OFFSET + len(APP)] = candidate
        self.rejected()
        length, sha = len(candidate), u["digest"](candidate)
        for variant in ((length - 16, sha), (length, "0" * 64)):
            with patch.dict(u["VARIANTS"], {version: (variant,)}):
                self.rejected()
        self.assertFalse(list(self.folder.glob("*.bin")))
        with patch.dict(u["VARIANTS"], {version: ((length, sha),)}):
            before = bytes(self.flash)
            self.run_update()
            self.api.write_flash.assert_called_once()
            self.assertEqual(self.flash, before[:OFFSET] + APP + before[OFFSET + len(APP):])
            [saved] = self.folder.glob("jacce-backup-0.5e-*.bin")
            self.assertEqual(saved.read_bytes(), before)
            with self.assertRaisesRegex(ValueError, "Ripristino non supportato"):
                u["previous_app"](saved, version)
            self.api.detect_chip.reset_mock()
            with self.assertRaisesRegex(ValueError, "solo come origine"):
                self.run_update(app=candidate)
            self.api.detect_chip.assert_not_called()

    def test_development_images_rejected_even_with_matching_manifest(self):
        name = u["APP"]
        for marker in (b"JACCE5 ", b"0.5e DEV", b"power bench "):
            with self.subTest(marker=marker):
                app = other_build(marker)
                (self.folder / name).write_bytes(app)
                (self.folder / "SHA256SUMS").write_text(f"{u['digest'](app)}  {name}\n")
                with self.assertRaisesRegex(ValueError, "sviluppo"):
                    u["build_image"](app)
                with self.assertRaisesRegex(ValueError, "sviluppo"):
                    u["load_app"](self.folder)
                with self.assertRaisesRegex(ValueError, "sviluppo"):
                    self.run_update(app=app)
        self.api.detect_chip.assert_not_called()

    def test_restore_options_stop_at_previous_version(self):
        output = io.StringIO()
        with patch("sys.argv", ["update-app.py", "--help"]), redirect_stdout(output):
            with self.assertRaises(SystemExit) as result:
                u["main"]()
        self.assertEqual(result.exception.code, 0)
        self.assertIn("--restore-0.5d-from", output.getvalue())
        self.assertNotIn("--restore-0.5e-from", output.getvalue())

    def test_restore_retains_daily_source(self):
        self.daily_setup()
        before = bytes(self.flash)
        candidate = simulated_old()
        original = bytearray(before)
        original[OFFSET:OFFSET + len(candidate)] = candidate
        original[0x9000:0x9004] = b"OLD!"
        self.slot.write_bytes(original)
        approved = len(candidate), u["digest"](candidate)
        with patch.dict(u["ORIGINALS"], {u["E2"]: approved}):
            app = u["previous_app"](self.slot)

            def restore(esp, pairs):
                self.assertEqual(pairs, [(OFFSET, candidate)])
                [saved] = self.folder.glob("jacce-backup-0.5e-*.bin")
                self.assertEqual(saved.read_bytes(), before)
                self.assertEqual(self.slot.read_bytes(), original)
                self.flash[OFFSET:OFFSET + len(candidate)] = candidate

            self.api.write_flash.side_effect = restore
            self.run_update(app=app)
            self.assertEqual(self.flash[0x9000:0x9004], b"TEST")
            with self.assertRaisesRegex(ValueError, "richiede"):
                self.run_update(app=app)
        self.assertEqual(self.slot.read_bytes(), original)
        self.api.write_flash.assert_called_once()

    def upgrade_fixture(self, revision):
        self.install_previous_fixture(revision)
        self.run_update()
        self.api.write_flash.assert_called_once()
        self.assertEqual(self.flash[OFFSET:OFFSET + len(APP)], APP)
        [saved] = self.folder.glob(f"jacce-backup-0.5a-e{revision.decode('ascii')}-*.bin")
        self.assertEqual(saved.stat().st_size, u["FLASH"])

    def test_release_identity_and_restore_order(self):
        identities = {
            9: (3880240, "90a11bcf74698d7a79421f9c5d95fd86381113fe5b80a8750f8d788d78a83857"),
            10: (3915488, "89fa1d607465d617d510d9853c64a73c5743863764404144f6ad5204a9d8cdf6"),
            11: (3915680, "630916eed773c9bf21690e909c383c32fb98d02435d58df33f5326ad19cefb84"),
            12: (3915760, "18d18729eb8b78079101f8590023bdef984f8f5311f2e970057ca9fedddea286"),
            13: (3916752, "9ea06147a5926faf4c4f0a5d10340b4de64aa4578d12339a7c3b6d5820b71cef"),
            14: (3916976, "254358fb4955e62ba1d7530bb2b91e6f951b686c552445c774e1c91badb4968d"),
            15: (3918800, "bdf9fdf73ee9052de32dc1885452363ba0be7846cf2690670b48915eba159774"),
            16: (3932128, "803ce2de094b32b825e606ffee0de98cfc4576d5111d12edc4ec484e3527952c"),
            17: (3933344, "ab89cc9965871aeae7e129de55b0d56e4c2fe3145d436f3327a4f19bc69a89ca"),
            18: (3933936, "12ff6e2bb4f387cc4fc2ba1670fc23b9d33e7e0700ac82f3f6ef1767836d85e7"),
            19: (3933968, "fbb9570277e25f298b6b165db5b42cd76d6d4b231e9e28b247f1bf95958f7bbb"),
            20: (3934704, "23e4aa89d1f5e8c119f3282267cbbe23e2f000102f59e70dd984b7faaa027cec"),
            21: (3946656, "ace6120a8408259c89d704329f363bf152135d75b8620987028f4c90b4ce8080"),
            22: (3948880, "1be2706575a41f467dab1ea43bf3227443ac7f69375c238b230122e3d7585f9c"),
        }
        versions = tuple(f"0.5a-e{n}".encode("ascii") for n in range(2, 23)) + (b"0.5b", b"0.5b-1", b"0.5b-2", b"0.5b-3", b"0.5b-4", b"0.5b-5", b"0.5b-6", b"0.5b-7", b"0.5b-8", b"0.5b-9", b"0.5b-10", b"0.5b-11", b"0.5b-12", b"0.5b-13", b"0.5b-14", b"0.5b-15", b"0.5b-29", b"0.5c", b"0.5c-1", b"0.5c-2", b"0.5d", b"0.5e")
        self.assertEqual(u["VERSIONS"], versions)
        self.assertEqual(u["ORIGINALS"][b"0.5b-14"],
                         (4135504, "6d4f5443bc9f2842d282f9f1b06e97e63ed13ab15034ffffc873cbe8e02d80bd"))
        self.assertEqual(u["ORIGINALS"][b"0.5b-10"],
                         (4064976, "7e0d683ad4f072f48fb70c563c2b8dd3863328c71499793a97a84b96e31419bd"))
        self.assertEqual(u["ORIGINALS"][b"0.5b-9"],
                         (4035648, "9558b75cf70158cdb59b5fef4e7359dcd75ee85ac6471448e8bff9b4ea773e97"))
        self.assertEqual(u["ORIGINALS"][b"0.5b-8"],
                         (4034752, "688491ff6d8091325b7efc437885867f47f551c509cd4c72d0037e4c0fee7b94"))
        self.assertEqual(u["ORIGINALS"][b"0.5b-7"],
                         (4032560, "f4b49348219affe42906079c77ff2d6ad897ba3eda9b45af8e332140ac5a1648"))
        self.assertEqual(u["ORIGINALS"][b"0.5b-6"],
                         (4017440, "307e425f818a2b90e1a3ba8fbc8b23729b62a1592672bd84ffd30f62281596a8"))
        self.assertEqual(u["ORIGINALS"][b"0.5b-5"],
                         (4012480, "712e185e2cfed00aeb690755bbc3216540ac7097503ccecef3ff6d83b68874c5"))
        for i, version in enumerate(versions[:-1]):
            with self.subTest(version=version):
                self.assertEqual(u["RESTORE_FROM"][version], versions[i + 1:])
                if i + 2 in identities:
                    self.assertEqual(u["ORIGINALS"][version], identities[i + 2])

    def test_05c2_variant_requires_exact_length_and_hash(self):
        version = b"0.5c-2"
        identities = u["supported_images"](version)
        self.assertEqual(len(set(identities)), 5)
        candidate = simulated_app(version=version)
        self.flash[OFFSET:OFFSET + len(APP)] = candidate
        self.rejected()
        sha = u["digest"](candidate)
        for variant in ((len(candidate) - 16, sha), (len(candidate), "0" * 64)):
            with patch.dict(u["VARIANTS"], {version: (variant,)}):
                self.rejected()
        with patch.dict(u["VARIANTS"], {version: ((len(candidate), sha),)}):
            self.run_update()
            [saved] = self.folder.glob("jacce-backup-0.5c-2-*.bin")
            self.assertEqual(u["previous_app"](saved, version), candidate)
        with self.assertRaises(ValueError):
            u["previous_app"](saved, version)

    def test_reject_unknown_two_digit_revision(self):
        with self.assertRaisesRegex(ValueError, "non supportata"):
            self.run_update(app=simulated_app(b"23"))
        self.api.detect_chip.assert_not_called()

    def test_wrong_board_or_missing_metadata(self):
        for token in (u["BOARD_ID"], b"T-Deck MAX", b"jacceOS " + u["TARGET"], b"JACCE-CONFIG/1 READY"):
            with self.subTest(marker=token):
                candidate = simulated_app(hide=(token,))
                with self.assertRaisesRegex(ValueError, "T-Deck MAX"):
                    self.run_update(app=candidate)
                self.api.detect_chip.assert_not_called()

    def test_ignore_unrelated_board_tag_after_image(self):
        self.flash[OFFSET:OFFSET + len(APP)] = simulated_app(hide=(u["BOARD_ID"],))
        after = OFFSET + len(APP)
        self.flash[after:after + len(u["BOARD_ID"])] = u["BOARD_ID"]
        self.rejected()

    def test_unrecognized_installed_image(self):
        for revision in (str(n).encode("ascii") for n in range(1, 23)):
            with self.subTest(revision=revision):
                self.flash[OFFSET:OFFSET + len(APP)] = simulated_old(revision)
                self.rejected()
        self.assertFalse(list(self.folder.glob("*.bin")))

    def test_refuse_newer_chip_revision(self):
        self.rom.get_chip_revision.return_value = 100
        self.rejected()
        self.api.run_stub.assert_not_called()

    def test_write_only_application_and_verify(self):
        self.install_previous_fixture()
        self.flash[0xf000:0xf020] = make_entry(3)
        before = bytes(self.flash)
        self.run_update()
        self.assertEqual(self.flash, before[:OFFSET] + APP + before[OFFSET + len(APP):])
        self.api.write_flash.assert_called_once()
        self.assertEqual(self.api.read_flash.call_count, 2)

    def test_readback_failure(self):
        self.install_previous_fixture()
        self.api.write_flash.side_effect = None
        with self.assertRaisesRegex(ValueError, "Rilettura"):
            self.run_update()
        self.api.reset_chip.assert_not_called()

    def test_esptool_api_with_emulated_flash(self):
        try:
            from esptool import cmds
        except ImportError:
            self.skipTest("Installa esptool==5.7.0 per il test di integrazione")
        # Esegue le operazioni di scrittura sulla memoria simulata.
        self.install_previous_fixture()
        esp = self.rom
        esp.IS_STUB, esp.IMAGE_CHIP_ID, esp.BOOTLOADER_FLASH_OFFSET = True, 9, 0
        esp.FLASH_SECTOR_SIZE, esp.FLASH_WRITE_SIZE, esp.WRITE_FLASH_ATTEMPTS = 4096, 16384, 1
        esp.get_secure_boot_v1_enabled.return_value = False
        esp.get_chip_revision.return_value = 2
        esp.flash_id.return_value = 0x1840ef
        esp.read_flash.side_effect = lambda a, n, fn: bytes(self.flash[a:a+n])
        esp.flash_md5sum.side_effect = lambda a, n: hashlib.md5(self.flash[a:a+n]).hexdigest()
        stream = bytearray()
        esp.flash_defl_block.side_effect = lambda data, seq, timeout: stream.extend(data)

        def finish(reboot, timeout):
            self.assertFalse(reboot)
            self.write(esp, [(OFFSET, zlib.decompress(stream))])

        esp.flash_defl_finish.side_effect = finish
        with patch.object(cmds, "detect_chip", return_value=nullcontext(esp)), \
                patch.object(cmds, "run_stub", return_value=esp), redirect_stdout(io.StringIO()):
            u["update"](cmds, APP, "COM7", self.folder, True)
        self.assertEqual(esp.flash_defl_begin.call_args.args[2], OFFSET)
        self.assertEqual(self.flash[OFFSET:OFFSET + len(APP)], APP)
        esp.hard_reset.assert_called_once()

    def test_initial_ota_blank(self):
        self.flash[0xe000:0x10000] = b"\xff" * 8192
        self.run_update(False)
        self.api.write_flash.assert_not_called()

    def test_ota_unsupported(self):
        for state in (0, 1, 3, 4, 8):
            self.flash[0xf000:0xf020] = make_entry(3, state)
            self.rejected()
        self.flash[0xf000:0xf020] = make_entry(2)
        self.rejected()
        self.flash[0xf000:0xf020] = make_entry(3)
        self.flash[0xf01f] ^= 1
        self.rejected()

    def test_security_and_chip(self):
        for flag in self.info["parsed_flags"]:
            self.info["parsed_flags"][flag] = True
            self.rejected()
            self.info["parsed_flags"][flag] = False
        self.info["flash_crypt_cnt"] = 1
        self.rejected()
        self.info["flash_crypt_cnt"] = 0
        self.rom.CHIP_NAME = "ESP32-S2"
        self.rejected()
        self.api.run_stub.assert_not_called()

    def test_layout_and_integrity(self):
        self.api.detect_flash_size.return_value = "8MB"
        self.rejected()
        self.api.detect_flash_size.return_value = "16MB"
        for index in (0x8048, OFFSET + 12, OFFSET + 128):
            self.flash[index] ^= 1
            self.rejected()
            self.flash[index] ^= 1
        self.flash.pop()
        self.rejected()

    def test_no_backup_in_repository(self):
        self.folder = ROOT / "release"
        self.rejected()
        self.api.detect_chip.assert_not_called()

    def test_stop_if_backup_cannot_be_synced(self):
        self.install_previous_fixture(b"3")
        with patch("os.fsync", side_effect=OSError("test")):
            with self.assertRaises(OSError):
                self.run_update()
        self.api.write_flash.assert_not_called()
        self.assertFalse(list(self.folder.glob("*.bin")))

    def test_reject_duplicate_app_entry(self):
        name = u["APP"]
        (self.folder / name).write_bytes(APP)
        (self.folder / "SHA256SUMS").write_text(f"{u['digest'](APP)}  {name}\n" * 2)
        with self.assertRaisesRegex(ValueError, "duplicata"):
            u["load_app"](self.folder)

    def test_restore_refuses_short_backup_and_wrong_revision(self):
        source = self.folder / "before.bin"
        source.write_bytes(APP)
        with self.assertRaisesRegex(ValueError, "16 MiB"):
            u["previous_app"](source)
        source.write_bytes(self.flash)
        with self.assertRaisesRegex(ValueError, "versione e2"):
            u["previous_app"](source)
        self.api.write_flash.assert_not_called()

    def unrecognized_restore(self, revision):
        candidate = simulated_old(revision)
        self.flash[OFFSET:OFFSET + len(APP)] = candidate
        source = self.folder / "other.bin"
        source.write_bytes(self.flash)
        with self.assertRaisesRegex(ValueError, "ufficiale"):
            u["previous_app"](source, b"0.5a-e" + revision)
        with self.assertRaisesRegex(ValueError, "non supportata"):
            self.run_update(app=candidate)
        self.api.detect_chip.assert_not_called()

    def simulated_restore(self, revision):
        candidate = simulated_old(revision)
        version = b"0.5a-e" + revision
        source = self.folder / "before.bin"
        self.folder = self.folder / "new"
        old_flash = bytearray(self.flash)
        old_flash[0x9000:0x9004] = b"OLD!"
        old_flash[OFFSET:OFFSET + len(APP)] = candidate
        source.write_bytes(old_flash)
        # Solo nel test, assegna l'hash del campione generato in memoria.
        with patch.dict(u["ORIGINALS"], {version: (len(candidate), u["digest"](candidate))}):
            app = u["previous_app"](source, version)
            self.run_update(app=app)
            self.assertEqual(self.flash[OFFSET:OFFSET + len(APP)], candidate)
            self.assertEqual(self.flash[0x9000:0x9004], b"TEST")
            with self.assertRaisesRegex(ValueError, "richiede"):
                self.run_update(app=app)
        self.api.write_flash.assert_called_once()


def add_revision_tests():
    # Una flash indipendente per ogni coppia. Copri anche i ripristini
    # intermedi senza duplicare i metodi di prova per ogni release.
    def restore(new, old):
        def run(test):
            if new is not None:
                test.install_previous_fixture(str(new).encode("ascii"))
            test.simulated_restore(str(old).encode("ascii"))
        return run

    for n in range(2, 23):
        rev = str(n).encode("ascii")
        setattr(UpdateTest, f"test_upgrade_e{n}", lambda t, r=rev: t.upgrade_fixture(r))
        setattr(UpdateTest, f"test_reject_unknown_e{n}", lambda t, r=rev: t.unrecognized_restore(r))
        setattr(UpdateTest, f"test_restore_to_e{n}", restore(None, n))
        for newer in range(n + 1, 10):
            setattr(UpdateTest, f"test_restore_e{newer}_to_e{n}", restore(newer, n))


add_revision_tests()


if __name__ == "__main__":
    unittest.main()
