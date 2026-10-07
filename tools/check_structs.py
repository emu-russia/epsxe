#!/usr/bin/env python3
"""Verify the byte layout claimed by epsxe_structs.h.

Parses the header (no compiler available), computes field offsets according to
the pack(1) rules, checks the "@0x..." offset comments against the computed
offsets, checks the declared struct sizes and prints a report.

Usage: python tools/check_structs.py [header]
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "epsxe_structs.h"

# types whose size is defined outside the header
EXTERNAL = {
    "SPU_VOICE_PARAM": 296,   # src/spucore.h: 74 * uint32_t
    "GTE_REGS": 0x100,        # src/gte.h: 32 data + 32 control registers
    "GTE_REG": 4,
    "GUID": 16,
    "LARGE_INTEGER": 8,
    "MINI_CHEAR_ENTRY": 24,
}
PRIM = {
    "uint8_t": 1, "int8_t": 1, "char": 1, "unsigned char": 1, "uint8": 1,
    "uint16_t": 2, "int16_t": 2, "unsigned short": 2, "short": 2,
    "uint32_t": 4, "int32_t": 4, "unsigned int": 4, "int": 4, "unsigned": 4,
    "uint64_t": 8, "int64_t": 8, "double": 8, "float": 4, "void*": 4, "void": 4,
    "size_t": 4,
}

STRUCT_RE = re.compile(r'typedef\s+(struct|union)\s+(\w+)\s*\{(.*?)\}\s*(\w+)\s*;', re.S)

# absolute address of the first field of every struct (IDA base symbol)
# fields whose symbol is anchored somewhere else than base+offset
ABS_OVERRIDE = {
    "PSX_MAIN_MEMORY.pio_mem": 0x896EC0,
    "PSX_MAIN_MEMORY.dcache":  0x8A6EE0,
}

BASE_OF = {
    "PSX_MAIN_MEMORY":      0x876EA0,
    "PSX_CPU_STATE":        0x50C260,
    "GTE_INDEX_LATCHES":    0x8A7EE0,
    "MDEC_COMMAND_STATE":   0x4FC4F0,
    "MDEC_SCALE_TABLE":     0x5120C0,
    "SPU_REGISTERS":        0x4E7100,
    "SPU_WORK_BUFFER":      0x4E7108,
    "SPU_RAM_VIEW":         0x467100,
    "SPU_REVERB_STATE":     0x4EF12C,
    "SPU_DSOUND_STATE":     0x4F7560,
    "SPU_ADPCM_STATE":      0x465540,
    "CDR_STATE":            0x50AE80,
    "CDR_STATUS":           0x50AF43,
    "SIO_REGISTERS":        0x526600,
    "SIO_CONTROLLER_STATE": 0x516560,
    "SIO_MEMCARD_STATE":    0x526860,
    "SIO_SAVE_TRAILER":     None,
    "PSX_INT_STATE":        0x50BFC0,
    "PSX_RCNT_TIMER":       0x50BFD0,
    "PSX_INT_TABLE_A_ENTRY": 0x50C010,
    "PSX_INT_TABLE_B_ENTRY": 0x50C150,
    "PSX_DMA_DPCR":         0x5164D0,
    "PSX_DMA_CHANNEL":      0x5164E0,
    "PSX_DMA_IMAGE":        0x5164E0,
    "PSX_HWREG_SCALARS":    0x566964,
    "PSX_HWREG_SHADOW":     0x516600,
    "PLUGIN_CALLBACK_TABLE": None,
    "EMULATOR_CONFIG":      0x44B030,
    "CDR_SECTOR_BUFFER":    0x50AF56,
    "CDR_SUBCH_CACHE":      0x5053E0,
    "CDR_PLUGIN_API_A":     0x5053F0,
    "CDR_PLUGIN_API_B":     0x505520,
    "CDR_TRACK_TABLES":     0x50553F,
    "CDR_SUBCHANNEL_BUF":   0x505680,
    "CDR_READ_CACHE":       0x505700,
    "CDR_PLUGIN_API_C":     0x50A080,
    "CDROM_ISO_PATHS":      0x50A0A0,
    "ISO_LOAD_STATE":       0x456D74,
    "CDROM_CORE_STATE":     0x4FD9A8,
    "CDFS_BUFFERS":         0x4FD9E8,
}

# "type name;" possibly followed by "[count]" already stripped of comments
FIELD_RE = re.compile(
    r'^\s*(?P<decl>[A-Za-z_][^\[;]*?)\s*'
    r'(?P<arr>(?:\[[^]]+\])*)\s*;\s*$'
)


def parse_array(dim):
    """Product of all array dimensions, e.g. '[8][0x930]' -> 8*0x930."""
    if not dim:
        return 1
    dims = re.findall(r'\[\s*([^]]+?)\s*\]', dim)
    if not dims:
        return 1
    total = 1
    for expr in dims:
        expr = expr.replace("sizeof", "")
        try:
            total *= int(eval(expr, {"__builtins__": {}}, {}))
        except Exception:
            return None
    return total


def field_size(typ, comment, sizes):
    """typ is the type text only (the field name has already been split off)."""
    typ = typ.strip()
    typ_norm = typ.replace(" *", "*").replace("* ", "*").replace(" ", "")
    if typ_norm.endswith('*'):
        return 4
    if typ_norm in PRIM:
        return PRIM[typ_norm]
    if typ in PRIM:
        return PRIM[typ]
    if typ in EXTERNAL:
        return EXTERNAL[typ]
    if typ in sizes:
        return sizes[typ]
    return None


def main():
    text = HEADER.read_text(encoding="utf-8")
    sizes = {}
    problems = []
    report = []

    structs = STRUCT_RE.findall(text)
    # first pass: sizes of previously defined structs
    for kind, tag, body, name in structs:
        off = 0
        lines = []
        for raw in body.splitlines():
            cmatch = re.search(r'@\+0x([0-9A-Fa-f]+)', raw)
            claimed = int(cmatch.group(1), 16) if cmatch else None
            absmatch = None if cmatch else re.search(r'@0x([0-9A-Fa-f]+)', raw)
            absoff = int(absmatch.group(1), 16) if absmatch else None
            # the @+0x.. @0x.. pair must be consistent: addr == base + offset
            pair = re.search(r'@\+0x([0-9A-Fa-f]+)\s+@0x([0-9A-Fa-f]+)', raw)
            line = re.sub(r'/\*.*?\*/', ' ', raw).strip()
            m = FIELD_RE.match(line)
            if not m:
                continue
            decl = m.group("decl").strip()
            if " " not in decl:
                problems.append(f"{name}: cannot split declaration '{decl}'")
                continue
            typ, fname = decl.rsplit(None, 1)
            count = parse_array(m.group("arr"))
            esz = field_size(typ, "", sizes)
            if esz is None or count is None:
                problems.append(f"{name}: cannot size field '{typ} {fname}'")
                continue
            sz = esz * count
            # consistency: absolute address in the comment must equal
            # base + offset, unless the field is explicitly anchored elsewhere
            if pair:
                rel, absolute = int(pair.group(1), 16), int(pair.group(2), 16)
                base = BASE_OF.get(name)
                override = ABS_OVERRIDE.get(f"{name}.{fname}")
                if base and override is not None:
                    if absolute != override:
                        problems.append(
                            f"{name}.{fname}: comment says @0x{absolute:X}, "
                            f"but the override table says 0x{override:X}")
                elif base and absolute != base + off:
                    problems.append(
                        f"{name}.{fname}: comment says @0x{absolute:X}, "
                        f"base 0x{base:X} + 0x{off:X} = 0x{base + off:X}")
            lines.append((off, sz, f"{typ} {fname}" + (f"[{count}]" if count != 1 else ""),
                          (claimed, absoff), ""))
            off += sz
        if kind == "union":
            off = max([l[1] for l in lines], default=0)
        sizes[name] = off
        report.append((name, kind, off, lines))
        print(f"DEBUG {name}: {[ (l[2], hex(l[1])) for l in lines ]}")

    print(f"header : {HEADER}")
    print(f"structs: {len(report)}\n")
    for name, kind, size, lines in report:
        print(f"{kind} {name}  size 0x{size:X} ({size})")
        for off, sz, decl, (claimed, absoff), comment in lines:
            flag = ""
            # "@+0xNNN" is an offset inside the struct and must match exactly;
            # "@0xNNN" is the absolute address of the stand-alone base global.
            if claimed is not None and claimed != off:
                flag = f"   <<< CLAIMED +0x{claimed:X} BUT COMPUTED +0x{off:X}"
                problems.append(f"{name}.{decl}: claimed +0x{claimed:X}, computed +0x{off:X}")
            print(f"    +0x{off:04X}  {sz:>6}  {decl:<42}{flag}")
        print()

    # verify EPSXE_STRUCT_SIZE assertions
    print("computed sizes:", {k: hex(v) for k, v in sorted(sizes.items())})
    for m in re.finditer(r'EPSXE_STRUCT_SIZE\(\s*(\w+)\s*,\s*(0x[0-9A-Fa-f]+|\d+)\s*\)', text):
        sname, val = m.group(1), int(m.group(2), 0)
        if sname not in sizes:
            problems.append(f"assert on unknown struct {sname}")
        elif sizes[sname] != val:
            problems.append(
                f"ASSERT {sname}: header says 0x{val:X}, computed 0x{sizes[sname]:X}")

    print("=" * 70)
    if problems:
        print(f"{len(problems)} PROBLEM(S):")
        for p in problems:
            print("  - " + p)
        return 1
    print("all offset comments and size assertions match the computed layout")
    return 0


if __name__ == "__main__":
    sys.exit(main())
