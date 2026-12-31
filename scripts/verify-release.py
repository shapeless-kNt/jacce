#!/usr/bin/env python3
from pathlib import Path
import hashlib

release = Path(__file__).resolve().parents[1] / 'release'
prefix = 'jacce-0.5e-T-Deck-MAX-'
full = (release / (prefix + 'full.bin')).read_bytes()
app = (release / (prefix + 'app.bin')).read_bytes()

def check(condition, message):
    if not condition:
        raise SystemExit(message)

# Apply the same boundary to release archives and the offline USB image.
blocked = (b'JACCE5 ', b'0.5e DEV', b'JACCE_UI_AUDIT', b'power bench ',
           b'[probe] path request', b'power trysleep', b'power floor 80', b'power sleep off',
           b'ansa.it/sito/notizie', b'rfc-editor.org/rfcrss.xml', b'feeds.bbci.co.uk/news/rss.xml')
for image in (app, full):
    check(not any(token in image for token in blocked), 'Non-production code in firmware')
for path in ('src/power/Discharge.h', 'src/boards/tdeckmax/app/FieldCheck.inc',
             'src/boards/tdeckmax/app/FieldCheck.h', 'src/usbnet/HealthProbe.h',
             'scripts/jacce-check.py', 'scripts/capture-serial.py', 'tests/test_check_tool.py', 'tests/host/test_field.cpp',
             'src/boards/tdeckmax/app/RrcConsole.h', 'src/boards/tdeckmax/app/RrcConsole.cpp',
             'dev', 'README-DEV.md'):
    check(not (release.parent / path).exists(), 'Unexpected private file: ' + path)
for source in (release.parent / 'src').rglob('*'):
    if source.is_file() and source.suffix.lower() in {'.c', '.cpp', '.cc', '.h', '.hpp', '.inc'}:
        contents = source.read_bytes()
        check(not any(token in contents for token in (*blocked, b'JACCE_ENABLE_DEV_CONSOLE')),
              'Non-production code in ' + str(source))
check({f.relative_to(release).as_posix() for f in release.rglob('*')
       if f.suffix.lower() in {'.bin', '.elf', '.map', '.hex', '.uf2', '.zip'}}
      == {prefix + 'app.bin', prefix + 'full.bin'},
      'Unexpected firmware files in release directory')

def verify(image):
    check(len(image) >= 24 and image[0] == 0xe9 and image[12:14] == b'\x09\x00'
          and 0 < image[1] <= 16, 'Expected ESP32-S3')
    pos = 24
    checksum = 0xef
    for _ in range(image[1]):
        check(pos + 8 <= len(image), 'Truncated segment header')
        size = int.from_bytes(image[pos+4:pos+8], 'little')
        pos += 8
        check(pos + size <= len(image), 'Truncated segment')
        for octet in image[pos:pos+size]:
            checksum ^= octet
        pos += size
    pos = (pos // 16 + 1) * 16
    check(pos + 32 <= len(image) and image[pos - 1] == checksum, 'Image checksum mismatch')
    check(image[23] == 1 and image[pos:pos+32] == hashlib.sha256(image[:pos]).digest(), 'Image digest mismatch')
    return pos + 32

check(verify(app) == len(app) <= 0x400000, 'Unexpected application size')
check(verify(full) <= 0x8000, 'Bootloader exceeds allocated space')
check(full[0x10000:] == app, 'Wrong application at offset 0x10000')
check(hashlib.sha256(full[0x8000:0x8c00]).hexdigest() ==
      '2d8ef36e2d9e195aa1b41dbeaafe0a10cbfdd6086a21071f6a2c3ce547989a9a',
      'Unexpected partition layout')
check(full[0x9000:0x10000] == b'\xff' * 0x7000, 'Unexpected NVS or OTA data')
check(app[32:36] == b'2T\xcd\xab' and app[48:80].split(b'\0')[0] == b'0.5e', 'Invalid release')
check(app[80:112].split(b'\0')[0] == b'jacce', 'Invalid project')
check(b'jacceOS 0.5e' in app, 'Wrong OS identification')
check(b'JACCE:TDECKMAX:A7682E:V1' in app, 'Wrong MAX modem profile')
check(b'T-Deck MAX' in app and b'JACCE-CONFIG/1 READY' in app, 'Wrong hardware or USB protocol')
for command in (b"JACCE7 ", b"AT+SIMCOMATI", b"AT+CSUB", b"AT*READVER", b"CLOSED",
                b"A7682M7_B15V01_241119", b"A7682M7_B18V03_260630", b"AT+LFOTA=?", b"AT+LFOTA=0,", b"AT+CRESET",
                b"AT+COPS=?", b"AT+CNMP?", b"AT+CSQ", b"AT+CIREG?", b"AT+CAVIMS?", b"AT+CIREP?", b"AT+CEMODE?",
                b"AT+CGDCONT?", b"AT+CGCONTRDP", b"AT+CFUN=0", b"AT+CFUN=1", b"IPV4V6"):
    check(command in app, "Missing A7682E service in this release: " + command.decode())
for feature in (b"/jacce.jbk", b"/jacce.txt", b"jacceOS encrypted backup JBK5", b"/sd/JCREPLAY.BIN", b"/sd/JCSNAP.TXN", b"jb_replay",
                b"/sd/JCLFS.TMP", b"/sd/JCLFSOLD.TMP", b"call-policy/suspended/1",
                b"Backup & restore", b"Keyboard & buttons", b"Banners & previews", b"Network technology", b"Modem check interval", b"Backup saved to /jacce.txt.", b"/.jacce-backup.state",
                b"CMUX AT resumed", b"CMUX clearing inherited DLCI 2", b"checking IPv4 fallback",
                b"retiring previous PPP session", b"previous PPP termination confirmed",
                b"CMUX lost / UART probe without rail cut", b"IMS enabled %d registered %d voice %d",
                b"/jacce/power/energy.csv", b"AT+CSCLK=0", b"CMUX data closed / AT active",
                b"IPCP refusal loop stopped", b"CSCLK unconfirmed / DTR low", b"/transport/rrc_resume.bin", b"rrc_hub", b"PING", b"TRACEROUTE", b"min/avg/max", b"MAX LTE RNDIS", b"MAX LTE ECM", b"JACCE_USB", b"PPP up", b"USB tethering",
                b"/jacce/lfota.txt", b"/jacce/lfota-stage.bin", b"IMS without voice",
                b"g_lora", b"g_wifi", b"g_lte", b"ltevoice", b"ltelast",
                b"[pwr] watchdog pc %08x", b"[modem] journal %s %lu ms, saved %d",
                b"RRC final keepalive admitted", b"RRC link recovered", b"[rrc] phase %d joined %u",
                b"UART lost / warm probe"):
    check(feature in app, "Missing 0.5e feature in application: " + feature.decode())
protocol = release.parent / "protocol"
prebuilt = protocol / "prebuilt/jacce-xtensa-esp32s3"
metadata = dict(line.split(": ", 1) for line in (prebuilt / "PROVENANCE.txt").read_text().splitlines())
for key, path in (("routing-patch.sha256", protocol / "patches/rns-interface-routing.patch"),
                  ("small.sha256", prebuilt / "small/libratspeak_protocol.a")):
    check(hashlib.sha256(path.read_bytes()).hexdigest() == metadata[key], f"Protocol mismatch for {path.name}")
lines = (release / 'SHA256SUMS').read_text(encoding='ascii').splitlines()
for name in (prefix + 'app.bin', prefix + 'full.bin', 'jacce-0.5e-library-sources.tar.xz'):
    sha = hashlib.sha256((release / name).read_bytes()).hexdigest()
    check([s for s in lines if s.endswith('  ' + name)] == [f'{sha}  {name}'],
          f'Manifest mismatch for {name}')
print('jacceOS 0.5e · ESP32-S3 · T-Deck MAX · %d bytes' % len(app))
