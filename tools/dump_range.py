#!/usr/bin/env python3
"""Dump the IDA listing (data.txt / rdata.txt) for an address range.

Usage:  python tools/dump_range.py <start_hex> <end_hex> [data.txt|rdata.txt|both]
        python tools/dump_range.py 0x4E7100 0x4F7590

Only lines whose address falls inside [start, end) are printed, in file order.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ADDR_RE = re.compile(r'^\.[a-z0-9]+:([0-9A-Fa-f]{8})')


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    start = int(sys.argv[1], 16)
    end = int(sys.argv[2], 16) if len(sys.argv) > 2 else start + 0x10000
    which = sys.argv[3] if len(sys.argv) > 3 else "both"
    files = []
    if which in ("both", "data.txt"):
        files.append(ROOT / "data.txt")
    if which in ("both", "rdata.txt"):
        files.append(ROOT / "rdata.txt")
    out = []
    for path in files:
        if not path.exists():
            continue
        cur = None
        keep = False
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            m = ADDR_RE.match(line)
            if m:
                cur = int(m.group(1), 16)
                keep = start <= cur < end
            if keep:
                out.append(line)
    text = "\n".join(out) + "\n"
    # ASCII-safe: the IDA dumps contain arrows that consoles cannot encode.
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    print(text, end="")
    return 0


if __name__ == "__main__":
    sys.exit(main())
