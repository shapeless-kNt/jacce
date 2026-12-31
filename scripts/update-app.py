#!/usr/bin/env python3
"""Aggiorna solo app0 alla 0.5e sul T-Deck MAX con A7682E e flash da 16 MiB.

Chiudi il monitor seriale, salva la microSD e collega un solo dispositivo.
Controlla il modello fisico. La porta USB identifica il chip e il software.
Sono accettate le app originali dalla e2 alla e22 e le versioni 0.5b, 0.5b-1, 0.5b-2, 0.5b-3, 0.5b-4, 0.5b-5, 0.5b-6, 0.5b-7, 0.5b-8, 0.5b-9, 0.5b-10, 0.5b-11, 0.5b-12, 0.5b-13, 0.5b-14, 0.5b-15, 0.5b-29, 0.5c, 0.5c-1, 0.5c-2 e 0.5d per il T-Deck MAX.
Per la 0.5c-2 sono riconosciute anche la revisione grafica, GridDaily, AudioPause e Compact.
La 0.5e precedente è riconosciuta dalla dimensione e dal suo SHA-256
esclusivamente come origine dell'aggiornamento alla nuova revisione.
La procedura opera sulla flash dell'ESP32-S3. La baseband del modem è separata.
La verifica riavvia la scheda e salva un backup privato della flash.
Per riusare una sola copia aggiornata, rinomina un backup completo verificato
della scheda in jacce-daily-<MAC base in 12 cifre esadecimali minuscole>.bin.
Le altre copie, incluso il primo backup, non vengono modificate.
  py -m pip install esptool==5.7.0
  py scripts/update-app.py --port COM5
Per verificare, salvare e scrivere in un'unica esecuzione aggiungi --write.
Il ripristino richiede --write e la copia precedente da 16 MiB della scheda.
Usa --restore-0.5b-14-from BACKUP per tornare alla 0.5b-14 o la variante
corrispondente alla versione salvata. Il ripristino conserva la copia quotidiana.
"""
import argparse
from functools import reduce
import hashlib
import operator
import os
from pathlib import Path
import struct
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
APP = "jacce-0.5e-T-Deck-MAX-app.bin"
TARGET = b"0.5e"
BOARD_ID = b"JACCE:TDECKMAX:A7682E:V1"
(E2, E3, E4, E5, E6, E7, E8, E9, E10, E11, E12,
 E13, E14, E15, E16, E17, E18, E19, E20, E21, E22) = (
    f"0.5a-e{n}".encode("ascii") for n in range(2, 23)
)
# Elenco in ordine di rilascio. Per ogni immagine compatibile
# verifichiamo versione, dimensione e hash dell'intera app.
ORIGINALS = {
    E2: (3754272, "64ea06bdea7652fc8fd5e42161b4d55b397b0cc2b55743c122b34f0092516978"),
    E3: (3775888, "17fbfeed272ce86618c907deb2b73944214c09cadc0c022d5f0c46dca142627f"),
    E4: (3801808, "f582c7f14e5dad7c0cec9464c56be606c704eda30caad10c3877f06ed0c7dafe"),
    E5: (3803408, "2233de2b3229c70577bf7361aac7ee458ccf566b19e8f06f36e08c7593385494"),
    E6: (3815824, "1947d5ceda21f996894896e7b6edac0c076c57f457923973c44c19f41c2da1e6"),
    E7: (3835984, "cdf97c68653f3c717cd1796cdc03500d6749f4a2cde3573c0bef9db28eb97bac"),
    E8: (3875968, "f5aa8b783416579183280ea93cf29caca18c374b0a619ff7516225f43883e415"),
    E9: (3880240, "90a11bcf74698d7a79421f9c5d95fd86381113fe5b80a8750f8d788d78a83857"),
    E10: (3915488, "89fa1d607465d617d510d9853c64a73c5743863764404144f6ad5204a9d8cdf6"),
    E11: (3915680, "630916eed773c9bf21690e909c383c32fb98d02435d58df33f5326ad19cefb84"),
    E12: (3915760, "18d18729eb8b78079101f8590023bdef984f8f5311f2e970057ca9fedddea286"),
    E13: (3916752, "9ea06147a5926faf4c4f0a5d10340b4de64aa4578d12339a7c3b6d5820b71cef"),
    E14: (3916976, "254358fb4955e62ba1d7530bb2b91e6f951b686c552445c774e1c91badb4968d"),
    E15: (3918800, "bdf9fdf73ee9052de32dc1885452363ba0be7846cf2690670b48915eba159774"),
    E16: (3932128, "803ce2de094b32b825e606ffee0de98cfc4576d5111d12edc4ec484e3527952c"),
    E17: (3933344, "ab89cc9965871aeae7e129de55b0d56e4c2fe3145d436f3327a4f19bc69a89ca"),
    E18: (3933936, "12ff6e2bb4f387cc4fc2ba1670fc23b9d33e7e0700ac82f3f6ef1767836d85e7"),
    E19: (3933968, "fbb9570277e25f298b6b165db5b42cd76d6d4b231e9e28b247f1bf95958f7bbb"),
    E20: (3934704, "23e4aa89d1f5e8c119f3282267cbbe23e2f000102f59e70dd984b7faaa027cec"),
    E21: (3946656, "ace6120a8408259c89d704329f363bf152135d75b8620987028f4c90b4ce8080"),
    E22: (3948880, "1be2706575a41f467dab1ea43bf3227443ac7f69375c238b230122e3d7585f9c"),
    b"0.5b": (3954464, "0dc34831cc6d173d5ce8ca33e98882fce3733b6c255246b520e5825c13bc2749"),
    b"0.5b-1": (3959712, "ff36c5414ca7216ec0a224e8d5913a6725bb4314bab186a8e4f007e810b08dab"),
    b"0.5b-2": (3961168, "24f82e9a4017b3449a544635f623d318af6a5ccf6a11a11d39eef1fe944ab1c3"),
    b"0.5b-3": (3963184, "1dbb607019cc29311a283499f4b8e745eea7f948086e105b50fbfacad917ba69"),
    b"0.5b-4": (4011568, "5779a0fd99608c288805e089fc845192e674e9b48ab4ebaa77363889fb68dd31"),
    b"0.5b-5": (4012480, "712e185e2cfed00aeb690755bbc3216540ac7097503ccecef3ff6d83b68874c5"),
    b"0.5b-6": (4017440, "307e425f818a2b90e1a3ba8fbc8b23729b62a1592672bd84ffd30f62281596a8"),
    b"0.5b-7": (4032560, "f4b49348219affe42906079c77ff2d6ad897ba3eda9b45af8e332140ac5a1648"),
    b"0.5b-8": (4034752, "688491ff6d8091325b7efc437885867f47f551c509cd4c72d0037e4c0fee7b94"),
    b"0.5b-9": (4035648, "9558b75cf70158cdb59b5fef4e7359dcd75ee85ac6471448e8bff9b4ea773e97"),
    b"0.5b-10": (4064976, "7e0d683ad4f072f48fb70c563c2b8dd3863328c71499793a97a84b96e31419bd"),
    b"0.5b-11": (4098864, "b0faf288612adbe4dec0d5c746742ab3d75912b4a226cb1ad868ce6521f995d0"),
    b"0.5b-12": (4128448, "1c604099edb7963101b64fca7a35b706c689f6ba3bde78f263bd0de338ebac83"),
    b"0.5b-13": (4131840, "cd9b34e987e3a9588c9caf8e0abd4ef6fb7f658fb3882018f72b637385951f18"),
    b"0.5b-14": (4135504, "6d4f5443bc9f2842d282f9f1b06e97e63ed13ab15034ffffc873cbe8e02d80bd"),
    b"0.5b-15": (4139168, "9cfd0f1c4f5da9c283ee0af7aa062c4fb2d524616a0493d542bb134a63e90ace"),
    b"0.5b-29": (4008736, "8296c9446335f750bbccf2cac8a941ab0194b337f7aa8b934ecbaee355b9eb25"),
    b"0.5c": (4008736, "141a1d0918cdcf07492571ac37cda68ff5d58c491ad6f3a68600dfdff929d445"),
    b"0.5c-1": (4042016, "677858086a295ef8fe308f15ba936a3526ed09f5143797fb1b23a687efb9bd5e"),
    b"0.5c-2": (4187920, "36516cfe56ed5043584da816567e97d04c0785de1835e55b4e889ad177bc804f"),
    b"0.5d": (4158944, "6a1a3c1f3c248f90a0b1c164ec5399ce257a4cbad6f675a50855fb30d09c41cb"),
}
# Lo stesso identificatore IDF comprende immagini diverse. L'elenco è condiviso
# con il sito USB. Nessuna corrispondenza basata soltanto sulla versione.
VARIANTS = {
    b"0.5c-2": (
        (4187888, "12eafbf228b518247c0e8b326a10ce384e88abebd249eb70adb1fe208f3e72aa"),  # r1
        (4192576, "c2c6450f5dc8b469ad6105697ecc252d1a2dc3001735f39cc64bd93984ac5219"),  # GridDaily
        (4194256, "45489a5b317968ca5890a439422c9462c9a85a36abaa1e3957043d06ecde4baa"),  # AudioPause
        (4015280, "5e2a2466910652f4a4c8ec93100c4b1e71a53248fca107a5ec6d07c6b9c3bca5"),  # Compact
    ),
    b"0.5d": (
        (4055344, "460c0c29ef0e6521cd9bad3f4cb7b7923f6227fe62e5b409e678241f14b3d81a"),
        (4067936, "62a5fc9066bf74bbdc0a8c0d739d8f001cfdf809b5e2e563ab91d13708d0906d"),
        (4076432, "8db867a11819fa5c15abe6f8a0c3f403cfe38a43cd0ad5fa3c477e21c1d5d017"),
        (4095520, "296c2e7a06620475e8d2d17bbeaf336ebbd99910f4f1071247ddc71a138b4895"),
        (4104688, "65ca0afd045f4fab75af744ddea0125f0cc2610e0ea71fca78849473cb703093"),
        (4114992, "ce0632bcbb64cc5d0decdacb836e05956a05024e100c89cd247d0fb9d13071be"),
        (4143744, "cadf9082bc8671266d23f8dc1b5f3c18ec7f0888e98e15ef3b9123f665d20a11"),
        (4153696, "3d87ef25701bdf0235c3fabb9c5a04f7724d4a0f3fda83dd630bf11b54fd1034"),
        (4156800, "c74d7ef6c73e7696739cf7d180f798298646699ab6ffa4a66b9bdb1c5d841468"),
        (4157504, "17cb895b3ed00f27090dc321737d2a26ab81ad855d1663f81e38b3c7e65d580c"),
        (4158480, "8d155cda59c36858c4360dae8c9a6ed88b7c0e80c087d661c16977987d908b4a"),
        (4165024, "cd7fa0edae5bdcaeba89f5464ef4accfdbe2ede2c665bb63a96a62528b81feb0"),
        (4166512, "88401f1929a22839d0d22ded6be3296004518b09bcc68b52888da9ada379477f"),
        (4167776, "47d03780523bb08d3251ca6afda74432bbbbd3430ff032ef10a001d7a6af8bdf"),
        (4172736, "3b4cf2324fea0e2319bc7e35fbb1f19e0369a5eeb4bf71937383c30cce09eadc"),
        (4137840, "11433cf499b92b3cc69f8564e8f01b17ad0f5bffbd6aba7030b388cd24be9c37"),
        (4143776, "6577b94fcdf4bc3cd8faef8c34db69959e9dd9f517a83b79ba9322fe9e337c03"),
        (4146496, "db843ead2af690c7c411ed599cb3fb55155e583b55d00479bad6d833c49f5262"),
        (4146704, "1dd5ffe2a98e20bf8c41a4a8ae109dee6cd1e3382562d581629db8332311d742"),
        (4153712, "bf78e466245d72f480f4555e629ff41b4c00c1435cedcbe9277d66784558a63c"),
        (4155808, "5e8252a9db76246c4c12a69f0ac1fffc2e398f5c9db24b2ca9e241bb603b3cfb"),
        (4156208, "463b115b4e2ff9262c258c0b71d1f2e858c686a1d85a450c4c44ebe85e0f8db1"),
        (4156752, "5118565faf195441bed978cf9c350a49aaebafc8e46870edd1792bea0c85ddfe"),
    ),
    b"0.5e": (
        (4179648, "8f58e41750707be6fc1ca0f1b4b17cb55d4d13d11a6cc22f936310d9444d4bbb"),
    ),
}
VERSIONS = (*ORIGINALS, TARGET)
RESTORE_FROM = {v: VERSIONS[i + 1:] for i, v in enumerate(ORIGINALS)}
FLASH, OFFSET, SLOT = 0x1000000, 0x10000, 0x400000
# Tabella IDF di partitions/jacce-16mb.csv, inclusi MD5 e padding (0xc00 byte).
TABLE_SHA = "2d8ef36e2d9e195aa1b41dbeaafe0a10cbfdd6086a21071f6a2c3ce547989a9a"


def check(ok, error):
    if not ok:
        raise ValueError(error)


def digest(blob):
    return hashlib.sha256(blob).hexdigest()


def supported_images(version):
    """Immagini di partenza, comprese le revisioni precedenti con lo stesso nome."""
    if version == TARGET:
        return VARIANTS[version]
    return (ORIGINALS[version], *VARIANTS.get(version, ()))


def release_identity(release):
    lines = (release / "SHA256SUMS").read_text(encoding="ascii").splitlines()
    entries = [s for s in lines if s.endswith("  " + APP)]
    check(len(entries) == 1 and len(entries[0]) == 66 + len(APP),
          "SHA-256 assente, non valido o voce duplicata")
    return (release / APP).stat().st_size, entries[0][:64]


def _image_metadata(data, exact):
    check(112 <= len(data) <= SLOT and data[0] == 0xe9 and 1 <= data[1] <= 16
          and data[12:14] == b"\x09\x00" and data[23] == 1, "Immagine ESP32-S3 non valida")
    pos, checksum = 24, 0xef
    for _ in range(data[1]):
        check(pos + 8 <= len(data), "Intestazione di segmento troncata")
        start = pos + 8
        pos = start + struct.unpack_from("<I", data, pos + 4)[0]
        check(pos <= len(data), "Segmento troncato")
        checksum = reduce(operator.xor, memoryview(data)[start:pos], checksum)
    end = (pos // 16 + 1) * 16
    check(end + 32 <= len(data) and (not exact or end + 32 == len(data))
          and data[end-1] == checksum and hashlib.sha256(data[:end]).digest() == data[end:end + 32],
          "Checksum o SHA-256 immagine non valido")
    check(data[32:36] == b"2T\xcd\xab" and data[80:112].split(b"\0")[0] == b"jacce",
          "App diversa da jacce")
    version = bytes(data[48:80]).split(b"\0")[0]
    if version == TARGET:
        check(BOARD_ID in data[:end] and b"T-Deck MAX" in data[:end] and b"jacceOS " + TARGET in data[:end]
              and b"JACCE-CONFIG/1 READY" in data[:end], "App diversa da jacceOS 0.5e per T-Deck MAX")
    return version, end + 32


def _production(data):
    check(not any(marker in data for marker in (b"JACCE5 ", b"0.5e DEV", b"power bench ")),
          "App di sviluppo non installabile")


def build_image(data):
    """Solo analisi offline del compilato, prima della creazione del manifesto."""
    version, _ = _image_metadata(data, exact=True)
    check(version == TARGET, "Versione del compilato errata")
    _production(data)
    return version


def image(data, exact=False, *, target_release=None):
    """Con target_release, ammetti come 0.5e di destinazione solo il pacchetto di produzione."""
    version, size = _image_metadata(data, exact)
    # Il resto dello slot può contenere dati di un'immagine più grande.
    identity = size, digest(data[:size])
    if version == TARGET:
        if target_release is not None:
            check(identity not in supported_images(TARGET), "Questa revisione è consentita solo come origine")
            _production(data)
            check(identity == release_identity(target_release), "SHA-256 diverso dal manifesto della release")
        else:
            check(identity in supported_images(version) or identity == release_identity(ROOT / "release"),
                  "App 0.5e non supportata. Richiesta un'immagine ufficiale")
    else:
        check(version in ORIGINALS, "Versione precedente non supportata")
        check(identity in supported_images(version),
              "App precedente non supportata. Richiesta una versione ufficiale o una build MAX riconosciuta")
    return version


def load_app(release):
    app = (release / APP).read_bytes()
    check(image(app, exact=True, target_release=release) == TARGET, "Versione del pacchetto errata")
    return app


def check_flash(data):
    check(len(data) == FLASH, "Lettura della flash incompleta")
    check(digest(data[0x8000:0x8c00]) == TABLE_SHA, "Tabella partizioni diversa da jacce-16mb")
    # Segui la politica di convalida del bootloader. Accetta solo settori
    # vergini o sequenze stabili con CRC corretto, senza rollback in corso.
    seqs = []
    for address in (0xe000, 0xf000):
        sector = data[address:address + 4096]
        if sector == b"\xff" * 4096:
            continue
        seq, state, crc = struct.unpack_from("<I20xII", sector)
        check(0 < seq < 0xffffffff and state in (2, 0xffffffff)
              and zlib.crc32(sector[:4], 0xffffffff) == crc, "Stato OTA non stabile o CRC errato")
        seqs.append(seq)
    # Senza factory, due settori vergini avviano app0 se la sua immagine è valida.
    check((max(seqs, default=1) - 1) % 2 == 0, "Lo slot selezionato è app1, aggiornamento interrotto")
    version = image(data[OFFSET:OFFSET + SLOT])
    print(f"app0, jacceOS {version.decode('ascii')}, destinazione 0x10000.")
    return version


def previous_app(path, expected=E2):
    check(expected in ORIGINALS, "Ripristino non supportato")
    path = path.expanduser()
    check(path.is_file() and path.stat().st_size == FLASH, "Serve un backup completo da 16 MiB")
    data = path.read_bytes()
    label = expected.decode("ascii")
    check(check_flash(data) == expected, f"Il backup non contiene la versione {label.rsplit('-', 1)[-1]}")
    for size, sha in supported_images(expected):
        app = data[OFFSET:OFFSET + size]
        if digest(app) == sha:
            return app
    raise ValueError(f"Il backup non contiene un'app riconosciuta per {label}")


def backup_folder(folder):
    folder = folder.expanduser().resolve()
    check(ROOT != folder and ROOT not in folder.parents and
          not any((p / ".git").exists() for p in (folder, *folder.parents)),
          "Usa una cartella privata esterna al progetto e ai repository")
    folder.mkdir(mode=0o700, parents=True, exist_ok=True)
    return folder


def backup(folder, data, current, *, replace=None):
    # Un file incompleto o non verificato non deve sembrare un backup valido.
    prefix = f"jacce-backup-{current.decode('ascii')}-"
    out = tempfile.NamedTemporaryFile(dir=folder, prefix=prefix, suffix=".tmp" if replace else ".bin", delete=False)
    path = Path(out.name)
    try:
        with out:
            out.write(data)
            out.flush()
            os.fsync(out.fileno())
        check(path.read_bytes() == data, "Verifica del backup fallita")
        if replace is not None:
            os.replace(path, replace)
            path = replace
    except BaseException:
        path.unlink(missing_ok=True)
        raise
    print(f"Backup privato verificato in {path}\nSHA-256 {digest(data)}")


def daily_slot(folder, rom):
    # Opt in by a device-specific name. No changes to unrelated backups.
    if not any(folder.glob("jacce-daily-*.bin")):
        return None
    address = bytes(rom.read_mac("BASE_MAC"))
    check(len(address) == 6, "MAC base non disponibile")
    slot = folder / f"jacce-daily-{address.hex()}.bin"
    check(not slot.is_symlink(), "Collegamento non ammesso per il backup")
    if not slot.exists():
        return None
    check(slot.is_file() and slot.stat().st_size == FLASH, "Backup quotidiano incompleto")
    return slot


def save_before_update(folder, rom, data, current):
    slot = daily_slot(folder, rom)
    if slot is None:
        backup(folder, data, current)
        return
    saved = slot.read_bytes()
    check_flash(saved)
    if saved == data:
        print("Backup quotidiano già aggiornato.")
        return
    backup(folder, data, current, replace=slot)


def update(api, app, port, folder, write=False, baud=460800):
    check(port and "://" not in port, "Specifica una porta seriale locale")
    version = image(app, exact=True, target_release=ROOT / "release")
    folder = backup_folder(folder)
    with api.detect_chip(port=port) as rom:
        check(rom.CHIP_NAME == "ESP32-S3", "La scheda non usa ESP32-S3")
        info = rom.get_security_info()
        flags = info["parsed_flags"]
        check(info["chip_id"] == 9 and not rom.secure_download_mode
              and flags["SECURE_BOOT_EN"] is False and flags["SECURE_DOWNLOAD_ENABLE"] is False
              and info["flash_crypt_cnt"] == 0 and rom.get_secure_boot_enabled() == 0
              and rom.get_flash_encryption_enabled() is False, "Profilo di sicurezza non supportato")
        # Verifica la compatibilità della revisione prima di scrivere l'applicazione.
        first, last = struct.unpack_from("<HH", app, 15)
        check(first <= rom.get_chip_revision() <= last, "Revisione ESP32-S3 non compatibile")
        esp = api.run_stub(rom)
        if baud != 115200:
            esp.change_baud(baud)
        api.attach_flash(esp)
        check(api.detect_flash_size(esp) == "16MB", "Richiesta flash da 16 MiB")
        data = api.read_flash(esp, 0, FLASH)
        current = check_flash(data)
        if version != TARGET:
            check(current in RESTORE_FROM[version],
                  "Il ripristino richiede una versione installata successiva a quella del backup")
        installed = data[OFFSET:OFFSET + len(app)] == app
        if current == version and not installed:
            print(f"Aggiornamento alla nuova revisione di jacceOS {version.decode('ascii')}.")
        print(f"App di destinazione {version.decode('ascii')} · SHA-256 {digest(app)}")
        if version != TARGET:
            # La copia quotidiana potrebbe essere la fonte del ripristino.
            backup(folder, data, current)
        else:
            save_before_update(folder, rom, data, current)
        if not write:
            print("Verifica completata senza scrittura. Usa --write per aggiornare.")
        elif installed:
            print("Immagine già installata. Nessuna scrittura.")
        else:
            print("Scrittura di app0 in corso. Non scollegare il cavo.")
            # Una porta riassegnata dopo una disconnessione potrebbe indicare un'altra scheda.
            esp.WRITE_FLASH_ATTEMPTS = 1
            api.write_flash(esp, [(OFFSET, app)])
            readback = api.read_flash(esp, 0, OFFSET + len(app))
            check(readback[:OFFSET] == data[:OFFSET], "Verifica di bootloader, partizioni, NVS o OTA fallita")
            check(readback[OFFSET:] == app, "Rilettura di app0 diversa dal file")
            print(f"Aggiornamento verificato byte per byte. Controlla {version.decode('ascii')} in Impostazioni > Dispositivo > Generali > Info.")
        api.reset_chip(esp)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter,
                                     allow_abbrev=False)
    parser.add_argument("--port", required=True, help="Porta locale, ad esempio COM5 o /dev/ttyACM0")
    parser.add_argument("--backup-dir", type=Path, default=Path.home() / "jacce-backups")
    parser.add_argument("--baud", type=int, choices=(115200, 460800), default=460800)
    parser.add_argument("--write", action="store_true", help="Scrivi solo app0 dopo il backup")
    restore = parser.add_mutually_exclusive_group()
    revisions = {v.decode("ascii").removeprefix("0.5a-"): v for v in ORIGINALS}
    for rev in revisions:
        restore.add_argument(f"--restore-{rev}-from", type=Path, metavar="BACKUP",
                             help=f"Ripristina solo l'app {rev} originale da un backup di 16 MiB.")
    args = parser.parse_args()
    try:
        import esptool
        from esptool import cmds
        check(esptool.__version__ == "5.7.0", "Installa esptool==5.7.0")
        for rev, version in revisions.items():
            option = rev.replace("-", "_")
            source = getattr(args, f"restore_{option}_from")
            if source:
                app = previous_app(source, version)
                break
        else:
            app = load_app(ROOT / "release")
        update(cmds, app, args.port, args.backup_dir, args.write, args.baud)
    except Exception as exc:
        parser.exit(1, f"Procedura interrotta. {exc}\n")


if __name__ == "__main__":
    main()
