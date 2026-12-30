"""Fail on storage ownership or Settings coverage changes needing migration review."""
from pathlib import Path
import re

project = Path(__file__).resolve().parents[3]
src = project / "src"
board = src / "boards/tdeckmax"
app = board / "app"


def read(path):
    return path.read_text(encoding="utf-8")


def compare(label, actual, expected):
    missing = expected - actual
    extra = actual - expected
    if missing or extra:
        raise SystemExit(f"{label}: missing {sorted(missing)}, unexpected {sorted(extra)}")
    print(f"PASS {label}: {len(actual)}")


def settings_fields():
    # The current Settings declaration has one statement per line. Fail on
    # unfamiliar syntax rather than assuming it denotes a function.
    model = read(src / "ui/Model.h").split("struct Settings {", 1)[1].split("\n};", 1)[0]
    depth = 0
    fields = set()
    for line in model.splitlines():
        line = line.partition("//")[0].strip()
        if not depth and line and "(" not in line:
            if not line.endswith(";"):
                raise SystemExit("Review Settings declaration: " + line)
            declarations = line[:-1].split(maxsplit=1)[1]
            declarations = re.sub(r"\{[^{}]*\}", "", declarations)
            for item in declarations.split(","):
                name = item.split("=")[0].split("[")[0].strip()
                if not re.fullmatch(r"\w+", name):
                    raise SystemExit("Review Settings field: " + name)
                fields.add(name)
        depth += line.count("{") - line.count("}")
    if depth or not fields:
        raise SystemExit("Review Settings declaration")
    return fields


def main():
    matches = read(app / "BackupState.h").split("inline bool matches(", 1)[1].split("\n}", 1)[0]
    checked = set(re.findall(r"JACCE_CHECK_SAVED\((\w+)\)", matches)) - {"name"}
    checked.update(set(re.findall(r"\blive\.(\w+)", matches)) - {"name"})
    compare("Settings fields checked before backup", checked, settings_fields())

    controls = set(re.findall(r"\b(lora[A-Z]\w*|radioRegion)\s*=",
                              read(src / "core/config/UserConfig.h").split("struct UserScalars {")[1].split("};")[0]))
    radio = read(app / "Mesh.cpp").split("bool networkSaved() {")[1].split("\n}")[0]
    compare("RF edits checked against committed configuration",
            set(re.findall(r"\ba\.(lora\w+|radioRegion)==b\.\1\b", radio)), controls)
    schema = read(src / "core/config/UserConfig.cpp").split("void UserConfig::writeJson")[1].split("\n}")[0]
    keys = set(re.findall(r'writer.member\("(radio_region|lora_\w+)"', schema))
    fixture = read(Path(__file__).with_name("roundtrip.cpp"))
    compare("RF JSON migration fixture", set(re.findall(r'"(radio_region|lora_\w+)":', fixture)), keys)

    # Keep one-off SIM operations separate from preferences. A new menu
    # action needs an explicit decision about persistence and migration.
    commands = read(src / "modem/SimServices.h").split("enum class SimAction", 1)[1]
    actions = {entry.strip() for entry in commands.split("{", 1)[1].split("}", 1)[0].split(",")}
    transient = {"Info", "Pin", "Puk", "Ussd", "Cancel", "ScanOperators", "AtCommand"}
    # A confirmed recovery writes the same per-SIM mode as a radio selection.
    network = {"AutoNetwork", "EnableIms", "SetApn", "AutoApn", "PppIpv4", "RadioMode",
               "RecoverNetwork", "SelectOperator"}
    compare("Reviewed SIM actions", actions, transient | network)
    test = read(project / "tests/host/test_apn.cpp")
    compare("Persistent network commands exercised", set(re.findall(r"SimAction::(\w+)", test)) - transient, network)
    migration = fixture.split("void modemMigration(", 1)[1].split("void transaction()", 1)[0]
    compare("Migrated modem profile fields", set(re.findall(r"\bp\.(\w+)", migration)),
            {"owner", "apn", "ipv4", "ims", "mode", "operator_set", "operator_plmn", "operator_act"})
    if not re.search(r'nvs_get_u8\([^;]*"call_vol"', migration):
        raise SystemExit("Review call volume migration")

    owners = set()
    for path in src.rglob("*"):
        if path.suffix in {".cpp", ".inc", ".h", ".hpp", ".c"}:
            owners.update(re.findall(rb'"(jacce_\w+|nimble_bond|jb_replay)"', path.read_bytes()))
    owners = {name.decode("ascii") for name in owners}
    guards = {"jacce_boot", "jacce_bb", "jacce_btguard", "jb_replay"}
    # A pending trial belongs to this modem. Never carry the receipt to
    # another device or discard it when restoring portable preferences.
    receipt = read(app / "GsmTrial.h")
    compare("Local GSM recovery namespace", set(re.findall(r'nvs_open\(\s*"(\w+)"', receipt)), {"jacce_bb"})
    owned = read(app / "BackupPreferences.h").split("static bool owned(", 1)[1].split("}", 1)[0]
    compare("Device-local NVS exclusions", set(re.findall(r'std::strcmp\(ns,\s*"(jacce_\w+)"', owned)),
            guards - {"jb_replay"})
    migrated = fixture.split("void sample()")[1].split('"sentinel"')[0]
    compare("NVS migration namespaces", set(re.findall(r'"(\w+)"', migrated)), owners - guards)
    mounts = set(re.findall(r'#define\s+SD_PATH_\w+\s+"(/[^"/]+)', read(board / "config/BoardConfig.h")))
    compare("SD_PATH root", mounts, {"/jacce"})


if __name__ == "__main__":
    main()
