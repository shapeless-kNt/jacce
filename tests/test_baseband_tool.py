#!/usr/bin/env python3
"""Prove locali. Nessun dispositivo, pacchetto del produttore o accesso di rete."""
from contextlib import redirect_stderr, redirect_stdout
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import ssl
import tempfile
import unittest
from unittest.mock import Mock, patch

SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "jacce-baseband.py"
spec = importlib.util.spec_from_file_location("baseband", SCRIPT)
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)

SOURCE = "A011B17V03A7682M7_A7682E_V102210927"
TARGET = "A011B18V03A7682M7_A7682E_V102210927"
DATA = bytes(range(255)) * 5
SHA = hashlib.sha256(DATA).hexdigest()
ITEM = dict(source=SOURCE, target=TARGET, file="fbf_dfota.bin", size=len(DATA), sha256=SHA)
MANIFEST = dict(schema=1, model="A7682E", format="LFOTA", updates=[ITEM])
PORT = ["--port", "COM7"]
INFO = f"INFO A7682E {SOURCE} 1"
LIVE = INFO + " LIVE"
URL = "https://updates.example.invalid/releases/delta.bin?test=1"


def line(reply):
    return f"JACCE7 {reply}\r\n".encode("ascii")


class USB:
    def __init__(self, *replies):
        self.commands = []
        self.replies = iter(replies)
        self.closed = False

    def write(self, data):
        assert not self.closed
        assert data.startswith(b"JACCE7 ") and data.endswith(b"\n") and b"\r" not in data
        self.commands.append(data[7:-1].decode("ascii"))
        return len(data)

    def read_until(self, terminator, size):
        assert not self.closed and terminator == b"\n" and size > 0
        reply = next(self.replies)
        if isinstance(reply, BaseException):
            raise reply
        return line(reply) if isinstance(reply, str) else reply

    def close(self):
        self.closed = True


class ToolTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base = Path(folder.name)
        self.catalog = self.base / "updates.json"
        self.package = self.base / ITEM["file"]
        self.catalog.write_text(json.dumps(MANIFEST), encoding="utf-8")
        self.package.write_bytes(DATA)
        self.check = PORT + ["--catalog", str(self.catalog)]
        self.apply = self.check + ["--apply"]
        self.out, self.err = io.StringIO(), io.StringIO()
        for ctx in (redirect_stdout(self.out), redirect_stderr(self.err)):
            ctx.__enter__()
            self.addCleanup(ctx.__exit__, None, None, None)
        network = patch.object(tool, "urlopen", side_effect=AssertionError("accesso di rete"))
        self.network = network.start()
        self.addCleanup(network.stop)
        https = patch.object(tool, "HTTPSConnection", side_effect=AssertionError("accesso HTTPS"))
        self.https = https.start()
        self.addCleanup(https.stop)
        self.fetch = ["--fetch-delta", URL, "--catalog", str(self.catalog), "--source", SOURCE, "--target", TARGET]

    def invoke(self, wire, args, expected=0):
        with patch.object(tool, "open_usb", return_value=wire) as usb:
            self.assertEqual(tool.main(args), expected, self.err.getvalue())
            usb.assert_called_once_with("COM7")
            self.assertTrue(wire.closed)
        return wire.commands

    def test_validate_revisions(self):
        self.assertEqual(tool.MADL_REV, TARGET)
        self.assertTrue(tool.upgrade(SOURCE, TARGET))
        self.assertTrue(tool.upgrade(SOURCE.replace("V03", ""), TARGET))
        for family, module in (("A011", "M7"), ("A110", "M6"), ("A124", "M7")):
            src = SOURCE.replace("A011", family).replace("M7", module)
            dst = src.replace("B17", "B18")
            self.assertTrue(tool.upgrade(src, dst))
            self.assertFalse(tool.upgrade(dst, src))
            self.assertFalse(tool.upgrade(src, src.replace("V03", "V04")))
        for value in (None, {}, "", "?", "A7682M7", "A011B17V03A7682M7", TARGET, SOURCE + "\n",
                      SOURCE.replace("B17", "B09"), SOURCE.replace("B17", "B19"),
                      SOURCE.replace("A011", "A124"), SOURCE.replace("A011", "A110"),
                      SOURCE.replace("V102", "V112"), SOURCE.replace("M7", "M6"),
                      SOURCE.replace("A7682E", "A7682S"), SOURCE.lower()):
            self.assertFalse(tool.upgrade(value, TARGET), value)

    def test_never_assert_dtr_or_rts(self):
        serial = Mock()
        link = serial.Serial.return_value
        link.open.side_effect = lambda: self.assertEqual((link.port, link.dtr, link.rts), ("COM7", False, False))
        with patch.dict("sys.modules", {"serial": serial}):
            self.assertIs(tool.open_usb("COM7"), link)
        serial.Serial.assert_called_once_with(port=None, baudrate=115200, timeout=0.25, write_timeout=5,
                                              xonxoff=False, rtscts=False, dsrdtr=False)
        link.open.assert_called_once_with()

    def test_default_fetch_only_after_exit(self):
        wire = USB(b"private identifier\n", line(INFO)[:15], line(INFO)[15:])
        def check_close(_):
            self.assertTrue(wire.closed)
            self.assertEqual(wire.commands, ["INFO", "EXIT"])
        with patch.object(tool, "fetch_madl", side_effect=check_close) as fetch:
            self.invoke(wire, PORT)
            fetch.assert_called_once_with(Path.cwd())
        self.assertIn(SOURCE, self.out.getvalue())
        self.assertNotIn("private", self.out.getvalue())

    def test_default_no_madl_for_unknown_current_or_other(self):
        for rev in ("?", "A7682M7_V1.11.1", TARGET, SOURCE.replace("A011", "A124"),
                    SOURCE.replace("V102", "V112"), SOURCE.replace("B17", "B19")):
            wire = USB(f"INFO A7682E {rev} 0")
            self.assertEqual(self.invoke(wire, PORT), ["INFO", "EXIT"])
        self.assertEqual(self.invoke(USB(INFO), PORT + ["--offline"]), ["INFO", "EXIT"])

    def test_discovery_timeout_and_retries(self):
        wire = USB(*(b"" for _ in range(600)))
        now = iter(i / 10 for i in range(2000))
        with patch.object(tool.time, "monotonic", side_effect=lambda: next(now)):
            commands = self.invoke(wire, PORT, 1)
        self.assertGreater(len(commands), 1)
        self.assertLessEqual(len(commands), 60)
        self.assertEqual(set(commands), {"INFO"})

    def test_info_preview_and_denials(self):
        self.assertEqual(self.invoke(USB(INFO), self.check), ["INFO", "EXIT"])
        for bad in (INFO[:-1] + "0", INFO.replace("V03", ""), INFO.replace("A7682E", "A7682S"),
                    INFO.replace(SOURCE, "?"), INFO + " extra", INFO.replace(SOURCE, "123456789012345")):
            self.assertEqual(self.invoke(USB(bad), self.apply, 1), ["INFO", "EXIT"])
        self.assertNotIn("123456789012345", self.out.getvalue())
        self.assertEqual(self.invoke(USB("ERROR unsupported"), self.apply, 1), ["INFO"])

    def test_request_prints_a_draft_only(self):
        wire = USB(b"IMSI 123456789012345\n", INFO)
        self.assertEqual(self.invoke(wire, PORT + ["--request"]), ["INFO", "EXIT"])
        draft = self.out.getvalue()
        self.assertIn("support@simcom.com", draft)
        self.assertIn(SOURCE, draft)
        self.assertNotIn("123456789012345", draft)
        self.network.assert_not_called()

    def test_live_b15_reuses_one_connection_until_closed(self):
        source = "A011B15V01A7682M7_A7682E_V102210927"
        report = f"INFO A7682E {source} 1 LIVE"
        self.catalog.write_text(json.dumps(dict(MANIFEST, updates=[dict(ITEM, source=source)])))
        self.assertEqual(self.invoke(USB(report, "CLOSED"), self.check), ["INFO", "EXIT"])
        wire = USB(report, "READY", "ACK 256", "ACK 512", "ACK 768", "ACK 1024", "ACK 1275",
                   "CONFIRM", "PROGRESS 1275", "DONE " + TARGET, b"[modem] starting\n", "CLOSED")
        commands = self.invoke(wire, self.apply)
        self.assertEqual(commands.count("APPLY"), 1)
        self.assertEqual(commands[-1], "APPLY")
        self.assertIn("stessa porta", self.out.getvalue())

    def test_live_unknown_build_never_uses_catalog_as_identity(self):
        wire = USB("INFO A7682E A011B15A7682M7 1 LIVE")
        self.assertEqual(self.invoke(wire, self.apply, 1), ["INFO", "EXIT"])

    def test_live_disconnect_after_done_never_retries(self):
        wire = USB(INFO + " LIVE", "READY", "ACK 256", "ACK 512", "ACK 768", "ACK 1024",
                   "ACK 1275", "CONFIRM", "DONE " + TARGET, OSError("disconnected"))
        commands = self.invoke(wire, self.apply, 1)
        self.assertEqual(commands.count("APPLY"), 1)
        self.assertEqual(commands[-1], "APPLY")
        self.assertIn("Esito da verificare", self.err.getvalue())

    def test_catalog_schema(self):
        for invalid in (dict(schema=True), dict(schema=2), dict(model="A7682"), dict(extra="x"),
                        dict(format="MADL"), dict(updates={}), dict(updates=[]),
                        dict(updates=[None]), dict(updates=[ITEM, ITEM]),
                        dict(updates=[dict(ITEM, extra=True)])):
            self.catalog.write_text(json.dumps(dict(MANIFEST, **invalid)), encoding="utf-8")
            self.assertEqual(self.invoke(USB(INFO), self.apply, 1), ["INFO", "EXIT"])
        for invalid in ('{"schema":1,"schema":1}', "not JSON", '[]'):
            self.catalog.write_text(invalid, encoding="utf-8")
            with self.assertRaises(ValueError):
                tool.delta(self.catalog, SOURCE)

    def test_refuse_non_exact_delta_and_unsafe_names(self):
        for changes in (dict(file="../fbf_dfota.bin"), dict(file=r"C:\\delta.bin"),
                        dict(file="firmware.bin"), dict(file="CP.bin"), dict(file="AUX.bin"),
                        dict(file="delta.zip"), dict(file="NUL"), dict(file=[]),
                        dict(size=1023), dict(size=len(DATA) + 1), dict(size=float(len(DATA))),
                        dict(size=tool.MAX_SIZE + 1), dict(sha256=SHA.upper()), dict(sha256="0" * 64),
                        dict(sha256=tool.MADL_SHA), dict(source=SOURCE.replace("V03", "")),
                        dict(target=SOURCE), dict(target=TARGET.replace("A011", "A124")),
                        dict(target=TARGET.replace("M7", "M6")), dict(target=TARGET.replace("V102", "V112"))):
            manifest = dict(MANIFEST, updates=[dict(ITEM, **changes)])
            self.catalog.write_text(json.dumps(manifest), encoding="utf-8")
            self.assertEqual(self.invoke(USB(INFO), self.apply, 1), ["INFO", "EXIT"], changes)

    def test_reject_renamed_archives_and_images(self):
        for prefix in (b"Rar!", b"PK\x03\x04", b"!CRANE!", b"BTPA", b"UBI#", b"\x1f\x8b", b"7z\xbc\xaf\x27\x1c",
                       bytes(257) + b"ustar", b"\xe9\x01" + bytes(10) + b"\x09\x00"):
            image = prefix + DATA[len(prefix):]
            self.package.write_bytes(image)
            item = dict(ITEM, sha256=tool.digest(image))
            self.catalog.write_text(json.dumps(dict(MANIFEST, updates=[item])), encoding="utf-8")
            self.assertEqual(self.invoke(USB(INFO), self.apply, 1), ["INFO", "EXIT"])
        self.assertEqual(len(tool.MADL_HASHES), 23)

    def test_missing_or_changed_file(self):
        self.package.write_bytes(DATA[::-1])
        self.assertEqual(self.invoke(USB(INFO), self.apply, 1), ["INFO", "EXIT"])
        self.package.unlink()
        self.assertEqual(self.invoke(USB(INFO), self.apply, 1), ["INFO", "EXIT"])

    def test_legacy_service_can_preview_but_never_upload(self):
        self.assertEqual(self.invoke(USB(INFO), self.check), ["INFO", "EXIT"])
        self.assertEqual(self.invoke(USB(INFO), self.apply, 1), ["INFO", "EXIT"])
        self.assertIn("Baseband USB LIVE", self.err.getvalue())

    def test_explicit_upload_and_confirm_exact_version(self):
        wire = USB(LIVE, LIVE, b"JACCE7 READY\n", "ACK 256", "ACK 512", "ACK 768", "ACK 1024", "ACK 1275",
                   "CONFIRM", "PROGRESS 1275", "DONE " + TARGET, "CLOSED")
        commands = self.invoke(wire, self.apply)
        chunks = [f"DATA {i} {DATA[i:i+256].hex()}" for i in range(0, len(DATA), 256)]
        self.assertEqual(commands, ["INFO", f"BEGIN {SOURCE} {TARGET} 1275 {SHA}", *chunks, "APPLY"])
        self.assertIn(SHA, self.out.getvalue())
        self.assertIn("BOOT", self.out.getvalue())

    def test_no_retry_after_wrong_ack(self):
        for reply in ("ACK 512", "ERROR uart", "ACK 0256", "READY", OSError("USB")):
            commands = self.invoke(USB(LIVE, "READY", reply), self.apply, 1)
            self.assertEqual([cmd.split()[0] for cmd in commands], ["INFO", "BEGIN", "DATA", "EXIT"])

    def test_no_exit_or_second_apply_when_uncertain(self):
        for replies in (["ERROR rejected"], ["DONE " + TARGET], ["CONFIRM", "ERROR verify"],
                        ["CONFIRM", "DONE " + SOURCE], ["CONFIRM", OSError("USB")]):
            wire = USB(LIVE, "READY", "ACK 256", "ACK 512", "ACK 768", "ACK 1024", "ACK 1275", *replies)
            commands = self.invoke(wire, self.apply, 1)
            self.assertEqual(commands.count("APPLY"), 1)
            self.assertEqual(commands[-1], "APPLY")
            self.assertNotIn("EXIT", commands)
        self.assertIn("non ripetere", self.err.getvalue())

    def test_invalid_cli_combinations(self):
        with patch.object(tool, "open_usb") as usb:
            for args in ([], PORT + ["--apply"], PORT + ["--fetch-madl"], ["--fetch-madl", "--offline"],
                         self.check + ["--app"], ["--fetch-madl", "--catalog", str(self.catalog)],
                         self.apply + ["--request"], ["--fetch-madl", "--request"],
                         self.fetch + PORT, self.fetch + ["--apply"], self.fetch + ["--offline"],
                         self.fetch + ["--request"], self.fetch + ["--fetch-madl"], self.fetch[:-2],
                         self.fetch[:2] + self.fetch[4:], self.fetch[:4] + self.fetch[6:],
                         self.apply + ["--target", TARGET], PORT + ["--source", SOURCE]):
                with self.assertRaises(SystemExit) as exc:
                    tool.main(args)
                self.assertEqual(exc.exception.code, 2)
            usb.assert_not_called()
            self.https.assert_not_called()

    def fake_download(self, content=DATA, status=200, **headers):
        self.https.side_effect = None
        connection = self.https.return_value
        response = connection.getresponse.return_value.__enter__.return_value
        response.status = status
        response.getheader.side_effect = headers.get
        response.read.return_value = content
        return connection, response

    def test_https_stages_exact_delta_and_rechecks_before_apply(self):
        self.package.unlink()
        connection, response = self.fake_download(**{"Content-Length": str(len(DATA))})
        with patch.object(tool, "open_usb") as usb:
            self.assertEqual(tool.main(self.fetch), 0, self.err.getvalue())
            self.assertEqual(tool.main(self.fetch), 0)  # riuso solo dopo verifica locale
            usb.assert_not_called()
        self.https.assert_called_once()
        args, kwargs = self.https.call_args
        self.assertEqual(args, ("updates.example.invalid",))
        self.assertTrue(kwargs["context"].check_hostname)
        self.assertEqual(kwargs["context"].verify_mode, ssl.CERT_REQUIRED)
        connection.request.assert_called_once_with("GET", "/releases/delta.bin?test=1")
        connection.close.assert_called_once()
        response.read.assert_called_once_with(len(DATA) + 1)
        self.assertEqual(self.package.read_bytes(), DATA)
        self.assertEqual(set(self.base.iterdir()), {self.catalog, self.package})
        self.assertIn(SHA, self.out.getvalue())
        self.assertNotIn(URL, self.out.getvalue())
        self.assertEqual(self.invoke(USB(INFO), self.check), ["INFO", "EXIT"])
        self.package.write_bytes(DATA[::-1])
        self.assertEqual(self.invoke(USB(INFO), self.apply, 1), ["INFO", "EXIT"])
        self.assertEqual(tool.main(self.fetch), 1)
        self.assertEqual(self.package.read_bytes(), DATA[::-1])
        self.https.assert_called_once()
        self.network.assert_not_called()

    def test_prepare_sd_offline_and_idempotent(self):
        root = self.base / "card"
        root.mkdir()
        args = ["--prepare-sd", str(root), *self.fetch[2:]]
        with patch.object(tool, "open_usb") as usb:
            for _ in range(2):
                self.assertEqual(tool.main(args), 0, self.err.getvalue())
            usb.assert_not_called()
        self.assertEqual((root / "lfota.bin").read_bytes(), DATA)
        self.assertEqual((root / "jacce/lfota.txt").read_bytes(),
                         f"LFOTA1 {SOURCE} {TARGET} 1275 {SHA}\nLOCAL\n".encode())
        self.network.assert_not_called()
        self.https.assert_not_called()

    def test_prepare_sd_conflict_before_writes(self):
        root = self.base / "card"
        folder = root / "jacce"
        folder.mkdir(parents=True)
        args = ["--prepare-sd", str(root), *self.fetch[2:]]
        payload, plan = root / "lfota.bin", folder / "lfota.txt"
        for existing, missing in ((payload, plan), (plan, payload)):
            existing.write_bytes(DATA[::-1])
            self.assertEqual(tool.main(args), 1)
            self.assertEqual(existing.read_bytes(), DATA[::-1])
            self.assertFalse(missing.exists())
            existing.unlink()
        self.assertEqual(tool.main(args[:-1] + [SOURCE]), 1)
        self.package.write_bytes(DATA[::-1])
        self.assertEqual(tool.main(args), 1)
        self.assertFalse(payload.exists() or plan.exists())
        self.network.assert_not_called()
        self.https.assert_not_called()

    def test_sd_rejects_mixed_modes_and_untrusted_paths(self):
        args = ["--prepare-sd", str(self.base), *self.fetch[2:]]
        with patch.object(tool, "open_usb") as usb:
            for bad in (args[:-2], args+["--apply"], args+PORT, args+["--fetch-madl"],
                        args+["--request"], self.fetch+["--operation", "downgrade"],
                        PORT+["--operation", "crossgrade"]):
                with self.assertRaises(SystemExit):
                    tool.main(bad)
            usb.assert_not_called()
        other = self.base / "other"
        other.mkdir()
        try:
            (self.base / "jacce").symlink_to(other, target_is_directory=True)
        except OSError:
            # Some hosts restrict symlink creation. A regular file
            # occupying the directory name must likewise block all writes.
            (self.base / "jacce").write_bytes(DATA)
        self.assertEqual(tool.main(args), 1)
        self.assertFalse((self.base / "lfota.bin").exists())
        self.assertFalse(list(other.iterdir()))

    def test_approved_changes_live_and_card(self):
        for source,target,action in (
                (TARGET, SOURCE, "DOWNGRADE"),
                (SOURCE, SOURCE.replace("V03", "V04"), "CROSSGRADE"),
                (SOURCE, TARGET.replace("A011", "A124"), "CROSSGRADE")):
            item = dict(ITEM, source=source, target=target, operation=action, approval="SIMCOM-CASE123")
            self.catalog.write_text(json.dumps(dict(MANIFEST, schema=2, updates=[item])))
            live = f"INFO A7682E {source} 1 LIVE"
            self.assertEqual(self.invoke(USB(live), self.apply, 1), ["INFO", "EXIT"])
            options = ["--operation", action.lower()]
            self.assertEqual(self.invoke(USB(live.removesuffix(" LIVE")), self.apply+options, 1),
                             ["INFO", "EXIT"])
            wire = USB(live, "READY", "ACK 256", "ACK 512", "ACK 768", "ACK 1024", "ACK 1275",
                       "CONFIRM", "DONE "+target, "CLOSED")
            commands = self.invoke(wire, self.apply+options)
            fields = f"{action} SIMCOM-CASE123 {source} {target} 1275 {SHA}"
            self.assertEqual(commands[1], fields)
            self.assertEqual(commands.count("APPLY"), 1)
            card = self.base / target
            card.mkdir()
            prepare = ["--prepare-sd",str(card),"--source",source,"--target",target,
                       "--catalog",str(self.catalog)]
            self.assertEqual(tool.main(prepare), 1)
            self.assertFalse(list(card.iterdir()))
            self.assertEqual(tool.main(prepare+options), 0, self.err.getvalue())
            self.assertEqual((card/"jacce/lfota.txt").read_bytes(),f"LFOTA2 {fields}\nLOCAL\n".encode())
            self.assertEqual((card/"lfota.bin").read_bytes(), DATA)
        self.network.assert_not_called()
        self.https.assert_not_called()

    def test_special_operations_fail_closed(self):
        for changes in (dict(operation="CROSSGRADE"),dict(operation="UPGRADE"),dict(approval=None),
                        dict(approval="SIMCOM-ABC"),dict(approval="SIMCOM-INVALID/CASE"),
                        dict(approval="SIMCOM-CASE123\n"),dict(approval="SIMCOM-"+17*"A"),
                        dict(source=TARGET.replace("V03","")),dict(target=SOURCE.replace("V03","")),
                        dict(target=SOURCE.replace("V102","V112")),dict(target=TARGET),
                        dict(operation="CROSSGRADE",target=SOURCE.replace("A011","A110").replace("M7","M6")),
                        dict(sha256=tool.MADL_SHA),dict(size=0)):
            item = dict(ITEM, source=TARGET, target=SOURCE, operation="DOWNGRADE", approval="SIMCOM-CASE123")
            item.update(changes)
            self.catalog.write_text(json.dumps(dict(MANIFEST,schema=2,updates=[item])))
            with self.assertRaises(ValueError):
                tool.delta(self.catalog, item["source"])

    def test_https_rejects_bad_endpoint_pair_and_manifest_before_connection(self):
        self.package.unlink()
        with patch.object(tool, "open_usb") as usb:
            for url in ("http://example.invalid/delta", "file:///delta.bin", "https://user:pass@host/path",
                        "https://host/path#frag", "https:///path", "https://host:99999/d", "https://host/x\n",
                        "https://host//elsewhere", "https://host\\bad/path", ""):
                self.assertEqual(tool.main(["--fetch-delta", url] + self.fetch[2:]), 1, url)
            self.assertEqual(tool.main(self.fetch[:-1] + [TARGET.replace("V03", "")]), 1)
            self.assertEqual(tool.main(self.fetch[:-3] + [SOURCE.replace("V03", "")] + self.fetch[-2:]), 1)
            for change in (dict(sha256=tool.MADL_SHA), dict(size=tool.MAX_SIZE + 1), dict(file="../test.bin"),
                           dict(url=URL), dict(target=TARGET.replace("M7", "M6"))):
                self.catalog.write_text(json.dumps(dict(MANIFEST, updates=[dict(ITEM, **change)])))
                self.assertEqual(tool.main(self.fetch), 1)
            self.https.assert_not_called()
            usb.assert_not_called()
            self.assertFalse(self.package.exists())

    def test_https_rejects_bad_responses_without_publishing(self):
        self.package.unlink()
        for status, headers in ((302, {"Location": "http://example.invalid/d"}), (206, {}), (404, {}),
                                (200, {"Content-Range": "bytes 0-1274/1500"}),
                                (200, {"Content-Length": "1276"}), (200, {"Content-Encoding": "gzip"}),
                                (200, {"Content-Length": "1275", "Transfer-Encoding": "chunked"})):
            self.https.reset_mock()
            connection, response = self.fake_download(status=status, **headers)
            self.assertEqual(tool.main(self.fetch), 1)
            connection.request.assert_called_once()
            connection.close.assert_called_once()
            response.read.assert_not_called()
        for payload in (DATA[:-1], DATA + b"x", DATA[::-1], b"Rar!" + DATA[4:]):
            if payload.startswith(b"Rar!"):
                item = dict(ITEM, sha256=tool.digest(payload))
                self.catalog.write_text(json.dumps(dict(MANIFEST, updates=[item])))
            self.fake_download(payload)
            self.assertEqual(tool.main(self.fetch), 1)
        self.https.side_effect = ssl.SSLCertVerificationError("untrusted")
        self.assertEqual(tool.main(self.fetch), 1)
        self.assertEqual(set(self.base.iterdir()), {self.catalog})
        self.network.assert_not_called()

    def test_https_never_replaces_concurrent_file(self):
        self.package.unlink()
        _, response = self.fake_download()
        def finish(_):
            self.package.write_bytes(b"existing")
            return DATA
        response.read.side_effect = finish
        self.assertEqual(tool.main(self.fetch), 1)
        self.assertEqual(self.package.read_bytes(), b"existing")
        self.assertEqual(set(self.base.iterdir()), {self.catalog, self.package})

    def test_fetch_pinned_download_and_cached_copy(self):
        content = b"Rar!" + DATA
        response = Mock(status=200)
        response.geturl.return_value = tool.MADL_URL
        self.network.side_effect = None
        self.network.return_value.__enter__.return_value = response
        path = self.base / tool.MADL_NAME
        with patch.object(tool, "MADL_SIZE", len(content)), patch.object(tool, "MADL_SHA", tool.digest(content)), \
                patch.object(Path, "cwd", return_value=self.base), patch.object(tool, "open_usb") as usb:
            for invalid in (content[:-1], content + b"x", content[::-1], b"<html>"):
                response.read.return_value = invalid
                self.assertEqual(tool.main(["--fetch-madl"]), 1)
                self.assertFalse(path.exists())
            response.read.return_value = content
            self.network.reset_mock()
            self.assertEqual(tool.main(["--fetch-madl"]), 0)
            self.assertEqual(path.read_bytes(), content)
            self.assertEqual(tool.main(["--fetch-madl"]), 0)
            path.write_bytes(content[::-1])
            self.assertEqual(tool.main(["--fetch-madl"]), 1)
            self.assertEqual(path.read_bytes(), content[::-1])
            self.network.assert_called_once_with(tool.MADL_URL, timeout=60)
            usb.assert_not_called()


if __name__ == "__main__":
    unittest.main()
