#!/usr/bin/env python3
"""Manutenzione USB jacceOS 0.5d sul T-Deck MAX con SIMCom A7682E.

La lettura della revisione non modifica la baseband. Il RAR LILYGO è solo
per MADL. Per LFOTA servono il catalogo locale fidato, il delta originale
per la coppia esatta di revisioni, --apply e la conferma fisica.
--fetch-delta prepara il delta sul PC via HTTPS senza aprire la USB.
--prepare-sd verifica e copia un delta locale senza usare la rete o la seriale.
"""
import argparse
import hashlib
from http.client import HTTPException, HTTPSConnection
import json
import os
from pathlib import Path
import re
import ssl
import sys
import tempfile
import time
from urllib.parse import urlsplit
from urllib.request import urlopen


MADL_REV = "A011B18V03A7682M7_A7682E_V102210927"
MADL_NAME = "A011B18A7682M7_A7682E_V102210927.rar"
MADL_URL = ("https://drive.usercontent.google.com/download?"
            "id=1D7R7yAtRTA0wkWouIRv8wSztfV5Bj-D9&export=download&confirm=t")
MADL_SHA = "b183344a01aef1511f685222c4dbbac39df858bc18656d4eda8658a9778bab7a"
MADL_SIZE = 21755128
MAX_SIZE = 5 * 1024 * 1024
BLOCK = 256
REVISION = re.compile(r"(A011|A110|A124)B([0-9]{2})(?:V[0-9]{2})?A7682(M[67])_A7682E_(V[0-9]{9})")

# Archivi di distribuzione, ZIP, simboli e singoli componenti MADL, anche rinominati.
# Questo filtro aggiuntivo non certifica la provenienza di un delta LFOTA.
MADL_HASHES = {
    MADL_SHA,
    "c04c827e4013d22719d48ebc5439a85bf5b4f56f6a3ad86cc99c06f4dddc1259",  # ZIP
    "de26b16b01a58ef77a03f0d8867cace03b3ea8dfce51ab7067561f1a983585f9",  # MDB
    "f566c1b65be1dfd0c1d980bcaeb509e9297bfbdc0edb095b563bf59eed5bdc77",  # ReliableData.bin
    "87eb321257d770857b426bdb439995dc315d11798974e60792e41a5056d9c36b",  # apn.bin
    "cb5358844469af2b20a93719415ec500e8c90eebbacf0b50ad705c5b8d4a5b21",  # bootloader.ubi
    "df3080f32a0708448fc57362294d9b281fa23329fe4978e061056b78b04a5b9e",  # btbin.bin
    "d2340b96e6266ddd2357bd073937e54ba90ec4caa261ee4a06abefbf1a43a859",  # btlst.bin
    "aa0ca6337d856bea4224e7ac122648ddea114b6b86eba7e2a47720e31fa27201",  # cp.bin
    "150b788bcd440da833dcab87d4e324945013374ac588640970237b394ee858d1",  # download.json
    "8dbda0428035dc92f36debc068208d99452f3b526cac7c90189a67e4391d583b",  # dsp.bin
    "c89c568e4dc7a4cbaf819f39d51bb81852a65b6d55c5a7b7b09dc8ac6570b305",  # firmware.bin
    "e9e825115f18dfdc3f3813f3d8aa93f3dc27ce7a7717b466017f1b05598a16e2",  # flasher.img
    "0c9223f44d19d21c6a341684e3e2887c10aad2b5b459fdf41c709103c23554dc",  # flashinfo.bin
    "21deea99740283ccdcadecd6b07a6de8ef75b42a8b1eed8e1a675650b13f518b",  # fota.json
    "422f7f85cd20601df732c82a27e694d9260e3600fba3337afe6a80e1c40cec32",  # fwcerts.bin
    "760215439386b05e90e71a59abe476be034f59251c769c03fd627eb11536c5fe",  # logo.bin
    "cbccd60993f3fec2ddfd8fb33a468ca45f5f6cce280f64c9dd9ec6f0105c0f7b",  # nvm.bin
    "28ba09df15a21b01a645d3116f0a83882835c7e7324b5aec7df0577ae9d1d2bf",  # partition.bin
    "9c9fdc3fab810d18bb0d4bb9f2ee28bb60f26bccf424bf5f4a67494be2f4bc50",  # preboot.img
    "17e3bbe589ba2ecb718b201d78c9f65f71fb3728a65e845809e2af45b4f3e62a",  # rf.bin
    "ab9fe27da47a9befbf8309c3b4c9f8dee668440d65f7432c3bd8864e99c467f0",  # system.img
    "df3eea395e5fdf0c6f1f3e9063a4c1814fbbbe00de31f7046cebd45bfba91f12",  # updater.bin
}
MADL_FILES = set(("reliabledata apn bootloader btbin btlst cp dsp firmware "
                  "flasher flashinfo fwcerts logo nvm partition preboot rf system updater").split())
CONTAINERS = (b"Rar!", b"PK\x03\x04", b"PK\x05\x06", b"PK\x07\x08", b"7z\xbc\xaf\x27\x1c",
              b"\x1f\x8b", b"BZh", b"\xfd7zXZ\x00", b"!CRANE!", b"BTPA", b"UBI#", b"FNIF",
              b"\x01\x00d\xaaxV4\x12", b"\xfe\xca\xfe\xca", b"\x7fELF", b"MZ")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(blob):
    return hashlib.sha256(blob).hexdigest()


def revision(name):
    """Le versioni Vxx distinguono le build, senza stabilirne l'ordine."""
    match = REVISION.fullmatch(name) if isinstance(name, str) else None
    if not match:
        return None
    family, number, hardware, sku = match.groups()
    if hardware != ("M6" if family == "A110" else "M7") or (family == "A011" and int(number) < 10):
        return None
    return (family, hardware, sku), int(number)


def operation(source, target):
    """Le qualifiche Vxx identificano varianti senza stabilirne l'ordine."""
    old, new = revision(source), revision(target)
    if not old or not new or old[0][1:] != new[0][1:] or source == target:
        return None
    same = old[0] == new[0]
    if same and old[1] < new[1]:
        return "UPGRADE"
    if len(source) != 35 or len(target) != 35:
        return None
    return "DOWNGRADE" if same and old[1] > new[1] else "CROSSGRADE"


def upgrade(source, target):
    return operation(source, target) == "UPGRADE"


def fetch_madl(directory):
    path = directory / MADL_NAME
    require(not path.is_symlink(), "Il percorso del RAR è un collegamento simbolico.")
    if path.exists():
        require(path.is_file() and path.stat().st_size == MADL_SIZE and digest(path.read_bytes()) == MADL_SHA,
                "File esistente diverso dal RAR atteso. Spostalo e riprova.")
    else:
        print("Scarico l'archivio MADL di LILYGO. Nessuna scrittura sul modem.", flush=True)
        with urlopen(MADL_URL, timeout=60) as response:
            require(response.status == 200 and response.geturl().startswith("https://"),
                    "Risposta inattesa durante il download MADL.")
            data = response.read(MADL_SIZE + 1)
        require(len(data) == MADL_SIZE and digest(data) == MADL_SHA,
                "RAR MADL diverso dal previsto o incompleto. Download scartato.")
        with path.open("xb") as out:
            try:
                out.write(data)
                out.flush()
            except OSError:
                out.close()
                path.unlink()
                raise
    print(f"RAR verificato per uso separato con MADL in {path.resolve()}")
    print(f"SHA-256 {MADL_SHA}")


def unique_keys(items):
    result = {}
    for key, value in items:
        require(key not in result, "Chiave JSON duplicata nel catalogo.")
        result[key] = value
    return result


def catalog_entry(catalog, active):
    """La fiducia proviene dal catalogo locale, mai dal server del delta."""
    require(catalog.is_file() and catalog.stat().st_size <= 1024 * 1024,
            "Serve un catalogo JSON locale fino a 1 MiB.")
    try:
        table = json.loads(catalog.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_keys)
    except (UnicodeError, json.JSONDecodeError, RecursionError) as exc:
        raise ValueError("Catalogo JSON non leggibile.") from exc
    require(isinstance(table, dict) and set(table) == {"schema", "model", "format", "updates"}
            and type(table["schema"]) is int and table["schema"] in (1, 2) and table["model"] == "A7682E"
            and table["format"] == "LFOTA" and isinstance(table["updates"], list),
            "Catalogo non conforme allo schema 1 o 2 per A7682E LFOTA.")
    updates, files, hashes = {}, set(), set()
    for entry in table["updates"]:
        fields = {"source", "target", "file", "size", "sha256"}
        if table["schema"] == 2:
            fields.add("operation")
            if isinstance(entry, dict) and entry.get("operation") != "UPGRADE":
                fields.add("approval")
        require(isinstance(entry, dict) and set(entry) == fields,
                "Voce del catalogo incompleta o con campi inattesi.")
        source, target, name, size, sha = (entry[key] for key in ("source", "target", "file", "size", "sha256"))
        expected = operation(source, target)
        require(expected and entry.get("operation", "UPGRADE") == expected,
                "Operazione incompatibile con le revisioni, la variante o il riferimento RF.")
        if expected != "UPGRADE":
            require(isinstance(entry["approval"], str) and re.fullmatch(r"SIMCOM-[A-Z0-9]{4,16}", entry["approval"]),
                    "Serve il riferimento SIMCom per la coppia di versioni e il delta autorizzati.")
        require(type(size) is int and 1024 <= size <= MAX_SIZE, "Dimensione LFOTA fuori intervallo.")
        require(isinstance(sha, str) and re.fullmatch("[0-9a-f]{64}", sha) and sha not in MADL_HASHES,
                "SHA-256 non valido o componente MADL.")
        require(isinstance(name, str) and re.fullmatch(r"[A-Za-z0-9_-]{1,128}\.bin", name)
                and name[:-4].lower() not in MADL_FILES
                and not re.fullmatch(r"(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])", name[:-4], re.I),
                "Serve un delta locale .bin con nome valido. Vietati percorsi e componenti MADL.")
        require(source not in updates and name.lower() not in files and sha not in hashes,
                "Catalogo ambiguo. Serve un solo delta originale per ogni revisione.")
        updates[source] = entry
        files.add(name.lower())
        hashes.add(sha)

    require(active in updates, "Nessun delta LFOTA per la revisione esatta rilevata.")
    return updates[active]


def verify_delta(entry, data):
    require(len(data) == entry["size"] and digest(data) == entry["sha256"],
            "Il delta non corrisponde al catalogo.")
    require(not data.startswith(CONTAINERS) and data[257:262] != b"ustar"
            and not (data[0] == 0xe9 and 1 <= data[1] <= 16 and data[12:14] == b"\x09\x00"),
            "Archivio o immagine completa rifiutati.")
    return data


def local_delta(path, entry):
    require(not path.is_symlink() and path.is_file() and path.stat().st_size == entry["size"],
            "Delta mancante, collegamento simbolico o dimensione diversa.")
    with path.open("rb") as stream:
        return verify_delta(entry, stream.read(entry["size"] + 1))


def delta(catalog, active):
    """Rilegge il catalogo e conserva in RAM esattamente i byte verificati."""
    entry = catalog_entry(catalog, active)
    return entry, local_delta(catalog.parent / entry["file"], entry)


def delta_fields(entry):
    return f"{entry['source']} {entry['target']} {entry['size']} {entry['sha256']}"


def transfer_kind(entry, requested):
    kind = entry.get("operation", "UPGRADE")
    require(kind == requested.upper(), "L'operazione non coincide con il catalogo. Controlla --operation.")
    if kind == "UPGRADE":
        return "BEGIN"
    print(f"{kind}   Riferimento da verificare con il produttore   {entry['approval']}")
    return f"{kind} {entry['approval']}"


def check_path(path):
    # Reject symlinks and directory junctions.
    if path.exists() or path.is_symlink():
        require(not path.is_symlink() and not (getattr(path.lstat(), "st_file_attributes", 0) & 0x400),
                f"Collegamento non ammesso per {path}.")


def prepare_sd(root, catalog, source, target, requested):
    entry, data = delta(catalog, source)
    require(entry["target"] == target, "La destinazione esatta non coincide con il catalogo.")
    kind = transfer_kind(entry, requested)
    header = "LFOTA1" if kind == "BEGIN" else f"LFOTA2 {kind}"
    plan = f"{header} {delta_fields(entry)}\nLOCAL\n".encode("ascii")
    check_path(root)
    require(root.is_dir(), "Indica la radice della microSD o una directory di preparazione esistente.")
    folder = root / "jacce"
    check_path(folder)
    require(not folder.exists() or folder.is_dir(), "jacce deve essere una directory.")
    files = ((root / "lfota.bin", data), (folder / "lfota.txt", plan))

    def matches(path, content):
        require(path.is_file() and path.stat().st_size == len(content),
                f"File incompatibile o non regolare, nessuna sostituzione di {path}.")
        with path.open("rb") as stream:
            require(stream.read(len(content) + 1) == content, f"Contenuto diverso in {path}.")

    # Check both names before writing anything. Exclusive creation also works
    # on FAT. Publish the manifest last, after a durable payload read-back.
    for path, content in files:
        check_path(path)
        if path.exists():
            matches(path, content)
    folder.mkdir(exist_ok=True)
    for path, content in files:
        check_path(folder)
        check_path(path)
        if not path.exists():
            with path.open("xb") as stream:
                require(stream.write(content) == len(content), f"Scrittura incompleta di {path}.")
                stream.flush()
                os.fsync(stream.fileno())
        matches(path, content)
    print(f"microSD verificata per {source} -> {target} ({len(data)} byte).")
    print(f"SHA-256 {entry['sha256']}\nFile {files[0][0]}\nManifesto {files[1][0]}\nNessuna installazione.")


def delta_endpoint(url):
    require(re.fullmatch(r"[!-~]{1,4096}", url) and "\\" not in url and "#" not in url,
            "URL del delta non valido.")
    parts = urlsplit(url)
    require(parts.scheme == "https" and parts.hostname and parts.username is None
            and parts.password is None and parts.path.startswith("/") and not parts.path.startswith("//")
            and parts.port != 0, "Serve un URL HTTPS diretto senza credenziali.")
    return parts


def download_delta(parts, entry):
    # Una sola richiesta diretta. Non seguire redirect né accettare dati
    # parziali o compressi che cambino il significato della dimensione.
    resource = parts.path + ("?" + parts.query if parts.query else "")
    try:
        connection = HTTPSConnection(parts.hostname, port=parts.port, timeout=60,
                                     context=ssl.create_default_context())
        try:
            connection.request("GET", resource)
            with connection.getresponse() as response:
                require(response.status == 200 and response.getheader("Content-Range") is None
                        and response.getheader("Content-Encoding", "identity").lower() == "identity",
                        "Serve una risposta HTTPS 200 completa, senza redirect né compressione.")
                length = response.getheader("Content-Length")
                transfer = response.getheader("Transfer-Encoding")
                require((length is None or length == str(entry["size"]))
                        and (transfer is None or (length is None and transfer.lower() == "chunked")),
                        "Dimensione HTTPS diversa dal catalogo o intestazioni ambigue.")
                return verify_delta(entry, response.read(entry["size"] + 1))
        finally:
            connection.close()
    except (OSError, HTTPException) as exc:
        raise ValueError("Download HTTPS interrotto. Verifica rete, certificato e URL.") from exc


def fetch_delta(catalog, source, target, url):
    entry = catalog_entry(catalog, source)
    require(entry["target"] == target, "La destinazione esatta non coincide con il catalogo.")
    endpoint = delta_endpoint(url)
    path = catalog.parent / entry["file"]
    if path.exists() or path.is_symlink():
        local_delta(path, entry)
    else:
        data = download_delta(endpoint, entry)
        # Pubblica il file intero dopo la rilettura, senza sostituire un
        # file comparso nel frattempo. Usare rename solo se esclude la sostituzione.
        temp = tempfile.NamedTemporaryFile(dir=path.parent, delete=False)
        try:
            with temp:
                temp.write(data)
                temp.flush()
                os.fsync(temp.fileno())
                temp.seek(0)
                verify_delta(entry, temp.read(entry["size"] + 1))
            if os.name == "nt":
                os.rename(temp.name, path)
            else:
                os.link(temp.name, path)
        finally:
            Path(temp.name).unlink(missing_ok=True)
    print(f"Delta LFOTA verificato sul PC per {source} -> {target} ({entry['size']} byte).")
    print(f"SHA-256 {entry['sha256']}\nFile {path}\nNessun accesso USB. Nessuna installazione.")


def open_usb(port):
    try:
        import serial
    except ImportError as exc:
        raise ValueError("Installa pyserial con py -m pip install pyserial==3.5") from exc
    # Impostare le linee prima dell'apertura per evitare un reset intenzionale.
    link = serial.Serial(port=None, baudrate=115200, timeout=0.25, write_timeout=5,
                         xonxoff=False, rtscts=False, dsrdtr=False)
    link.dtr = False
    link.rts = False
    link.port = port
    link.open()
    return link


def request_draft(active, supported):
    print("\nBozza per support@simcom.com. Nessun messaggio inviato.")
    if active == "?":
        print("Revisione non disponibile. Rileggila prima di richiedere un delta.")
    print(f"""Subject: A7682E on LILYGO T-Deck MAX | LFOTA delta, GSM 900 and IMS

Dear SIMCom support,

My LILYGO T-Deck MAX uses an A7682E with reported revision {active}.
AT+LFOTA=? support was {'detected' if supported else 'not confirmed'} by the host.
The modem loses UART and RI when registering in GSM-only mode with
900 MHz enabled. Does {MADL_REV} address this or network scan hangs?
How can I verify the PA/PCB variant and exact part number? Please confirm
support for GSM 900/1800, LTE, VoLTE, CMUX/PPP, SMS, CREC, STTONE,
COUTGAIN, the modem file system, and preservation of RF/NV data.
If compatible with this specific build and board, please
provide an official AT+LFOTA differential package for this exact source,
its full source and target revision strings, byte count, SHA-256 via a
trusted channel, release notes, power, recovery and rollback instructions. Please
clarify any carrier profile or provisioning requirements. If this build
requires MADL instead, please confirm the supported procedure with LILYGO.

Thank you.""")


class Maintenance:
    """Trame ASCII del servizio e7. Nessun accesso AT generico."""

    def __init__(self, link):
        self.link = link
        self.partial = b""
        self.info = None
        self.live = False
        self.applying = False
        self.deadline = time.monotonic() + 40 * 60

    def send(self, body):
        line = f"JACCE7 {body}\n".encode("ascii")
        require(self.link.write(line) == len(line), "Scrittura USB incompleta.")

    def receive(self, seconds, discover=False):
        end = min(self.deadline, time.monotonic() + seconds)
        next_request = 0
        while time.monotonic() < end:
            if discover and time.monotonic() >= next_request:
                self.send("INFO")
                next_request = time.monotonic() + 1
            self.partial += self.link.read_until(b"\n", size=256)
            if not self.partial.endswith(b"\n"):
                require(len(self.partial) < 4096, "Riga USB troppo lunga.")
                continue
            line, self.partial = self.partial[:-1].removesuffix(b"\r"), b""
            if not line.startswith(b"JACCE7 "):
                continue  # Non stampare i log del dispositivo.
            reply = line[7:].decode("ascii", errors="replace")
            if reply == self.info:
                continue
            if re.fullmatch(r"ERROR [A-Za-z0-9_.-]{1,48}", reply):
                raise ValueError(f"Errore del servizio jacceOS {reply[6:]}.")
            return reply
        if discover:
            raise ValueError("Servizio USB JACCE7 non rilevato entro 60 s. Controlla porta e modalità.")
        raise ValueError("Tempo di attesa USB scaduto. Nessuna ritrasmissione.")

    def identify(self):
        self.info = self.receive(60, discover=True)
        match = re.fullmatch(r"INFO A7682E (\?|[A-Za-z][A-Za-z0-9_.-]{0,95}) ([01])( LIVE)?", self.info)
        require(match, "Risposta INFO inattesa. Serve Baseband USB di jacceOS per A7682E.")
        active, supported, live = match.groups()
        self.live = bool(live)
        print(f"A7682E   Baseband {active}   LFOTA {'disponibile' if supported == '1' else 'non confermato'}")
        return active, supported == "1"

    def wait_closed(self):
        if self.live:
            require(self.receive(30) == "CLOSED", "Uscita dalla manutenzione non confermata.")
            print("Manutenzione conclusa sulla stessa porta USB.")

    def install(self, entry, data, kind):
        require(self.live, "Il servizio precedente riavvia il MAX. Per scrivere serve Baseband USB LIVE.")
        target = entry["target"]
        self.send(f"{kind} {delta_fields(entry)}")
        require(self.receive(120) == "READY", "Il servizio non ha autorizzato il trasferimento.")
        for pos in range(0, len(data), BLOCK):
            chunk = data[pos:pos + BLOCK]
            self.send(f"DATA {pos} {chunk.hex()}")
            require(self.receive(10) == f"ACK {pos + len(chunk)}", "Conferma USB del blocco errata.")
            if (pos + len(chunk)) % (256 * 1024) == 0:
                print(f"Trasferiti {pos + len(chunk)} di {len(data)} byte.", flush=True)
        self.applying = True  # Da qui anche una risposta persa può indicare un avvio reale.
        self.deadline = time.monotonic() + 60 * 60
        self.send("APPLY")
        require(self.receive(60) == "CONFIRM", "Conferma fisica non richiesta come previsto.")
        print("Verifica lo SHA-256 sul display e con il fornitore. Solo se coincide, tieni premuto "
              "il tasto laterale BOOT per 3 s entro 90 s. Mantieni alimentato il dispositivo.", flush=True)
        while True:
            result = self.receive(60 * 60)
            if result == f"DONE {target}":
                self.wait_closed()
                print(f"Revisione riletta dal dispositivo dopo LFOTA {target}. Verifica ora IMS e i servizi.")
                return
            require(re.fullmatch(r"PROGRESS [0-9]{1,10}", result),
                    "Risposta finale o revisione inattesa. Ricontrolla la baseband.")
            print(f"LFOTA in corso, {result[9:]} byte.", flush=True)


def inspect_port(options):
    session = Maintenance(open_usb(options.port))
    try:
        active, supported = session.identify()
        if active == "A011B15V01A7682M7_A7682E_V102210927":
            print("B15V01, build 241119. Verifica il codice prodotto con il fornitore prima di installare.")
        candidate = upgrade(active, MADL_REV)
        if active == MADL_REV:
            print("Revisione identica al pacchetto LILYGO esaminato.")
        elif candidate:
            print(f"Possibile aggiornamento MADL a {MADL_REV}. Verifica la compatibilità con LILYGO.")
        else:
            print("Nessuna corrispondenza per un aggiornamento MADL automatico.")
        if options.request:
            request_draft(active, supported)
            return False
        if options.catalog:
            require(revision(active), "Revisione tecnica incompleta. Nessun suffisso dedotto dal catalogo.")
            entry, data = delta(options.catalog, active)
            kind = transfer_kind(entry, options.operation or "upgrade")
            if entry["target"] == MADL_REV:
                print("Con la B18 il funzionamento del GSM resta da confermare. "
                      "Verifica registrazione chiamate, note U22 e file in Funzioni del modem.")
            print(f"Delta LFOTA verificato per {active} -> {entry['target']} ({len(data)} byte).")
            print(f"SHA-256 {entry['sha256']}", flush=True)
            if options.apply:
                require(supported, "Il modem non ha confermato il supporto LFOTA.")
                session.install(entry, data, kind)
            else:
                print("Solo anteprima. Nessun trasferimento.")
            return False
        return candidate and not options.offline
    except (OSError, ValueError, KeyboardInterrupt):
        if session.applying:
            print("Esito da verificare. Mantieni l'alimentazione e non ripetere l'operazione. "
                  "Attendi il completamento sul dispositivo e ricontrolla la revisione.", file=sys.stderr)
        raise
    finally:
        try:
            if session.info is not None and not session.applying:
                session.send("EXIT")
                if sys.exc_info()[0] is None:
                    session.wait_closed()
        finally:
            session.link.close()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--port", help="porta USB di jacceOS in manutenzione")
    source.add_argument("--fetch-madl", action="store_true", help="scarica solo il RAR verificato senza USB")
    source.add_argument("--fetch-delta", metavar="URL", help="prepara sul PC un delta LFOTA via HTTPS senza USB")
    source.add_argument("--prepare-sd", metavar="ROOT", type=Path, help="crea e verifica i file locali della microSD")
    parser.add_argument("--source", metavar="REV", help="revisione esatta di partenza per download o microSD")
    parser.add_argument("--target", metavar="REV", help="revisione esatta di destinazione per download o microSD")
    parser.add_argument("--operation", choices=("upgrade", "downgrade", "crossgrade"),
                        help="scelta esplicita per catalogo USB o microSD, predefinita upgrade")
    parser.add_argument("--offline", action="store_true", help="disattiva il download automatico del RAR")
    parser.add_argument("--request", action="store_true", help="mostra una bozza per SIMCom senza invio o download")
    parser.add_argument("--catalog", type=Path, help="catalogo LFOTA locale fidato")
    parser.add_argument("--apply", action="store_true", help="invia il delta e richiedi conferma sul dispositivo")
    args = parser.parse_args(argv)
    if args.operation and not (args.catalog and (args.port or args.prepare_sd)):
        parser.error("--operation richiede --catalog con --port o --prepare-sd")
    if args.prepare_sd is not None:
        if not (args.catalog and args.source and args.target) or args.offline or args.apply or args.request:
            parser.error("--prepare-sd richiede --catalog, --source e --target, senza accesso USB")
    elif args.fetch_delta is not None:
        if not (args.catalog and args.source and args.target) or args.offline or args.apply or args.request:
            parser.error("--fetch-delta richiede solo --catalog, --source e --target")
    elif args.source is not None or args.target is not None:
        parser.error("--source e --target si usano solo con --fetch-delta o --prepare-sd")
    if args.fetch_madl and (args.offline or args.catalog or args.apply or args.request):
        parser.error("--fetch-madl si usa da solo")
    if args.request and (args.catalog or args.apply):
        parser.error("--request richiede solo --port")
    if args.apply and not args.catalog:
        parser.error("--apply richiede --port e --catalog")
    try:
        if args.prepare_sd is not None:
            prepare_sd(args.prepare_sd, args.catalog, args.source, args.target, args.operation or "upgrade")
        elif args.fetch_delta is not None:
            fetch_delta(args.catalog, args.source, args.target, args.fetch_delta)
        elif args.fetch_madl or inspect_port(args):
            fetch_madl(Path.cwd())
        return 0
    except (OSError, HTTPException, ValueError) as exc:
        print(f"Operazione interrotta. {exc}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("Operazione interrotta dall'utente.", file=sys.stderr)
        return 130


if __name__ == "__main__":
    sys.exit(main())
