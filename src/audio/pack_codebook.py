"""Pack the exact decimal samples printed by Codec2's pinned generator."""
from decimal import Decimal
import hashlib
from pathlib import Path
import re
import sys


SOURCE_SHA256 = "175d7c072049eea96a669c10932f0315ac67b38c83b7e6a27c53abfb8aa0b18e"


def pack(source, output):
    data = source.read_bytes()
    if hashlib.sha256(data).hexdigest() != SOURCE_SHA256:
        raise ValueError("Unexpected Codec2 newamp1 table or layout")
    tables = re.findall(rb"static float codes[01]\[\] = \{\s*#endif([^}]+)}", data)
    if len(tables) != 2:
        raise ValueError("Expected both newamp1 codebooks")

    # Rice code of order 16. Split off the remainders for aligned loads.
    low, high, sums = [], bytearray(), bytearray()
    pos = 0
    for book, table in enumerate(tables):
        values = table.split(b",")
        if len(values) != 512 * 20:
            raise ValueError("Expected 512 vectors of dimension 20")
        # The first codebook has correlated neighbours. The second already
        # contains residuals. Both have nearly zero vector means.
        for i, token in enumerate(values):
            if i % 20 == 0:
                previous = total = 0
            sample = Decimal(token.decode("ascii")) * 10000
            n = int(sample)
            if sample != n or (sample.is_signed() and not n):
                raise ValueError(f"Unrepresentable sample {sample}")
            total += n
            if i % 20 == 19:
                # Retain even the last decimal of each nonzero row sum.
                if not -4 <= total <= 11:
                    raise ValueError(f"Unrepresentable vector sum {total}")
                if i // 20 % 2:
                    sums[-1] |= (total + 4) << 4
                else:
                    sums.append(total + 4)
                continue
            delta, previous = n - previous, n if book == 0 else 0
            code = 2 * delta if delta >= 0 else -2 * delta - 1
            if code >= 1 << 22:
                raise ValueError(f"Code exceeds the decoder limit at book {book}, sample {i}")
            low.append(code & 65535)
            pos += code >> 16
            while len(high) <= pos // 8:
                high.append(0)
            high[pos // 8] |= 1 << (pos % 8)
            pos += 1

    with output.open("w", encoding="ascii", newline="\n") as out:
        out.write("// Generated from Codec2 newamp1vq_cb (LGPL-2.1).\n")
        for typ, name, values in (("uint16_t", "low", low), ("uint8_t", "high", high),
                                  ("uint8_t", "sums", sums)):
            out.write(f"static constexpr {typ} {name}[] = {{\n")
            for i in range(0, len(values), 16):
                out.write(",".join(map(str, values[i:i + 16])) + ",\n")
            out.write("};\n")
    print(f"Codec2 newamp1: {2*512*20*4} -> {len(low)*2+len(high)+len(sums)} bytes")


if __name__ == "__main__":
    pack(Path(sys.argv[1]), Path(sys.argv[2]))
