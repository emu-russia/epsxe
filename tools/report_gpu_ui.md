# GPU plugin interface / dynarec / main-UI globals — .data reconstruction report

Scope: GPU plugin interface (A), dynarec (B), main/UI state (C), plugin interface blocks (D).
Out of scope per instructions: SPU core, CDR core, SIO, int_reg, mdma/hw shadow, mdec, gte, CPU registers.

Sources used (all citations are `<file>:<line>` or `<function>+<hex offset>` from `tools/addr_map.tsv`):

* `data.txt` (IDA `.data` listing, 0x44B000–0x8B6FFF), `rdata.txt` (`.rdata`, 0x448228–0x44A892)
* `tools/addr_map.tsv` — addr / name / decl / size / gap / xrefs
* `decompiled\*.c`, `src\*.c`, `src\psemu.h`, `src\pch.h`, `src\_gen\globals.h`
* `tools/undeclared_per_file.txt`, `tools\need_union.txt`

## Method notes / traps found while doing this (important for other agents)

1. **`addr_map.tsv` "size" is wrong for binary-radix `dup()`** — `tools/addr_map.py:74` parses
   `^([0-9A-Fa-f]+)h?\s+dup\(` with radix 16 only, so IDA's `<n>b` (binary) form is mis-scaled.
   Example: `Keys3 dw 10000b dup(0)` is reported as size 2097174 but is really 16 words = 32 bytes
   (`data.txt:1054`; verified arithmetically: 0x456028−0x456008 = 0x20).
2. **`addr_map.tsv` keeps only the *first* `; DATA XREF:` line of a symbol.** Continuation lines
   (`db ?` with no name) are dropped by `addr_map.py:43-44`. Use `tools/dump_range.py` for full xref lists.
3. **IDA cannot type the block boundaries of arrays**: many `db ?`/`dw ?` symbols are just the *first
   unnamed byte run* IDA ran into. Their real extent must be derived from the code (memset/stride/loop
   bounds). Several such cases are corrected below (gpu_keyboard_state, g_KeyboardStatePrev,
   byte_8A9540/byte_8A9140, byte_8A90C0).
4. **`0x1Bh`, `0x16h`, `0x89h`, `0x3Ch`, `0x61h`, `0x7Dh` sizes in the 0x50AA/0x50AC/0x50AD range are
   gaps to the next *named* symbol, not real sizes.** The real arrays are keyboard/joystick state
   buffers (see block `R_GPU_INPUT`).
5. `src\_gen\globals.h` is a *derived* artifact (`tools/gen_globals.py`): where a name is listed there
   but has **no** entry in `addr_map.tsv`/`data.txt`, the reconstruction invented storage for it.
   Those cases are listed explicitly in "Unknowns".

Arithmetic checks used (all verified):
* plugin interface block = 0x400 bytes → `VideoPlugin` 0x8B1980, `SoundPlugin` 0x8B1D80,
  `CdromPlugin` 0x8B2180 are exactly 0x400 apart (`data.txt` decls `db 400h dup(?)`).
* `GPUFreeze_t` = 4 + 4 + 0x400 + 0x100000 = **0x100408** = the `malloc(0x100408)` in
  `decompiled\gpu_freeze.c:13` and read size `1049608` in `decompiled\gpu_unfreeze.c:11`.
* `recomp_code_base/recomp_metadata` tables: `malloc(0x280000)` + `for(i=0;i<0x280000;i+=4)`
  (`decompiled\dynarec_init.c:19-29`) ⇒ 0xA0000 dword slots indexed by *byte* address
  (`a1 & 0x1FFFFC`, BIOS `(a1 & 0x7FFC)+0x200000` → max 0x27FFFC, `decompiled\dynarec_invalidate_range.c:13-16,46-49`).
* JIT code-cache offsets: stubs at 0x000/0x040/0x080/0x0C0/0x140/0x1C0/0x240/0x300/0x3C0 in
  `dynarec_init` ⇒ `code_ptr = 0x480` at return; `dynarec_execute` calls/writes `recomp_buffer+1152`
  = 0x480 (`dynarec_execute.c:8-24`); `dynarec_invalidate` sets `code_ptr = recomp_buffer+1216` = 0x4C0
  (`dynarec_invalidate.c:8`) ⇒ 0x480 + 0x40 = 0x4C0 ✔ (entry stub = 64 bytes).
* cached-block reset threshold `code_ptr - recomp_buffer >= 2080768` = 0x1FC000 (`dynarec_compile.c:169`).
* plugin name list 0x8A9540 … 0x8B1540 = 0x8000 = 32 × 0x400 ✔.
* backend dispatch table 0x4FC484 … 0x4FC4E0 = 0x5C = 11×4 (SPU) + 12×4 (CDR) ✔.

---

## Block: R_GPU_INPUT (GPU plugin callbacks + input/perf globals)  @0x50AA30 size=0x43C

evidence: `decompiled\gpu_load_plugin.c:17-73` (every pointer is written by its own absolute
`GetProcAddress` store — no base+offset addressing anywhere, therefore **these are separate globals,
not one C struct**); readers `decompiled\gpu_open.c`, `gpu_dma.c`, `gpu_frame_update.c`,
`gpu_freeze.c`, `gpu_unfreeze.c`, `gpu_do_freeze.c`, `gpu_cursor.c`, `gpu_make_snapshot.c`,
`gpu_show_screen_pic.c`; region bytes `data.txt` (dump of 0x50AA20–0x50AE80).
The region also contains input/DirectInput and performance-counter globals (marked *input* below), so a
single packed struct over the whole range would be wrong — the per-symbol entries are the truth.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  8   | Frequency | qpc_frequency | LARGE_INTEGER | `gpu_init_performance_counter.c:11` QueryPerformanceFrequency(&Frequency) |
|0x008|  4   | GPUgetScreenPic | GPU_getScreenPic | `long(*)(uchar*)` | plugin export; `gpu_freeze.c:21-27` |
|0x00C|  4   | GPUopen | GPU_open | `long(*)(HWND)` | `gpu_open.c:5`, `gpu_load_plugin.c:23` |
|0x010|  4   | GPUwriteStatus | GPU_writeStatus | `void(*)(uint32_t)` | `gpu_writeStatus.c`, plugin export |
|0x014|  4   | — (align 8) | pad_0x014 | uint8_t[4] | `data.txt:0050AA44 align 8` |
|0x018|  8   | gpu_performance_counter | gpu_perf_counter | LARGE_INTEGER | `gpu_frame_update.c:7-12` QueryPerformanceCounter |
|0x020|  4   | GPUsetMode | GPU_setMode | `long(*)(uint32_t)` | plugin export only (`gpu_load_plugin.c:56`) |
|0x024| 0x0C  | — (align 10h) | pad_0x024 | uint8_t[12] | `data.txt:0050AA54 align 10h` |
|0x030|0x100  | gpu_keyboard_state (+ byte_50AA7B/91/92/93/94/AAD0..AAD7) | gpu_keyboard_state[256] | uint8_t[0x100] | decl `db 1Bh dup(?)` is a gap only; real size 0x100 from `cont_process_input.c:42` `memset(gpu_keyboard_state,0,0x100)`; indexed by VK code in `gpu_output_win_callback`/`gpu_plugin.c:35,38`. The byte_50AAxx symbols are IDA's names for individual indices of this same array. |
|0x130|  4   | dword_50AB60 | analog_pad_state | uint32_t | only xrefs `cont_build_controller_response_analog+67↑r/+B9↑r` (input) |
|0x134|  4   | GPUgetMode | GPU_getMode | `long(*)(void)` | plugin export only |
|0x138|  4   | GPUdmaChain | GPU_dmaChain | `long(*)(uint32_t*,uint32_t)` | `gpu_dma.c` (gpu_plugin.c:346) |
|0x13C|  4   | — (pad) | pad_0x13C | uint32_t | gap 0x50AB6C→0x50AB70 |
|0x140|  8   | PerformanceCount | perf_count_last | LARGE_INTEGER | `gpu_frame_update.c:9,24` |
|0x148|  8   | — (align 8) | pad_0x148 | uint8_t[8] | MSG needs 8-align |
|0x150|0x1C  | g_msg | msg_pump | MSG | decl `MSG <?>`; `gpu_frame_update.c:4-8` PeekMessage/TranslateMessage; end 0x16C=0x50AB9C = next symbol ✔ |
|0x16C|  4   | GPUdisplayFlags | GPU_displayFlags | `long(*)(uint32_t)` | `gpu_display_flags.c` |
|0x170|  4   | GPUtest | GPU_test | `long(*)(void)` | plugin export |
|0x174|  4   | GPUconfigure | GPU_configure | `long(*)(void)` | plugin export |
|0x178|0x18  | — | pad_0x178 | uint8_t[0x18] | gap 0x50ABA4→0x50ABC0 |
|0x190|0x100  | g_KeyboardStatePrev (+ byte_50ABE0@0x1B0, byte_50AC00@0x1D0, byte_50AC20@0x1F0[0xA0]) | g_KeyboardStatePrev[256] | uint8_t[0x100] | decl `db ?`; indexed by scan code 0..255 in `cont_process_input.c:154-185`; written `controller_setup_callback`/`diUpdateDeviceStates`. The byte_50ABE0/byte_50AC00/byte_50AC20 names are IDA sub-ranges at indices 0x20/0x40/0x60 of this same array. |
|0x290|0x80  | byte_50ACC0..byte_50ACCE, byte_50ACD0..byte_50ACDE, byte_50ACDF[97] | input_axis_state | uint8_t[0x80] | xrefs `diUpdateDeviceStates` (input); ends exactly at 0x50AD40 |
|0x310|0x80  | g_JoystickButtonState, byte_50AD41, byte_50AD42, byte_50AD43[125] | joystick_button_state | uint8_t[0x80] | `diUpdateDeviceStates`/`cont_process_input`; ends at 0x50ADC0 ✔ |
|0x390|  4   | GPUwriteDataMem | GPU_writeDataMem | `void(*)(uint32_t*,int)` | `gpu_dma.c` |
|0x394|  4   | GPUshutdown | GPU_shutdown | `long(*)(void)` | `gpu_destroy.c:10` |
|0x398|  4   | GPUcursor | GPU_cursor | `void(*)(int,int,int)` | `gpu_cursor.c` |
|0x39C|  4   | GPUmakeSnapshot | GPU_makeSnapshot | `void(*)(void)` | `gpu_make_snapshot.c` |
|0x3A0|  4   | GPUclose | GPU_close | `long(*)(void)` | `gpu_close.c:4` |
|0x3A4|  4   | dword_50ADD4 | GPU_clearDynarec | `void(*)(void(*)(void))` | `gpu_load_plugin.c:70-73`; called once with `gpu_clear_dynarec_callback` |
|0x3A8|  4   | GPUreadDataMem | GPU_readDataMem | `void(*)(uint32_t*,int)` | `gpu_dma.c` |
|0x3AC|  4   | GPUfreeze | GPU_freeze | `long(*)(uint32_t, GPUFreeze_t*)` | **the freeze entry point**; `gpu_freeze.c:17`, `gpu_unfreeze.c:12`, `gpu_do_freeze.c:4` |
|0x3B0|  4   | GPUabout | GPU_about | `void(*)(void)` | plugin export |
|0x3B4|0x1C  | — | pad_0x3B4 | uint8_t[0x1C] | gap 0x50ADE0→0x50AE00 |
|0x3D0|0x10  | g_KeyboardState, word_50AE02..word_50AE0E | g_KeyboardState | uint16_t[8] | xrefs `diUpdateDeviceStates`, `controller_setup_callback` (input) |
|0x3E0|0x30  | — (align 40h) | pad_0x3E0 | uint8_t[0x30] | `data.txt:0050AE10 align 40h` pads up to 0x50AE40 |
|0x410|  4   | GPUwriteData | GPU_writeData | `void(*)(uint32_t)` | `gpu_writeData.c` |
|0x414|  4   | GPUinit | GPU_init | `long(*)(void)` | `gpu_load_plugin.c:74` |
|0x418|  4   | GPUreadStatus | GPU_readStatus | `uint32_t(*)(void)` | `gpu_readStatus.c` |
|0x41C|  4   | gpu_hInstance | gpu_hInstance | HINSTANCE | `gpu_create_output_window.c:5`, `gpu_register_output_win_class.c` |
|0x420|  4   | GPUupdateLace | GPU_updateLace | `void(*)(void)` | `gpu_frame_update.c:22,28` |
|0x424|  4   | — (align 8) | pad | uint8_t[4] | |
|0x428|  8   | gpu_performance_threshold | gpu_perf_threshold | int64_t | `gpu_init_performance_counter.c:10,19` |
|0x430|  4   | GPUshowScreenPic | GPU_showScreenPic | `long(*)(uchar*)` | `gpu_show_screen_pic.c`, `gpu_hide_screen_pic.c` |
|0x434|  4   | GPUreadData | GPU_readData | `uint32_t(*)(void)` | `gpu_readData.c` |
|0x438|  4   | dword_50AE68 | error_log_FILE | FILE* | `ui_error.c:42` fclose(dword_50AE68) — same object as `src\_gen\globals.h` `error_log_file` |

Region end = 0x50AE6C (= 0x50AA30 + 0x43C), then `align 20h` → 0x50AE80.

GPU plugin callbacks present (24): init, shutdown, open, close, configure, about, test, writeData,
writeStatus, readData, readStatus, dmaChain, getMode, setMode, updateLace, makeSnapshot,
writeDataMem, readDataMem, displayFlags, freeze, getScreenPic, showScreenPic, cursor, clearDynarec.
Not present (declared in `src\psemu.h:58-75` as typedefs but never imported in this build):
`GPUkeypressed`, `GPUdisplayText`, `GPUaddVertex`, `GPUsetSpeed`.

## Block: GPU2_GPUFREEZE_BUFFER  @(<heap>) size=0x100408

evidence: `decompiled\gpu_freeze.c:13,17,19` (`malloc(0x100408)`, `*(_DWORD*)v3 = 1`, `GPUfreeze(1,v3)`),
`decompiled\gpu_unfreeze.c:9-12` (`malloc(0x100408)`, `gzread(...,1049608)`, `GPUfreeze(0,v2)`),
`decompiled\gpu_do_freeze.c:4` (`GPUfreeze(2, &slot)`), `src\psemu.h:60-66` (`GPUFreeze_t`).
**This is a foreign-plugin buffer, not a .data object.** There is **no internal GPU core in the EXE**:
the only GPU-related .data objects are the import pointers above (grep of `data.txt` for
GPU/GpuDataFormat yields nothing else). Layout is therefore exactly the public PDK struct:

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00000| 4 | — (heap) | ulFreezeVersion | uint32_t | emulator pre-sets it to 1 (`gpu_freeze.c:14`); plugin mode 1=save, 0=load, 2=slot snapshot |
|0x00004| 4 | — | ulStatus | uint32_t | GPU status register image (plugin contract) |
|0x00008|0x400| — | ulControl[256] | uint32_t[256] | GPU control/command registers |
|0x00408|0x100000| — | psxVRam[524288] | uint16_t[1024*512] | 1 MB VRAM |
| total | 0x100408 | | | | 4+4+0x400+0x100000 = 0x100408 ✔ |

Container format around it (savestate): 7-byte chunk header = 3-char tag `"GPU"` + uint32 size
0x100408. `gpu_freeze.c:7-9` shows `char Buffer[3]; int v7;` back-to-back, i.e. `sprintf(Buffer,"%s",a1)`
writes `"GPU\0"` and the size write then overwrites the NUL — this is why the emitted header is 7 bytes.
`decompiled\state_save.c:38` passes `"GPU"`, `state_load.c:47` reads it back.

## Block: B1_DYNAREC_CACHE  @0x5164C0 size=0x10

evidence: `dynarec_init.c:11-30`, `dynarec_deinit.c:4-9`, `dynarec_invalidate.c:6-9`,
`dynarec_invalidate_range.c:17-62`, `dynarec_compile.c:163,169-199,2322`, `mem_hw_reg_write_byte.c:67`,
`mem_write_half.c:89`, `mem_write_word.c:24`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | recomp_buffer | recomp_buffer | uint8_t* | `malloc(0x200040)` then 64-byte aligned → 2 MB code cache; `dynarec_init.c:13-18` |
|0x004|  4   | recomp_code_base | recomp_code_base | uint32_t* | `malloc(0x280000)`; **block table**: `[addr & 0x1FFFFC]` = pointer to compiled block, `recomp_buffer` = "not compiled"; `dynarec_init.c:19,26-27,195` |
|0x008|  4   | recomp_metadata | recomp_metadata | uint32_t* | `malloc(0x280000)`; same index space, stores the *first* microblock pointer of a compiled range for invalidation; `dynarec_compile.c:196-198` (`v159` when `v158==1`) |
|0x00C|  4   | patch_offset_ptr | patch_offset_ptr | uint8_t* | scratch jump-displacement patch site during codegen; `dynarec_compile.c:381,394,423,457,...` (write then 1-byte relative patch) |

Table arithmetic: `malloc(0x280000)` bytes / 4 = 0xA0000 dwords; index used is the *byte* address
masked to a multiple of 4, max `(0x7FFFC)+0x200000` = 0x27FFFC (`dynarec_invalidate_range.c:13-16,46-49`) ⇒
0x280000 bytes exactly ✔. End 0x5164D0 (align 10h → 0x5164E0).

Code-cache layout (derived, `dynarec_init`/`dynarec_execute`/`dynarec_invalidate`):

| off in recomp_buffer | size | meaning |
|---|---|---|
|0x000|0x40|stub #1 (block-dispatch epilogue, patches `dword_45594F/958/960/968/972`)|
|0x040|0x40|stub #2 |
|0x080|0x40|stub #3 |
|0x0C0|0x80|stub #4 (mem_read_hooks dispatch)|
|0x140|0x80|stub #5 (hw_reg_read_half dispatch)|
|0x1C0|0x80|stub #6 (hw_reg_read_word / mem_write_hooks)|
|0x240|0xC0|stub #7 (write hooks)|
|0x300|0xC0|stub #8 (write word)|
|0x3C0|0xC0|stub #9 |
|0x480|0x40|**entry stub**, written by `dynarec_execute` and jumped to via `recomp_buffer+1152`|
|0x4C0|…0x1FC000|JIT block area; reset when `code_ptr - recomp_buffer >= 0x1FC000`|

## Block: B2_DYNAREC_X86_TEMPLATES  @0x4558BC size=0xCC

evidence: `dynarec_init.c:208-217,262-271,317-326` (`qmemcpy(code_ptr+55, &byte_455948, 0x3C)` then
`word_455984`, `byte_455986`), `dynarec_compile.c` xrefs `+30DD/+3113/+3646/+367C/+38F5/+3921/+3B65/+3B91`,
`data.txt` dump of 0x4558A0-0x4559A0.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000| 0x10 | byte_4558BC | x86_tmpl_a | uint8_t[16] | xref `dynarec_compile+30DD↑o` |
|0x010| 0x10 | byte_4558CC | x86_tmpl_b | uint8_t[16] | xref `dynarec_compile+3113↑o` |
|0x020| 0x10 | byte_4558DC | x86_tmpl_c | uint8_t[16] | xref `dynarec_compile+3646↑o` |
|0x030| 0x10 | byte_4558EC | x86_tmpl_d | uint8_t[16] | xref `dynarec_compile+367C↑o` |
|0x040| 0x0C | byte_4558FC | x86_tmpl_e | uint8_t[12] | xref `dynarec_compile+38F5↑o`; then 4 pad |
|0x050| 0x10 | byte_45590C | x86_tmpl_f | uint8_t[16] | xref `dynarec_compile+3921↑o` |
|0x060| 0x0F | byte_45591C | x86_tmpl_g | uint8_t[15] | xref `dynarec_compile+3B65↑o`; then 1 pad |
|0x070| 0x10 | byte_45592C | x86_tmpl_h | uint8_t[16] | xref `dynarec_compile+3B91↑o` |
|0x080|  4   | video_scanlines | video_scanlines | uint32_t | init 0x106 (262) in `WinMain.c:53`; used `dynarec_hw_update.c:100,112` |
|0x084|  4   | cpu_speed_scale | cpu_speed_scale | uint32_t | init 0x86A (2154) `WinMain.c:54`; patched into generated code `dynarec_init.c:41` |
|0x088|  1   | xenogears_trick_enabled | xenogears_trick_enabled | uint8_t | init 1; `dynarec_hw_update.c:86`, toggled `cont_process_input.c:131` |
|0x089|  1   | byte_455945 | compat_level | uint8_t | init 5; read `dynarec_compile.c:3233`, written by CLI |
|0x08A|  1   | cpu_overclock_setting | cpu_overclock_setting | uint8_t | init 1; `parse_command_line_options.c` |
|0x08B|  1   | — | pad | uint8_t | |
|0x08C|0x3C  | byte_455948 (+dword_45594F/958/960/968/972 inside) | jit_prologue_tmpl | uint8_t[0x3C] | copied verbatim into each stub; the 5 dwords are the *patched* fields: 45594F@+7 = recomp_code_base, 455958@+0x10 = recomp_buffer, 455960@+0x18 = recomp_buffer, 455968@+0x20 = recomp_metadata, 455972@+0x2A = recomp_buffer (`dynarec_init.c:208-212,214`) |
|0x0C8|  2   | word_455984 | jit_tmpl_word | uint16_t | appended after the 0x3C block (`dynarec_init.c:216`) |
|0x0CA|  1   | byte_455986 | jit_tmpl_byte | uint8_t | `dynarec_init.c:217` |
|0x0CB|  1   | — | pad | uint8_t | end 0x455988; next named symbol 0x455FA1 |

## Block: B3_DYNAREC_CACHE_CONTROL  @0x4FC4E0 size=0x10

evidence: `dynarec_execute.c:22` (resets dword_4FC4EC), `dynarec_hw_update.c:27-28`, `dynarec_invalidate.c:8`,
`dynarec_compile.c:4,169`, `gpu_clear_dynarec_callback.c:3`, `cont_process_input.c:45-46`, raw dump.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | code_ptr | code_ptr | uint8_t* | current code-generation cursor (`dynarec_compile.c:4`, reset to `recomp_buffer+1216`) |
|0x004|  1   | dynarec_clear_needed | dynarec_clear_needed | uint8_t | set by `gpu_clear_dynarec_callback`, consumed `dynarec_hw_update.c:129-133` |
|0x005|  1   | adjust_timing | adjust_timing | uint8_t | CLI `-adjusttiming` (`parse_command_line_options.c`) |
|0x006|  1   | cd_extra_setting | cd_extra_setting | uint8_t | used `dynarec_hw_update.c:100` (vblank line offset 32 vs 1); written from cheat parse |
|0x007|  5   | — (`db ?`×5) | pad | uint8_t[5] | raw dump 0x4FC4E7-0x4FC4EB |
|0x00C|  4   | dword_4FC4EC | spu_async_tick | uint32_t | `++dword_4FC4EC & 0x1F == 0` → `spu_async_update_cb(32*cpu_speed_scale)` (`dynarec_hw_update.c:27-28`) |

## Block: B4_DYNAREC_RCNT_TIMERS  @0x50BFD0 size=0x30

evidence: `dynarec_hw_update.c:65-98`, `cpu_execute.c` (reads dword_50BFE4/BFF4/50BFEC),
`irq_clear_hw_regs.c`, `irq_rcnt_write_reg.c`, `hw_reg_read_half.c/+113,+11A,+18D,+1B5,+219`,
`hw_reg_read_word.c/+27D`, raw dump of 0x50BF60-0x50C380.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | dword_50BFD0 | rcnt0_value | uint32_t | accumulator compared against 0x50BFDC (`dynarec_hw_update.c:69-72`) |
|0x004|  4   | dword_50BFD4 | rcnt0_mode | uint32_t | bit 0x100 = "count every cycle", 0x50 = IRQ enable; `dynarec_hw_update.c:67,73` |
|0x008|  4   | dword_50BFD8 | rcnt0_target | uint32_t | read by register reads only (`hw_reg_read_half+219`, `hw_reg_read_word+27D`); writer not present in this dump → value = target register |
|0x00C|  4   | dword_50BFDC | rcnt0_compare | uint32_t | threshold (`dynarec_hw_update.c:70`), written by `irq_clear_hw_regs+34` |
|0x010|  4   | dword_50BFE0 | rcnt1_value | uint32_t | `dynarec_hw_update.c:79-80` |
|0x014|  4   | dword_50BFE4 | rcnt1_mode | uint32_t | `dynarec_hw_update.c:77,83`; also read by `cpu_execute` |
|0x018|  4   | — (`db ?`×4) | rcnt1_target (untyped) | uint32_t | raw dump 0x50BFE8-0x50BFEB; no name given by IDA |
|0x01C|  4   | dword_50BFEC | rcnt1_compare | uint32_t | `dynarec_hw_update.c:80` |
|0x020|  4   | dword_50BFF0 | rcnt2_value | uint32_t | xenogears trick counter (`dynarec_hw_update.c:90-94`) |
|0x024|  4   | dword_50BFF4 | rcnt2_mode | uint32_t | `dynarec_hw_update.c:86-95` |
|0x028|  4   | — (`db ?`×4) | rcnt2_target (untyped) | uint32_t | raw dump 0x50BFF8-0x50BFFB |
|0x02C|  4   | dword_50BFFC | rcnt2_compare | uint32_t | `dynarec_hw_update.c:92`; written `irq_rcnt_write_reg+EF` |

## Block: B5_PSX_CORE_SHADOW  @0x50C260 size=0x80

evidence: `dynarec_hw_update.c:15-24,138-142`, `dynarec_execute.c:8-18`, `state_save.c:27`,
`irq_cpu_interrupt.c:15`, `op_*.c`, raw dump.
(CPU register *contents* are out of scope; only the addresses/roles are reported.)

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | reg_pc | reg_pc | uint32_t* | **pointer** to the CPU PC slot: `*(_DWORD*)reg_pc = ...` everywhere; `state_save.c:27` writes 0x16C bytes from this address |
|0x004|  4   | cpu_LO | cpu_LO | uint32_t | `op_MULT.c:3F` |
|0x008|  4   | cpu_HI | cpu_HI | uint32_t | `op_MULT.c:39` |
|0x00C|  4   | cpu_opcode | cpu_opcode | uint32_t | `gte_exec_opcode.c`, `op_UNKNOWN.c:1D` |
|0x010|  4   | hw_update_counter | hw_update_counter | uint32_t | `(x & 0xC0000000)==0x80000000` = "skip hw update" flag; reloaded with `cpu_speed_scale` (`dynarec_hw_update.c:15,32`) |
|0x014| 0x30  | cop0_regs, dword_50C280[9] | cop0_regs | uint32_t[12] | `op_MTC0.c:105`, `op_MFC0.c:26`; extent 0x50C274..0x50C2A4 (IDA splits it into `cop0_regs dd ?` + `align 10h` + `dword_50C280 dd 9 dup(?)`); CPU scope |
|0x044| 0x0C  | dword_50C2A4, dword_50C2A8, dword_50C2AC | cpu_shadow_50C2A4 | uint32_t[3] | `mem_hw_reg_write_byte.c:loc_41CF13`, `mem_write_half.c:loc_41D00A`, `op_MTC0.c:4C`, `op_SYSCALL.c:8` (cache-isolation / SYSCALL status) |
|0x050|  4   | — (`db ?`×4) | pad | uint8_t[4] | raw dump 0x50C2B0-0x50C2B3 |
|0x054| 0x2C  | dword_50C2B4 dd 0Bh dup(?) | cpu_shadow_50C2B4 | uint32_t[11] | zeroed by `dynarec_hw_update.c:14`; 44 bytes ending at 0x50C2E0 = `cpu_gpr` ✔ |

Note: `cpu_gpr[32]` @0x50C2E0 size 0x80 (`dynarec_execute.c:11`, `dynarec_compile.c:181`) is the GPR
file — CPU scope, listed only for the offset arithmetic (0x50C2B4+0x2C = 0x50C2E0 ✔,
0x50C2E0+0x80 = 0x50C360 ✔).

## Block: B6_EMU_FRAME_TIMING  @0x50C360 size=0x2C

evidence: `dynarec_hw_update.c:100-137`, `op_UNKNOWN.c:5,B`, `epsxe_main_loop_runner.c:38-67`,
`WinMain.c:46-54`, `ui_error.c:18`, `cfg_load_settings.c`, `cfg_save_settings.c`, raw dump.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | dword_50C360 | frame_counter | uint32_t | incremented once per vblank; `&3` → forcespu IRQ, `&0x3F` → cdr motor status (`dynarec_hw_update.c:104,134`) |
|0x004|  4   | dword_50C364 | scanline_counter | uint32_t | incremented per hw update, compared to `video_scanlines - (cd_extra_setting?32:1)` (`dynarec_hw_update.c:100,112`) |
|0x008|  4   | — (db×4) | pad | uint8_t[4] | |
|0x00C|  4   | dynarec_enabled | dynarec_enabled | uint32_t | 0 = interpreter (`cpu_execute`), 1 = dynarec; other non-zero = dynarec path with `nullsub_1` (`epsxe_main_loop_runner.c:38-67`); init 1 `WinMain.c:47` |
|0x010|  4   | dword_50C370 | unknown_50C370 | uint32_t | only writer `WinMain+109` (=0); **no reader found** → meaning unknown |
|0x014|  4   | unknown_timing_value | unknown_timing_value | uint32_t | `loader_parse_cheat_entry+89↑w`, `net_netplay_handler+254↑r` |
|0x018|  4   | forcepad | forcepad | uint32_t | SIO-IRQ trick flag, bit 0x80 toggled by `cont_process_input.c:105`; CLI `-forcepad` |
|0x01C|  4   | loaded_file_type | loaded_file_type | uint32_t | 0=none,1=CD(no disc)/BIOS,2=?,3=ISO,4=EXE/ZIP (`epsxe_main_loop_runner.c:21-54`, `main_window_callback.c:64-138`) |
|0x020|  4   | reset_flag | reset_flag | uint32_t | set by menu Reload (`main_window_callback.c:171`), consumed `epsxe_main_loop_runner.c:19,40` |
|0x024|  4   | country_setting | country_setting | uint32_t | 255/0/1 (auto/JAP/USA) menus; only the low byte is stored (`cfg_load_settings.c:190`) |
|0x028|  4   | version_setting | version_setting | uint32_t | config version, 0x10600 (`cfg_load_settings.c:198-212`) |

## Block: B7_INTERNAL_BACKEND_DISPATCH  @0x4FC484 size=0x5C

evidence: `decompiled\select_plugins_backend.c` / `src\plugin.c:38-118` (all 23 slots assigned in one
function), readers in `epsxe_main_loop_runner.c`, `state_save.c`, `state_load.c`, `save_load_state.c`,
`ui_error.c`, `main_window_callback.c`, `fatal_error_with_message_box.c`, `xa_setup_adpcm_decoder.c`.
This is the **only genuinely contiguous function-pointer table** in the plugin area; it selects the
built-in SPU core / CDR core when `SoundPlugin == "SPUCORE"` / `CdromPlugin == "W9XCDRCORE" | "W2KCDRCORE"`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00| 4 | spu_dma_cb | spu_dma | `int(*)(void)` | `select_plugins_backend` / `src\plugin.c:42,56` |
|0x04| 4 | spu_read_register_cb | spu_read_register | `int(*)(uint32_t)` | `src\plugin.c:43,57` |
|0x08| 4 | spu_write_register_cb | spu_write_register | `int(*)(uint32_t,uint16_t)` | `src\plugin.c:44,58` |
|0x0C| 4 | spu_init_cb | spu_init | `int(*)(void)` | `epsxe_main_loop_runner.c:28` |
|0x10| 4 | spu_destroy_cb | spu_destroy | `int(*)(void)` | `ui_error.c:16-17` |
|0x14| 4 | spu_play_adpcm_cb | spu_play_adpcm | `int(*)(void*)` | `src\plugin.c:47,61` |
|0x18| 4 | spu_set_adpcm_flag_cb | spu_set_adpcm_flag | `int(*)(void)` | `xa_setup_adpcm_decoder+15F` |
|0x1C| 4 | spu_update_cb | spu_update | `int(*)(void)` | `save_load_state.c:14,19` |
|0x20| 4 | spu_freeze_cb | spu_freeze | `int(*)(char*,void*)` | `state_save.c:39` |
|0x24| 4 | spu_unfreeze_cb | spu_unfreeze | `int(*)(char*,void*)` | `state_load.c:48` |
|0x28| 4 | spu_async_update_cb | spu_async_update | `int(*)(int)` | `dynarec_hw_update.c:28` |
|0x2C| 4 | cdrom_init_cb | cdrom_init | `int(*)(void)` | `epsxe_main_loop_runner.c:22` |
|0x30| 4 | cdrom_deinit_cb | cdrom_deinit | `int(*)(int)` | `main_window_callback.c:193,206` |
|0x34| 4 | cdrom_get_first_last_TN_cb | cdrom_get_first_last_TN | `int(*)(int*,int*)` | `src\plugin.c:102` |
|0x38| 4 | cdrom_track_to_msf | cdrom_track_to_msf | `int(*)(int,int,int,int)` | `src\plugin.c:103` |
|0x3C| 4 | cdrom_read_data_cb | cdrom_read_data | `int(*)(int,int,int,int)` | `src\plugin.c:104` |
|0x40| 4 | cdrom_play_cdda_cb | cdrom_play_cdda | `int(*)(int,int,int)` | `src\plugin.c:105` |
|0x44| 4 | cdrom_stop_cb | cdrom_stop | `int(*)(void)` | `src\plugin.c:106` |
|0x48| 4 | cdrom_reset_cb | cdrom_reset | `int(*)(void)` | `main_window_callback.c:219` |
|0x4C| 4 | cdrom_unused_cb | cdrom_unused | `int(*)(void)` | `nullsub_1` placeholder |
|0x50| 4 | cdrom_lba_to_msf_cb | cdrom_lba_to_msf | `int(*)(int,int,int,int,int,int)` | `src\plugin.c:109` |
|0x54| 4 | cdrom_verify_sub_cb | cdrom_verify_sub | `int(*)(int,int,int,int)` | `src\plugin.c:110` |
|0x58| 4 | cdrom_subchannel_read_cb | cdrom_subchannel_read | `int(*)(void)` | `epsxe_main_loop_runner.c:25` |

size 0x5C = 11 SPU + 12 CDR slots ✔; the table ends exactly where `code_ptr` (0x4FC4E0) begins.

## Block: D1_PLUGIN_NAME_BUFFERS (4 × 0x400)  @0x8B1980 / 0x8B1D80 / 0x8B2180 / 0x8B4180 size=0x400 each

evidence: `data.txt` decls `db 400h dup(?)`; writers `cfg_load_settings.c:8-23` (`sprintf(VideoPlugin,"NULL")`,
`sprintf(SoundPlugin,"SPUCORE")`, `sprintf(CdromPlugin,"NULL")`, `sprintf(NetPlugin,"DISABLED")`),
`cfg_save_settings`, `setup_wizard_callback.c:35-37`, `main_window_callback.c:54,56` (strcmp),
`gpu_load_plugin.c:9-11` (`sprintf(LibFileName,"%s%s","plugins\\",VideoPlugin)`),
`net_load_plugin.c:8`, `plugin.c:8,40,68,83`.
**These are the "0x400-byte plugin blocks" — they are plugin *file-name/path* buffers (MAX_PATH), not
callback tables.** There is no 0x400-byte callback block anywhere in .data; the callbacks are loose
globals (see R_GPU_INPUT, D2, D3, D4).

| block | address | size | ida symbol | proposed field name | C type | meaning |
|---|---|---|---|---|---|---|
|Video|0x8B1980|0x400|VideoPlugin|VideoPlugin|char[0x400]|GUI-relative DLL name under `plugins\`; "NULL" = not configured |
|Sound|0x8B1D80|0x400|SoundPlugin|SoundPlugin|char[0x400]|"SPUCORE" selects the built-in core |
|CDROM|0x8B2180|0x400|CdromPlugin|CdromPlugin|char[0x400]|"W9XCDRCORE"/"W2KCDRCORE"/"NULL"/DLL name |
|NET|0x8B4180|0x400|NetPlugin|NetPlugin|char[0x400]|"DISABLED" or DLL name; `network_enabled` derived from it (`net_load_plugin.c:9-18`)|

Adjacent path buffers (same family, useful for the C struct):
`temp_path[0x400]` @0x8B1560, `byte_8B2580[0x400]` @0x8B2580 (write-only, `WinMain.c:43` sets
`"INTERNAL"`; no reader in the recovered symbol set), `bios_name[0x800]` @0x8B2980 (registry
"BiosName", default `"bios\\scph1001.bin"`, `cfg_load_settings.c:24-25`), `Memcard1[0x400]` @0x8B3180,
`Memcard2[0x400]` @0x8B3580, `IsoDirectory[0x400]` @0x8B3980, `default_filename[0x400]` @0x8B3D80,
`ppf_filename[0xC00]` @0x8B4580, `state_file_from_cmdline[0x400]` @0x8B5180,
`cheat_file_from_cmdline[0x400]` @0x8B55A0. Interleaved singletons: `PSEgetLibName` @0x8B1544,
`dword_8B1548`/`dword_8B154C` @0x8B1548/4C (pad-button dialog temp, `controller_setup_callback`),
`PSEconfigure` @0x8B1550 (gap 0x8B1548…0x8B1550 has 4 unnamed bytes at 0x8B1554…0x8B1560),
`byte_8B1960[0x20]` @0x8B1960 (XA ADPCM decoder state).

## Block: D2_PLUGIN_LIST_AND_SELECTION  @0x8A84C0 size=0x9080 (through 0x8B1540)

evidence: `setup_wizard_search_video_plugin.c:98,111,133,210`,
`setup_wizard_search_spu_plugin.c`, `setup_wizard_search_cdrom_plugin.c:76,88,197,242,251`,
`setup_wizard_search_bios.c:62,118,131,149`, `search_video_plugin.c:87,100,122,147,208`,
`search_spu_plugin.c`, `search_cdrom_plugin.c`, `search_net_plugin.c`, `setup_wizard_callback.c:35-38`.

| off | abs | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|-----|------|-----------|---------------------|--------|--------------------|
|0x0000|0x8A84C0|0x400|byte_8A84C0|selected_video_plugin|char[0x400]|`sprintf(byte_8A84C0,"%s",&list[1024*idx])` (`setup_wizard_search_video_plugin.c:210`); copied to VideoPlugin at wizard end |
|0x0400|0x8A88C0|0x400|byte_8A88C0|selected_spu_plugin|char[0x400]|`setup_wizard_search_spu_plugin` |
|0x0800|0x8A8CC0|0x400|byte_8A8CC0|selected_cdrom_plugin|char[0x400]|`setup_wizard_search_cdrom_plugin.c:251` |
|0x0C00|0x8A90C0|0x080|byte_8A90C0|selected_bios_path|char[0x80]|`sprintf(byte_8A90C0,"%s",&list[1024*idx])` (`setup_wizard_search_bios.c:62`); size 0x80 because 0x8A9140 is the next IDA item (`db 80h dup(?)`) |
|0x0C80|0x8A9140|0x380|byte_8A9140|(alias: list base − 0x400)|—|**IDA artifact**: the insert-shift loop is compiled as `&list[count] - 0x400` and IDA folded that constant into a second symbol. Not an independent object. |
|0x0D80|0x8A94C0|0x1|byte_8A94C0|cdrom_test_done|uint8_t|set to 1 in `setup_wizard_search_cdrom_plugin.c:198`, read at :242; cleared `setup_wizard_callback.c:6` |
|0x0D84|0x8A94C4|0x4|PSEgetLibVersion|PSEgetLibVersion|`int(*)(int)`|plugin export slot |
|0x0DA0|0x8A94E0|0x1C|stru_8A94E0|msg_pump|MSG|`create_main_window.c:30-33`, `save_load_state.c:29-32` (GetMessage loop); end 0x8A94FC = next symbol ✔ |
|0x0DBC|0x8A94FC|0x4|GPUabout_0|tmp_GPUabout|`void(*)(void)`|temp pointer for the "About" button (`search_video_plugin.c:195-199`) |
|0x0DC0|0x8A9500|0x20|byte_8A9500|pad_8A9500|uint8_t[0x20]|`controller_setup_callback` only |
|0x0DE0|0x8A9520|0x4|PSEgetLibType|PSEgetLibType|`int(*)(void)`|type query: 1=CDR, 2=GPU, 4=SPU (`src\psemu.h:9-14`) |
|0x0E00|0x8A9540|0x8000|byte_8A9540 + byte_8A9544|plugin_name_list[32]|char[32][0x400]|**the plugin-name list**: entries 0x400 bytes each, base 0x8A9540, `strcpy(&list[idx],name)`/`sprintf(Buffer,"%s%s","plugins\\",list[idx])`; 0x8B1540−0x8A9540 = 0x8000 = 32 entries ✔. `byte_8A9544` is just IDA's split of the same array (0x8A9544+0x7FFC = 0x8B1540 ✔) |
|0x0E00|0x8A9540|0x800|(inside list, first 2 slots)|the W9X/W2K internal cores|char[2][0x400]|`setup_wizard_search_cdrom_plugin.c:76,88` pre-loads entries `"W9XCDRCORE"` and `"W2KCDRCORE"` into list[0], list[1] before scanning `plugins\*.dll` |

Base proof: the insert code writes the new name at `list[count]` (via `byte_8A9540`) but shifts
entries using `byte_8A9140 + 1024*count`, i.e. `list[count-1]` — base 0x8A9540 is the only reading that
does not clobber `PSEgetLibVersion`/`stru_8A94E0`/`PSEgetLibType` at 0x8A94C4-0x8A9540
(`setup_wizard_search_bios.c:118-149`).

## Block: D3_GPU_PLUGIN_TEMP_POINTERS  @0x8A84A8 size=0x0C (interleaved)

evidence: `search_video_plugin.c:149-151,178-183,194-199`, `setup_wizard_search_{video,spu,cdrom}_plugin.c`,
`setup_wizard_search_spu_plugin.c`, `setup_wizard_search_cdrom_plugin.c:208-232` (reuses `GPUinit_0`,
`PSEconfigure`, `GPUtest_0`, `GPUshutdown_0`, `GPUabout_0` for CDR/SPU too — the names are historical).

| off | abs | size | ida symbol | proposed field name | C type | evidence |
|-----|-----|------|-----------|---------------------|--------|----------|
|0x000|0x8A84A8|4|GPUshutdown_0|tmp_shutdown|`int(*)(void)`|`search_video_plugin.c:151` |
|0x004|0x8A84AC|4|g_hInstance|g_hInstance|HINSTANCE|`create_main_window.c:7`, `register_win_class.c:11,13`, all `DialogBoxParamA` calls |
|0x008|0x8A84B0|4|GPUtest_0|tmp_test|`int(*)(void)`|`search_video_plugin.c:150` |

(then `byte_8A84C0` starts; the 4 bytes 0x8A84B4-0x8A84BF are unnamed alignment padding)

## Block: D4_SPU_PLUGIN_REGISTRY  @0x8A8010 size=0xC8 (two runs)

evidence: `decompiled\spu_load_plugin.c` (each slot assigned by its own `GetProcAddress`),
`src\spu_plugin.c`, readers `spu_load_plugin`, `spu_dma`, `spu_write_register`, `spu_read_register`,
`spu_play_adpcm`, `spu_destroy`, `spu_update`, `spu_async_update`, raw dump 0x8A7EE0-0x8A84C0.

| abs | size | ida symbol | proposed field name | C type | evidence |
|-----|------|-----------|---------------------|--------|----------|
|0x8A8010|4|SPUupdate|SPU_update|`int(*)(void)`|`spu_update.c` |
|0x8A8014|4|SPUwriteRegister|SPU_writeRegister|`void(*)(uint32_t,uint16_t)`|`spu_write_register.c:18` |
|0x8A8018|4|SPUtest|SPU_test|`int(*)(void)`|plugin export |
|0x8A801C|4|SPUstartChannels1|SPU_startChannels1|`void(*)(uint32_t)`|`spu_write_register.c:125` |
|0x8A8020|4|SPUstartChannels2|SPU_startChannels2|`void(*)(uint32_t)`|`spu_write_register.c:144` |
|0x8A8024|4|SPUregisterCallback|SPU_registerCallback|`void(*)(void(*)(void))`|`spu_load_plugin.c:406` |
|0x8A8028|4|SPUconfigure|SPU_configure|`int(*)(void)`|plugin export |
|0x8A802C|4|SPUplayADPCMchannel|SPU_playADPCMchannel|`void(*)(void*)`|`spu_play_adpcm.c:45` |
|0x8A8030|4|SPUplaySample|SPU_playSample|`void(*)(uint8_t)`|plugin export |
|0x8A8034|4|SPUasync|SPU_async|`void(*)(uint32_t)`|plugin export |
|0x8A8038|4|SPUwriteDMAMem|SPU_writeDMAMem|`void(*)(uint16_t*,int)`|plugin export |
|0x8A803C|4|SPUclose|SPU_close|`int(*)(void)`|`spu_close.c` |
|0x8A8040|4|SPUstopChannels1|SPU_stopChannels1|`void(*)(uint32_t)`|plugin export |
|0x8A8044|4|SPUstopChannels2|SPU_stopChannels2|`void(*)(uint32_t)`|plugin export |
|0x8A8048|4|SPUinit|SPU_init|`int(*)(void)`|plugin export |
|0x8A804C|4|SPUsetPitch|SPU_setPitch|`void(*)(uint32_t,uint16_t)`|plugin export |
|0x8A8050|4|SPUfreeze|SPU_freeze|`int(*)(uint32_t,void*)`|`spu_freeze.c` |
|0x8A8054|4|SPUsetVolumeL|SPU_setVolumeL|`int(*)(uint16_t)`|plugin export |
|0x8A8058|4|SPUsetVolumeR|SPU_setVolumeR|`int(*)(uint16_t)`|plugin export |
|0x8A805C|4|SPUreadDMA|SPU_readDMA|`uint16_t(*)(void)`|plugin export |
|0x8A8060|4|SPUabout|SPU_about|`void(*)(void)`|plugin export |
|0x8A8064|4|SPUshutdown|SPU_shutdown|`int(*)(void)`|`spu_destroy.c:loc_40B95E` |
|0x8A8068|0x18|—|pad|uint8_t[0x18]|to dword_8A8080 |
|0x8A8080|4|dword_8A8080|spu_dma_state|uint32_t|`spu_dma` (not a callback) |
|0x8A8084|0x400|word_8A8084|spu_reg_shadow[0x200]|uint16_t[0x200]|SPU register shadow (SPU-core scope, listed for the gap arithmetic: 0x8A8084+0x400 = 0x8A8484 ✔) |
|0x8A8484|1|spu_need_to_be_closed|spu_need_to_be_closed|uint8_t|`spu_load_plugin`/`spu_destroy` |
|0x8A8488|4|— (`db ?`×4)|pad|uint8_t[4]|alignment to 0x8A848C |
|0x8A848C|4|SPUwriteDMA|SPU_writeDMA|`void(*)(uint16_t)`|`spu_dma.c:AE` |
|0x8A8490|4|SPUsetAddr|SPU_setAddr|`void(*)(uint32_t,uint32_t)`|`spu_write_register.c:107` |
|0x8A8494|4|SPUreadDMAMem|SPU_readDMAMem|`void(*)(uint16_t*,int)`|`spu_dma.c:116` |
|0x8A8498|4|SPUputOne|SPU_putOne|`void(*)(uint32_t,uint32_t)`|`spu_dma.c:E4` |
|0x8A849C|4|SPUgetOne|SPU_getOne|`uint32_t(*)(uint32_t)`|`spu_dma.c:177` |
|0x8A84A0|4|SPUreadRegister|SPU_readRegister|`uint16_t(*)(uint32_t)`|`spu_read_register.c:2D` |
|0x8A84A4|4|SPUopen|SPU_open|`int(*)(HWND)`|`spu_open.c` |

## Block: D5_CDR_PLUGIN_REGISTRY  @0x5053F0 size=0x148 (scattered) + @0x50A080 size=0x20

evidence: `decompiled\ext_cdrom_load_plugin.c` (writes every slot), readers
`ext_CDR_read.c`, `ext_CDRplay.c`, `ext_CDRstop.c`, `ext_cdrom_deinit.c`, `ext_CDR_get_first_last_track.c`,
`iso_load.c`, `iso_read_data.c`, `cdrom_fake_*.c`, raw dumps.

| abs | size | ida symbol | proposed field name | C type | evidence |
|-----|------|-----------|---------------------|--------|----------|
|0x5053F0|4|CDRgetTD|CDR_getTD|`int(*)(uint8_t,uint8_t,uint8_t*)`|`ext_cdrom_load_plugin` |
|0x5053F4|4|CDRplay|CDR_play|`int(*)(uint8_t*)`|`ext_CDRplay.c:A` |
|0x5053F8|4|CDRgetTN|CDR_getTN|`int(*)(uint8_t*)`|`ext_cdrom_load_plugin+188` |
|0x5053FC|4|CDRopen|CDR_open|`int(*)(void)`|`ext_cdrom_load_plugin+153` |
|0x505400|4|dword_505400|iso_FILE|FILE*|`iso_load.c:201`, `iso_read_data.c:36` (not a callback) |
|0x505404|4|CDRconfigure|CDR_configure|`int(*)(void)`|plugin export |
|0x505408|0x18|—|pad|uint8_t[0x18]|to `cdrom_fake_filename` |
|0x505420|0x100|cdrom_fake_filename|cdrom_fake_filename|char[0x100]|CLI `-cdromfake` path (`parse_command_line_options.c:459,508`) |
|0x505520|4|CDRgetBufferSub|CDR_getBufferSub|`uint8_t*(*)(void)`|plugin export |
|0x505524|4|track_info_buffer|track_info_buffer|uint32_t|CDR bookkeeping |
|0x505528|4|current_position_msf|current_position_msf|uint32_t|CDR bookkeeping |
|0x50552C|2|current_position_low|current_position_low|uint16_t|CDR bookkeeping |
|0x50552E|2|—|pad|uint8_t[2]|`align 10h` at 0x50552E |
|0x505530|4|CDRgetBuffer|CDR_getBuffer|`uint8_t*(*)(void)`|`ext_CDR_read.c:10C` |
|0x505534|4|CDRclose|CDR_close|`int(*)(void)`|`ext_cdrom_deinit.c:21` |
|0x505538|7|—|pad|uint8_t[7]|to track_msf_table |
|0x50553F|…|track_msf_table/minutes/seconds/sectors, first_last_tracks, track_*_table[0x139]|CDR track tables|—|CDR-core scope, listed for gap arithmetic only |
|0x50A080|4|CDRreadTrack|CDR_readTrack|`int(*)(uint8_t*)`|`ext_CDR_read.c:106` |
|0x50A084|4|FileHandle|cdrom_FileHandle|FILE*|`cdrom_fake_create_file.c:32` |
|0x50A088|4|CDRinit|CDR_init|`int(*)(void)`|plugin export |
|0x50A08C|4|CDRshutdown|CDR_shutdown|`int(*)(void)`|`ext_cdrom_deinit.c:loc_43073C` |
|0x50A090|2|byte_50A090, byte_50A091|cdrom_fake_flags|uint8_t[2]|`cdrom_fake_*` |
|0x50A092|2|—|pad|uint8_t[2]|`align 4` |
|0x50A094|4|CDRtest|CDR_test|`int(*)(void)`|plugin export |
|0x50A098|4|dword_50A098|iso_FILE2|FILE*|`iso_load.c:28` |
|0x50A09C|4|CDRstop|CDR_stop|`int(*)(void)`|`ext_CDRstop.c:9` |
|0x50A0A0|0x100|bin_iso_file|bin_iso_file|char[0x100]|ISO path (`main_window_callback.c:126`, CLI) |

## Block: D6_NET_PLUGIN_REGISTRY  @0x50A1A8 size=0x50

evidence: `decompiled\net_load_plugin.c:23-52` (own `GetProcAddress` per slot), readers
`net_close.c`, `net_open.c`, `net_fill_input.c`, `net_netplay_handler.c`, `net_pause.c`, `net_resume.c`.

| off | abs | size | ida symbol | proposed field name | C type | evidence |
|-----|-----|------|-----------|---------------------|--------|----------|
|0x000|0x50A1A8|4|NETshutdown|NET_shutdown|`int(*)(void)`|`net_close.c:42` |
|0x004|0x50A1AC|4|NETopen|NET_open|`int(*)(HWND)`|`net_open.c:1C` |
|0x008|0x50A1B0|4|NETpadState|NET_padState|`int(*)(void*,int)`|`net_fill_input.c:E0` |
|0x00C|0x50A1B4|4|NETtransferData|NET_transferData|`int(*)(void*,int,int)`|`net_netplay_handler.c:1E7` |
|0x010|0x50A1B8|8|—|pad|uint8_t[8]|unnamed between 0x50A1B8 and dword_50A1C0 |
|0x018|0x50A1C0|4|dword_50A1C0|net_input_state|uint32_t|`net_fill_input.c:98,D0` (not a callback) |
|0x01C|0x50A1C4|7|byte_50A1C4..byte_50A1CA|net_input_bytes|uint8_t[7]|`net_fill_input.c:9E..BC` |
|0x023|0x50A1CB|5|— (align 10h)|pad|uint8_t[5]|to 0x50A1D0 |
|0x028|0x50A1D0|4|dword_50A1D0|net_input_state2|uint32_t|`net_fill_input.c:92,CA` |
|0x02C|0x50A1D4|4|byte_50A1D4..byte_50A1D7|net_input_bytes2|uint8_t[4]|`net_fill_input.c:27,105` |
|0x030|0x50A1D8|4|dword_50A1D8|net_input_state3|uint32_t|`net_fill_input.c:57,12B` |
|0x034|0x50A1DC|4|NETresume|NET_resume|`int(*)(void)`|`net_resume.c:18` |
|0x038|0x50A1E0|4|dword_50A1E0|net_reset_state|uint32_t|`net_netplay_handler.c:20,1ED` |
|0x03C|0x50A1E4|4|NETcompareData|NET_compareData|`int(*)(void*,int)`|`net_netplay_handler.c:25` |
|0x040|0x50A1E8|4|NETqueryPlayer|NET_queryPlayer|`int(*)(void)`|`net_netplay_handler.c:13` |
|0x044|0x50A1EC|4|NETclose|NET_close|`int(*)(void)`|`net_close.c:28` |
|0x048|0x50A1F0|4|NETpause|NET_pause|`int(*)(void)`|`net_pause.c:12` |
|0x04C|0x50A1F4|4|NETinit|NET_init|`int(*)(void)`|`net_load_plugin.c:54` |

(0x50A1F8-0x50A1FF = unnamed alignment; 0x50A200 `byte_50A200`, 0x50A201 `byte_50A201[0x41F]`,
0x50A620-0x50A62B = netplay buffers outside the registry.)

## Block: C1_PLUGIN_MODULE_HANDLES  @0x4FD98C size=0x24 (interleaved)

evidence: `gpu_load_plugin.c:13,16`, `gpu_destroy.c:4`, `gpu_close.c:5`, `spu_load_plugin.c:56`,
`ext_cdrom_load_plugin`, `net_load_plugin.c:20`, `epsxe_main_loop_runner.c`, `cont_process_input.c:197-208`.

| off | abs | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|-----|------|-----------|---------------------|--------|--------------------|
|0x000|0x4FD98C|4|hOutputWnd|hOutputWnd|HWND|`gpu_create_output_window.c:19`, `save_load_state.c:24` |
|0x004|0x4FD990|4|hGpuModule|hGpuModule|HMODULE|`gpu_load_plugin.c:13` |
|0x008|0x4FD994|1|gpu_closed|gpu_closed|uint8_t|1 = plugin closed (`gpu_load_plugin.c:16`) |
|0x009|0x4FD995|1|use_performance_counters|use_performance_counters|uint8_t|CLI `-perfcounter`; `gpu_init_performance_counter.c:7` |
|0x00A|0x4FD996|2|—|pad|uint8_t[2]|`align 4` |
|0x00C|0x4FD998|4|hNetModule|hNetModule|HMODULE|`net_load_plugin.c:20` |
|0x010|0x4FD99C|4|network_enabled|network_enabled|uint32_t|set when NetPlugin != "DISABLED"; `cont_process_input.c:35,83,198` |
|0x014|0x4FD9A0|4|dword_4FD9A0|net_reset_pending|uint32_t|written `cont_process_input:loc_42D780`, `+4BE` |
|0x018|0x4FD9A4|8|— (align 8)|pad|uint8_t[8]| |
|0x024|0x4FD9B0|4|hCdrModule|hCdrModule|HMODULE|`ext_cdrom_load_plugin` |

`hSpuModule` @0x45B8EC (4) and `spu_need_to_be_closed` @0x8A8484 (1) sit in other regions
(see C2 / D4).

## Block: C2_MAIN_WINDOW_HANDLES  @0x45B8CC size=0x24

evidence: `create_main_window.c:6-35`, `main_window_callback.c:36-49,549-556`,
`register_win_class.c:11-14`, `open_file_dialog` (uses `g_hWnd`), `save_load_state.c:24-35`,
`spu_load_plugin.c:56`, `gpu_load_plugin.c`, `setup_wizard_init.c:14`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | byte_45B8CC | build_tag | char[4] | all-zero 4-byte string used as the `%s` version suffix in `dbg_print`/`print_version.c:4`; IDA also uses it as the *constant 0* (`setup_wizard_init.c:14` `FileName[0] = byte_45B8CC`) — a zero-move artifact |
|0x004|  4   | gpu_freeze_counter | gpu_freeze_counter | uint8_t (+3 pad) | IDA `dd 0`, but only `LOBYTE` is used: `gpu_freeze_with_counter.c:4` (`(x+1)%5`), `get/set_gpu_freeze_counter.c`; savestate slot index 0..4 |
|0x008|  4   | g_hWnd | g_hWnd | HWND | main GUI window (`create_main_window.c:25`) |
|0x00C|  4   | dword_45B8D8 | hBitmapTitle | HBITMAP | `LoadBitmapA(g_hInstance,0x8C)` (`create_main_window.c:10`), blitted in WM_PAINT |
|0x010|  4   | h | hBitmapLogo | HBITMAP | `LoadBitmapA(g_hInstance,0x8E)` (`create_main_window.c:11`) |
|0x014|  1   | setup_wizard_required | setup_wizard_required | uint8_t | set by `cfg_load_settings.c:197,209`; consumed `main_window_callback.c:571-573` |
|0x018|  4   | dword_45B8E4 | plugin_count | uint32_t | entry count shared by all 4 plugin/bios list dialogs and reset by each (see D2) |
|0x01C|  1   | byte_45B8E8 | shift_down | uint8_t | VK_SHIFT state from WM_KEYDOWN/UP; forces `fastboot = 0` when starting a game (`main_window_callback.c:42,62`) |
|0x020|  4   | hSpuModule | hSpuModule | HMODULE | `spu_load_plugin.c:56` |

## Block: C3_UI_DIALOG_IDS_AND_STATE_MENU  @0x44DD19 size=0x33

evidence: `main_window_callback.c:174-181,290-299,315-333,353-367`, `controller_set_joypad.c:19,28`,
`controller_set_keyboard.c:19,E4`, `controller_setup_callback.c:70E,745`,
`setup_wizard_*`, raw dump of 0x44DD00-0x44DE00.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  1   | g_bDisableMouse | g_bDisableMouse | uint8_t | GUI disable flag (menu enable, cursor) |
|0x001|  1   | pad_number_menu_selection | pad_number_menu_selection | uint8_t | 1..4 = which controller the dialog edits |
|0x003|0x20  | word_44DD1C (`dw 40Ah,40Ch,409h,...` + `dw 407h,411h,410h,40Fh,40Eh,416h,41Ah`) | pad_button_dialog_ids[16] | uint16_t[16] | `controller_set_keyboard.c:19,E4`; 16 dialog-item ids (addr_map reports size 18 because it counts only the first `dw` line — see trap #2) |
|0x023|  2   | nIDDlgItem | nIDDlgItem | uint16_t | `controller_set_joypad.c:19` (0x41C) |
|0x025|  6   | — (`db 1Bh,04,1Dh,04,1Eh,04`) | pad_axis_dialog_ids | uint8_t[6] | 3 × (id,4) pairs, raw dump |
|0x02B|  1   | edit_button_id | edit_button_id | uint8_t | `controller_setup_callback.c:70E` |
|0x02F|  4   | setup_wizard_step | setup_wizard_step | uint32_t | wizard state machine 0..8 (`setup_wizard_callback.c:10-43`), init `-1` |

## Block: C4_SAVE_STATE_UI  @0x44DF24 etc. (scattered)

evidence: `main_window_callback.c:251-279` (menu commands 40030-40039 set 10..14 / 0..4),
`main_window_callback.c:212-213,517-536` (`check_state_exists(0..4)`),
`decompiled\save_load_state.c:8,44-63`, `sstates.c`/`state_save.c:9`, `state_load.c:15-23`,
`src\sstates.c:20-127`.

| abs | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x44DF24|4|dword_44DF24|state_slot_command|uint32_t|init 0xFFFFFFFF; 0..4 = load slot, 10..14 = save slot, 255 = abort (`save_load_state.c:8,44-63`). The decompiler renders it as `*(_DWORD*)dword_44DF24` (array type) — semantically a plain int |
|0x44C0AC|1|save_state_ver|save_state_ver|uint8_t|init 0xFF; written as the 2-byte version at file offset +5 of the "ePSXe" header (`state_save.c:16-19`), read back for `cdr_unfreeze_new`/`mdec_unfreeze` selection (`state_load.c:38-46`) |
|0x4F7594|4|dword_4F7594|state_io_suspend|uint32_t|1 = savestate I/O in progress (mutes SPU updates) — `save_load_state.c:10,43` |
|0x8B3D80|0x400|default_filename|default_filename|char[0x400]|state file base name; `sprintf("sstates\\%s.%03d", default_filename, slot)` (`state_save.c:9`, `state_load.c:17`, `check_state_exists.c`) |
|0x8B5180|0x400|state_file_from_cmdline|state_file_from_cmdline|char[0x400]|"-state" CLI override; `"NULL"` when unused (`WinMain.c:44`, `state_load.c:15-22`) |
|0x8B55A0|0x400|cheat_file_from_cmdline|cheat_file_from_cmdline|char[0x400]|"-cheat" CLI (`WinMain.c:61`) |
|—|?|gpu_freeze_counter|see C2 @0x45B8D0|uint8_t|selected slot 0..4 for both save & load |
|—|?|screen_pic_display_counter|screenshots shown counter|int|`cont_process_input.c:53-58` (150 after slot switch); **address not present in data.txt** → see Unknowns |

## Block: C5_EMULATOR_STARTUP_FLAGS (scattered, from WinMain + CLI)

evidence: `decompiled\WinMain.c:40-63`, `decompiled\parse_command_line_options.c`,
`cfg_load_settings.c`, `cfg_save_settings.c`, `epsxe_main_loop_runner.c`.

| abs | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x44B030|1|fastboot|fastboot|uint8_t|init 1; skip BIOS shell (`epsxe_main_loop_runner.c:46-47`); cleared by Shift during game start |
|0x44B031|1|create_window_flag|create_window_flag|uint8_t|init 1; 0 = headless/no GUI (`epsxe_main_loop_runner.c:4`) |
|0x44DD19|1|g_bDisableMouse|g_bDisableMouse|uint8_t|see C3 |
|0x44F71C|1|sound_enabled|sound_enabled|uint8_t|init 1; selects `SPUCORE` backend (`plugin.c:40`) |
|0x4F75A8|1|sound_use_xa|sound_use_xa|uint8_t|config "SoundXA" |
|0x456D7C|1|sound_use_cdda|sound_use_cdda|uint8_t|init 1; config "SoundCDDA" |
|0x45744C|1|ppf_enabled|ppf_enabled|uint8_t|PPF auto-patch toggle (`main_window_callback.c:294`) |
|0x4F8318|1|gtrace|gtrace|uint8_t|CLI trace flag |
|0x4F831D|1|byte_4F831D|pslib_flag|uint8_t|CLI `-pslib` |
|0x4FC4E5|1|adjust_timing|adjust_timing|uint8_t|see B3 |
|0x4FD850|4|mdec_disable|mdec_disable|uint32_t|config "Version" defaulting |
|0x4FD860|1|parasite_eve_cheat|parasite_eve_cheat|uint8_t|CLI cheat toggle |
|0x4FD880|1|nocdstatus|nocdstatus|uint8_t|CLI |
|0x4FD881|1|byte_4FD881|nocdstatus2|uint8_t|CLI |
|0x4FD8DC|4|point_device_enabled|point_device_enabled|uint32_t|derived from `controller_port_modes` (`cfg_load_settings.c:226-233`) |
|0x4FD8E4/8E8/8EC|4 each|dword_4FD8E4/8E8/8EC|analog_mode_flags[3]|uint32_t|"GamepadSubType" |
|0x4FD8F8|1|multitap_1|multitap_1|uint8_t|multitap enable (menu 40054) |
|0x4FD9B4|1|extsubchanhle|extsubchanhle|uint8_t|CLI `-extsubchanhle` |
|0x4557A8|1|byte_4557A8|compat_flag_4557A8|uint8_t|init 1; CLI |
|0x455FA1|1|nocd|nocd|uint8_t|init from menu; `main_window_callback.c:63` |
|0x455FA2|1|xa_read_enable|xa_read_enable|uint8_t|CLI |
|0x455FA3|1|ignore_cmd|ignore_cmd|uint8_t|CLI |
|0x455FA4|1|cd_inc|cd_inc|uint8_t|CLI |
|0x455FA5|1|report_mode_enabled|report_mode_enabled|uint8_t|CLI `-report` |
|0x455FA8|4|word_455FA8|nocd_overwrite|uint16_t (+2 pad)|CLI `-nocdoverwrite` (only LOBYTE written) |
|0x456FB1|1|use_subchannel|use_subchannel|uint8_t|init 1; CLI `-subchan`/`-nosubchan` |
|0x456FA4/A8/AC|4 each|cdrom_haid/target/lun|cdrom_haid/target/lun|uint32_t|W9X ASPI config (init -1) |
|0x45B8C8|1|forcespu|forcespu|uint8_t|CLI/`-forcespu` |
|0x45B8C9|1|old_timing|old_timing|uint8_t|CLI |
|0x45B8CA|1|noauto|noauto|uint8_t|CLI |
|0x50C378|4|forcepad|forcepad|uint32_t|see B6 |
|0x50C384|4|country_setting|country_setting|uint32_t|see B6 |
|0x50C388|4|version_setting|version_setting|uint32_t|see B6 |

(Addresses are absolute; duplicates of one name in this table do not occur — each row is a distinct object.)

## Block: C6_CONSOLE_AND_PERFORMANCE  @0x4FF9F0 size=0x08, @0x4FFC1C size=0x10

evidence: `alloc_console.c:22`, `dbg_print_no_flush.c:24,44`, `reopen_console_log.c`,
`set_console_log_flush_pending.c`, `check_and_clear_console_log_flush_pending.c`, `dump_log.c:28`,
`ui_error.c:25-43`, `gpu_init_performance_counter.c`, `gpu_frame_update.c`.

| abs | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x4FF9F0|1|console_log_flush_pending|console_log_flush_pending|uint8_t|console re-open/flush scheduling |
|0x4FF9F1|1|console_allocated|console_allocated|uint8_t|"Logswindow" config; toggled by menu 40051 |
|0x4FF9F2|1|byte_4FF9F2|console_log_dirty|uint8_t|`reopen_console_log`, `dump_log:28` |
|0x4FF9F3|1|—|pad|uint8_t|`align 4` |
|0x4FF9F4|4|console_log_handle|console_log_handle|FILE*|log file handle (read in many modules) |
|0x4FFC1C|4|hConsoleOutput|hConsoleOutput|HANDLE|`alloc_console.c:22` |
|0x4FFC20|4|last_tick_count|last_tick_count|uint32_t|`get_tick_count.c:6` |
|0x4FFC24|4|ppf_sector_lists|ppf_sector_lists|void*|PPF scope |
|0x4FFC28|4|ppf_file_data|ppf_file_data|char*|PPF scope |
|0x458A00|?|console_out_file|console_out_file|FILE|`__initstdio`-style FILE object, `ui_error.c:29`; IDA gives no size (gap 11976) → real size = `sizeof(FILE)` (unknown from these dumps) |
|0x50AE68|4|dword_50AE68|error_log_FILE|FILE*|`ui_error.c:42` |
|0x50AA30/48, 0x50AB70, 0x50AE58, 0x4FD995|—|Frequency, gpu_performance_counter, PerformanceCount, gpu_performance_threshold, use_performance_counters|performance counters|—|see R_GPU_INPUT / C1 |

## Block: C7_BIOS_DESCRIPTOR_TABLE  @0x44DD4C size=0x1D4

evidence: `setup_wizard_search_bios.c:99-112`, `calc_bios_checksum.c`, `loader_check_bios_file_exists.c`,
`src\bios_descr.h`, raw dump 0x44DD00-0x44DF30.

| off | abs | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|-----|------|-----------|---------------------|--------|--------------------|
|0x000|0x44DD4C|0x24|debug_bios|debug_bios|BIOS_DESCR|`{uint32_t crc; char name[32];}`; `.crc` is (mis)used as the *loop count* of retail BIOSes in `setup_wizard_search_bios.c:99-109` (value 0x0D = 13 > the 12 real entries) |
|0x024|0x44DD70|0x1B0|retail_bioses + 11 anonymous entries|retail_bioses[12]|BIOS_DESCR[12]|entries at 0x44DD70, 0x44DD94, 0x44DDB8, 0x44DDDC, 0x44DE00, 0x44DE24, 0x44DE48, 0x44DE6C, 0x44DE90, 0x44DEB4, 0x44DED8, 0x44DEFC — stride 0x24 = 36 ✔ (`36*v8 + 4513104` in `setup_wizard_search_bios.c:112`, 4513104 = 0x44DD70); table ends at 0x44DF20 |

(0x44DF20-0x44DF23 = 4 unnamed bytes with no xrefs; 0x44DF24 = `dword_44DF24`, see C4.)

## Proposed packed C structs

```c
/* ---------- A: GPU plugin interface (EXE side) ----------
 * NOT one struct: every pointer below is a separate global (own absolute
 * GetProcAddress store).  Declared here as one logical "registry" only. */
typedef struct {           /* individual externs, addresses in R_GPU_INPUT */
    long  (*GPU_init)(void);
    long  (*GPU_shutdown)(void);
    long  (*GPU_open)(HWND);
    long  (*GPU_close)(void);
    long  (*GPU_configure)(void);
    void  (*GPU_about)(void);
    long  (*GPU_test)(void);
    void  (*GPU_writeData)(uint32_t);
    void  (*GPU_writeStatus)(uint32_t);
    uint32_t (*GPU_readData)(void);
    uint32_t (*GPU_readStatus)(void);
    long  (*GPU_dmaChain)(uint32_t *ram, uint32_t addr);
    long  (*GPU_getMode)(void);
    long  (*GPU_setMode)(uint32_t);
    void  (*GPU_updateLace)(void);
    void  (*GPU_makeSnapshot)(void);
    void  (*GPU_writeDataMem)(uint32_t *, int);
    void  (*GPU_readDataMem)(uint32_t *, int);
    long  (*GPU_displayFlags)(uint32_t);
    long  (*GPU_freeze)(uint32_t mode, GPUFreeze_t *buf);
    long  (*GPU_getScreenPic)(unsigned char *);
    long  (*GPU_showScreenPic)(unsigned char *);
    void  (*GPU_cursor)(int, int, int);
    void  (*GPU_clearDynarec)(void (*cb)(void));
} GPU_If;                  /* logical only: sizeof() is meaningless */

/* ---------- GPU savestate payload (heap, plugin-owned) ---------- */
#pragma pack(push,1)
typedef struct {
    uint32_t ulFreezeVersion;      /* 0x00000 : emulator writes 1        */
    uint32_t ulStatus;             /* 0x00004                            */
    uint32_t ulControl[256];       /* 0x00008 .. 0x00407                 */
    uint16_t psxVRam[1024*512];    /* 0x00408 .. 0x100407  (1 MB)        */
} GPUFreeze_t;                     /* == 0x100408                        */
#pragma pack(pop)

/* ---------- B: dynarec ---------- */
typedef struct {                   /* @0x5164C0, 0x10 bytes */
    uint8_t  *recomp_buffer;       /* 0x000 : 2 MB code cache (+64 align) */
    uint32_t *recomp_code_base;    /* 0x004 : 0xA0000 entries             */
    uint32_t *recomp_metadata;     /* 0x008 : 0xA0000 entries             */
    uint8_t  *patch_offset_ptr;    /* 0x00C : codegen scratch             */
} DynarecCache;

typedef struct {                   /* @0x4FC4E0, 0x10 bytes */
    uint8_t  *code_ptr;            /* 0x000 */
    uint8_t   dynarec_clear_needed;/* 0x004 */
    uint8_t   adjust_timing;       /* 0x005 */
    uint8_t   cd_extra_setting;    /* 0x006 */
    uint8_t   pad_007[5];          /* 0x007 */
    uint32_t  spu_async_tick;      /* 0x00C */
} DynarecControl;

typedef struct {                   /* @0x50BFD0, 3 x 0x10 bytes */
    uint32_t value;                /* counter                                   */
    uint32_t mode;                 /*   bit0x100 = per-cycle, 0x50 = IRQ enable */
    uint32_t target;               /*   target register (named only for timer 0)*/
    uint32_t compare;              /*   IRQ threshold                          */
} RcntTimer;
/* RcntTimer rcnt[3];   @0x50BFD0 (timer0 also has IDA name dword_50BFD8 for .target) */

typedef struct {                   /* @0x50BFD0 .. @0x50BFFF, 0x30 bytes */
    RcntTimer rcnt0;               /* 0x000 */
    RcntTimer rcnt1;               /* 0x010 : .target unnamed in the dump */
    RcntTimer rcnt2;               /* 0x020 : xenogears trick             */
} RcntTimers;

typedef struct {                   /* @0x50C260, 0x80 bytes (CPU contents OOS) */
    uint32_t *reg_pc;              /* 0x000 pointer into the CPU reg block    */
    uint32_t  cpu_LO;              /* 0x004 */
    uint32_t  cpu_HI;              /* 0x008 */
    uint32_t  cpu_opcode;          /* 0x00C */
    uint32_t  hw_update_counter;   /* 0x010 bit31 = "skip hw update"          */
    uint32_t  cop0_regs[12];       /* 0x014 .. 0x043 (incl. dword_50C280[9])  */
    uint32_t  cache_ctl[3];        /* 0x044 dword_50C2A4/A8/AC                */
    uint8_t   pad_050[4];          /* 0x050 */
    uint32_t  shadow_50C2B4[11];   /* 0x054 .. 0x07F (44 bytes)               */
} PsxCoreShadow;                   /* end == 0x50C2E0 = cpu_gpr[32]           */

typedef struct {                   /* @0x50C360, 0x2C bytes */
    uint32_t frame_counter;        /* 0x000 */
    uint32_t scanline_counter;     /* 0x004 */
    uint8_t  pad_008[4];           /* 0x008 */
    uint32_t dynarec_enabled;      /* 0x00C */
    uint32_t unknown_50C370;       /* 0x010 write-only, meaning unknown       */
    uint32_t unknown_timing_value; /* 0x014 */
    uint32_t forcepad;             /* 0x018 */
    uint32_t loaded_file_type;     /* 0x01C */
    uint32_t reset_flag;           /* 0x020 */
    uint32_t country_setting;      /* 0x024 (only low byte used)              */
    uint32_t version_setting;      /* 0x028 */
} EmuFrameState;

typedef struct {                   /* @0x4558BC, template block (see B2) */
    uint8_t  tmpl[8][16];          /* 0x000 x86 templates (last two ragged)   */
    uint32_t video_scanlines;      /* 0x080 */
    uint32_t cpu_speed_scale;      /* 0x084 */
    uint8_t  xenogears_trick_enabled;/* 0x088 */
    uint8_t  compat_level;         /* 0x089 byte_455945 */
    uint8_t  cpu_overclock_setting;/* 0x08A */
    uint8_t  pad_08B;              /* 0x08B */
    uint8_t  jit_prologue_tmpl[0x3C];/* 0x08C byte_455948 (+5 patched dwords) */
    uint16_t jit_tmpl_word;        /* 0x0C8 */
    uint8_t  jit_tmpl_byte;        /* 0x0CA */
    uint8_t  pad_0CB;              /* 0x0CB */
} DynarecTemplates;

/* ---------- D: plugin dispatch / name blocks ---------- */
typedef struct {                   /* @0x4FC484, 0x5C bytes */
    int (*spu_dma)(void);
    int (*spu_read_register)(uint32_t);
    int (*spu_write_register)(uint32_t, uint16_t);
    int (*spu_init)(void);
    int (*spu_destroy)(void);
    int (*spu_play_adpcm)(void *);
    int (*spu_set_adpcm_flag)(void);
    int (*spu_update)(void);
    int (*spu_freeze)(const char *, void *);
    int (*spu_unfreeze)(const char *, void *);
    int (*spu_async_update)(int);
    int (*cdrom_init)(void);
    int (*cdrom_deinit)(int);
    int (*cdrom_get_first_last_TN)(int *, int *);
    int (*cdrom_track_to_msf)(int, int, int, int);
    int (*cdrom_read_data)(int, int, int, int);
    int (*cdrom_play_cdda)(int, int, int);
    int (*cdrom_stop)(void);
    int (*cdrom_reset)(void);
    int (*cdrom_unused)(void);
    int (*cdrom_lba_to_msf)(int, int, int, int, int, int);
    int (*cdrom_verify_sub)(int, int, int, int);
    int (*cdrom_subchannel_read)(void);
} InternalBackendTable;            /* 11*4 + 12*4 = 0x5C ✔ */

typedef struct {                   /* plugin selector dialogs: 0x8A84C0 .. 0x8B1540, 0x9080 bytes */
    char selected_video[0x400];    /* 0x0000 */
    char selected_spu  [0x400];    /* 0x0400 */
    char selected_cdrom[0x400];    /* 0x0800 */
    char selected_bios [0x080];    /* 0x0C00 */
    uint8_t pad_0C80[0x40];        /* 0x0C80..0x0CBF (byte_8A9140 alias region) */
    uint8_t pad_0CC0[0x340];       /* 0x0CC0..0x0FFF: unnamed */
    uint8_t cdrom_test_done;       /* 0x0D80 */
    uint8_t pad_0D81[3];
    int   (*PSEgetLibVersion)(int);/* 0x0D84 */
    uint8_t pad_0D88[0x18];        /* 0x0D88..0x0D9F */
    MSG   msg_pump;                /* 0x0DA0 (28 bytes) -> 0x0DBC */
    void (*tmp_GPUabout)(void);    /* 0x0DBC */
    uint8_t pad_0DC0[0x20];        /* 0x0DC0 (byte_8A9500) */
    int   (*PSEgetLibType)(void);  /* 0x0DE0 */
    uint8_t pad_0DE4[0x1C];        /* 0x0DE4..0x0DFF */
    char  plugin_name_list[32][0x400]; /* 0x0E00 .. 0x8DFF (0x8000, 32 entries) */
} PluginSelectorState;             /* sizeof == 0x9080 */

typedef struct {                   /* @0x45B8CC, 0x24 bytes */
    char     build_tag[4];         /* 0x000 (empty)                            */
    uint8_t  gpu_freeze_counter;   /* 0x004 (uint32_t slot in IDA)             */
    uint8_t  pad_005[3];
    HWND     g_hWnd;               /* 0x008 */
    HBITMAP  hBitmapTitle;         /* 0x00C dword_45B8D8 */
    HBITMAP  hBitmapLogo;          /* 0x010 h */
    uint8_t  setup_wizard_required;/* 0x014 */
    uint8_t  pad_015[3];
    uint32_t plugin_count;         /* 0x018 dword_45B8E4 */
    uint8_t  shift_down;           /* 0x01C byte_45B8E8 */
    uint8_t  pad_01D[3];
    HMODULE  hSpuModule;           /* 0x020 */
} MainWindowState;

typedef struct {                   /* @0x4FD98C, 0x24 bytes */
    HWND     hOutputWnd;           /* 0x000 */
    HMODULE  hGpuModule;           /* 0x004 */
    uint8_t  gpu_closed;           /* 0x008 */
    uint8_t  use_performance_counters; /* 0x009 */
    uint8_t  pad_00A[2];
    HMODULE  hNetModule;           /* 0x00C */
    uint32_t network_enabled;      /* 0x010 */
    uint32_t net_reset_pending;    /* 0x014 dword_4FD9A0 */
    uint8_t  pad_018[8];
    HMODULE  hCdrModule;           /* 0x024 */
} PluginModules;
```

## Unknown / padding fields

| address | bytes | what IDA shows | status |
|---|---|---|---|
|0x50AA44|4|`align 8`|pad before LARGE_INTEGER|
|0x50AA54|0x0C|`align 10h`|pad before gpu_keyboard_state|
|0x50AA7B/91/92/93/94/AAD0…AAD7|—|named bytes|**not independent**: indices of `gpu_keyboard_state[256]`|
|0x50AB6C|4|unnamed|pad before PerformanceCount|
|0x50AB78|8|unnamed|pad before MSG g_msg|
|0x50ABA8|0x18|unnamed|pad before g_KeyboardStatePrev|
|0x50ABE0/0x50AC00/0x50AC20|0x20/0x20/0xA0|named byte runs|**not independent**: sub-ranges of `g_KeyboardStatePrev[256]` (indices 0x20 / 0x40 / 0x60..0xFF)|
|0x50ACC0…0x50AD3F|0x80|named byte runs|input/DI axis state (not GPU); exact field split needs the input agent|
|0x50AD40…0x50ADC0|0x80|named byte runs|input/DI joystick button state (not GPU)|
|0x50ADE4|0x1C|unnamed|pad before g_KeyboardState|
|0x50AE10|0x30|`align 40h`|pad|
|0x50AE54|4|`align 8`|pad|
|0x50AE6C|0x14|`align 20h`|pad (region end 0x50AE80)|
|0x4FC4E7|5|`db ?`×5|pad inside DynarecControl|
|0x50BFE8/0x50BFF8|4/4|`db ?`×4|**unnamed timer target words** for rcnt1/rcnt2 — real field, no IDA name|
|0x50C2B0|4|`db ?`×4|pad|
|0x50C368|4|`db ?`×4|pad before dynarec_enabled|
|0x50C38C|0x54|`unused_arr db 54h dup(?)`|unnamed trailing region up to byte_50C3E0|
|0x50A1B8|8|unnamed|pad inside NET registry|
|0x50A1CB|5|`align 10h`|pad|
|0x505408|0x18|unnamed|pad|
|0x50552E|2|`align 10h`|pad|
|0x505538|7|unnamed|pad before track tables|
|0x8A84B4|0xC|unnamed|pad before byte_8A84C0|
|0x8A94C8|0x18|unnamed|pad between PSEgetLibVersion and stru_8A94E0|
|0x8A9500|0x20|byte_8A9500|input/dialog temp, not named semantically|
|0x8A9524|0x1C|unnamed|pad before plugin_name_list|
|0x8B1554|0xC|unnamed|pad (PSEconfigure → temp_path)|
|0x8B1960|0x20|byte_8B1960|XA ADPCM state (SPU/other agent)|

## Open questions / what would resolve them

1. **The following symbols are referenced by the decompiled code but are absent from
   `data.txt`/`varlist.txt`/`addr_map.tsv`, so their addresses are `?`**:
   `ui_feedback_timer`, `save_state_request`, `load_state_request`, `increase_slot_state_request`,
   `make_snapshot_request`, `toggle_pad_mode_request`, `switch_controller_slot_request`,
   `toggle_sio_irq_request`, `toggle_xenogears_trick_request`, `netplay_reset_request`,
   `dynarec_clear_request`, `selected_slot_for_mode_switch`, `screen_pic_display_counter`,
   `keyboard_escape_pressed`, `sio_irq_assert_request`, `dynarec_active`, `error_log_file`.
   Evidence they exist as globals in the IDA DB: `decompiled\cont_process_input.c:31-143`,
   `debug.h:19`, `fatal_error_with_message_box.c:13`, `tools/undeclared_per_file.txt:54-69,127-136`.
   Likely explanation: these were **renamed in the IDA database after `data.txt` was generated**
   (data.txt still carries the old `byte_4FD984` / `word_4FD986` / `dword_4FD988` / `dword_4FD9A0` /
   `byte_50AADx` names for exactly this cont_process_input-private state, see `data.txt` xrefs
   `cont_process_input+13C/+242/+262/loc_42D780/+4BE`).
   **Resolution**: re-export `.data`/`.bss` (or the symbol table) from the current `ePSXe.exe.i64`;
   the four `0x4FD984/0x4FD986/0x4FD988/0x4FD9A0` slots are the strongest candidates for
   `keyboard_escape_pressed`(byte) / `sio…`(word) / `ui_feedback_timer`(dword) / `net…`(dword) but the
   mapping is **not** proven by the available dumps.
2. `dword_50C370` @0x50C370 — written 0 once by `WinMain+109`, never read in the recovered code:
   unknown (possibly the "dynarec_active" backup). Retype from the current IDA DB.
3. `dword_4FF9E8` @0x4FF9E8 — written only (`|= 0x2000`, `|= 0x800000` in `dynarec_compile.c:426,506`),
   no reader anywhere in the decompiled set: must be a per-block flag word; the reader was probably
   inlined or lives in a not-yet-decompiled block.
4. `dword_50BFD8` @0x50BFD8 and the unnamed 0x50BFE8/0x50BFF8 words: only readers were found for
   0x50BFD8 (`hw_reg_read_half+219`, `hw_reg_read_word+27D`) — need the writers (`irq_rcnt_write_reg`
   disassembly) to confirm they are the RCNT target registers.
5. `byte_8B2580` @0x8B2580 — write-only ("INTERNAL"): presumably `netInfo.BIOSpath`, but the netInfo
   fill code does not reference it in the recovered set.
6. Sizes that cannot be derived from these dumps: `console_out_file` @0x458A00 (IDA gives no size; it is
   a CRT `FILE`, VC6 size not recoverable here) and `debug_bios.crc`-as-count oddity in
   `setup_wizard_search_bios.c:99`.
7. No plugin GUIDs / plugin name strings exist in `.rdata`: the only GUIDs are DirectInput IIDs
   (`rdata.txt` 0x448500/0x4485D0/0x4485E0) plus the DirectInput `DIDATAFORMAT`s
   `g_JoystickDataFormat` @0x448728, `g_MouseDataFormat` @0x448740, `g_KeyboardDataFormat` @0x448758
   (each 0x18 bytes). Plugin identification is exclusively `PSEgetLibType()` (1=CDR, 2=GPU, 4=SPU,
   16=NET per `src\psemu.h:9-14`) plus `PSEgetLibName`/`PSEgetLibVersion`.
