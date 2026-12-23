"""Check individual Xtensa ENTRY frames. This is not a call-chain bound."""
import re
import sys
from pathlib import Path
from elftools.elf.elffile import ELFFile

source = Path(__file__).resolve().parents[1] / "src/boards/tdeckmax/main.cpp"
budget = int(re.search(r"SET_LOOP_TASK_STACK_SIZE\((\d+)\)", source.read_text(encoding="utf-8"))[1])
with open(sys.argv[1], "rb") as stream:
    elf = ELFFile(stream)
    if elf["e_machine"] != "EM_XTENSA" or not elf.little_endian:
        raise SystemExit("Expected little-endian Xtensa ELF")
    for name in ("rs_handheld_rns_init", "rs_handheld_rns_open_transport"):
        symbol, = elf.get_section_by_name(".symtab").get_symbol_by_name(name)
        section = elf.get_section(symbol["st_shndx"])
        offset = symbol["st_value"] - section["sh_addr"]
        entry = section.data()[offset:offset + 3]
        if len(entry) != 3 or entry[0] != 0x36 or entry[1] & 15 != 1:
            raise SystemExit(f"Unrecognized ENTRY a1 in {name}")
        frame = (int.from_bytes(entry, "little") >> 12) * 8
        print(f"{name} frame={frame} task={budget}", flush=True)
        # Preserve at least 8 KiB for callers, nested calls and window spills.
        if frame + 8192 > budget:
            raise SystemExit(f"Insufficient loop stack margin for {name}")
