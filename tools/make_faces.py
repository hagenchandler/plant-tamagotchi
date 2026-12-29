#!/usr/bin/env python3
import sys

def convert(path):
    rows = [line.rstrip("\n") for line in open(path)]
    assert len(rows) == 32 and all(len(r) == 32 for r in rows), path
    out = []
    for page in range(4):
        for x in range(32):
            byte = 0
            for bit in range(8):
                y = page * 8 + bit
                if rows[y][x] == "#":
                    byte |= 1 << bit          # <-- your line
            out.append(byte)
    return out

print("#pragma once\n#include <stdint.h>\n")
for name in ["happy", "thirsty", "sad"]:
    data = convert(f"faces/face_{name}.txt")
    print(f"static const uint8_t face_{name}[128] = {{")
    for i in range(0, 128, 8):
        print("    " + ", ".join(f"0x{b:02X}" for b in data[i:i+8]) + ",")
    print("};\n")
