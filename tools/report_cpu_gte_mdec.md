# Reconstructed global blocks: PSX CPU state, GTE register file, MDEC state

Scope: the three global clusters that the save-state code freezes/unfreezes with hard-coded
sizes, plus the MDEC IDCT coefficient table.

Frozen-size constraints that the layouts below must (and do) satisfy:

| block | base | size | caller evidence |
|-------|------|------|-----------------|
| `reg_pc` CPU/emulator blob | 0x0050C260 | **0x16C (364)** | `decompiled/state_save.c:25,27` (`*(_DWORD *)&v2[3] = 364;` + `gzwrite(..., reg_pc, 0x16Cu)`), `decompiled/state_load.c:31` (`gzread(v3, reg_pc, 364)`) |
| `gte_regs` | 0x008A7F00 | **0x100 (256)** | `decompiled/gte_freeze.c:8,10` (`v4 = 256; gzwrite(..., &gte_regs, 0x100u)`), `gte_unfreeze.c:7` |
| `mdec_command` | 0x004FC4F0 | **0x60 (96)** | `mdec_freeze.c:10,12`, `mdec_freeze2.c:8,10`, `mdec_unfreeze.c:8`, `mdec_unfreeze2.c:7` |
| `mdec_scale_table` | 0x005120C0 | **0x80 (128)** | `mdec_freeze.c:13`, `mdec_unfreeze.c:9`; independently confirmed by the v1 header size: `mdec_freeze.c:10` writes `v4 = 1248` (= 0x4E0 = 0x60 + 0x80 + 0x400) |

Facts used as global evidence:

* `tools/dump_range.py` / `tools/addr_map.tsv` for every address, declaration and XREF
  (`data.txt` line numbers cited below).
* IDA XREF kinds matter here: `↑w` = direct store to the symbol address, `↑r` = load of the
  symbol value, `↑o` = address of the symbol taken. These distinguish "the symbol *is* the
  object" from "the symbol is a pointer to the object".
* `decompiled/gte_rtps.c` + `gte_rtpt.c` are the only two functions that do **not** use the IDA
  `GTE_REGS` type: they load the pointer `dword_44F950` (initialised to `8A7F00h`, i.e.
  `&gte_regs`; `data.txt:788`) and then use *raw byte offsets* into `gte_regs`
  (`*(__m64 *)(v0 + 128)`, `*(int *)(v0 + 224)`, …). Those raw offsets are the strongest
  evidence for the GTE layout, because they are independent of IDA's struct type.

---

## Block: PSX CPU registers + emulator bookkeeping  @0x50C260 size=0x16C

evidence: `decompiled/state_save.c:25,27`; `decompiled/state_load.c:13,31,32,33`;
`decompiled/cpu_clear_regs.c:4-11`; `decompiled/cpu_execute.c:26,28,66,68,70,71,73-79,148,152,157,161,162,168`;
`decompiled/cpu_load_bios_shell.c:18-21`; `decompiled/op_JR.c:9,10`; `decompiled/op_MTC0.c:14-66`;
`decompiled/op_MFC0.c:9`; `decompiled/op_RFE.c:7-11`; `decompiled/op_SYSCALL.c:6-10`;
`decompiled/irq_cpu_interrupt.c:6-16`; `decompiled/mem_write_word.c:16`;
`decompiled/hw_reg_read_word.c:89,100-102,112-115`; `decompiled/loader_parse_cheat_entry.c:24-31`;
`decompiled/WinMain.c:46-54`; `decompiled/parse_command_line_options.c:60,65`;
`decompiled/dynarec_hw_update.c:14,19-23,32,33`;
`data.txt:3185` (reg_pc) … `data.txt:3238` (unused_arr).

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | `reg_pc` | `pc` | `uint32_t` | Current program counter (the value itself, **not** a pointer — see note 1). `cpu_clear_regs.c:4` sets it to `0xBFC00000` (BIOS entry); `op_JR.c:10` `*(_DWORD *)reg_pc = cpu_gpr[v0]`; `op_J.c:10`, `op_JAL.c:11` keep the top 4 bits of the old PC; `cpu_execute.c:26,33,68` fetch/increment it. `data.txt:3185` `↑w` from `epsxe_main_loop_runner+144` (`epsxe_main_loop_runner.c:47`) and `↑o` from `state_save` prove the PC lives *at* 0x50C260. |
|0x004|  4   | `cpu_LO` | `lo` | `uint32_t` | MIPS LO. Written by `op_MULT.c:9` / `op_MULTU.c:10` (`__SET_PAIR__(cpu_HI, cpu_LO, result)` — the 64-bit pair store is why IDA records `op_MULT+3F↑w` here), `op_DIV.c:14,21`, `op_DIVU.c:14,21`, `op_MTLO.c:9`; read by `op_MFLO.c:8`; cleared by `cpu_clear_regs.c:10`. `data.txt:3187`. |
|0x008|  4   | `cpu_HI` | `hi` | `uint32_t` | MIPS HI. Written by `op_MULT.c:9`, `op_MULTU.c:10`, `op_DIV.c:16,20`, `op_DIVU.c:16,20`, `op_MTHI.c:9`; read by `op_MFHI.c:8`; cleared by `cpu_clear_regs.c:11`. `data.txt:3189`. |
|0x00C|  4   | `cpu_opcode` | `opcode` | `uint32_t` | Instruction word currently being executed: set from the fetch in `cpu_execute.c:28`, decoded by every `op_*.c` (`BYTE2(cpu_opcode)` = rt, `(cpu_opcode>>11)&0x1F` = rd, `(cpu_opcode>>21)&0x1F` = rs), printed by `op_UNKNOWN.c:7`. `data.txt:3191`. |
|0x010|  4   | `hw_update_counter` | `hw_update_counter` (signed cycle countdown) | `int32_t` | Signed countdown of CPU cycles to the next horizontal-blank/hardware update: `cpu_execute.c:73-79` `v8 = --hw_update_counter; if (hw_update_counter < 0) { … hw_update_counter = cpu_speed_scale + v8; ++dword_50C364; … }`; reloaded to `cpu_speed_scale` in `dynarec_hw_update.c:32`; `cpu_clear_regs.c:7` zeroes it. Read as "cycles remaining" by timer register reads (`hw_reg_read_word.c:89,100-102,112-115`: `target - hw_update_counter`, `scale - hw_update_counter`) and by `spu_read_register:loc_40BF94` (`data.txt:3193`). |
|0x014| 0x40| `cop0_regs` (array) | `cop0[16]` | `uint32_t[16]` | COP0 register file, 16 dwords = exactly the `memset(cop0_regs, 0, 0x40u)` in `cpu_clear_regs.c:6`; generic write `cop0_regs[v0] = cpu_gpr[v1]` in `op_MTC0.c:65` (v0 = `(opcode>>11)&0x1F`) and generic read in `op_MFC0.c:9`. Individual indices: **3 = BPC** (`op_MTC0.c:47-64` implements the breakpoint-write quirk on `dword_50C280[0]` = 0x50C280 = `cop0_regs[3]`), **8 = BadVaddr** (write rejected, `op_MTC0.c:14-15`), **12 = SR** (= `dword_50C2A4`, `op_MTC0.c:34-44`, `op_RFE.c:7-11` pops the 3-deep interrupt stack, `cpu_execute.c:71`/`irq_cpu_interrupt.c:10,16` test `SR & 0x401` and push `SR = (SR & ~0x3F) | ((SR & 0xF) << 2)`, `mem_write_word.c:16` tests `SR & 0x10000` = the IsC cache-isolation bit), **13 = CAUSE** (= `dword_50C2A8`, `op_MTC0.c:19-20`, `irq_cpu_interrupt.c:14` writes 1024), **14 = EPC** (= `dword_50C2AC`, `op_SYSCALL.c:6`, `irq_cpu_interrupt.c:13`), **15 = PRId** (write rejected, `op_MTC0.c:14-15`; `data.txt:3207-3210` = 4 unreferenced `db`). Indices 0-2, 4-7, 9-11 are only touched through the generic path, so their identity is unproven (see open questions). |
|0x054| 0x2C| `dword_50C2B4` (`dd 0Bh dup(?)`) | `unknown_054[11]` | `uint32_t[11]` | Unknown. Only element `[0]` is referenced anywhere: `dynarec_hw_update.c:14` (and `src/dynarec.c:31`) do `dword_50C2B4[0] = 0;` on entry to the dynarec per-scanline update. `data.txt:3211`. IDA's `11 dup` is the gap up to `cpu_gpr`; the real array length is unknown (≥1 dword). |
|0x080| 0x80| `cpu_gpr` (`dd 20h dup(?)`) | `gpr[32]` | `uint32_t[32]` | The 32 MIPS GPRs, r0..r31 at `+4*i`. `cpu_clear_regs.c:5` `memset(cpu_gpr, 0, 0x80u)`; `cpu_execute.c:70` re-zeroes `cpu_gpr[0]` after every instruction (r0 hard-wired); indexed by rs/rt/rd everywhere (e.g. `op_MFC0.c:9`, `op_MTC0.c:18,36,52`). `data.txt:3213`. |
|0x100|  4   | `dword_50C360` | `frame_counter` | `uint32_t` | VBlank/frame counter: `cpu_execute.c:162` `++dword_50C360` at the end of each frame; `cpu_load_bios_shell.c:21`; `dynarec_hw_update.c:115`; periodic work keyed off it (`& 3` → SPU force, `& 0x3F` → `cdr_update_motor_status()`, `cpu_execute.c:152,168`); printed as debug context by `op_UNKNOWN.c:9`. `data.txt:3215`. |
|0x104|  4   | `dword_50C364` | `scanline_counter` (v_count) | `uint32_t` | Current scanline: incremented once per hblank (`cpu_execute.c:78`, `cpu_load_bios_shell.c:18`, `dynarec_hw_update.c:33`), compared with `video_scanlines - 22` / `video_scanlines` (`cpu_execute.c:148,157`), reset to 0 at frame end (`cpu_execute.c:161`). `data.txt:3217`. |
|0x108|  4   | (4 × `db ?`, unnamed) | `unknown_108` | `uint8_t[4]` | Unreferenced in the whole IDA database (`data.txt:3219-3222` show four `db ?` with no XREF). |
|0x10C|  4   | `dynarec_enabled` | `dynarec_enabled` | `uint32_t` | Dynarec mode (0 off / 1 on / other = pseudo-dynarec); set to 1 in `WinMain.c:47`, tested in `epsxe_main_loop_runner.c:38,57`. **Proof it is inside the 364-byte range:** `state_load.c:13` saves it before `gzread(...,364)` and `state_load.c:32` restores it after. `data.txt:3223`. |
|0x110|  4   | `dword_50C370` | `unknown_110` | `uint32_t` | Only reference in the binary: `WinMain.c:48` `dword_50C370 = 0;` (`data.txt:3225`). Purpose unknown. |
|0x114|  4   | `unknown_timing_value` | `unknown_timing_value` | `uint32_t` | Per-game value taken from the cheat DB (`loader_parse_cheat_entry.c:24-26`, `signed __int8`, `-1` = leave alone) and exchanged with the netplay peer as the second byte of a packet (`net_netplay_handler.c:80,90`). Only the low byte is meaningful. `data.txt:3226`. |
|0x118|  4   | `forcepad` | `forcepad` | `uint32_t` | Forced I_STAT bits: `hw_reg_read_word.c:156` `result = *(_DWORD *)int_reg \| forcepad;`. Value is 0 or 128 (`0x80` = controller IRQ) — `parse_command_line_options.c:60` (`-forcepad` → 128) and `:65` (`-noForcepad` → 0); also set from the cheat DB (`loader_parse_cheat_entry.c:29-31`). `data.txt:3228`. |
|0x11C|  4   | `loaded_file_type` | `loaded_file_type` | `uint32_t` | 1 = CD image, 3 = ?, 4 = PS-EXE/demo (`epsxe_main_loop_runner.c:21,24,44,49`); initialised to 1 in `WinMain.c:51`. **Proof it is inside the 364-byte range:** saved/restored around the `gzread` in `state_load.c:14,33`. `data.txt:3230`. |
|0x120|  4   | `reset_flag` | `reset_flag` | `uint32_t` | "reset requested" flag: `WinMain.c:52` = 0; `cpu_execute.c:165-167` breaks the main loop when set; `epsxe_main_loop_runner.c:19,40`. Note it is *not* protected across `state_load`, so loading a state restores the value stored in the file. `data.txt:3232`. |
|0x124|  4   | `country_setting` | `country_setting` | `uint32_t` | Console region setting; `WinMain.c:50` `= 255`; `cfg_load_settings.c:…` (see `data.txt:3234`). |
|0x128|  4   | `version_setting` | `version_setting` | `uint32_t` | Console/BIOS version setting; `WinMain.c:46` `= 0`; `cfg_load_settings.c` (`data.txt:3236`). |
|0x12C| 0x40| part of `unused_arr` (`db 54h dup(?)`) | `unknown_12C` | `uint8_t[0x40]` | 64 bytes inside the frozen range that no code references (`data.txt:3238`). `unused_arr` itself runs 0x50C38C..0x50C3E0 (84 bytes), i.e. 20 bytes of it (0x50C3CC..0x50C3E0) lie **outside** the frozen 0x16C range; the block ends at 0x50C3CC and the next object (`byte_50C3E0`, the SSE/MDEC IDCT workspace) is 32-byte aligned, which explains the 0x14 bytes of padding. |

Total: 4+4+4+4+4 (0x00-0x13) + 0x40 (cop0) + 0x2C (unknown_054) + 0x80 (gpr) + 11×4 (0x100-0x12B) + 0x40 (unknown_12C) = **0x16C** ✓

Note 1 — `reg_pc` is *not* a pointer. Three independent facts:
(a) `data.txt:3185-3186` records `↑w` (a direct store to 0x50C260) from `epsxe_main_loop_runner+144`
    and `↑o` (address taken) from `state_save+D5`; a pointer variable would produce `↑r` on those
    sites;
(b) nothing anywhere in the 513 decompiled functions assigns a pointer value to `reg_pc`
    (`grep 'reg_pc\s*=[^=]'` only finds `*(_DWORD *)reg_pc = …` stores through it);
(c) every other object of the block (`cpu_LO`, `cpu_gpr`, `cop0_regs`, …) is physically laid out
    immediately after 0x50C260, so the 364-byte object *is* that memory. The hand-written
    `src/cpu.h:7` (`extern unsigned char *reg_pc;`) is therefore a reconstruction artefact; the
    comment in `data.txt:3184` (`; char reg_pc[]`) comes from the same mis-typing.

---

## Block: GTE register file  @0x8A7F00 size=0x100

evidence: `data.txt:3508-3509` (`gte_regs GTE_REGS <?>`, next symbol `byte_8A8000` at exactly
+0x100); `data.txt:788` (`dword_44F950 dd 8A7F00h`, read by `gte_rtps+3`/`gte_rtpt`);
`decompiled/gte_freeze.c:8,10` (256 bytes); `decompiled/gte_clear_regs.c:4`
(`memset(&gte_regs, 0, sizeof(gte_regs))`); `decompiled/gte_exec_opcode.c:191-266`
(MFC2/CFC2/MTC2/CTC2 index paths) and the giant inlined command dispatcher;
`decompiled/gte_read_data_register.c`, `gte_write_data_register.c`, `gte_cc.c`, `gte_rtps.c`,
`gte_rtpt.c`, `dynarec_compile.c:1573-1721`.

### Structure of the block (hard facts)

* `sizeof` = 0x100 = `32 * 4` **data** registers followed by `32 * 4` **control** registers.
* `data[0]` is at +0x000 and `ctrl[0]` at +0x080. Proof for the ctrl base:
  `gte_rtps.c:28,55,61,79,96,103,119,126` use offset **+252** as the FLAG register (cleared at
  the start of RTPS, error bits OR-ed in) and `0xFC - 31*4 = 0x80`; the AVSZ3 path uses
  `ctrl[29]` and AVSZ4 uses `ctrl[30]` (`gte_exec_opcode.c:3507,4164`), i.e. the last two
  registers before FLAG.
* Every entry is a 4-byte union. IDA's member names are `.u32`, `.s32`, `.u16.hi`, `.u16.lo`,
  `.s16.hi`, `.s16.lo`, and **`.hi` is the first member in memory, i.e. bits 0-15** (`.lo` = bits
  16-31). This is inverted relative to the usual reading and is proven by three independent
  uses:
  - `gte_write_data_register.c:8-9`: writes to SZ0..SZ3 keep only `a2.u16.hi` → the low half;
  - `gte_exec_opcode.c:250-253`: LWC2 to IRGB builds `IR1 = (data[28].u16.hi & 0x1F) << 7`
    (IRGB R = bits 0-4) and `IR2 = 4*(…& 0x3E0)`, `IR3 = (…>>3)&0xF80`;
  - `gte_cc.c:82,84`: `G = HIBYTE(data[6].u16.hi)` (bits 8-15), `B = LOBYTE(data[6].s16.lo)`
    (bits 16-23) — exactly the PSX RGBC byte order R,G,B,CODE.
* `src/gte.h` declares the union in the same member order (`hi` first) — that part is correct —
  but **all of its register macros pick the wrong half** (`GTE_RT11` = `ctrl[0].s16.lo`, which is
  really RT12; `GTE_IR1` = `data[9].s16.lo`, which is really the sign extension). Corrections are
  listed at the end of this report.
* Data-register value conventions observed in the binary:
  - 16-bit pairs (`VXY*`, `SXY*`, `RGBC`/`RGB*`) are stored word-contiguous: X/R in bits 0-15
    (`.hi`), Y/G in bits 16-31 (`.lo`), B in bits 16-23, CODE in bits 24-31.
  - single 16-bit registers (`VZ*`, `OTZ`, `IR0..IR3`, `SZ0..SZ3`, RGB FIFO halves) live in the
    **low** half; the MMX paths (`gte_rtps.c:57-58`) store a sign-extended 32-bit copy
    (`_m_psradi(…,0x10)`), while the LWC2 path (`gte_exec_opcode.c:251-253`) leaves the high half
    zero. Nothing reads the high half of those registers except through `.s16.lo`, so both
    conventions are compatible.
  - `MAC0..MAC3` and `LZCS` are full 32-bit values.

### Data registers (data[], +0x000..+0x07F)

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | `gte_regs.data[0]` | `VXY0` (VX0 = bits 0-15, VY0 = 16-31) | `GTE_REG` | `gte_exec_opcode.c:373-374` `VX0 = data[0].s16.hi`, `VY0 = data[0].s16.lo` (RTPS MAC row 1, `:768-771`); MMX sign-extend pair in `gte_rtps.c:34`. Confirmed. |
|0x004|  4   | `gte_regs.data[1]` | `VZ0` (bits 0-15) | `GTE_REG` | `gte_exec_opcode.c:372` (`data[1].s16.hi` used as VZ0 in the same MAC row). Confirmed. |
|0x008|  4   | `gte_regs.data[2]` | `VXY1` | `GTE_REG` | `gte_exec_opcode.c:271-278,320-329` (V1 MAC rows: `data[2].s16.hi` = VX1, `.s16.lo` = VY1). Confirmed. |
|0x00C|  4   | `gte_regs.data[3]` | `VZ1` | `GTE_REG` | same rows: `data[3].s16.hi` = VZ1. Confirmed. |
|0x010|  4   | `gte_regs.data[4]` | `VXY2` | `GTE_REG` | `gte_exec_opcode.c:286-297,305-310` (V2 rows / light matrix). Confirmed. |
|0x014|  4   | `gte_regs.data[5]` | `VZ2` | `GTE_REG` | same rows: `data[5].s16.hi` = VZ2. Confirmed. |
|0x018|  4   | `gte_regs.data[6]` | `RGBC` (R b0, G b1, B b2, CODE b3) | `GTE_REG` | `gte_cc.c:80-85` (R = `LOBYTE(.u32)`, G = `HIBYTE(.u16.hi)`, B = `LOBYTE(.s16.lo)`), `:191,197-198` (CODE = `HIBYTE(.u32)`). Confirmed. |
|0x01C|  4   | `gte_regs.data[7]` | `OTZ` (bits 0-15) | `GTE_REG` | `gte_exec_opcode.c:3514` `data[7].u16.hi = data[24].s32 >> 12` (AVSZ3), `:4174` (AVSZ4), clamping writes `-1`/`0` at `:3519,3525`. Confirmed. |
|0x020|  4   | `gte_regs.data[8]` | `IR0` (bits 0-15, signed) | `GTE_REG` | interpolation factor: `gte_dcpl.c:16`, `gte_dpcs.c:16`, `gte_dpct.c:25` (`data[8].s16.hi * … >> 12`). Confirmed. |
|0x024|  4   | `gte_regs.data[9]` | `IR1` (bits 0-15, signed) | `GTE_REG` | `gte_cc.c:80,90` (MAC1 = `IR1 * R >> 8`), `gte_read_data_register.c:13` (ORGB R = `data[9].u16.hi`), `gte_write_data_register.c:22` (IRGB→IR1). Confirmed. |
|0x028|  4   | `gte_regs.data[10]` | `IR2` | `GTE_REG` | `gte_cc.c:82,107`; `gte_read_data_register.c:12`. Confirmed. |
|0x02C|  4   | `gte_regs.data[11]` | `IR3` | `GTE_REG` | `gte_cc.c:84,124`; `gte_read_data_register.c:11`. Confirmed. |
|0x030|  4   | `gte_regs.data[12]` | `SXY0` (SX0 bits 0-15, SY0 16-31) | `GTE_REG` | NCLIP `gte_exec_opcode.c:355-360` (`data[12].s16.hi` = SX0, `.s16.lo` = SY0); FIFO shift `gte_rtps.c:37`, `gte_write_data_register.c:16-18`; dynarec address patches `dynarec_compile.c:1694,1701`. Confirmed. |
|0x034|  4   | `gte_regs.data[13]` | `SXY1` | `GTE_REG` | same sites (`dynarec_compile.c:1688,1704,1711`; `gte_rtps.c:37`). Confirmed. |
|0x038|  4   | `gte_regs.data[14]` | `SXY2` | `GTE_REG` | NCLIP; `gte_write_data_register.c:12`; dynarec patches `&data[14].s16.lo` = address of **SY2** (`dynarec_compile.c:1691,1714`) → SX2 = `.hi`, SY2 = `.lo`. Confirmed. |
|0x03C|  4   | `gte_regs.data[15]` | `SXYP` (mirror of SXY2) | `GTE_REG` | `gte_write_data_register.c:13` (`case 0xE: data[15] = a2`), `:18` (write to 15 pushes the FIFO); `gte_rtps.c:112` stores the freshly computed SXY2 into offset 60 = data[15]. Confirmed. |
|0x040|  4   | `gte_regs.data[16]` | `SZ0` (bits 0-15) | `GTE_REG` | AVSZ4 `gte_exec_opcode.c:4165` (`data[16].u16.hi`); FIFO shift `gte_rtps.c:38`. Confirmed. |
|0x044|  4   | `gte_regs.data[17]` | `SZ1` | `GTE_REG` | AVSZ3 `gte_exec_opcode.c:3508`; FIFO shift `gte_rtps.c:38`. Confirmed. |
|0x048|  4   | `gte_regs.data[18]` | `SZ2` | `GTE_REG` | AVSZ3 `:3508`; FIFO shift `gte_rtps.c:39`. Confirmed. |
|0x04C|  4   | `gte_regs.data[19]` | `SZ3` | `GTE_REG` | AVSZ3/4 `:3508,4168`; RTPS clamp+store `gte_rtps.c:59-83`. Confirmed. |
|0x050|  4   | `gte_regs.data[20]` | `RGB0` (R b0,G b1,B b2,CODE b3) | `GTE_REG` | `gte_cc.c:138` (FIFO shift), `:149-160,187-198` (R/G/B/CODE byte stores). Confirmed. |
|0x054|  4   | `gte_regs.data[21]` | `RGB1` | `GTE_REG` | `gte_cc.c:141,138`. Confirmed. |
|0x058|  4   | `gte_regs.data[22]` | `RGB2` | `GTE_REG` | `gte_cc.c:141,149-198`. Confirmed. |
|0x05C|  4   | `gte_regs.data[23]` | `RES1` (reserved) | `GTE_REG` | **Never referenced** by any decompiled function (index 23 is absent from the used-index set of all `gte_*.c`). Part of the 32-entry array, frozen/restored verbatim. |
|0x060|  4   | `gte_regs.data[24]` | `MAC0` | `GTE_REG` | NCLIP `gte_exec_opcode.c:356`; AVSZ3/4 `:3507,4164`; RTPS `gte_rtps.c:115` (`*(_DWORD *)(v0 + 96)`). Confirmed. |
|0x064|  4   | `gte_regs.data[25]` | `MAC1` | `GTE_REG` | `gte_cc.c:81,90`; `gte_rtps.c:57` (8-byte store at +100 = MAC1,MAC2). Confirmed. |
|0x068|  4   | `gte_regs.data[26]` | `MAC2` | `GTE_REG` | `gte_cc.c:83,107`; `gte_rtps.c:57`. Confirmed. |
|0x06C|  4   | `gte_regs.data[27]` | `MAC3` | `GTE_REG` | `gte_cc.c:85,124`; `gte_rtps.c:58` (offset 108). Confirmed. |
|0x070|  4   | `gte_regs.data[28]` | `IRGB` (15-bit color, low bits) | `GTE_REG` | `gte_write_data_register.c:20-25`, `gte_exec_opcode.c:250-253`. Confirmed. |
|0x074|  4   | `gte_regs.data[29]` | `ORGB` (15-bit color, low bits) | `GTE_REG` | `gte_read_data_register.c:9-14`, `gte_exec_opcode.c:207-213` (in_ptr write of the packed value). Confirmed. |
|0x078|  4   | `gte_regs.data[30]` | `LZCS` (32-bit) | `GTE_REG` | `gte_read_data_register.c:8` / `gte_exec_opcode.c:202` (`gte_count_leading_bits(data[30].s32)`). Confirmed. |
|0x07C|  4   | `gte_regs.data[31]` | `LZCR` (computed on read) | `GTE_REG` | Never stored: register 31 reads return `gte_count_leading_bits(data[30].s32)` (`gte_read_data_register.c:7-8`, `gte_exec_opcode.c:200-204`). The slot exists (array element) and is frozen, but the emulator keeps it unused/0. |

### Control registers (ctrl[], +0x080..+0x0FF)

`ctrl[i]` is at `0x080 + 4*i`. The inlined MVMVA/RTPS code uses `.s16.hi` for the *first* half of
each pair and `.s16.lo` for the second (see `gte_exec_opcode.c:768-782`), which is what the
"bits" column records.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x080|  4   | `gte_regs.ctrl[0]` | `RT11` (bits 0-15), `RT12` (16-31) | `GTE_REG` | `gte_exec_opcode.c:769` `VX0*ctrl[0].s16.hi + VY0*ctrl[0].s16.lo`; MMX row 1 read at offset 128 (`gte_rtps.c:43,46`). Confirmed. |
|0x084|  4   | `gte_regs.ctrl[1]` | `RT13` (0-15), `RT21` (16-31) | `GTE_REG` | `:770,774` (`VZ0*ctrl[1].s16.hi` = RT13; `VX0*ctrl[1].s16.lo` = RT21); MMX row 2 read at offset 134 = `ctrl[1]+2` (`gte_rtps.c:43`). Confirmed. |
|0x088|  4   | `gte_regs.ctrl[2]` | `RT22` (0-15), `RT23` (16-31) | `GTE_REG` | `:773,774`. Confirmed. |
|0x08C|  4   | `gte_regs.ctrl[3]` | `RT31` (0-15), `RT32` (16-31) | `GTE_REG` | `:779,781`; MMX row 3 read at offset 140 (`gte_rtps.c:43`). Confirmed. |
|0x090|  4   | `gte_regs.ctrl[4]` | `RT33` (bits 0-15, sign-extended) | `GTE_REG` | `:782` `VZ0*ctrl[4].s16.hi` = RT33. Confirmed. |
|0x094|  4   | `gte_regs.ctrl[5]` | `TRX` (32-bit signed) | `GTE_REG` | `:769` added into MAC1; MMX 64-bit add of `(TRX,TRY)` at offset 148 (`gte_rtps.c:46`). Confirmed. |
|0x098|  4   | `gte_regs.ctrl[6]` | `TRY` (32-bit signed) | `GTE_REG` | `:772`, same MMX add. Confirmed. |
|0x09C|  4   | `gte_regs.ctrl[7]` | `TRZ` (32-bit signed) | `GTE_REG` | `:777`; MMX add at offset 156 (`gte_rtps.c:45`). Confirmed. |
|0x0A0|  4   | `gte_regs.ctrl[8]` | `L11` (0-15), `L12` (16-31) | `GTE_REG` | `gte_exec_opcode.c:286-288,805-808` (light matrix rows: `data[0].hi*ctrl[8].hi + data[0].lo*ctrl[8].lo + data[1].hi*ctrl[9].hi`). Confirmed. |
|0x0A4|  4   | `gte_regs.ctrl[9]` | `L13` (0-15), `L21` (16-31) | `GTE_REG` | `:289,290`. Confirmed. |
|0x0A8|  4   | `gte_regs.ctrl[10]` | `L22` (0-15), `L23` (16-31) | `GTE_REG` | `:292,293`. Confirmed. |
|0x0AC|  4   | `gte_regs.ctrl[11]` | `L31` (0-15), `L32` (16-31) | `GTE_REG` | `:294,296`. Confirmed. |
|0x0B0|  4   | `gte_regs.ctrl[12]` | `L33` (bits 0-15) | `GTE_REG` | `:297` (`data[5].hi*ctrl[12].hi`). Confirmed. |
|0x0B4|  4   | `gte_regs.ctrl[13]` | `RBK` (32-bit signed) | `GTE_REG` | `gte_cc.c:14,30` (background red base), `gte_dpcs.c:14`. Confirmed. |
|0x0B8|  4   | `gte_regs.ctrl[14]` | `GBK` | `GTE_REG` | `gte_cc.c:18`, `gte_dpcs.c:14`. Confirmed. |
|0x0BC|  4   | `gte_regs.ctrl[15]` | `BBK` | `GTE_REG` | `gte_cc.c:22`, `gte_dpcs.c:17`. Confirmed. |
|0x0C0|  4   | `gte_regs.ctrl[16]` | `LR1` (0-15), `LR2` (16-31) | `GTE_REG` | `gte_cc.c:16` (`IR2*ctrl[16].s16.lo` = LR2), `:17` (`IR1*ctrl[16].s16.hi` = LR1). Confirmed. |
|0x0C4|  4   | `gte_regs.ctrl[17]` | `LR3` (0-15), `LG1` (16-31) | `GTE_REG` | `gte_cc.c:15` (LR3), `:21` (LG1). Confirmed. |
|0x0C8|  4   | `gte_regs.ctrl[18]` | `LG2` (0-15), `LG3` (16-31) | `GTE_REG` | `gte_cc.c:19` (LG3), `:20` (LG2). Confirmed. |
|0x0CC|  4   | `gte_regs.ctrl[19]` | `LB1` (0-15), `LB2` (16-31) | `GTE_REG` | `gte_cc.c:24` (LB2), `:25` (LB1). Confirmed. |
|0x0D0|  4   | `gte_regs.ctrl[20]` | `LB3` (bits 0-15) | `GTE_REG` | `gte_cc.c:23` (`IR3*ctrl[20].s16.hi`). Confirmed. |
|0x0D4|  4   | `gte_regs.ctrl[21]` | `RFC` | `GTE_REG` | far colour: `gte_dcpl.c:14`, `gte_dpcs.c:14`, `gte_exec_opcode.c:428,481`. Confirmed. |
|0x0D8|  4   | `gte_regs.ctrl[22]` | `GFC` | `GTE_REG` | `gte_dcpl.c:16`, `gte_exec_opcode.c:432`. Confirmed. |
|0x0DC|  4   | `gte_regs.ctrl[23]` | `BFC` | `GTE_REG` | `gte_dcpl.c:17`, `gte_exec_opcode.c:435`. Confirmed. |
|0x0E0|  4   | `gte_regs.ctrl[24]` | `OFX` (screen offset X, **16.16 fixed point**) | `GTE_REG` | `gte_rtps.c:90` adds `(*(int *)(v0 + 224) >> 16)` to the projected X before the ±0x400/±0x3FF clamp and before SXY2 is stored (`:108-112`); offset 224 = `0x80 + 24*4`. The `>>16` is correct because the GTE keeps OFX in 16.16 format (games write `center << 16`). Confirmed. |
|0x0E4|  4   | `gte_regs.ctrl[25]` | `OFY` (16.16 fixed point) | `GTE_REG` | `gte_rtps.c:91` (offset 228). Confirmed. |
|0x0E8|  4   | `gte_regs.ctrl[26]` | `H` (projection plane distance, unsigned 16-bit) | `GTE_REG` | `gte_rtps.c:84-87` (offset 232: `if (2*SZ3 < H) overflow; quotient = (H << 16)/SZ3`) → H is the plain 16-bit value in the low half. Confirmed. |
|0x0EC|  4   | `gte_regs.ctrl[27]` | `DQA` (signed 16-bit, depth-queue A) | `GTE_REG` | `gte_rtps.c:114-115` (offset 236: `OTZ = (DQB>>12) + ((DQA*quotient)>>12)`, `MAC0 = quotient*DQA + DQB`). Confirmed. |
|0x0F0|  4   | `gte_regs.ctrl[28]` | `DQB` (32-bit, depth-queue B) | `GTE_REG` | same lines (offset 240). Confirmed. |
|0x0F4|  4   | `gte_regs.ctrl[29]` | `ZSF3` (signed 16-bit) | `GTE_REG` | AVSZ3: `gte_exec_opcode.c:3507-3508` `MAC0 = ctrl[29].s16.hi * (SZ1+SZ2+SZ3)`. Confirmed. |
|0x0F8|  4   | `gte_regs.ctrl[30]` | `ZSF4` (signed 16-bit) | `GTE_REG` | AVSZ4: `:4164-4168` `MAC0 = ctrl[30].s16.hi * (SZ0+SZ1+SZ2+SZ3)`. Confirmed. |
|0x0FC|  4   | `gte_regs.ctrl[31]` | `FLAG` (32-bit, bits 12-31 used) | `GTE_REG` | cleared at the start of every command and OR-ed with error bits: `gte_rtps.c:29,55,61,79,96,103,119,126`; `gte_cc.c:37,43,54,60,71,77`; bit meanings match PSX: `0x80000000` error, `0x01000000` IR1 sat, `0x00800000` IR2, `0x00400000` IR3, `0x00200000`/`0x00100000`/`0x00080000` RGB sat, `0x00040000` SZ3/OTZ, `0x00020000` div overflow, `0x00010000`/`0x00008000` MAC0 ±, `0x00004000`/`0x00002000` SX2/SY2, `0x00001000` IR0. Confirmed. |

Total: 32 × 4 (data) + 32 × 4 (ctrl) = **0x100** ✓

Not part of the block (important for freeze/unfreeze code): the scratch globals at
`gte_regs+0x100` — `byte_8A8000`, `byte_8A8001`, `dword_8A8004/8/0C`
(`data.txt:3510-3520`, `gte_cc.c:142-144`) hold the pre-saturation R/G/B and the CFC2/MTC2 index;
they are separate symbols past the 0x100 boundary and are **not** frozen.

---

## Block: MDEC command/status state  @0x4FC4F0 size=0x60

evidence: `data.txt:2183-2201` (the named fields and their gaps);
`decompiled/state_save.c:34-37` + `decompiled/mdec_freeze.c:10-14`,
`mdec_freeze2.c:8-10`, `mdec_unfreeze.c:8-10`, `mdec_unfreeze2.c:7`;
`decompiled/hw_reg_write_word.c:158-163` (MDEC register writes: 0x1F801820 → `mdec_write_command`,
0x1F801824 → `mdec_handle_special_command`);
`decompiled/hw_reg_read_word.c:34-37` (0x1F801824 read = `mdec_param_count | mdec_status | mdec_timer_count`);
`decompiled/mdec_init.c:4-12`, `mdec_write_command.c:6-11`, `mdec_decode.c:13-28,69-75`,
`mdec_dma_in_handler.c:12-22`, `mdec_timer_handler.c:9-31`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | `mdec_command` | `command` | `uint32_t` | Last value written to the MDEC command register 0x1F801820 (`hw_reg_write_word.c:158-159` → `mdec_write_command.c:6`). Read back all over the decoder: bit 27 = mono/output mode (`mdec_decode.c:26,28` `& 0x8000000`), `== 0x40000001` = "set IDCT scale table" (`mdec_dma_in_handler.c:13`, `mdec_decode`), `(cmd & 0xF5FF0000) == 0x30000000` = variable-length decode command (`mdec_write_command.c:7`, `mdec_dma_in_handler.c:18`), `== 0x80000000` = reset/data-in special command (`mdec_handle_special_command.c:6`). `mdec_init.c:4` clears it. |
|0x004|  4   | `mdec_param_count` | `param_count` | `uint32_t` | OR-ed into the 0x1F801824 status read (`hw_reg_read_word.c:35`; the read also clears `mdec_timer_count`, `:36`). Written only by `mdec_init.c:5` (= 0) — i.e. vestigial in this build (no code ever increments it). `data.txt:2185`. |
|0x008|  4   | `mdec_timer_count` | `timer_count` (status hold bits) | `uint32_t` | Part of the 0x1F801824 status word; cleared whenever the status register is read (`hw_reg_read_word.c:36`); set to `-65536` (0xFFFF0000) when a decode completes (`mdec_decode.c:73`, only when `mdectiming`); zeroed by the timer when it expires (`mdec_timer_handler.c:28`). Meaning of the exact value is unproven (see open questions). |
|0x00C|  4   | `mdec_in_ptr` | `in_ptr` | `uint32_t` (host pointer) | Input bitstream cursor: `mdec_dma_in_handler.c:20` `= (int)ram + (mdec_dma_src[0] & 0x1FFFFF)`; advanced by the RL decoder (`mdec_decode.c:41,53,61` `mdec_in_ptr = (int)mdec_rl_decode(...)`); `mdec_handle_special_command.c:8` `mdec_in_ptr = mdec_out_addr` for command 0x80000000. `data.txt:2189`. |
|0x010|  4   | `mdec_out_addr` | `out_addr` | `uint32_t` (host pointer) | Destination address set together with `in_ptr` in `mdec_dma_in_handler.c:21` and used as the source of the 0x80000000 reset (`mdec_handle_special_command.c:8-9`). `data.txt:2191`. |
|0x014|  4   | `mdec_status` | `status` | `uint32_t` | 0x44000000 while a timed decode is pending (`mdec_decode.c:72`), 0 when the timer expires (`mdec_timer_handler.c:14`); part of the 0x1F801824 readback. `data.txt:2193`. |
|0x018|  1   | `mdec_timer` | `timer` | `int8_t` | Busy countdown: `-1` = idle (`mdec_init.c:10`), `1` = just started (`mdec_decode.c:74`), decremented in `mdec_timer_handler.c:9-31`; while `<= 0` it counts down to `-10` before the status is released. Stored as a single byte (`data.txt:2195`). |
|0x019|  3   | `align 4` | `pad_019` | `uint8_t[3]` | Compiler padding after the 1-byte `mdec_timer` (`data.txt:2196` `align 4`); the next symbol is at 0x4FC50C. |
|0x01C|  4   | `mdec_param_word` | `param_word` | `uint32_t` | Latched low 16 bits of a variable-length decode command: `mdec_write_command.c:7-8` `if ((cmd & 0xF5FF0000) == 0x30000000) mdec_param_word = (unsigned __int16)cmd;`; cleared in `mdec_init.c:11`. `data.txt:2198`. |
|0x020|  2   | `mdec_bit15_flag` | `bit15_flag` | `uint16_t` | `mdec_write_command.c:9-10` `= (cmd >> 10) & 0x8000`, i.e. MDEC command bit 25 moved into bit 15 (the latched "bit 15" of the MDEC data-out format). Written only (no reader was decompiled); cleared in `mdec_init.c:12`. `data.txt:2200`. |
|0x022| 0x3E| (62 × `db ?`, unnamed) | `unknown_022[0x3E]` | `uint8_t[0x3E]` | Every byte from 0x4FC512 to 0x4FC54F is an unnamed `db ?` with **no XREF anywhere in the IDA database** (`data.txt:2201-2263`), no data constant points into the range, and no decompiled function indexes `mdec_command` with an offset. Still frozen/restored verbatim. See open questions. |

Total: 6×4 + 1 + 3 + 4 + 2 + 0x3E = 24 + 10 + 62 = **0x60** ✓

Byte map of the whole 0x60 block (for the "per-byte" audit):

```
0x00..0x03 command (u32)        0x04..0x07 param_count (u32)   0x08..0x0B timer_count (u32)
0x0C..0x0F in_ptr (u32)         0x10..0x13 out_addr (u32)      0x14..0x17 status (u32)
0x18       timer (s8)           0x19..0x1B pad (3)             0x1C..0x1F param_word (u32)
0x20..0x21 bit15_flag (u16)     0x22..0x5F unknown (62 bytes, no references)
```

---

## Block: MDEC IDCT / scale coefficient table  @0x5120C0 size=0x80

evidence: `data.txt:3243-3244` (`__int16 mdec_scale_table[64]`, `dd 20h dup(?)`, i.e. 32 dwords =
128 bytes) and `data.txt:3246` (`mdec_idct_buffer` starts at 0x512140 = 0x5120C0 + 0x80, which is
exactly the end of the array); `decompiled/mdec_set_scale_table.c:139-145` fills it as 16-bit
elements until the pointer reaches `mdec_idct_buffer`; `decompiled/mdec_rl_decode.c:26,32` reads
16-bit elements; frozen 0x80 by `mdec_freeze.c:13` / `mdec_unfreeze.c:9`, and the v1 header size
1248 = 0x60 + **0x80** + 0x400 (`mdec_freeze.c:10`) confirms the 0x80 payload independently.

Element size is **2 bytes, 64 elements** (IDA's `__int16[64]` type is correct here; the `dd 20h
dup` declaration is just 128 raw bytes). Contents: `idct_coef[i] = (cosine_const[p[i]] *
game_scale[p[i]] + 2048) >> 12`, where `game_scale` is the 64-byte table the game DMAed with
command 0x40000001 and `p[]` is an internal permutation (`v4[]` in
`mdec_set_scale_table.c:75-138`, e.g. `0,1,5,6,14,15,27,28,2,4,7,13,…`). It is indexed by the
zigzag position of the coefficient (`mdec_rl_decode.c:32` `mdec_scale_table[mdec_zigzag[v5]]`).

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000| 2 | `mdec_scale_table[0]` | `idct_coef[0]` | `int16_t` | DC scale term, used directly in `mdec_rl_decode.c:26` (`*v8 = mdec_scale_table[0] * (dc << …)`). |
|0x002| 2 | `mdec_scale_table[1]` | `idct_coef[1]` | `int16_t` | filled by `mdec_set_scale_table.c:143`, read at `mdec_rl_decode.c:32`. |
|0x004| 2 | `mdec_scale_table[2]` | `idct_coef[2]` | `int16_t` | idem. |
|0x006| 2 | `mdec_scale_table[3]` | `idct_coef[3]` | `int16_t` | idem. |
|0x008| 2 | `mdec_scale_table[4]` | `idct_coef[4]` | `int16_t` | idem. |
|0x00A| 2 | `mdec_scale_table[5]` | `idct_coef[5]` | `int16_t` | idem. |
|0x00C| 2 | `mdec_scale_table[6]` | `idct_coef[6]` | `int16_t` | idem. |
|0x00E| 2 | `mdec_scale_table[7]` | `idct_coef[7]` | `int16_t` | idem. |
|0x010| 2 | `mdec_scale_table[8]` | `idct_coef[8]` | `int16_t` | idem. |
|0x012| 2 | `mdec_scale_table[9]` | `idct_coef[9]` | `int16_t` | idem. |
|0x014| 2 | `mdec_scale_table[10]` | `idct_coef[10]` | `int16_t` | idem. |
|0x016| 2 | `mdec_scale_table[11]` | `idct_coef[11]` | `int16_t` | idem. |
|0x018| 2 | `mdec_scale_table[12]` | `idct_coef[12]` | `int16_t` | idem. |
|0x01A| 2 | `mdec_scale_table[13]` | `idct_coef[13]` | `int16_t` | idem. |
|0x01C| 2 | `mdec_scale_table[14]` | `idct_coef[14]` | `int16_t` | idem. |
|0x01E| 2 | `mdec_scale_table[15]` | `idct_coef[15]` | `int16_t` | idem. |
|0x020| 2 | `mdec_scale_table[16]` | `idct_coef[16]` | `int16_t` | idem. |
|0x022| 2 | `mdec_scale_table[17]` | `idct_coef[17]` | `int16_t` | idem. |
|0x024| 2 | `mdec_scale_table[18]` | `idct_coef[18]` | `int16_t` | idem. |
|0x026| 2 | `mdec_scale_table[19]` | `idct_coef[19]` | `int16_t` | idem. |
|0x028| 2 | `mdec_scale_table[20]` | `idct_coef[20]` | `int16_t` | idem. |
|0x02A| 2 | `mdec_scale_table[21]` | `idct_coef[21]` | `int16_t` | idem. |
|0x02C| 2 | `mdec_scale_table[22]` | `idct_coef[22]` | `int16_t` | idem. |
|0x02E| 2 | `mdec_scale_table[23]` | `idct_coef[23]` | `int16_t` | idem. |
|0x030| 2 | `mdec_scale_table[24]` | `idct_coef[24]` | `int16_t` | idem. |
|0x032| 2 | `mdec_scale_table[25]` | `idct_coef[25]` | `int16_t` | idem. |
|0x034| 2 | `mdec_scale_table[26]` | `idct_coef[26]` | `int16_t` | idem. |
|0x036| 2 | `mdec_scale_table[27]` | `idct_coef[27]` | `int16_t` | idem. |
|0x038| 2 | `mdec_scale_table[28]` | `idct_coef[28]` | `int16_t` | idem. |
|0x03A| 2 | `mdec_scale_table[29]` | `idct_coef[29]` | `int16_t` | idem. |
|0x03C| 2 | `mdec_scale_table[30]` | `idct_coef[30]` | `int16_t` | idem. |
|0x03E| 2 | `mdec_scale_table[31]` | `idct_coef[31]` | `int16_t` | idem. |
|0x040| 2 | `mdec_scale_table[32]` | `idct_coef[32]` | `int16_t` | idem. |
|0x042| 2 | `mdec_scale_table[33]` | `idct_coef[33]` | `int16_t` | idem. |
|0x044| 2 | `mdec_scale_table[34]` | `idct_coef[34]` | `int16_t` | idem. |
|0x046| 2 | `mdec_scale_table[35]` | `idct_coef[35]` | `int16_t` | idem. |
|0x048| 2 | `mdec_scale_table[36]` | `idct_coef[36]` | `int16_t` | idem. |
|0x04A| 2 | `mdec_scale_table[37]` | `idct_coef[37]` | `int16_t` | idem. |
|0x04C| 2 | `mdec_scale_table[38]` | `idct_coef[38]` | `int16_t` | idem. |
|0x04E| 2 | `mdec_scale_table[39]` | `idct_coef[39]` | `int16_t` | idem. |
|0x050| 2 | `mdec_scale_table[40]` | `idct_coef[40]` | `int16_t` | idem. |
|0x052| 2 | `mdec_scale_table[41]` | `idct_coef[41]` | `int16_t` | idem. |
|0x054| 2 | `mdec_scale_table[42]` | `idct_coef[42]` | `int16_t` | idem. |
|0x056| 2 | `mdec_scale_table[43]` | `idct_coef[43]` | `int16_t` | idem. |
|0x058| 2 | `mdec_scale_table[44]` | `idct_coef[44]` | `int16_t` | idem. |
|0x05A| 2 | `mdec_scale_table[45]` | `idct_coef[45]` | `int16_t` | idem. |
|0x05C| 2 | `mdec_scale_table[46]` | `idct_coef[46]` | `int16_t` | idem. |
|0x05E| 2 | `mdec_scale_table[47]` | `idct_coef[47]` | `int16_t` | idem. |
|0x060| 2 | `mdec_scale_table[48]` | `idct_coef[48]` | `int16_t` | idem. |
|0x062| 2 | `mdec_scale_table[49]` | `idct_coef[49]` | `int16_t` | idem. |
|0x064| 2 | `mdec_scale_table[50]` | `idct_coef[50]` | `int16_t` | idem. |
|0x066| 2 | `mdec_scale_table[51]` | `idct_coef[51]` | `int16_t` | idem. |
|0x068| 2 | `mdec_scale_table[52]` | `idct_coef[52]` | `int16_t` | idem. |
|0x06A| 2 | `mdec_scale_table[53]` | `idct_coef[53]` | `int16_t` | idem. |
|0x06C| 2 | `mdec_scale_table[54]` | `idct_coef[54]` | `int16_t` | idem. |
|0x06E| 2 | `mdec_scale_table[55]` | `idct_coef[55]` | `int16_t` | idem. |
|0x070| 2 | `mdec_scale_table[56]` | `idct_coef[56]` | `int16_t` | idem. |
|0x072| 2 | `mdec_scale_table[57]` | `idct_coef[57]` | `int16_t` | idem. |
|0x074| 2 | `mdec_scale_table[58]` | `idct_coef[58]` | `int16_t` | idem. |
|0x076| 2 | `mdec_scale_table[59]` | `idct_coef[59]` | `int16_t` | idem. |
|0x078| 2 | `mdec_scale_table[60]` | `idct_coef[60]` | `int16_t` | idem. |
|0x07A| 2 | `mdec_scale_table[61]` | `idct_coef[61]` | `int16_t` | idem. |
|0x07C| 2 | `mdec_scale_table[62]` | `idct_coef[62]` | `int16_t` | idem. |
|0x07E| 2 | `mdec_scale_table[63]` | `idct_coef[63]` | `int16_t` | last element; `mdec_idct_buffer` follows immediately at 0x512140. |

Total: 64 × 2 = **0x80** ✓

---

## Proposed C definitions

```c
/* ------------------------------------------------------------------ *
 * A. PSX CPU + emulator bookkeeping blob (= the save-state "PSX" chunk) *
 *    @0x50C260, sizeof == 0x16C (364)                                  *
 * ------------------------------------------------------------------ */
#pragma pack(push, 1)

/* COP0 register indices (only these are confirmed by the binary; the
 * generic MTC0/MFC0 paths can index 0..31, see open questions) */
enum {
    COP0_BPC      = 3,   /* op_MTC0.c:47-64  (dword_50C280 = cop0[3])   */
    COP0_BADVADDR = 8,   /* op_MTC0.c:14-15  write rejected             */
    COP0_SR       = 12,  /* dword_50C2A4: SR & 0x401, IsC = 0x10000     */
    COP0_CAUSE    = 13,  /* dword_50C2A8                                */
    COP0_EPC      = 14,  /* dword_50C2AC                                */
    COP0_PRID     = 15   /* op_MTC0.c:14-15  write rejected             */
};

typedef struct PSX_CPU_STATE {          /* total 0x16C */
    uint32_t pc;                        /* 0x000 reg_pc          */
    uint32_t lo;                        /* 0x004 cpu_LO          */
    uint32_t hi;                        /* 0x008 cpu_HI          */
    uint32_t opcode;                    /* 0x00C cpu_opcode      */
    int32_t  hw_update_counter;         /* 0x010 signed cycle countdown */
    uint32_t cop0[16];                  /* 0x014 cop0_regs       */
    uint32_t unknown_054[11];           /* 0x054 dword_50C2B4 (+0x2C pad to 0x080) */
    uint32_t gpr[32];                   /* 0x080 cpu_gpr         */
    uint32_t frame_counter;             /* 0x100 dword_50C360    */
    uint32_t scanline_counter;          /* 0x104 dword_50C364    */
    uint8_t  unknown_108[4];            /* 0x108 unreferenced    */
    uint32_t dynarec_enabled;           /* 0x10C                 */
    uint32_t unknown_110;               /* 0x110 dword_50C370    */
    uint32_t unknown_timing_value;      /* 0x114 (low byte used) */
    uint32_t forcepad;                  /* 0x118 I_STAT force mask */
    uint32_t loaded_file_type;          /* 0x11C                 */
    uint32_t reset_flag;                /* 0x120                 */
    uint32_t country_setting;           /* 0x124                 */
    uint32_t version_setting;           /* 0x128                 */
    uint8_t  unknown_12C[0x40];         /* 0x12C..0x16C unreferenced */
} PSX_CPU_STATE;                        /* sizeof == 0x16C */
```

```c
/* ------------------------------------------------------------------ *
 * B. GTE register file @0x8A7F00, sizeof == 0x100                      *
 * ------------------------------------------------------------------ */

/* NOTE on member naming: IDA's members are `.u16.hi/.u16.lo` and
 * `.s16.hi/.s16.lo`, where **`.hi` is the first word in memory, i.e.
 * bits 0-15**, and `.lo` is bits 16-31.  The names below keep the same
 * memory order but are self-documenting (w0 = bits 0-15).            */
typedef union GTE_REG {
    uint32_t u32;
    int32_t  s32;
    struct { int16_t  w0, w1; } s16;   /* s16.w0 == IDA .s16.hi (0-15) */
    struct { uint16_t w0, w1; } u16;   /* u16.w0 == IDA .u16.hi (0-15) */
} GTE_REG;                              /* 4 bytes */

typedef struct GTE_REGS {
    GTE_REG data[32];                   /* 0x000: VXY0,VZ0,VXY1,VZ1,VXY2,VZ2,RGBC,OTZ,
                                                  IR0..IR3, SXY0..SXYP, SZ0..SZ3,
                                                  RGB0..RGB2,RES1, MAC0..MAC3, IRGB,ORGB,
                                                  LZCS,LZCR                          */
    GTE_REG ctrl[32];                   /* 0x080: RT11..RT33, TRX,TRY,TRZ,
                                                  L11..L33, RBK,GBK,BBK, LR1..LB3,
                                                  RFC,GFC,BFC, OFX,OFY,H,DQA,DQB, ZSF3,ZSF4,
                                                  FLAG                               */
} GTE_REGS;                             /* sizeof == 0x100 */

/* Corrected access helpers (the ones in src/gte.h pick the wrong half!) */
#define GTE_W0(r)      ((r).u16.w0)          /* == IDA .u16.hi, bits 0-15  */
#define GTE_W1(r)      ((r).u16.w1)          /* == IDA .u16.lo, bits 16-31 */
#define GTE_VX0(g)     ((g)->data[0].s16.w0)
#define GTE_VY0(g)     ((g)->data[0].s16.w1)
#define GTE_VZ0(g)     ((g)->data[1].s16.w0)
#define GTE_VX1(g)     ((g)->data[2].s16.w0)
#define GTE_VY1(g)     ((g)->data[2].s16.w1)
#define GTE_VZ1(g)     ((g)->data[3].s16.w0)
#define GTE_VX2(g)     ((g)->data[4].s16.w0)
#define GTE_VY2(g)     ((g)->data[4].s16.w1)
#define GTE_VZ2(g)     ((g)->data[5].s16.w0)
#define GTE_RGBC_R(g)  ((uint8_t)((g)->data[6].u32))
#define GTE_RGBC_G(g)  ((uint8_t)((g)->data[6].u32 >> 8))
#define GTE_RGBC_B(g)  ((uint8_t)((g)->data[6].u32 >> 16))
#define GTE_RGBC_C(g)  ((uint8_t)((g)->data[6].u32 >> 24))
#define GTE_OTZ(g)     ((g)->data[7].u16.w0)
#define GTE_IR0(g)     ((g)->data[8].s16.w0)
#define GTE_IR1(g)     ((g)->data[9].s16.w0)
#define GTE_IR2(g)     ((g)->data[10].s16.w0)
#define GTE_IR3(g)     ((g)->data[11].s16.w0)
#define GTE_SX0(g)     ((g)->data[12].s16.w0)
#define GTE_SY0(g)     ((g)->data[12].s16.w1)
#define GTE_SX1(g)     ((g)->data[13].s16.w0)
#define GTE_SY1(g)     ((g)->data[13].s16.w1)
#define GTE_SX2(g)     ((g)->data[14].s16.w0)
#define GTE_SY2(g)     ((g)->data[14].s16.w1)
#define GTE_SZ0(g)     ((g)->data[16].u16.w0)
#define GTE_SZ1(g)     ((g)->data[17].u16.w0)
#define GTE_SZ2(g)     ((g)->data[18].u16.w0)
#define GTE_SZ3(g)     ((g)->data[19].u16.w0)
#define GTE_MAC0(g)    ((g)->data[24].s32)
#define GTE_MAC1(g)    ((g)->data[25].s32)
#define GTE_MAC2(g)    ((g)->data[26].s32)
#define GTE_MAC3(g)    ((g)->data[27].s32)
#define GTE_LZCS(g)    ((g)->data[30].s32)
#define GTE_RT11(g)    ((g)->ctrl[0].s16.w0)
#define GTE_RT12(g)    ((g)->ctrl[0].s16.w1)
#define GTE_RT13(g)    ((g)->ctrl[1].s16.w0)
#define GTE_RT21(g)    ((g)->ctrl[1].s16.w1)
#define GTE_RT22(g)    ((g)->ctrl[2].s16.w0)
#define GTE_RT23(g)    ((g)->ctrl[2].s16.w1)
#define GTE_RT31(g)    ((g)->ctrl[3].s16.w0)
#define GTE_RT32(g)    ((g)->ctrl[3].s16.w1)
#define GTE_RT33(g)    ((g)->ctrl[4].s16.w0)
#define GTE_TRX(g)     ((g)->ctrl[5].s32)
#define GTE_TRY(g)     ((g)->ctrl[6].s32)
#define GTE_TRZ(g)     ((g)->ctrl[7].s32)
#define GTE_L11(g)     ((g)->ctrl[8].s16.w0)
#define GTE_L12(g)     ((g)->ctrl[8].s16.w1)
#define GTE_L13(g)     ((g)->ctrl[9].s16.w0)
#define GTE_L21(g)     ((g)->ctrl[9].s16.w1)
#define GTE_L22(g)     ((g)->ctrl[10].s16.w0)
#define GTE_L23(g)     ((g)->ctrl[10].s16.w1)
#define GTE_L31(g)     ((g)->ctrl[11].s16.w0)
#define GTE_L32(g)     ((g)->ctrl[11].s16.w1)
#define GTE_L33(g)     ((g)->ctrl[12].s16.w0)
#define GTE_RBK(g)     ((g)->ctrl[13].s32)
#define GTE_GBK(g)     ((g)->ctrl[14].s32)
#define GTE_BBK(g)     ((g)->ctrl[15].s32)
#define GTE_LR1(g)     ((g)->ctrl[16].s16.w0)
#define GTE_LR2(g)     ((g)->ctrl[16].s16.w1)
#define GTE_LR3(g)     ((g)->ctrl[17].s16.w0)
#define GTE_LG1(g)     ((g)->ctrl[17].s16.w1)
#define GTE_LG2(g)     ((g)->ctrl[18].s16.w0)
#define GTE_LG3(g)     ((g)->ctrl[18].s16.w1)
#define GTE_LB1(g)     ((g)->ctrl[19].s16.w0)
#define GTE_LB2(g)     ((g)->ctrl[19].s16.w1)
#define GTE_LB3(g)     ((g)->ctrl[20].s16.w0)
#define GTE_RFC(g)     ((g)->ctrl[21].s32)
#define GTE_GFC(g)     ((g)->ctrl[22].s32)
#define GTE_BFC(g)     ((g)->ctrl[23].s32)
#define GTE_OFX(g)     ((g)->ctrl[24].s32)   /* 16.16 fixed point */
#define GTE_OFY(g)     ((g)->ctrl[25].s32)   /* 16.16 fixed point */
#define GTE_H(g)       ((g)->ctrl[26].u16.w0)
#define GTE_DQA(g)     ((g)->ctrl[27].s16.w0)
#define GTE_DQB(g)     ((g)->ctrl[28].s32)
#define GTE_ZSF3(g)    ((g)->ctrl[29].s16.w0)
#define GTE_ZSF4(g)    ((g)->ctrl[30].s16.w0)
#define GTE_FLAG(g)    ((g)->ctrl[31].u32)
```

```c
/* ------------------------------------------------------------------ *
 * C. MDEC command/status state @0x4FC4F0, sizeof == 0x60               *
 * ------------------------------------------------------------------ */
typedef struct MDEC_STATE {
    uint32_t command;        /* 0x000 last command written to 0x1F801820       */
    uint32_t param_count;    /* 0x004 status-readback bits (always 0 in build) */
    uint32_t timer_count;    /* 0x008 status hold: 0xFFFF0000 while busy       */
    uint32_t in_ptr;         /* 0x00C input bitstream cursor (host pointer)    */
    uint32_t out_addr;       /* 0x010 output/destination address               */
    uint32_t status;         /* 0x014 0x44000000 busy / 0 idle                 */
    int8_t   timer;          /* 0x018 busy countdown, -1 = idle                */
    uint8_t  pad_019[3];     /* 0x019..0x01C compiler alignment padding        */
    uint32_t param_word;     /* 0x01C low 16 bits of the last 0x3xxxxxxx cmd   */
    uint16_t bit15_flag;     /* 0x020 command bit 25 latched into bit 15       */
    uint8_t  unknown_022[0x3E]; /* 0x022..0x060 62 bytes, no references anywhere */
} MDEC_STATE;                /* sizeof == 0x60 */

/* ------------------------------------------------------------------ *
 * D. MDEC IDCT/scale coefficient table @0x5120C0, sizeof == 0x80       *
 * ------------------------------------------------------------------ */
typedef int16_t MDEC_IDCT_COEF[64];   /* 64 x 16-bit = 0x80 bytes */

#pragma pack(pop)
```

---

## Unknown / padding fields (summary)

| block | offset | length | what is known | what would resolve it |
|-------|--------|--------|---------------|-----------------------|
| CPU | 0x054 | 0x2C (11 dwords) | IDA created `dword_50C2B4 dd 0Bh dup(?)`; only `[0]` is referenced (`dynarec_hw_update.c:14` clears it). Anything ≥ 1 dword is consistent with the data. | Inspect the machine code emitted by `dynarec_compile` / the dynarec's generated code for the constant `0x50C2B4` (generated code has no static XREFs in IDA); or query the IDA DB `.i64` for the real array size. |
| CPU | 0x108 | 4 | 4 unnamed `db ?` (`data.txt:3219-3222`), zero XREFs. | same as above |
| CPU | 0x110 | 4 | `dword_50C370`, written once (`WinMain.c:48` = 0). | grep the .i64 for other XREFs; the dump truncated `data.txt:3225` after one line. |
| CPU | 0x12C | 0x40 | inside `unused_arr` (0x50C38C..0x50C3E0), no XREFs; the block ends at 0x50C3CC and 0x14 bytes of the array (0x50C3CC..0x50C3E0) are alignment padding before the 32-byte-aligned `byte_50C3E0`. | full XREF list of 0x50C38C from the .i64; disassembly of any dynarec-generated readers. |
| GTE | 0x05C | 4 | `data[23]` is never referenced (no read, no write). | – (reserved on hardware; expected) |
| GTE | 0x07C | 4 | `data[31]` (LZCR) is never written; reads are computed from `data[30]`. | – |
| MDEC | 0x022 | 0x3E | 62 unnamed bytes with zero XREFs; no constant points into the range; `mdec_command` is never indexed with a variable offset; the compiler emitted no gap markers, so IDA had no idea either. | full XREF list of 0x4FC4F0/0x4FC512 from the .i64 (the dump truncated the comment); or compare with a published ePSXe 1.6.0 source if one exists. |

## Open questions

1. **`cop0_regs` length vs. index range.** The binary clears exactly 0x40 bytes
   (`cpu_clear_regs.c:6`) and the semantics of indices 3/8/12/13/14/15 line up perfectly, so the
   array is 16 dwords. But the generic paths index `cop0_regs[(opcode>>11)&0x1F]`
   (`op_MFC0.c:9`, `op_MTC0.c:65`), i.e. 0..31; a game that writes COP0 rd = 16..31 would spill
   into `dword_50C2B4`. Whether that is an intentional "scratch" area or an ePSXe bug cannot be
   decided from the data alone.
2. **`cop0_regs[3]` is used for two different things.** Within the CPU it behaves as BPC
   (`op_MTC0.c:47-64`), but the CD-subchannel code reads the same dword as if it were a
   buffer/PSX address: `ext_CDR_verify_subchannel_data.c:19`, `W2k_cdrom_read_data.c:102,156`,
   `W9x_cdrom_read_data.c:102,156`, `cdrom_w2k.c:1472,1526`, `cdrom_w9x.c:1189,1243`,
   `src/cdr_plugin.c:460` all test `(dword_50C280[0] & 0x1F000000) == 0x1F000000`. No writer of
   that value was decompiled. Either ePSXe deliberately parks the subchannel buffer address in the
   BPC slot, or a second object is aliased at 0x50C280 by the linker. Not resolved.
3. **Is the CPU block one struct or just a contiguous run of globals?** It is frozen as one
   364-byte unit (`state_save.c:27`) and `state_load.c:13,32-33` protects exactly
   `dynarec_enabled` and `loaded_file_type` across the `gzread`, which proves those two globals lie
   inside the range. Whether the original source had a single struct (or wrote a fixed-size blob
   over unrelated globals) is cosmetic for the layout, but it does change whether the tail
   (`unknown_12C`) is a real member.
4. **MDEC `timer_count` / `param_count` semantics.** Both are OR-ed into the 0x1F801824 readback.
   `timer_count` is set to `0xFFFF0000` at the end of a decode and cleared by the timer/servicing;
   `param_count` is never written after init. Their intended bit meaning inside the MDEC status
   word (parameter-words-remaining / current command) is unproven.
5. **GTE `OFX`/`OFY` scaling.** They are read as `(*(int *)(base+224) >> 16)` in RTPS
   (`gte_rtps.c:90-91`), i.e. ePSXe uses only the high half — consistent with the GTE's 16.16
   fixed-point screen offsets (`OFX = center << 16`). Anyone re-implementing from this report must
   keep that convention; the field is still a plain 32-bit dword written verbatim by CTC2
   (`gte_exec_opcode.c:262`).
6. **`src/gte.h` is wrong in two places** and should be fixed before it is used as a reference:
   (a) every macro that pairs a name with `.s16.lo`/`.u16.lo` picks the *second* word
   (`RT11↔RT12`, `RT13↔RT21`, `RT22↔RT23`, `RT31↔RT32`, `RT33`, `L11…L33`, `LR1…LB3`, `IR0…IR3`,
   `SX/SY`, `SZ0…SZ3`, `OTZ`, `H`, `DQA`, `ZSF3/ZSF4` are all swapped relative to the binary);
   (b) `GTE_H_RAW`/`GTE_DQA` etc. therefore read the sign-extension half. The `GTE_REG` union and
   the `GTE_REGS` layout themselves are correct.
7. **`src/cpu.h:7` `extern unsigned char *reg_pc;`** should be `uint32_t pc;` (or an
   `unsigned char reg_pc[4]` if the name is kept); see Note 1.
