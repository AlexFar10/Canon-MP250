#!/usr/bin/env python3
"""List Canon BJ command headers (XML, BJL, ESC [ / ESC ( / ESC @) in a print stream.

Usage: canon_cmds.py FILE [max_raster_cmds]
Prints every non-raster command; raster data commands (ESC ( A, ESC ( F,
ESC ( e) are counted, and only the first few are shown.
"""
import sys
from collections import Counter

def main():
    path = sys.argv[1]
    max_raster = int(sys.argv[2]) if len(sys.argv) > 2 else 3
    data = open(path, "rb").read()
    i, n = 0, len(data)
    counts = Counter()
    shown_raster = 0
    while i < n:
        if data.startswith(b"<?xml", i):
            end = data.find(b"</cmd>", i)
            end = n if end < 0 else end + 6
            blob = data[i:end]
            op = blob.split(b"<ivec:operation>")[1].split(b"<")[0] if b"<ivec:operation>" in blob else b"?"
            print(f"{i:8d} XML {op.decode()} ({end - i} bytes)")
            i = end
        elif data.startswith(b"BJLSTART", i):
            end = data.find(b"BJLEND\n", i)
            end = n if end < 0 else end + 7
            body = data[i + 9:end - 7].decode(errors="replace").strip().replace("\n", "; ")
            print(f"{i:8d} BJL  {body}")
            i = end
        elif data[i] == 0x1B and i + 1 < n and data[i + 1] in (0x28, 0x5B):
            cmd = chr(data[i + 2])
            ln = data[i + 3] | (data[i + 4] << 8)
            args = data[i + 5:i + 5 + ln]
            kind = "ESC(" if data[i + 1] == 0x28 else "ESC["
            key = f"{kind}{cmd}"
            counts[key] += 1
            if cmd in "AFe" and kind == "ESC(":
                if shown_raster < max_raster:
                    print(f"{i:8d} {key} len={ln} (raster)")
                    shown_raster += 1
            else:
                print(f"{i:8d} {key} len={ln} args={args.hex()}")
            i += 5 + ln
        elif data[i] == 0x1B and i + 1 < n and data[i + 1] == 0x40:
            print(f"{i:8d} ESC@")
            i += 2
        elif data[i] == 0x0C:
            print(f"{i:8d} FF (eject)")
            i += 1
        else:
            counts["other-byte"] += 1
            i += 1
    print("counts:", dict(counts))

if __name__ == "__main__":
    main()
