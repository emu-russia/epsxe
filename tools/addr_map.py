#!/usr/bin/env python3
"""Build a complete address -> symbol map from the IDA data segment dumps.

Inputs : data.txt, rdata.txt, varlist.txt, varunknown.txt
Outputs: tools/addr_map.tsv  (addr, segment, name, decl, size, xrefs)
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = Path(__file__).resolve().parent / "addr_map.tsv"

IDA_RE = re.compile(r'^\.([a-z0-9]+):([0-9A-Fa-f]+)\s+(?:(\w+)\s+)?(.*)$')
XREF_RE = re.compile(r';\s*DATA XREF:\s*(.*)$')


def parse_files():
    records = []          # (addr, seg, name, decl)
    comments = {}         # addr -> list of comment lines
    order = []
    for fname in ("data.txt", "rdata.txt"):
        p = ROOT / fname
        if not p.exists():
            continue
        lines = p.read_text(encoding="utf-8", errors="replace").splitlines()
        i = 0
        n = len(lines)
        while i < n:
            line = lines[i]
            i += 1
            if not line.startswith("."):
                continue
            m = IDA_RE.match(line)
            if not m:
                continue
            seg, addr, name, rest = m.groups()
            rest = rest.strip()
            # continuation of a '\' terminated line
            while rest.endswith("\\") and i < n:
                nxt = lines[i]
                i += 1
                rest = rest[:-1].strip() + " " + nxt.split(":", 1)[-1].strip()
            if name is None:
                continue
            if not rest or rest.startswith(";"):
                # pure comment / align pseudo-entry
                key = int(addr, 16)
                comments.setdefault(key, []).append(line.strip())
                continue
            records.append((int(addr, 16), seg, name, rest))
            comments.setdefault(int(addr, 16), []).append(line.strip())
            # collect following comment lines belonging to this decl
            while i < n and lines[i].startswith(".") and not IDA_RE.match(lines[i]):
                comments[int(addr, 16)].append(lines[i].strip())
                i += 1
            while i < n and lines[i].startswith(".") and IDA_RE.match(lines[i]):
                m2 = IDA_RE.match(lines[i])
                if m2.group(3) is None and m2.group(4).strip().startswith(";"):
                    comments[int(addr, 16)].append(lines[i].strip())
                    i += 1
                else:
                    break
    return records, comments


def parse_size(decl):
    """Return (kind, count, elem_size) approx from an IDA declaration."""
    d = decl.split(";")[0].strip()
    # db/dw/dd/dq with dup()
    m = re.match(r'^(db|dw|dd|dq|dt)\s+(.+)', d, re.I)
    if m:
        unit = {"db": 1, "dw": 2, "dd": 4, "dq": 8, "dt": 10}[m.group(1).lower()]
        val = m.group(2).strip()
        dm = re.match(r'^([0-9A-Fa-f]+)h?\s+dup\s*\(', val)
        if dm:
            return m.group(1).lower(), int(dm.group(1), 16) * unit, unit
        # count comma separated values
        cnt = 0
        depth = 0
        cur = ""
        parts = []
        for ch in val:
            if ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
            if ch == "," and depth == 0:
                parts.append(cur)
                cur = ""
            else:
                cur += ch
        if cur.strip():
            parts.append(cur)
        return m.group(1).lower(), len(parts) * unit, unit
    # typed declarations
    tm = re.match(r'^(\w+)\s+(.+)$', d)
    if tm:
        return tm.group(1), None, None
    return d[:20], None, None


def main():
    records, comments = parse_files()
    records.sort(key=lambda r: r[0])
    rows = []
    for idx, (addr, seg, name, decl) in enumerate(records):
        end = records[idx + 1][0] if idx + 1 < len(records) else addr
        kind, size, unit = parse_size(decl)
        gap = end - addr
        xrefs = []
        for c in comments.get(addr, []):
            xm = XREF_RE.search(c)
            if xm:
                xrefs.append(xm.group(1))
            elif "; DATA XREF" not in c and not c.rstrip().endswith("\\") and ";" in c:
                pass
        rows.append((addr, seg, name, decl, kind, size, gap, " | ".join(xrefs)))
    with OUT.open("w", encoding="utf-8") as f:
        f.write("addr\tseg\tname\tdecl\tkind\tsize\tgap\txrefs\n")
        for r in rows:
            f.write("%08X\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" % (
                r[0], r[1], r[2], r[3], r[4], r[5] if r[5] is not None else "",
                r[6], r[7]))
    print(f"wrote {OUT} ({len(rows)} symbols)")


if __name__ == "__main__":
    main()
