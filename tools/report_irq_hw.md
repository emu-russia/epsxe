# ePSXe.exe (.data) — interrupt controller & hardware-register shadow layout

Scope: `int_reg` (irq_freeze image), the hw-register shadow (`byte_516600`), the DMA
channel shadow (`mdec_dma_src` image), the DMA source/pointer state and the aliased
IRQ/SIO delay globals.

Sources used (all paths relative to `C:\Work\epsxe`):

* `data.txt` (IDA .data listing, addresses + xrefs), `tools/addr_map.tsv` (symbol → address/size/xrefs).
* `decompiled\irq_*.c`, `decompiled\hw_reg_*.c`, `decompiled\mem_hw_reg_*.c`, `decompiled\mem_write_half.c`,
  `decompiled\dynarec_hw_update.c`, `decompiled\dynarec_compile.c`, `decompiled\cdr_*.c`, `decompiled\sio_*.c`,
  `decompiled\gpu_dma*.c`, `decompiled\spu_dma.c`, `decompiled\cdr_dma.c`, `decompiled\mdec_dma_in_handler.c`,
  `decompiled\select_plugins_backend.c`.
* Hand reconstructions (byte-identical to the decompiled bodies): `src\hw.c`, `src\intr.c`, `src\irq_misc.c`,
  `src\cdr.c`, `src\plugin.c`; generated globals `src\_gen\globals.c`.

Two facts that drive everything below:

1. **IDA types the interesting globals as byte arrays.** `data.txt` prints `; char int_reg[]`,
   `; char dword_4FD870[]`, `; char dword_5164D0[]`, `; char dword_566964[]`, `; char gpu_dma_channel_status[]`.
   Consequently `sym[i]` in the decompiled C is the **byte** at `sym + i`, while `*(_DWORD *)sym` is a 32-bit access.
   This is what makes `dword_5164D0[1] < 0` / `dword_5164D0[0] & 8` (byte 0 / byte 1 of the DPCR dword) and
   `int_reg[1] & 2` (byte 1 → **I_STAT** bit 9 = SPU) come out exactly right.
2. **Freeze record sizes are hard constraints**: `0x290` (irq), `4 + 4 + 0x60 + 0x10000 = 0x10068` (hw_reg).

---

## Block: PSX_INT_STATE (`int_reg`, irq_freeze()/irq_unfreeze() image)  @0x50BFC0 size=0x290
evidence: `decompiled\irq_freeze.c:10-16` (`gzwrite(a2, dword_4FD870,4)`, `...4FD874,4`, `...4FD878,4`,
`dword_50C218 = sio_transfer_timeout`, `dword_50C21C = dword_4FD868`, `dword_50C220[0] = sio_transfer_pending`,
`gzwrite(a2, int_reg, 0x290)`); `decompiled\irq_unfreeze.c:7-13` (`gzread(a2, int_reg, 656)` + the reverse
copies); base address `int_reg = 0x50BFC0` from `data.txt:3113` / `tools\addr_map.tsv:2281` (decl `dd ?`, size 4,
repr. as `char int_reg[]`); `src\intr.c:171-201` is the same function hand-reconstructed.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | int_reg @0x50BFC0 | i_stat | uint32_t | I_STAT (0x1F801070). Write: `hw_reg_write_word.c:52-62` (`*int_reg &= a2 & int_mask`), halfword variant `mem_hw_reg_write_half.c:41-48` (`*(u32)int_reg = (u16)(int_mask & a2 & *(u16)int_reg)` → only 16 bits survive). Read: `hw_reg_read_word.c:147-157`, `hw_reg_read_half.c:99-106` (`*int_reg \| forcepad`). Bits seen: 0x001 VBLANK `dynarec_hw_update.c:100-119`, 0x004 CDROM `irq_cdrom_assert_int.c:4`, 0x008 DMA `irq_dma_assert_int.c:7-11`, 0x010/0x020/0x040 TIMER0/1/2 `dynarec_hw_update.c:74/84/96`, 0x080 SIO `irq_sio_assert_int.c:4`, 0x200 SPU `dynarec_hw_update.c:38-41` |
|0x004|  4   | int_mask @0x50BFC4 | i_mask | uint32_t | I_MASK (0x1F801074). Write `hw_reg_write_word.c:63-65`, `mem_hw_reg_write_half.c:49-51`; read `hw_reg_read_word.c:158-160`, `hw_reg_read_half.c:107-109`; used by `irq_cpu_interrupt.c:7`, `dynarec_hw_update.c:17/99/104/107`, `cpu_execute.c:71/152/155` |
|0x008|  4   | dword_50BFC8 | i_dicr | uint32_t | **DICR shadow** (0x1F8010F4). `hw_reg_write_word.c:181-185` (`= a2 & 0xFFFFFF \| old & ~(a2\|0xFFFFFF)` → bits 24-31 preserved), byte write `mem_hw_reg_write_byte.c:26-28` (addr 0x1F8010F6 → bits 16-23), read `hw_reg_read_word.c:77-79`; IRQ logic `irq_dma_assert_int.c:7-11` (bit `ch+16` = enable, bit `ch+24` = flag). IDA symbol inside the block |
|0x00C|  4   | (unnamed) | pad_00C | uint8_t[4] | `data.txt:3119 align 10h`; no xref → **unknown pad** (block offset 0x00C..0x00F) |
|0x010|  4   | dword_50BFD0[0] | rcnt[0].counter | uint32_t | RCnt0 counter (0x1F801100). `dynarec_hw_update.c:65-75` (`dword_50BFD0[0] += v3`, `>= dword_50BFDC[0]`), `hw_reg_read_word.c:80-92`, `hw_reg_read_half.c:110-122`, cleared by `irq_rcnt_write_reg.c:10-19`, `irq_clear_hw_regs.c:14-20` |
|0x014|  4   | dword_50BFD4[0] | rcnt[0].mode | uint32_t | RCnt0 mode (0x1F801104). Written `irq_rcnt_write_reg.c:26` as `a2 & 0x3FF \| 0x1000`; flags used: 0x100 (clock select 512 vs `cpu_speed_scale`), 0x200 (÷8), 0x008 (limit reload), 0x050 (IRQ on overflow) — `dynarec_hw_update.c:67/73` |
|0x018|  4   | dword_50BFD8[0] | rcnt[0].target | uint32_t | RCnt0 target (0x1F801108). `irq_rcnt_write_reg.c:43`, read `hw_reg_read_word.c:96-98`, `hw_reg_read_half.c:61-65` |
|0x01C|  4   | dword_50BFDC[0] | rcnt[0].limit | uint32_t | Emulator-only wrap threshold: `= (u16)target` when mode&8 and target!=0, else 0xFFFF (`irq_rcnt_write_reg.c:27-36/44-47`); compared in `dynarec_hw_update.c:70`, `cpu_execute.c:122` |
|0x020|  4   | dword_50BFE0 (= dword_50BFD0[4]) | rcnt[1].counter | uint32_t | RCnt1 counter (0x1F801110); `dynarec_hw_update.c:76-85`, `cpu_execute.c:129-136` |
|0x024|  4   | dword_50BFE4 (= dword_50BFD4[4]) | rcnt[1].mode | uint32_t | RCnt1 mode (0x1F801114) |
|0x028|  4   | (unnamed) @0x50BFE8 = dword_50BFD8[8] | rcnt[1].target | uint32_t | RCnt1 target (0x1F801118); named only through the array arithmetic `dword_50BFD8[4*((a1>>4)&3)]` (`hw_reg_read_word.c:55-56`) → IDA shows `db` x4 |
|0x02C|  4   | dword_50BFEC (= dword_50BFDC[4]) | rcnt[1].limit | uint32_t | RCnt1 threshold; `dynarec_hw_update.c:80` |
|0x030|  4   | dword_50BFF0 (= dword_50BFD0[8]) | rcnt[2].counter | uint32_t | RCnt2 counter (0x1F801120); special path `dynarec_hw_update.c:86-98` (+ `xenogears_trick_enabled`), only updated when `(mode & 1) == 0` |
|0x034|  4   | dword_50BFF4 (= dword_50BFD4[8]) | rcnt[2].mode | uint32_t | RCnt2 mode (0x1F801124) |
|0x038|  4   | (unnamed) @0x50BFF8 = dword_50BFD8[12] | rcnt[2].target | uint32_t | RCnt2 target (0x1F801128); `hw_reg_read_word.c:52-56` |
|0x03C|  4   | dword_50BFFC (= dword_50BFDC[8]) | rcnt[2].limit | uint32_t | RCnt2 threshold; also patched by the Parasite Eve cheat (`irq_rcnt_write_reg.c:50-55` `dword_50BFFC >>= 2`) |
|0x040|  4   | dword_50C000 (= dword_50BFD0[12]) | rcnt[3].counter | uint32_t | RCnt3 = vertical-blank counter (0x1F801130); `++dword_50C000` only once per frame in `dynarec_hw_update.c:116`, `cpu_execute.c:163` |
|0x044|  4   | (unnamed) @0x50C004 = dword_50BFD4[12] | rcnt[3].mode | uint32_t | RCnt3 mode (0x1F801134); proven by `dword_50BFD4[4*((a1>>4)&3)]` with a1=0x1F801134 → base+0x30 (`hw_reg_read_word.c:59-68`); IDA has only `align 10h` here (`data.txt:3154`) |
|0x048|  4   | (unnamed) @0x50C008 = dword_50BFD8[12] | rcnt[3].target | uint32_t | RCnt3 target (0x1F801138); `hw_reg_read_word.c:53-56`, `hw_reg_read_half.c:61-65` |
|0x04C|  4   | (unnamed) @0x50C00C = dword_50BFDC[12] | rcnt[3].limit | uint32_t | RCnt3 threshold; `*(int *)((char *)dword_50BFDC + v2)`, `v2 = 16*((a1>>4)&3)` = 0x30 (`irq_rcnt_write_reg.c:24-47`) |
|0x050| 0x140 | dword_50C010 / dword_50C014 / dword_50C018 / dword_50C01C | table_a[16] | PSX_INT_TABLE_A_ENTRY[16] | **unknown** 16-entry table, 5 dwords/entry (see next block) |
|0x190| 0x0C0 | dword_50C150 / dword_50C154 / dword_50C158 | table_b[16] | PSX_INT_TABLE_B_ENTRY[16] | **unknown** 16-entry table, 3 dwords/entry (see next block) |
|0x250|  4   | dword_50C210 | spu_irq_delay | uint32_t | Pending-SPU-IRQ registration counter: `++` in `irq_spu_registered_callback.c:4`, decremented in `dynarec_hw_update.c:38-42` / `cpu_execute.c:90-94` while `(int_reg[1] & 2) == 0` — because `int_reg` is `char[]`-typed, `int_reg[1]` is **byte 1 of I_STAT**, i.e. the condition is "I_STAT bit 9 (SPU) not yet pending" (contrast with the explicit dword test `int_mask & 0x200` three lines below at `dynarec_hw_update.c:104`). Cleared in `irq_clear_hw_regs.c:28` |
|0x254|  1   | gpu_dma2_delay_counter | gpu_dma2_delay_counter | int8_t | GPU DMA2 IRQ delay; `gpu_dma2_interrupt.c:8-22` (`<=0` → assert IRQ, `-1` = idle), reset to -1 `irq_clear_hw_regs.c:29` |
|0x255|  1   | gpu_dma6_delay_counter | gpu_dma6_delay_counter | int8_t | GPU DMA6 (OTC) IRQ delay; `gpu_dma6_interrupt.c:6-18`, set to 1 in `hw_reg_write_word.c:218`, reset -1 `irq_clear_hw_regs.c:30` |
|0x256|  1   | gpu_dma2_state | gpu_dma2_state | int8_t | GPU DMA2 state machine (-2 done, 0 idle, 1 running); `gpu_dma.c:59/82/87`, `hw_reg_read_word.c:127-132`, `gpu_dma2_interrupt.c:6-16` |
|0x257|  1   | (unnamed) | pad_257 | uint8_t | `data.txt:3177 align 4` → **unknown pad** |
|0x258|  4   | dword_50C218 | sio_transfer_timeout_alias | uint32_t | **Freeze slot**, not a real register. `dword_50C218 = sio_transfer_timeout` before the gzwrite (`irq_freeze.c:13`), restored after the gzread (`irq_unfreeze.c:11`). Only xrefs are irq_freeze/irq_unfreeze (`tools\addr_map.tsv:2286`) |
|0x25C|  4   | dword_50C21C | sio_transfer_delay_alias | uint32_t | **Freeze slot** for `dword_4FD868` (`irq_freeze.c:14`, `irq_unfreeze.c:12`) |
|0x260|  4   | dword_50C220[0] | sio_transfer_pending_alias | uint32_t | **Freeze slot** for `sio_transfer_pending` (`irq_freeze.c:15`, `irq_unfreeze.c:13`) |
|0x264| 0x02C | dword_50C220[1..11] | unused_264 | uint32_t[11] | Never referenced by any function (`irq_freeze`/`irq_unfreeze` touch only `[0]`); IDA declares `dword_50C220` as `dd 10h dup(?)` = **16** dwords, i.e. 4 dwords of that declaration (`0x50C250..0x50C260`) lie **outside** this 0x290 image (see open questions) |
|**0x290**| | **end** | | | `0x50BFC0 + 0x290 = 0x50C250`; next IDA symbol is `reg_pc @0x50C260` (`data.txt:3184`) |

Arithmetic check: `0x010 + 4*0x10 (timers) = 0x050` → `+0x140 (table_a) = 0x190` → `+0x0C0 (table_b) = 0x250`
→ `+4 (0x250) = 0x254` → `+3 bytes = 0x257` → `+1 pad = 0x258` → `+0x0C = 0x264` → `+0x2C = 0x290`. ✔

### Sub-block: RCnt0..RCnt3 (root counters)  @0x50BFD0 size=0x040
evidence: four *separate* IDA symbols (`dword_50BFD0/4/8/DC`, `data.txt:3120-3130`) used as **dword arrays with a
4-element stride of 0x10 bytes**: `for (j = 0; j < 16; j += 4) { dword_50BFD0[j]=0; ... }` (`irq_clear_hw_regs.c:14-20`)
clears exactly the four counters `0x50BFD0/0x50BFE0/0x50BFF0/0x50C000`, and
`*(int *)((char *)dword_50BFD4 + 16*((a1>>4)&3))` (`irq_rcnt_write_reg.c:24-26`) addresses timer `t = (a1>>4)&3`.
`hw_reg_read_word.c:80-116` maps address bits `(a1>>4)&3` → timer index for 0x1F8011x0/4/8.

| off (from 0x50BFD0) | size | ida symbol | proposed field | C type | evidence / meaning |
|-----|------|-----------|----------------|--------|--------------------|
|0x00 (timer t) | 4 | dword_50BFD0[4t] (t0:0x50BFD0, t1:0x50BFE0, t2:0x50BFF0, t3:0x50C000) | counter | uint32_t | current counter value (0x1F8011x0) |
|0x04 (timer t) | 4 | dword_50BFD4[4t] (0x50BFD4/0x50BFE4/0x50BFF4/0x50C004) | mode | uint32_t | mode (0x1F8011x4), stored `(v & 0x3FF) \| 0x1000` |
|0x08 (timer t) | 4 | dword_50BFD8[4t] (0x50BFD8/0x50BFE8/0x50BFF8/0x50C008) | target | uint32_t | target (0x1F8011x8); t1/t2/t3 unnamed in IDA |
|0x0C (timer t) | 4 | dword_50BFDC[4t] (0x50BFDC/0x50BFEC/0x50BFFC/0x50C00C) | limit | uint32_t | emulator threshold/reload (`target & 0xFFFF` or 0xFFFF) |

### Sub-block: PSX_INT_TABLE_A  @0x50C010 size=0x140 (unknown, 16 × 5 dwords)
evidence: `decompiled\irq_clear_hw_regs.c:21-27`
`for (k = 0; k < 80; k += 5) { dword_50C010[k]=0; dword_50C014[k]=0; dword_50C018[k]=0; dword_50C01C[k]=0; }`
(dword indexing, so entry `i` starts at `0x50C010 + 0x14*i`, 16 entries; the 5th dword is never cleared).
Symbol inventory `data.txt:3155-3162`; `dword_50C01C` span `dd 4Dh dup(?)` = 0x134 bytes → ends exactly at 0x50C150.
xrefs: **irq_clear_hw_regs only** (verified across `data.txt`, `tools\addr_map.tsv`, every `decompiled\*.c`,
`src\*.c`, and by searching the decimal forms 5296xxx — nothing else references these addresses).

| off (entry i = 0x050+0x14*i in the block) | size | ida symbol | proposed field | C type | evidence / meaning |
|-----|------|-----------|----------------|--------|--------------------|
|entry+0x00| 4 | dword_50C010[5i] | f0 | uint32_t | cleared at reset only; **unknown** |
|entry+0x04| 4 | dword_50C014[5i] | f1 | uint32_t | cleared at reset only; **unknown** |
|entry+0x08| 4 | dword_50C018[5i] | f2 | uint32_t | cleared at reset only; **unknown** |
|entry+0x0C| 4 | dword_50C01C[5i] | f3 | uint32_t | cleared at reset only; **unknown** |
|entry+0x10| 4 | (unnamed) | unknown | uint32_t | never cleared, never referenced; consumes the tail of IDA's `dword_50C01C` array |

### Sub-block: PSX_INT_TABLE_B  @0x50C150 size=0x0C0 (unknown, 16 × 3 dwords)
evidence: `decompiled\irq_clear_hw_regs.c:8-13`
`for (i = 0; i < 48; i += 3) { dword_50C150[i]=0; dword_50C154[i]=0; dword_50C158[i]=0; }`
→ entry `i` at `0x50C150 + 0x0C*i`, 16 entries, `0x50C150 + 0xC0 = 0x50C210` (next symbol `dword_50C210`).
`dword_50C158` span `dd 2Eh dup(?)` = 0xB8 → ends exactly at 0x50C210 (`data.txt:3163-3168`). xrefs: irq_clear_hw_regs only.

| off (entry i = 0x190+0x0C*i in the block) | size | ida symbol | proposed field | C type | evidence / meaning |
|-----|------|-----------|----------------|--------|--------------------|
|entry+0x00| 4 | dword_50C150[3i] | f0 | uint32_t | cleared at reset only; **unknown** |
|entry+0x04| 4 | dword_50C154[3i] | f1 | uint32_t | cleared at reset only; **unknown** |
|entry+0x08| 4 | dword_50C158[3i] | f2 | uint32_t | cleared at reset only; **unknown** |

---

## Block: PSX_DMA_CHANNELS (`mdec_dma_src` image, hw_reg_freeze() record 3)  @0x5164E0 size=0x060
evidence: `decompiled\hw_reg_freeze.c:12-13` (`gzwrite(a2, mdec_dma_src, 0x60)`, then `byte_516600, 0x10000`);
`decompiled\hw_reg_unfreeze.c:9-10` (`gzread(...,96)`, `gzread(...,0x10000)`);
`decompiled\select_plugins_backend.c:77-80` zeroes `dword_5164D0` (4), `dword_566964` (4), `mdec_dma_src` (0x60)
and `byte_516600` (0x10000) — the same four objects, in the same order/sizes as the freeze;
`data.txt:3267-3348`; hand copy `src\hw.c:551-574`.
Indexing proof: `hw_reg_write_word.c:113/123` uses `mdec_dma_src[3*((u8)a1>>4)-24]` and
`dword_5164E4[3*((u8)a1>>4)-24]`; for 0x1F801080/0x1F8010D0/0x1F8010E0 this yields indices 0/15/18, i.e.
`0x5164E0 + 12*ch` (MADR view) and `0x5164E4 + 12*ch` (BCR view, `dword_5164E4` is `mdec_dma_src+4`).
CHCR = MADR + 8 (`mdec_dma_control[0]` = `mdec_dma_src[2]`).

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00| 4 | mdec_dma_src (0x5164E0) | ch[0].madr | uint32_t | DMA0 (MDECin) MADR, 0x1F801080; `hw_reg_write_word.c:122-124`, `mdec_dma_in_handler.c:7/15` |
|0x04| 4 | dword_5164E4 (0x5164E4) | ch[0].bcr | uint32_t | DMA0 BCR, 0x1F801084; written via `dword_5164E4[...]` (`hw_reg_write_word.c:112-114`) |
|0x08| 4 | mdec_dma_control (0x5164E8) | ch[0].chcr | uint32_t | DMA0 CHCR, 0x1F801088; `hw_reg_write_word.c:76-84` (`== 0x1000201` in `mdec_dma_in_handler.c:8`), mode bit 0x1000000 cleared after completion |
|0x0C| 4 | mdec_dma_dest (0x5164EC) | ch[1].madr | uint32_t | DMA1 (MDECout) MADR, 0x1F801090; `mdec_decode.c` reads it |
|0x10| 4 | mdec_image_size (0x5164F0) | ch[1].bcr | uint32_t | DMA1 BCR, 0x1F801094 |
|0x14| 4 | mdec_dma_status (0x5164F4) | ch[1].chcr | uint32_t | DMA1 CHCR, 0x1F801098; `hw_reg_write_word.c:85-96` |
|0x18| 4 | gpu_dma_address (0x5164F8) | ch[2].madr | uint32_t | DMA2 (GPU) MADR, 0x1F8010A0; `gpu_dma.c:18/21` |
|0x1C| 4 | gpu_dma_control (0x5164FC) | ch[2].bcr | uint32_t | DMA2 BCR, 0x1F8010A4 (`HIWORD` = block count, low 16 = block size, `gpu_dma.c:19-20/27`) |
|0x20| 4 | gpu_dma_channel_status (0x516500) | ch[2].chcr | uint32_t | DMA2 CHCR, 0x1F8010A8; `hw_reg_write_word.c:97-101`, `gpu_dma.c:23/45/63`, `gpu_dma2_interrupt.c:13` |
|0x24| 4 | dword_516504 (0x516504) | ch[3].madr | uint32_t | DMA3 (CDROM) MADR, 0x1F8010B0; `cdr_dma.c:12/24` |
|0x28| 4 | dword_516508 (0x516508) | ch[3].bcr | uint32_t | DMA3 BCR, 0x1F8010B4; `cdr_dma.c:10-19` (block count `HIWORD`, size low 16, default 1 × 512) |
|0x2C| 4 | dword_51650C (0x51650C) | ch[3].chcr | uint32_t | DMA3 CHCR, 0x1F8010B8; `hw_reg_write_word.c:29-38` (`dword_5164D0[1] < 0` = DPCR ch3 enable), `cdr_dma.c:13` |
|0x30| 4 | dword_516510 (0x516510) | ch[4].madr | uint32_t | DMA4 (SPU) MADR, 0x1F8010C0; `spu_dma.c:18/21` |
|0x34| 4 | dword_516514 (0x516514) | ch[4].bcr | uint32_t | DMA4 BCR, 0x1F8010C4; `spu_dma.c:19-20` |
|0x38| 4 | dword_516518 (0x516518) | ch[4].chcr | uint32_t | DMA4 CHCR, 0x1F8010C8; `hw_reg_write_word.c:128-136`, `spu_dma.c:24/59/84` |
|0x3C| 4 | (unnamed) @0x51651C = mdec_dma_src[15] | ch[5].madr | uint32_t | DMA5 (PIO) MADR, 0x1F8010D0; written through `mdec_dma_src[3*((u8)a1>>4)-24]` → index 15 (`hw_reg_write_word.c:122-124`), hence the 4 `db ?` bytes at `data.txt:3298-3301` |
|0x40| 4 | (unnamed) @0x516520 = dword_5164E4[15] | ch[5].bcr | uint32_t | DMA5 BCR, 0x1F8010D4; `dword_5164E4[15]` (`hw_reg_write_word.c:110-114`), 4 `db ?` at `data.txt:3302-3305` |
|0x44| 4 | dword_516524 (0x516524) | ch[5].chcr | uint32_t | DMA5 CHCR, 0x1F8010D8; `hw_reg_write_word.c:137-144`, `irq_dma_assert_int(5)`; enable test is the literal mask 0x800008 (`&bios_image[37248]`, bios_image @0x7F6E80 → 0x7F6E80+0x9188 = 0x800008 = DPCR bit 23 (ch5) **plus** bit 3 (ch0), see open questions) |
|0x48| 4 | dword_516528 (0x516528) | ch[6].madr | uint32_t | DMA6 (OTC/GPU) MADR, 0x1F8010E0; `hw_reg_write_word.c:191-210` |
|0x4C| 4 | dword_51652C (0x51652C) | ch[6].bcr | uint32_t | DMA6 BCR, 0x1F8010E4; used as loop counter in `hw_reg_write_word.c:192-208` (`v5 = dword_51652C`) |
|0x50| 4 | gpu_dma6_status (0x516530) | ch[6].chcr | uint32_t | DMA6 CHCR, 0x1F8010E8; `hw_reg_write_word.c:188-224` (compares against 0x11000002, `& 0x1000000` = linked list), `gpu_dma6_interrupt.c` |
|0x54| 0x0C | (unnamed) | unknown_54 | uint8_t[12] | `data.txt:3313 align 10h` (0x516534..0x516540, next symbol `sio_multitap_state`); no xref → **unknown pad**, but it *is* inside the 0x60-byte freeze record |
|**0x60**| | **end** | | | `0x5164E0 + 0x60 = 0x516540`; 7 × 0x0C = 0x54 real bytes + 0x0C pad = 0x60 ✔ |

### Accompanying hw_reg_freeze() scalars
| addr | size | ida symbol | proposed field name | C type | evidence / meaning |
|------|------|-----------|---------------------|--------|--------------------|
|0x5164D0| 4 | dword_5164D0 | dma_dpcr | uint32_t | **DPCR** (0x1F8010F0): written `hw_reg_write_word.c:176-180` (`*(_DWORD *)dword_5164D0 = a2`), read `hw_reg_read_word.c:74-76`, zeroed `select_plugins_backend.c:77`. Channel-enable bit tests (byte indexing, see note 1): ch0 `[0]&8` bit3 `hw_reg_write_word.c:78`, ch1 `[0]<0` bit7 `:87`, ch2 `[1]&8` bit11 `:99`, ch3 `[1]<0` bit15 `:32`, ch4 `&0x80000` bit19 `:130`, ch6 `&0x8000000` bit27 `:189` |
|0x5164D4| 0x0C | (unnamed) | — | uint8_t[12] | `data.txt:3266 align 10h`; no xref → **unknown pad**, **not** part of the freeze |
|0x566964| 4 | dword_566964 | unknown_566964 | uint32_t | Freeze record 2 (`hw_reg_freeze.c:11`/`hw_reg_unfreeze.c:8`); zeroed at plugin selection `select_plugins_backend.c:78` = `src\plugin.c:114`; **no reader anywhere**; sits at the end of `byte_547060[0x1F902]` (0x547060..0x566962, SIO memory-card buffer, `src\sio.c:572-573`) behind `word_566962` (SIO), before `align 20h` + `zip_entry_names @0x566980` (`data.txt:3416-3420`). Purpose unresolved |

hw_reg_freeze() record total: `4 (0x5164D0) + 4 (0x566964) + 0x60 (0x5164E0) + 0x10000 (0x516600) = 0x10068 = 65640`
= the `int v4 = 65640;` constant in `decompiled\hw_reg_freeze.c:8`. ✔

### Address map 0x5164D0 .. 0x516608 (as requested)
| addr | size | owner | in which freeze |
|------|------|-------|-----------------|
|0x5164D0| 4 | dword_5164D0 = DPCR | hw_reg_freeze record 1 |
|0x5164D4| 0x0C | **unknown pad** (`align 10h`) | not saved |
|0x5164E0| 0x54 | DMA0..DMA6 MADR/BCR/CHCR (`mdec_dma_src` image) | hw_reg_freeze record 3 |
|0x516534| 0x0C | **unknown pad** (`align 10h`) | part of hw_reg_freeze record 3 (inside the 0x60) |
|0x516540| 4 | sio_multitap_state | sio_freeze trailer (`sio_freeze.c:13-14`) |
|0x516544| 0x1C | **unknown pad** (`align 20h`) | not saved |
|0x516560| 0x44 | sio_controller_state (+response buffer/id bytes) | sio_freeze record 2 (0x84 from 0x516560) |
|0x5165A4| 3 | sio_controller_response_alt / byte_5165A5 / byte_5165A6 | sio_freeze record 2 |
|0x5165A7| 0x59 | **unknown pad** (`align 80h`) | not saved |
|0x516600| 0x10000 | byte_516600 hw-register shadow (ends 0x526600) | hw_reg_freeze record 4 |
|0x526600| 4 | byte_526600 (SIO) | sio_freeze record 1 (`sio_freeze.c:9`, 0x214 bytes) |
|0x526604/0x526608| 8 | sio0_mode_reg / sio0_control_reg | sio_freeze record 1 |

So: `mdec_dma_src` sits **0x10 bytes after** `dword_5164D0` and its 0x60 window ends **0xC0 bytes before**
`byte_516600`; the gap contains the SIO controller block and paddings.

---

## Block: PSX_HWREG_SHADOW (`byte_516600`, hw_reg_freeze() record 4)  @0x516600 size=0x10000
evidence: `decompiled\hw_reg_freeze.c:13` (`gzwrite(a2, byte_516600, 0x10000)`),
`decompiled\hw_reg_unfreeze.c:10`, `decompiled\select_plugins_backend.c:80`;
declaration `db 10000h dup(?)` `data.txt:3349`. Index = **address & 0xFFFF**; only these offsets are ever touched:

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x0000| 0x1000 | byte_516600 | page_1F80 | uint8_t[0x1000] | shadow of the 0x1F800000 window (scratch pad range); no writer in the analysed code; the only write below 0x1000 goes through `dcache` instead (`mem_hw_reg_write_byte.c:11-15`) |
|0x1000| 4 | byte_516600[0x1000] | exp1_base | uint32_t | 0x1F801000; `hw_reg_write_word.c:11-15` writes any 4-byte register in [0x1F801000,0x1F801020] at `[(u16)a1]` |
|0x1004| 4 | byte_516600[0x1004] | exp2_base | uint32_t | 0x1F801004 |
|0x1008| 4 | byte_516600[0x1008] | exp1_delay | uint32_t | 0x1F801008 |
|0x100C| 4 | byte_516600[0x100C] | exp3_delay | uint32_t | 0x1F80100C |
|0x1010| 4 | byte_516600[0x1010] | bios_delay | uint32_t | 0x1F801010 |
|0x1014| 4 | byte_516600[0x1014] | spu_delay | uint32_t | 0x1F801014: 32-bit write `hw_reg_write_word.c:11-15`, **16-bit** write `mem_hw_reg_write_half.c:18-20` / `mem_write_half.c:20-22`, 32-bit read `hw_reg_read_word.c:139-142`, 16-bit read `hw_reg_read_half.c:72-74` → the only shadow cell that is both read and written |
|0x1018| 4 | byte_516600[0x1018] | cdrom_delay | uint32_t | 0x1F801018 |
|0x101C| 4 | byte_516600[0x101C] | exp2_delay | uint32_t | 0x1F80101C |
|0x1020| 4 | byte_516600[0x1020] | com_delay | uint32_t | 0x1F801020 |
|0x1024| 0x3C | byte_516600 | pad_1024 | uint8_t[0x3C] | never written (the write range stops at 0x1023); **unknown** |
|0x1060| 4 | byte_516600[0x1060] | ram_size | uint32_t | 0x1F801060: write `hw_reg_write_word.c:49-51`, read `hw_reg_read_word.c:139-142` |
|0x1064| 0x1FDD | byte_516600 | pad_1064 | uint8_t[0x1FDD] | 0x1064..0x2040, never referenced; **unknown** |
|0x2041| 1 | byte_516600[8257] | post_byte | uint8_t | 0x1F802041: `mem_hw_reg_write_byte.c:43-45` (`byte_516600[8257] = a2`) |
|0x2042| 0xDFBE | byte_516600 | rest | uint8_t[0xDFBE] | 0x2042..0xFFFF, never referenced; **unknown** |

The register names are the documented PSX memory-control registers (the routine writes the whole
`0x1F801000..0x1F801020` block word-wise, so any of those addresses can be shadowed).

---

## Block: PSX_IRQ_DELAY_GLOBALS (irq_freeze() records 1-3, *outside* int_reg)  @0x4FD864 size=0x01C
evidence: `decompiled\irq_freeze.c:10-12` writes each of these as its **own** 4-byte record **before** the
`int_reg` image; `decompiled\irq_unfreeze.c:7-9` reads them back; `data.txt:2295-2312`.

| off | abs addr | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|----------|------|-----------|---------------------|--------|--------------------|
|0x000| 0x4FD864 | 4 | sio_transfer_timeout | sio_transfer_timeout | uint32_t | absolute counter deadline for the RX-ready IRQ; `sio_read_data_byte.c:4-8`, `sio_schedule_transfer.c:22`, `dynarec_hw_update.c:62`, `hw_reg_read_half.c:83`, cleared `irq_clear_hw_regs.c:31` |
|0x004| 0x4FD868 | 4 | dword_4FD868 | sio_transfer_delay | uint32_t | scheduled (delayed) SIO timeout; promoted into `sio_transfer_timeout` in `dynarec_hw_update.c:59-64`; set in `sio_schedule_transfer.c:33`; cleared `irq_clear_hw_regs.c:32` |
|0x008| 0x4FD86C | 4 | sio_transfer_pending | sio_transfer_pending | uint32_t | 0 / 0x80 (128) pending flag; `sio_read_data_byte.c:4-7`, `sio_schedule_transfer.c:23/34`, `dynarec_hw_update.c:54-58`, `hw_reg_read_half.c:83-87`, cleared `irq_clear_hw_regs.c:33` |
|0x00C| 0x4FD870 | 4 | dword_4FD870 | irq_delay_deadline | uint32_t | absolute deadline for the deferred IRQ bits; compared with `hw_update_counter` in `hw_reg_read_half.c:100`, `hw_reg_write_word.c:55`; set `irq_sio_update.c:18`; cleared `irq_clear_hw_regs.c:34` |
|0x010| 0x4FD874 | 4 | dword_4FD874 | irq_delay_delta | uint32_t | relative delay request (`cpu_speed_scale + result - 535`, `irq_sio_update.c:12`); promoted in `dynarec_hw_update.c:48-53`; cleared `irq_clear_hw_regs.c:35` |
|0x014| 0x4FD878 | 4 | dword_4FD878 | irq_delay_bits | uint32_t | pending I_STAT bits (0x80 = SIO); OR-ed into `int_reg` in `dynarec_hw_update.c:43-47`, `hw_reg_write_word.c:53-60`, `mem_hw_reg_write_half.c:42-46`, `irq_sio_update.c:19`; cleared `irq_clear_hw_regs.c:36` |
|0x018| 0x4FD87C | 2 | word_4FD87C | cdr_idle_counter | uint16_t | **CDR** counter, *not* part of any IRQ freeze: alias of `g_cdr_idle_counter` (`decompiled\cdr_freeze.c:9`, `cdr_unfreeze.c:10`), `++`/reset in `cdr_process_delays.c:9-14`, compared with `word_455FA6` |
|0x01A| 0x4FD87E | 2 | (unnamed) | pad_4FD87E | uint8_t[2] | `data.txt:2312 align 10h` |

`parasite_eve_cheat` (`db ?` at 0x4FD860, used as a byte in `irq_rcnt_write_reg.c:52-53`) and the
`0x4FD884/0x4FD888/0x4FD88C` control globals follow; they are unrelated to the IRQ freeze.

### CDR tail cluster directly before int_reg (asked about `word_50BF82`)
| abs addr | size | ida symbol | proposed field name | C type | evidence / meaning |
|----------|------|-----------|---------------------|--------|--------------------|
|0x50BF80| 2 | g_cdr_delay_counter | cdr_delay_counter | uint16_t | `cdr_play_tick.c:8/65/71-73`, `cdr_unfreeze.c:9` |
|0x50BF82| 2 | word_50BF82 | cdr_spindown_counter | uint16_t | **alias of `g_cdr_spindown_counter` (u8 @0x50BF67) in the CDR freeze** (`cdr_freeze.c:10`: `g_cdr_spindown_counter = word_50BF82;`, `cdr_unfreeze.c:11`: `word_50BF82 = (u8)g_cdr_spindown_counter;`), zeroed by `cdr_init_report_mode.c:7`, incremented/compared in `cdr_play_tick.c:8/65/71-73`. It is **0x3E bytes before** `int_reg` and is **not** part of the int_reg image |
|0x50BF84| 1 | g_cdr_irq_mode | cdr_irq_mode | uint8_t | `cdr_reg1_write:loc_42B7A5` read |
|0x50BF85| 0x3B | (unnamed) | pad_50BF85 | uint8_t[0x3B] | `data.txt:3111 align 40h` → padding that 64-byte-aligns `int_reg` |

The whole CDR save image is `g_cdr_response_fifo @0x50AE80` … `+0x112C = 0x50BFAC` (`cdr_freeze.c:12`),
so `word_50BF82` and `g_cdr_irq_mode` live inside the CDR image, and only 0x50BF85..0x50BFC0 is padding.

---

## Answer to the alias question, per named symbol

| named symbol | own address | offset inside the 0x290 int_reg block | how it is saved |
|--------------|-------------|----------------------------------------|-----------------|
| int_reg | 0x50BFC0 | 0x000 (block base) | `gzwrite(..., int_reg, 0x290)` `irq_freeze.c:16` |
| dword_50C218 (= `sio_transfer_timeout`) | 0x50C218 | **0x258** | value copied from `sio_transfer_timeout` @0x4FD864 into the image slot (`irq_freeze.c:13`), copied back on load (`irq_unfreeze.c:11`) |
| dword_50C21C (= `dword_4FD868`) | 0x50C21C | **0x25C** | slot for `dword_4FD868` @0x4FD868 (`irq_freeze.c:14`, `irq_unfreeze.c:12`) |
| dword_50C220[0] (= `sio_transfer_pending`) | 0x50C220 | **0x260** | slot for `sio_transfer_pending` @0x4FD86C (`irq_freeze.c:15`, `irq_unfreeze.c:13`) |
| dword_4FD870 | 0x4FD870 | **outside** (−0xE750) | dedicated `gzwrite(...,4)` / `gzread(...,4)` record (`irq_freeze.c:10`, `irq_unfreeze.c:7`) |
| dword_4FD874 | 0x4FD874 | **outside** (−0xE74C) | dedicated record (`irq_freeze.c:11`, `irq_unfreeze.c:8`) |
| dword_4FD878 | 0x4FD878 | **outside** (−0xE748) | dedicated record (`irq_freeze.c:12`, `irq_unfreeze.c:9`) |
| sio_transfer_timeout | 0x4FD864 | outside (−0xE75C) | via its 0x50C218 alias only |
| dword_4FD868 | 0x4FD868 | outside (−0xE758) | via its 0x50C21C alias only |
| sio_transfer_pending | 0x4FD86C | outside (−0xE754) | via its 0x50C220[0] alias only |
| word_4FD87C | 0x4FD87C | outside (−0xE744) | **not** saved by irq_freeze; CDR alias `g_cdr_idle_counter` via `cdr_freeze`/`cdr_unfreeze` |
| word_50BF82 | 0x50BF82 | outside (−0x03E) | **not** saved by irq_freeze; CDR alias `g_cdr_spindown_counter` via `cdr_freeze`/`cdr_unfreeze` |
| dword_5164D0 | 0x5164D0 | n/a (hw_reg freeze record 1) | `gzwrite(...,4)` `hw_reg_freeze.c:10` |
| dword_566964 | 0x566964 | n/a (hw_reg freeze record 2) | `gzwrite(...,4)` `hw_reg_freeze.c:11` |
| mdec_dma_src | 0x5164E0 | n/a (hw_reg freeze record 3, 0x60) | `gzwrite(...,0x60)` `hw_reg_freeze.c:12` |
| byte_516600 | 0x516600 | n/a (hw_reg freeze record 4, 0x10000) | `gzwrite(...,0x10000)` `hw_reg_freeze.c:13` |

Note the asymmetry: `dword_4FD870/4FD874/4FD878` are stored as **their own** freeze records, while the three
SIO values are stored **inside** the int_reg image tail (offsets 0x258/0x25C/0x260) and are therefore
overwritten on every freeze — which is safe because `addr_map.tsv` shows the only xrefs to
0x50C218/0x50C21C/0x50C220 are irq_freeze/irq_unfreeze themselves (no live register there).

---

## Proposed packed C structs

```c
#pragma pack(push, 1)

/* ---------- root counters (inside PSX_INT_STATE @0x50BFD0, 4 x 0x10) ---------- */
typedef struct PSX_RCNT {
    uint32_t counter;   /* 0x1F8011x0  current counter (dword_50BFD0[4t] ..)      */
    uint32_t mode;      /* 0x1F8011x4  stored as (v & 0x3FF) | 0x1000             */
    uint32_t target;    /* 0x1F8011x8  target (dword_50BFD8[4t])                  */
    uint32_t limit;     /* emulator wrap threshold = target & 0xFFFF or 0xFFFF    */
} PSX_RCNT;                                              /* 0x10 */

/* ---------- unknown tables inside PSX_INT_STATE ---------- */
typedef struct PSX_INT_TABLE_A_ENTRY {                   /* 16 x 0x14 @0x50C010 */
    uint32_t f0, f1, f2, f3;   /* cleared by irq_clear_hw_regs()            */
    uint32_t unknown;          /* never cleared, never referenced           */
} PSX_INT_TABLE_A_ENTRY;                                 /* 0x14 */

typedef struct PSX_INT_TABLE_B_ENTRY {                   /* 16 x 0x0C @0x50C150 */
    uint32_t f0, f1, f2;       /* cleared by irq_clear_hw_regs()            */
} PSX_INT_TABLE_B_ENTRY;                                 /* 0x0C */

/* ---------- the irq_freeze() / irq_unfreeze() image ---------- */
typedef struct PSX_INT_STATE {                           /* @0x50BFC0, size 0x290 */
    uint32_t i_stat;                    /* 0x000 @0x50BFC0  0x1F801070 (int_reg)  */
    uint32_t i_mask;                    /* 0x004 @0x50BFC4  0x1F801074 (int_mask) */
    uint32_t i_dicr;                    /* 0x008 @0x50BFC8  0x1F8010F4 (dword_50BFC8) */
    uint8_t  pad_00C[4];                /* 0x00C  IDA "align 10h", unknown        */
    PSX_RCNT rcnt[4];                   /* 0x010..0x04F  RCnt0..RCnt3             */
    PSX_INT_TABLE_A_ENTRY table_a[16];  /* 0x050..0x18F  unknown                  */
    PSX_INT_TABLE_B_ENTRY table_b[16];  /* 0x190..0x24F  unknown                  */
    uint32_t spu_irq_delay;             /* 0x250 @0x50C210  (dword_50C210)        */
    int8_t   gpu_dma2_delay_counter;    /* 0x254 @0x50C214  -1 = idle             */
    int8_t   gpu_dma6_delay_counter;    /* 0x255 @0x50C215  -1 = idle             */
    int8_t   gpu_dma2_state;            /* 0x256 @0x50C216  -2/0/1                */
    uint8_t  pad_257;                   /* 0x257  IDA "align 4"                   */
    /* --- freeze aliases: copied from/to the standalone globals in
       irq_freeze()/irq_unfreeze(), never used as registers --- */
    uint32_t sio_transfer_timeout;      /* 0x258 @0x50C218 = dword_50C218         */
    uint32_t sio_transfer_delay;        /* 0x25C @0x50C21C = dword_50C21C         */
    uint32_t sio_transfer_pending;      /* 0x260 @0x50C220[0]                     */
    uint32_t unused_264[11];            /* 0x264..0x28F  dword_50C220[1..11]      */
} PSX_INT_STATE;                                         /* 0x290 == 656 */

/* ---------- the three standalone IRQ/SIO delay globals (own freeze records) ---- */
typedef struct PSX_IRQ_DELAY_GLOBALS {                   /* @0x4FD864 (not one image) */
    uint32_t sio_transfer_timeout;      /* 0x4FD864                              */
    uint32_t sio_transfer_delay;        /* 0x4FD868  (dword_4FD868)              */
    uint32_t sio_transfer_pending;      /* 0x4FD86C                              */
    uint32_t irq_delay_deadline;        /* 0x4FD870  (dword_4FD870)              */
    uint32_t irq_delay_delta;           /* 0x4FD874  (dword_4FD874)              */
    uint32_t irq_delay_bits;            /* 0x4FD878  (dword_4FD878)              */
} PSX_IRQ_DELAY_GLOBALS;                                 /* 0x18 */

/* ---------- DMA channel shadow (the 0x60 bytes saved from mdec_dma_src) ------- */
typedef struct PSX_DMA_CHANNEL {                         /* 3 words per channel    */
    uint32_t madr;                      /* 0x1F8010x0                            */
    uint32_t bcr;                       /* 0x1F8010x4                            */
    uint32_t chcr;                      /* 0x1F8010x8                            */
} PSX_DMA_CHANNEL;                                       /* 0x0C */

typedef struct PSX_DMA_IMAGE {                           /* @0x5164E0, size 0x60   */
    PSX_DMA_CHANNEL ch[7];              /* 0x00..0x53: ch0 MDECin, ch1 MDECout,
                                           ch2 GPU, ch3 CDROM, ch4 SPU,
                                           ch5 PIO, ch6 OTC/GPU               */
    uint8_t unknown_54[0x0C];            /* 0x54..0x5F IDA "align 10h", unknown   */
} PSX_DMA_IMAGE;                                         /* 0x60 */

typedef struct PSX_DMA_DPCR {                            /* @0x5164D0 (record 1)   */
    uint32_t dpcr;                      /* 0x1F8010F0, bit 3/7/11/15/19/23/27 = enable ch0..ch6 */
} PSX_DMA_DPCR;                                          /* 0x04 */

/* ---------- hw register shadow (record 4) ---------- */
typedef struct PSX_HWREG_SHADOW {                        /* @0x516600, size 0x10000 */
    uint8_t raw[0x10000];               /* index = (physical addr & 0xFFFF)      */
} PSX_HWREG_SHADOW;

/* named view of the shadow cells the code actually touches */
typedef struct PSX_HWREG_SHADOW_VIEW {
    uint8_t  unk_0000[0x1000];
    uint32_t exp1_base;                 /* 0x1000  0x1F801000                    */
    uint32_t exp2_base;                 /* 0x1004  0x1F801004                    */
    uint32_t exp1_delay;                /* 0x1008  0x1F801008                    */
    uint32_t exp3_delay;                /* 0x100C  0x1F80100C                    */
    uint32_t bios_delay;                /* 0x1010  0x1F801010                    */
    uint32_t spu_delay;                 /* 0x1014  0x1F801014 (word+r/w)         */
    uint32_t cdrom_delay;               /* 0x1018  0x1F801018                    */
    uint32_t exp2_delay;                /* 0x101C  0x1F80101C                    */
    uint32_t com_delay;                 /* 0x1020  0x1F801020                    */
    uint8_t  unk_1024[0x3C];
    uint32_t ram_size;                  /* 0x1060  0x1F801060                    */
    uint8_t  unk_1064[0x1FDD];
    uint8_t  post_byte;                 /* 0x2041  0x1F802041                    */
    uint8_t  unk_2042[0xDFBE];
} PSX_HWREG_SHADOW_VIEW;                                 /* 0x10000 */

/* ---------- the whole hw_reg_freeze() record (all 4 sub-objects) -------------- */
typedef struct PSX_HW_SAVESTATE {
    uint32_t             dpcr;          /* @0x5164D0                             */
    uint32_t             unknown_566964;/* @0x566964 (record 2, purpose unknown) */
    PSX_DMA_IMAGE        dma;           /* @0x5164E0  0x60                       */
    PSX_HWREG_SHADOW     shadow;        /* @0x516600  0x10000                    */
} PSX_HW_SAVESTATE;                                      /* logical total 0x10068
                                                            (the order in the file is
                                                            dpcr, 0x566964, dma, shadow) */

#pragma pack(pop)

/* compile-time checks */
typedef char epsxe_size_PSX_RCNT          [(sizeof(PSX_RCNT) == 0x10) ? 1 : -1];
typedef char epsxe_size_PSX_INT_TABLE_A   [(sizeof(PSX_INT_TABLE_A_ENTRY) == 0x14) ? 1 : -1];
typedef char epsxe_size_PSX_INT_TABLE_B   [(sizeof(PSX_INT_TABLE_B_ENTRY) == 0x0C) ? 1 : -1];
typedef char epsxe_size_PSX_INT_STATE     [(sizeof(PSX_INT_STATE) == 0x290) ? 1 : -1];
typedef char epsxe_size_PSX_DMA_CHANNEL   [(sizeof(PSX_DMA_CHANNEL) == 0x0C) ? 1 : -1];
typedef char epsxe_size_PSX_DMA_IMAGE     [(sizeof(PSX_DMA_IMAGE) == 0x60) ? 1 : -1];
typedef char epsxe_size_PSX_HWREG_SHADOW  [(sizeof(PSX_HWREG_SHADOW) == 0x10000) ? 1 : -1];
```

Migration notes for the existing `decompiled\*.c` / `src\*.c` names:

* `*(_DWORD *)int_reg` → `int_state.i_stat`; `int_mask` → `int_state.i_mask`;
  `dword_50BFC8` → `int_state.i_dicr`; `int_reg[0]` / `int_reg[1]` are **byte 0 / byte 1 of `i_stat`**
  (the symbol is `char[]`-typed: `int_reg[0] & 4` = I_STAT bit 2, `int_reg[1] & 2` = I_STAT bit 9).
* `dword_50BFD0[4t]` → `int_state.rcnt[t].counter`, `dword_50BFD4[4t]` → `.mode`,
  `dword_50BFD8[4t]` → `.target`, `dword_50BFDC[4t]` → `.limit`.
* `dword_50C210` → `int_state.spu_irq_delay`; `dword_50C218/50C21C/50C220[0]` are freeze slots only.
* `mdec_dma_src[3*ch]` → `dma.ch[ch].madr`, `dword_5164E4[3*ch]` → `.bcr`,
  `mdec_dma_control[0]`/`mdec_dma_status`/`gpu_dma_channel_status`/`dword_51650C`/`dword_516518`/
  `dword_516524`/`gpu_dma6_status` → `dma.ch[0..6].chcr`.
* `dword_5164D0` (DPCR, byte-indexed `[0]`/`[1]`) → `dma_dpcr.dpcr` with byte aliasing cast.
* `byte_516600[(u16)a1]` → `hwreg_shadow.raw[addr & 0xFFFF]` (or the `.view` fields for 0x1000..0x1060/0x2041).

---

## Unknown / padding fields (complete list)

| abs address | size (bytes) | block offset | reason |
|-------------|--------------|--------------|--------|
|0x50BFCC| 4 | PSX_INT_STATE +0x00C | IDA `align 10h`, no xref |
|0x50BFE8| 4 | +0x028 (rcnt[1].target) | IDA `db`×4 — actually used through `dword_50BFD8[8]`; named by stride, no direct xref |
|0x50BFF8| 4 | +0x038 (rcnt[2].target) | same, `dword_50BFD8[12]` |
|0x50C004| 0x0C | +0x044..0x04F (rcnt[3].mode/target/limit) | IDA `align 10h`; proven by the `dword_50BFD4/8/DC + 0x30` array arithmetic |
|0x50C020 + 0x14*i (i = 0..15) | 4 each | table_a[i].unknown | never cleared, never referenced |
|0x50C224| 0x2C | +0x264..0x28F | `dword_50C220[1..11]`, never referenced (freeze/reserved) |
|0x50C250| 0x10 | *(outside the 0x290 image)* | `dword_50C220[12..15]` by IDA's `dd 10h dup(?)` declaration; not saved by irq_freeze |
|0x50C217| 1 | +0x257 | IDA `align 4` |
|0x4FD87E| 2 | — | IDA `align 10h` after `word_4FD87C` |
|0x50BF85| 0x3B | — | IDA `align 40h` (64-byte-aligns int_reg) |
|0x5164D4| 0x0C | — | IDA `align 10h`, no xref, not saved |
|0x516534| 0x0C | PSX_DMA_IMAGE +0x54 | IDA `align 10h`, no xref, **but inside the 0x60 freeze size** |
|0x566968| 0x18 | — | IDA `align 20h` after `dword_566964` |
|0x516544| 0x1C | — | IDA `align 20h` before `sio_controller_state` |
|0x5165A7| 0x59 | — | IDA `align 80h` before `byte_516600` |
|0x516600+0x1024| 0x3C | shadow +0x1024 | shadow region never written/read |

## Open questions / what would resolve them

1. **`dword_50C010` (16×5 dwords, +0x050..+0x18F) and `dword_50C150` (16×3 dwords, +0x190..+0x24F)** — geometry is
   certain (from `irq_clear_hw_regs.c:8-27`, dword indexing), semantics are unknown: the only references in the
   entire .data xref map are the four/three stores of `irq_clear_hw_regs()`. No decompiled function indexes
   `int_reg` beyond `int_reg[1]`, and the dynarec only embeds `int_reg`, `&int_mask`, `cpu_speed_scale`, `ram`,
   `recomp_code_base` (`dynarec_compile.c:1472/1474/1512/1514`). To resolve: dump the code xrefs for the exact
   addresses from the .i64 (IDA "xrefs to 0x50C010"), or check whether ePSXe's own hw/DMA scheduler indexes
   them via a base pointer computed at run time.
2. **`dword_566964`** — 4 bytes, only zeroed (`select_plugins_backend.c:78` = `src\plugin.c:114`) and saved;
   no reader. To resolve: find the writer that gives it meaning (none exists in the analysed code, so it may be
   vestigial, or written from a plugin/`dynarec` path not present in the decompiled set).
3. **`dword_50C250..0x50C260`** — IDA folds these 16 bytes into `dword_50C220[12..15]`, but they lie outside the
   0x290 irq_freeze image and are not referenced by irq_freeze/irq_unfreeze. Whether they are live state
   (e.g. `reg_pc` prologue) needs the code xrefs.
4. **Ch5 DPCR enable test** in `hw_reg_write_word.c:139` is the compile-time constant `0x800008`
   (`&bios_image[37248]`, `bios_image = 0x7F6E80` → `0x800008`), i.e. it tests DPCR bit 23 (ch5) **or** bit 3
   (ch0). Either an emulation quirk/bug or an intentional "ch5 or ch0" condition; documented as literal.
5. **`word_50BF82` vs `g_cdr_spindown_counter` (u8 @0x50BF67)** — the freeze widens an 8-bit counter into a
   16-bit word and truncates back; the two are aliases of the same logical counter across a CDR savestate, not
   two independent registers.
6. `dword_50C220`'s IDA size (`dd 10h dup(?)`) exceeds the int_reg image by 16 bytes; treat the IDA size as
   inferred (it merely fills the gap up to `reg_pc @0x50C260`).

## Cross-check summary (write/read widths observed)

* `int_reg` block: dword writes for I_STAT/I_MASK/DICR (and the halfword path at 0x1F801070/0x1F801074 which
  only preserves 16 bits), byte writes for DICR bits 16-23 (`mem_hw_reg_write_byte.c:26-28`), byte-level bit
  tests via the `char[]` typing.
* Timers: dword accesses only, address-selected by `(a1>>4)&3` and `(u8)a1>>4`.
* DMA shadow: dword accesses, indexed `3*ch` in two strided views (`mdec_dma_src`, `dword_5164E4`) plus
  explicit CHCR symbols.
* Shadow: dword writes for 0x1F801000..0x1F801020 + 0x1F801060, halfword for 0x1F801014, byte for 0x1F802041,
  index always `addr & 0xFFFF`.
