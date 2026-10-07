# Hardware register shadow + DMA + hardware I/O globals (.data)

Scope of this report: `0x5164D0..0x516610` (DMA + DPCR + the SIO state that fills that range, item A),
`0x516600..0x5265FF` (64 KB hw register
image), `0x566964`, the DMA/DICR/root-counter cluster at `0x50BFC0..0x50C24F`, and the SIO MMIO
register shadow used by the hw dispatch functions.
`int_reg` (0x50BFC0) and `int_mask` (0x50BFC4) are **not** covered here (other agent) — they are only
listed as container members so the `0x290` state blob can be mapped.

Verification of all hard size constraints (arithmetic cross-checked against the binaries):

* `0x5164E0 + 0x60 = 0x516540` — next IDA symbol is `sio_multitap_state` @0x516540 (`data.txt`).
* `0x5164D0 + 0x70 = 0x516540` — the full DMA register struct proposed below (4 + 12 pad + 7*12 + 12 pad)
  ends exactly where the frozen 0x60 block ends, which is also where the next symbol starts.
* `0x516600 + 0x10000 = 0x526600` — next IDA symbol is `byte_526600` @0x526600 (`data.txt`).
* `4 + 4 + 0x60 + 0x10000 = 0x10068 = 65640` = the literal block size stored by
  `hw_reg_freeze` (`decompiled/hw_reg_freeze.c:9  v4 = 65640`) → confirms the four freeze sizes.
* `0x50BFC0 + 0x290 = 0x50C250`; `0x290 = 656` = the literal in `decompiled/irq_unfreeze.c:8`
  (`gzread(a2, int_reg, 656)`) and `decompiled/irq_freeze.c:16` (`gzwrite(..., int_reg, 0x290)`).
* `hw_reg_freeze` write order == `hw_reg_unfreeze` read order (4, 4, 0x60, 0x10000)
  → address↔symbol assignment below is forced: `dword_5164D0`=0x5164D0, `dword_566964`=0x566964,
  `mdec_dma_src`=0x5164E0, `byte_516600`=0x516600.

---

## Block: DMA DPCR shadow + pad  @0x5164D0 size=0x10 (4 used + 12 pad)

evidence: `decompiled/hw_reg_write_word.c:178` (write via `0x1F8010F0`), `:32,:78,:87,:99,:130,:139,:189`
(byte/bit tests), `decompiled/hw_reg_read_word.c:75` (read via `0x1F8010F0`),
`decompiled/hw_reg_freeze.c:10` (4 bytes saved), `data.txt` `005164D0 ; char dword_5164D0[]`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | dword_5164D0 | `dma_dpcr` | `uint32_t` (accessed as 4 bytes, see note) | DMA Control Register DPCR (hw 0x1F8010F0). Written whole at `hw_reg_write_word.c:178`, read whole at `hw_reg_read_word.c:75`. Read at **byte** granularity for channel-enable tests: byte0 bit3 = CH0 enable (`:78` `dword_5164D0[0] & 8`), byte0 bit7 = CH1 (`:87` `dword_5164D0[0] < 0`), byte1 bit3 = CH2 (`:99`), byte1 bit7 = CH3 (`:32` `dword_5164D0[1] < 0`), dword bit19 = CH4 (`:130` `& 0x80000`), dword bit23 = CH5 (`:139`, see pad note), dword bit27 = CH6 (`:189` `& 0x8000000`). IDA type is `char dword_5164D0[]`, i.e. a byte array — every `*(_DWORD *)` cast in the decompiled code is an explicit 32-bit access. |
|0x004|  12  | (none) | `_pad_dpcr_0` | `uint8_t[12]` | `data.txt` `005164D4 align 10h`; no xref anywhere. Exists only so that `mdec_dma_src` is 16-byte aligned. |

⚠ **Typing warning (probably an active bug in the rebuilt tree):** `src/_gen/globals.h:422` declares
`extern unsigned int dword_5164D0[1];`. With that type `dword_5164D0[1]` reads the *padding* at
0x5164D4 (always 0) and `dword_5164D0[0] < 0` tests bit 31 instead of bit 7. Two of the seven
channel-enable tests (`hw_reg_write_word.c:32` CH3/CDR and `:87` CH1/MDEC-out) are then always false.
The declaration must become a byte-addressable object (`union { uint32_t w; uint8_t b[4]; }` or
`uint8_t[4]`).

---

## Block: DMA channel register file ("mdec_dma_src", the frozen 0x60 block)  @0x5164E0 size=0x60

evidence: freeze/unfreeze size `0x60` (`decompiled/hw_reg_freeze.c:12`, `hw_reg_unfreeze.c:9`),
base address from `data.txt` `005164E0 mdec_dma_src`, `memset(mdec_dma_src,0,0x60)`
(`decompiled/select_plugins_backend.c:79`), index formula in both directions
(`decompiled/hw_reg_write_word.c:113,123,138` and `decompiled/hw_reg_read_word.c:126,168`:
`3*((uint8_t)addr>>4) - 24`, i.e. 12-byte stride, channel `ch = (addr>>4)&0xF` = 8..14).

The block is exactly **7 DMA channels × 3 dwords (MADR, BCR, CHCR) = 84 (0x54) bytes + 12 pad**.
`mdec_dma_src` (base+0x00), `dword_5164E4` (base+0x04) and `mdec_dma_control[0]` (base+0x08) are
simply three IDA symbols pointing into the same triplet array at +0/+4/+8.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | mdec_dma_src[0] | `ch[0].madr` | `uint32_t` | CH0 (MDEC-in, hw 0x1F801080) source address. Written `hw_reg_write_word.c:123` (case 0x1F801080), read `mdec_dma_in_handler.c:7,15` (`mdec_dma_src[0]`) and `hw_reg_read_word.c:168`. |
|0x004|  4   | dword_5164E4[0] | `ch[0].bcr` | `uint32_t` | CH0 block control (hw 0x1F801084). Written `hw_reg_write_word.c:113`. |
|0x008|  4   | mdec_dma_control[0] | `ch[0].chcr` | `uint32_t` | CH0 channel control (hw 0x1F801088). Written `hw_reg_write_word.c:77`; tested `== 0x1000201` (start bit24 + 0x201) in `mdec_dma_in_handler.c:8`. |
|0x00C|  4   | mdec_dma_dest | `ch[1].madr` | `uint32_t` | CH1 (MDEC-out, hw 0x1F801090) destination address; read `mdec_decode.c:16,25` (`mdec_dma_dest & 0x1FFFFF`). |
|0x010|  4   | mdec_image_size | `ch[1].bcr` | `uint32_t` | CH1 block control (hw 0x1F801094) = image size; `mdec_decode.c:14` uses `HIWORD(...) * LOWORD(...)` = width×height (LOWORD = block size, HIWORD = block count). |
|0x014|  4   | mdec_dma_status | `ch[1].chcr` | `uint32_t` | CH1 channel control (hw 0x1F801098). Written `hw_reg_write_word.c:86`; busy bit cleared `mdec_timer_handler.c:15`; compared `== 0x1000200` in `mdec_decode.c:15`. |
|0x018|  4   | gpu_dma_address | `ch[2].madr` | `uint32_t` | CH2 (GPU, hw 0x1F8010A0); read `gpu_dma.c:18,21`. |
|0x01C|  4   | gpu_dma_control | `ch[2].bcr` | `uint32_t` | CH2 block control (hw 0x1F8010A4); `gpu_dma.c:19` `HIWORD` = block count, `:20` `LOWORD` = block size (in words), multiplied at `:27,:47` (`v1*v2`). IDA name says "control" but the value is BCR. |
|0x020|  4   | gpu_dma_channel_status | `ch[2].chcr` | `uint32_t` | CH2 channel control (hw 0x1F8010A8). Written `hw_reg_write_word.c:98`; compared `== 0x1000200 / 0x1000201 / 0x1000401` (`gpu_dma.c:23,45,63`); busy bit cleared `gpu_dma.c:85`, `gpu_dma2_interrupt.c:13`, `hw_reg_read_word.c:130`. |
|0x024|  4   | dword_516504 | `ch[3].madr` | `uint32_t` | CH3 (CD-ROM, hw 0x1F8010B0) address; `cdr_dma.c:12,24`. |
|0x028|  4   | dword_516508 | `ch[3].bcr` | `uint32_t` | CH3 block control (hw 0x1F8010B4); `cdr_dma.c:10` `HIWORD` = block count (default 1 at `:16`), `:11` `LOWORD` = block size (default 512 at `:18`). |
|0x02C|  4   | dword_51650C | `ch[3].chcr` | `uint32_t` | CH3 channel control (hw 0x1F8010B8). Written `hw_reg_write_word.c:31`; tested `(x & 0x11000000)==0x11000000` in `cdr_dma.c:13`; triggered by DPCR bit15 (`hw_reg_write_word.c:32`). |
|0x030|  4   | dword_516510 | `ch[4].madr` | `uint32_t` | CH4 (SPU, hw 0x1F8010C0) address; `spu_dma.c:18,21`, `spucore_dma.c:15`. |
|0x034|  4   | dword_516514 | `ch[4].bcr` | `uint32_t` | CH4 block control (hw 0x1F8010C4); `spu_dma.c:19,20` / `spucore_dma.c:16,17` → HIWORD count, LOWORD size. |
|0x038|  4   | dword_516518 | `ch[4].chcr` | `uint32_t` | CH4 channel control (hw 0x1F8010C8). Written `hw_reg_write_word.c:129` (as `*(_DWORD *)dword_516518`); compared `== 0x1000200/0x1000201` in `spu_dma.c:24,59`, `spucore_dma.c:21,39`; DPCR bit19 gate (`hw_reg_write_word.c:130`). |
|0x03C|  4   | (none — `data.txt` `0051651C db ?`) | `ch[5].madr` | `uint32_t` | CH5 (PIO/expansion, hw 0x1F8010D0). No IDA symbol because it is reached only through `mdec_dma_src[15]` (`3*13-24`), see `hw_reg_write_word.c:123` case 0x1F8010D0. 4 unnamed bytes in `data.txt`. |
|0x040|  4   | (none — `data.txt` `00516520 db ?`) | `ch[5].bcr` | `uint32_t` | CH5 block control (hw 0x1F8010D4), reached through `dword_5164E4[15]` (`hw_reg_write_word.c:113` case 0x1F8010D4). 4 unnamed bytes. |
|0x044|  4   | dword_516524 | `ch[5].chcr` | `uint32_t` | CH5 channel control (hw 0x1F8010D8), written `hw_reg_write_word.c:138`. **No transfer is performed** — the IRQ is asserted immediately (`:141-142`); the "UNK/no handler" case for PIO. |
|0x048|  4   | dword_516528 | `ch[6].madr` | `uint32_t` | CH6 (OTC, hw 0x1F8010E0) start address; read `hw_reg_write_word.c:191,197,203`. |
|0x04C|  4   | dword_51652C | `ch[6].bcr` | `uint32_t` | CH6 block control (hw 0x1F8010E4) = number of words; `hw_reg_write_word.c:192,195` and `:211` (`v3 <= 0x40` → complete immediately). |
|0x050|  4   | gpu_dma6_status | `ch[6].chcr` | `uint32_t` | CH6 channel control (hw 0x1F8010E8). Written `hw_reg_write_word.c:188`; the OTC walking loop `:193-210` writes 0xFFFFFF links backwards through `ram`; busy bit clear `gpu_dma6_interrupt.c:11`. |
|0x054|  12  | (none) | `_pad_dma_0` | `uint8_t[12]` | `data.txt` `00516534 align 10h`; no xref. Padding inside the frozen 0x60 block (0x516534..0x51653F) — the freeze copies it verbatim, so it must be modelled. |

Notes:
* The IRQ number passed to `irq_dma_assert_int` equals the channel index (0..6):
  `hw_reg_write_word.c:82`(0), `:93`(1), `gpu_dma.c:58`(2), `hw_reg_write_word.c:36`(3),
  `:134`(4), `:142`(5), `:214`(6).
* DPCR bit for CH5 is rendered by IDA as `((unsigned int)&bios_image[37248] & *(_DWORD *)dword_5164D0)`
  (`hw_reg_write_word.c:139`). `bios_image` is at 0x7F6E80 (`tools/addr_map.tsv`), so the literal is
  `0x7F6E80 + 37248 = 0x800008` → masks **bit 23** (CH5 enable, correct) *plus* bit 3 (CH0 enable, a
  harmless ePSXe quirk). Do not "fix" this to `0x800000` if bit-exact replay is wanted.

---

## Block: hardware register image `byte_516600`  @0x516600 size=0x10000

evidence: `decompiled/hw_reg_freeze.c:13` (`gzwrite(..., byte_516600, 0x10000)`),
`decompiled/select_plugins_backend.c:80` (`memset(byte_516600, 0, 0x10000)`), writers/readers
`decompiled/hw_reg_write_word.c:13,50`, `decompiled/mem_hw_reg_write_half.c:19`,
`decompiled/mem_write_half.c:21`, `decompiled/mem_hw_reg_write_byte.c:44`,
`decompiled/hw_reg_read_word.c:141`, `decompiled/hw_reg_read_half.c:73`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00000| 0x10000 | byte_516600 | `hw_regs_image` | `uint8_t[0x10000]` | Raw **byte image of the hw page 0x1F800000..0x1F80FFFF**, indexed by `addr & 0xFFFF` (base = 0x1F800000). Proof of the base: `mem_hw_reg_write_byte.c:44` writes `byte_516600[8257]` for hw address 0x1F802041 and `8257 = 0x2041 = 0x1F802041 - 0x1F800000`; and all other accesses use `(unsigned __int16)addr` of an address in 0x1F8010xx. |
|0x01000..0x01020 (indices) | – | – | memory-control area (hw 0x1F801000..0x1F801020) | – | Only *storage*: `hw_reg_write_word.c:11-14` stores **any** dword write in 0x1F801000..0x1F801020 verbatim (`*(_DWORD *)&byte_516600[(uint16_t)a1] = a2`); of that range only index 0x1014 is ever read back (see next row). No named fields exist for these registers anywhere. |
|0x01014| 4 (word in half-path) | – | `hw_reg_1f801014` (doc: SPU/CPU delay) | – | Written word at `mem_hw_reg_write_half.c:19`, `mem_write_half.c:21`; read dword at `hw_reg_read_word.c:141` **and** word at `hw_reg_read_half.c:73`. Only MMIO register with both word and halfword access into the image. |
|0x01060| 4 | – | `hw_reg_1f801060` (doc: RAM_SIZE) | – | Written dword `hw_reg_write_word.c:50`, read dword `hw_reg_read_word.c:141`. |
|0x02041| 1 | – | `hw_reg_1f802041` | – | Written byte `mem_hw_reg_write_byte.c:44`. Only index above 0x1000 that is not in 0x1F8010xx. |
|(rest)| – | – | `_unused_image` | – | All other indices are never read or written: SPU 0x1C00+, CD-ROM 0x1800+, GPU 0x1810+ are **not** mirrored (see negative evidence D). The first 0x1000 bytes (scratchpad range) are never touched either (`dcache` handles 0x1F800000-0x1F800FFF, `mem_hw_reg_write_half.c:76`). |

---

## Block: SIO pad/controller state filling the rest of range A  @0x516540 size=0xC0

evidence: `data.txt` (`00516540 sio_multitap_state`, `00516544 align 20h`, `00516560 sio_controller_state`,
`00516564 sio_controller_response_buffer`, `00516565`..`0051656A byte_516565..byte_51656A`,
`0051656B byte_51656B db 38h dup`, `005165A3 sio_controller_slot_index`, `005165A4`,
`005165A5`, `005165A6`, `005165A7 align 80h`). **Every xref is an SIO function**
(`sio_build_multitap_response`, `sio_handle_config_command`, `sio_command`, `sio_controller_init`,
`sio_reset_controller_state`, `sio_freeze`/`sio_unfreeze`) — listed only so
that the requested range 0x5164D0..0x516610 is fully accounted for; these are SIO module state, **not**
hardware register shadows, and need no hw struct.

| off | size | ida symbol | note |
|-----|------|-----------|------|
|0x516540|  4   | sio_multitap_state | SIO multitap state (also copied in `sio_freeze.c` temp buffer) |
|0x516544| 0x1C | `align 20h` | padding |
|0x516560|  4   | sio_controller_state (db[4]) | per-slot controller state |
|0x516564| 1+1+1+1 | sio_controller_response_buffer, byte_516565, byte_516566, byte_516567 | controller response bytes |
|0x516568| 1+1+1 | byte_516568, byte_516569, byte_51656A | ditto |
|0x51656B| 0x38 | byte_51656B (db 38h dup) | controller response buffer tail |
|0x5165A3| 1+1+1+1 | sio_controller_slot_index, sio_controller_response_alt, byte_5165A5, byte_5165A6 | slot index + alt response |
|0x5165A7| 0x59 | `align 80h` | padding up to `byte_516600` (`0x5165A7 + 0x59 = 0x516600`) |

---

## Block: unknown 4-byte hw state item  @0x566964 size=4

evidence: `decompiled/hw_reg_freeze.c:11`, `decompiled/hw_reg_unfreeze.c:8`,
`decompiled/select_plugins_backend.c:78` (= `src/plugin.c:114`), `data.txt` `00566964 dword_566964`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | dword_566964 | `hw_state_unknown_566964` | `uint32_t` | Saved/restored by the hw state block (2nd of 4 items, between DPCR and the DMA file) and zeroed at plugin (re)selection. **There is no read of it anywhere in the 513 decompiled functions and no read/reference at all in `addr_map.tsv`.** IDA's xref list is truncated (`; hw_reg_freeze+40↑o ...`), so further xrefs exist in the binary but cannot be listed with the data currently in the workspace (no IDA install, `.i64` btree pages are not raw-scannable). It is *not* DICR (DICR is `dword_50BFC8`, see below) and *not* `word_566962` (a 16-bit SIO/memcard block number used by `sio_command`/`backup/sio.c:533-573`); the adjacency is a linker artifact (immediately after the 0x1F902-byte SIO buffer `byte_547060`). |

---

## Block: DMA DICR shadow (+pad)  @0x50BFC8 size=8 (4 used + 4 pad)

evidence: `decompiled/irq_dma_assert_int.c:6,8` (`1 << (ch+16)` enable test, `1 << (ch+24)` flag set),
`decompiled/hw_reg_write_word.c:183` (hw 0x1F8010F4), `decompiled/hw_reg_read_word.c:78` (read),
`decompiled/mem_hw_reg_write_byte.c:27` (hw 0x1F8010F6 byte write), `data.txt` `0050BFC8`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | dword_50BFC8 | `dma_dicr` | `uint32_t` | DICR (hw 0x1F8010F4). Bits 0-23 R/W, bits 24-30 = per-channel IRQ flags, bit 31 master enable. Write `hw_reg_write_word.c:183`: `dicr = (a2 & 0xFFFFFF) \| (dicr & ~(a2 \| 0xFFFFFF))` = write-1-to-clear on bits 24-31. `irq_dma_assert_int.c:6` gates on `(1 << (ch+16)) & dicr` (bits 16-22 = per-channel IRQ enable) and sets `dicr \|= 1 << (ch+24)`. Byte write at 0x1F8010F6 patches bits 16-23 (`mem_hw_reg_write_byte.c:27`). |
|0x004|  4   | (none) | `_pad_dicr_0` | `uint8_t[4]` | `data.txt` `0050BFCC align 10h`; keeps `rcnt` 16-byte aligned. |

---

## Block: root counters `rcnt[4]`  @0x50BFD0 size=0x40

evidence: `decompiled/irq_rcnt_write_reg.c:16-47` (`16 * ((a1 >> 4) & 3)` stride, cases 0x1100/04/08,
0x1110, 0x1120, 0x1130, 0x1134, 0x1138 — **four** slots), `decompiled/hw_reg_read_word.c:52-116`,
`decompiled/hw_reg_read_half.c:25-27,33,42,52,65,83-97,110-122`, `decompiled/cpu_execute.c:117-146`,
`decompiled/dynarec_hw_update.c:65-98`, `decompiled/irq_clear_hw_regs.c:14-20`.

Slot layout (per slot, 0x10 bytes): `count` @+0, `mode` @+4, `target` @+8, `cmp` @+0xC.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | dword_50BFD0 (alias `rcnt[0].count`) | `rcnt[0].count` | `uint32_t` | Timer0 counter base (hw 0x1F801100). Reset to 0 on mode write `irq_rcnt_write_reg.c:25`, advanced `cpu_execute.c:121` / `dynarec_hw_update.c:69`; read-back adds the partial cycle: `count + (512 or cpu_speed_scale) - hw_update_counter` (`hw_reg_read_word.c:80-92`). |
|0x004|  4   | dword_50BFD4 | `rcnt[0].mode` | `uint32_t` | Timer0 mode (hw 0x1F801104). Stored as `a2 & 0x3FF \| 0x1000` (`irq_rcnt_write_reg.c:26`) — **bit 12 is an internal flag that leaks back on read** (`hw_reg_read_word.c:68,95`). Bit8 (0x100) selects whether the counter advances by 512 or by `cpu_speed_scale` (`cpu_execute.c:119-121`; the live read divides `hw_update_counter << 9` by `cpu_speed_scale` at `hw_reg_read_word.c:89`); bits 4+6 (0x50) = IRQ mode (`cpu_execute.c:125`). |
|0x008|  4   | dword_50BFD8 | `rcnt[0].target` | `uint32_t` | Timer0 target (hw 0x1F801108); stored raw (`irq_rcnt_write_reg.c:43`), read back raw (`hw_reg_read_half.c:65`). |
|0x00C|  4   | dword_50BFDC | `rcnt[0].cmp` | `uint32_t` | 16-bit compare value derived from `target`: `(uint16_t)target` when `(mode & 8) && target`, else `0xFFFF` (`irq_rcnt_write_reg.c:29,34,45,47`). Used as the wrap threshold `if (count >= cmp) { count = 0; ... }` (`cpu_execute.c:122`, `dynarec_hw_update.c:70`). |
|0x010|  4   | dword_50BFE0 | `rcnt[1].count` | `uint32_t` | Timer1 counter (hw 0x1F801110); incremented by 1 per cycle (`cpu_execute.c:131`, `dynarec_hw_update.c:79`). |
|0x014|  4   | dword_50BFE4 | `rcnt[1].mode` | `uint32_t` | Timer1 mode (hw 0x1F801114). |
|0x018|  4   | (none — `data.txt` `0050BFE8 db ?` ×4) | `rcnt[1].target` | `uint32_t` | Timer1 target (hw 0x1F801118); referenced only as `dword_50BFD8[4]` so IDA left it unnamed. |
|0x01C|  4   | dword_50BFEC | `rcnt[1].cmp` | `uint32_t` | as `rcnt[0].cmp`. |
|0x020|  4   | dword_50BFF0 | `rcnt[2].count` | `uint32_t` | Timer2 counter (hw 0x1F801120); the frame loop adds `cpu_speed_scale` or `>>3` (`cpu_execute.c:138-140`). |
|0x024|  4   | dword_50BFF4 | `rcnt[2].mode` | `uint32_t` | Timer2 mode (hw 0x1F801124); bit9 (0x200) selects /8 (`cpu_execute.c:138`). |
|0x028|  4   | (none — `data.txt` `0050BFF8 db ?` ×4) | `rcnt[2].target` | `uint32_t` | Timer2 target (hw 0x1F801128). `irq_rcnt_write_reg.c:50-55` halves `dword_50BFFC` (cmp) when `parasite_eve_cheat` and the write hits 0x1128/0x1124. |
|0x02C|  4   | dword_50BFFC | `rcnt[2].cmp` | `uint32_t` | as `rcnt[0].cmp`. |
|0x030|  4   | dword_50C000 | `rcnt[3].count` | `uint32_t` | 4th slot counter, mapped to hw 0x1F801130..0x1F80113F (reserved area). `irq_clear_hw_regs.c:16` clears it as part of this array; read of hw 0x1F801130 returns a hard 0 (`hw_reg_read_word.c:57-58`) but 0x1F801134/0x1F801138 return mode/target of slot 3 (`hw_reg_read_word.c:52-60`,
`hw_reg_read_half.c:31,37,52`) and writes to 0x1F801130/34/38 are accepted
(`irq_rcnt_write_reg.c:13,23,41`). It is furthermore incremented **once per frame**
(`cpu_execute.c:163`, `dynarec_hw_update.c:116`). |
|0x034|  4   | (none — inside `data.txt` `0050C004 align 10h`) | `rcnt[3].mode` | `uint32_t` | Written by `irq_clear_hw_regs.c:17` (`dword_50BFD4[12]`), read via `dword_50BFD4[4*((addr>>4)&3)]` for hw 0x1F801134 (`hw_reg_read_word.c:59-60`). IDA has no data item here (region is reported as `align 10h`). |
|0x038|  4   | (none — inside `align 10h`) | `rcnt[3].target` | `uint32_t` | idem, `dword_50BFD8[12]`, hw 0x1F801138. |
|0x03C|  4   | (none — inside `align 10h`) | `rcnt[3].cmp` | `uint32_t` | idem, `dword_50BFDC[12]` (`irq_clear_hw_regs.c:19`). |

⚠ `0x50C004..0x50C00F` is listed by IDA as `align 10h` padding, yet `irq_clear_hw_regs` writes 3 dwords
there through the array symbols (`dword_50BFD4[12]`, `dword_50BFD8[12]`, `dword_50BFDC[12]`, indices
0,4,8,12). The array interpretation (4 slots × 16 bytes) is the only one consistent with both the
clear loop and every read/write path; treat the IDA `align` there as a listing artifact.

---

## Block: unknown hw state array A  @0x50C010 size=0x140

evidence: `decompiled/irq_clear_hw_regs.c:21-27` — `for (k = 0; k < 80; k += 5) memset-4×:
dword_50C010[k], dword_50C014[k], dword_50C018[k], dword_50C01C[k]`. The four symbols are at
+0/+4/+8/+12, so this is **16 entries × 20 bytes (5 dwords)**. `data.txt` xref lists for 0x50C010,
0x50C014, 0x50C018, 0x50C01C show **exactly one xref each and no `...` truncation** → IDA knows of no
other reference in the whole binary.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 + 0x14*i | 4 | dword_50C010 | `unknownA[i].f0` | `uint32_t` | cleared only (`irq_clear_hw_regs.c:23`) |
|0x004 + 0x14*i | 4 | dword_50C014 | `unknownA[i].f1` | `uint32_t` | cleared only (`:24`) |
|0x008 + 0x14*i | 4 | dword_50C018 | `unknownA[i].f2` | `uint32_t` | cleared only (`:25`) |
|0x00C + 0x14*i | 4 | dword_50C01C | `unknownA[i].f3` | `uint32_t` | cleared only (`:26`) |
|0x010 + 0x14*i | 4 | (part of `dword_50C01C dd 4Dh dup(?)`) | `unknownA[i].f4` | `uint32_t` | cleared only (`:26`, the dump of 0x4D dwords spans 0x50C01C..0x50C14F) |

Meaning: **unknown**. Write-only state (zeroed at reset, saved/restored as part of the 0x290 IRQ/hw
blob but read by nothing). Do not invent a name; keep it an opaque `uint8_t unknownA[0x140]` unless a
field-level struct is required for state compatibility.

## Block: unknown hw state array B  @0x50C150 size=0xC0

evidence: `decompiled/irq_clear_hw_regs.c:8-13` — `for (i = 0; i < 48; i += 3)` clearing
`dword_50C150[i]`, `dword_50C154[i]`, `dword_50C158[i]` (+0/+4/+8) → **16 entries × 12 bytes (3 dwords)**.
Same "exactly one xref, no `...`" observation in `data.txt`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 + 0x0C*i | 4 | dword_50C150 | `unknownB[i].f0` | `uint32_t` | cleared only (`irq_clear_hw_regs.c:10`) |
|0x004 + 0x0C*i | 4 | dword_50C154 | `unknownB[i].f1` | `uint32_t` | cleared only (`:11`) |
|0x008 + 0x0C*i | 4 | dword_50C158 | `unknownB[i].f2` | `uint32_t` | cleared only (`:12`); `data.txt` declares 0x2E dwords, spanning 0x50C158..0x50C20F |

Meaning: **unknown**, write-only, same status as array A. (Sizes 16×20 and 16×12 sum to exactly
0x200 bytes inside the 0x290 state blob — a plausible single 0x200-byte register cache split into
two stride groups, but nothing in the binary supports any concrete identification.)

---

## Block: hw state tail (counters + SIO staging)  @0x50C210 size=0x40

evidence: `decompiled/irq_clear_hw_regs.c:28-36`, `decompiled/dynarec_hw_update.c:38-42`,
`decompiled/cpu_execute.c:90-94`, `decompiled/irq_spu_registered_callback.c:4`,
`decompiled/gpu_dma2_interrupt.c`, `decompiled/gpu_dma6_interrupt.c`,
`decompiled/hw_reg_read_word.c:127-132`, `decompiled/irq_freeze.c:13-16`,
`decompiled/irq_unfreeze.c:11-13`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | dword_50C210 | `spu_irq_delay_counter` | `uint32_t` | Countdown: `irq_spu_registered_callback` increments it, the frame loop sets int_reg bit 9 (0x200 = SPU IRQ) and decrements while the bit is clear (`cpu_execute.c:90-94`, `dynarec_hw_update.c:38-42`). Cleared at reset (`irq_clear_hw_regs.c:28`). |
|0x004|  1   | gpu_dma2_delay_counter | `gpu_dma2_delay_counter` | `uint8_t` (signed) | `int8_t` countdown for CH2 completion; reset to -1 (`irq_clear_hw_regs.c:29`), set to 1 for a deferred IRQ (`gpu_dma.c:81`), counted down in `gpu_dma2_interrupt.c`. |
|0x005|  1   | gpu_dma6_delay_counter | `gpu_dma6_delay_counter` | `uint8_t` (signed) | same for CH6/OTC (`irq_clear_hw_regs.c:30`, `hw_reg_write_word.c:218`, `gpu_dma6_interrupt.c`). |
|0x006|  1   | gpu_dma2_state | `gpu_dma2_state` | `int8_t` | Linked-list DMA (CH2) progress state: `-2` done, `0` busy, `1` pending (`gpu_dma.c:59,82,87`); read by the CHCR2 read path to decide whether the busy bit must be masked: `hw_reg_read_word.c:127-132`. |
|0x007|  1   | (none) | `_pad_gpu_dma_state` | `uint8_t` | `data.txt` `0050C217 align 4`. |
|0x008|  4   | dword_50C218 | `sio_transfer_timeout_stage` | `uint32_t` | Staging slot: `irq_freeze.c:13` copies `sio_transfer_timeout` (0x4FD864) here **before** writing the blob; `irq_unfreeze.c:11` copies it back. Not used at run time. |
|0x00C|  4   | dword_50C21C | `sio_transfer_delay_stage` | `uint32_t` | Same pattern for `dword_4FD868` (`irq_freeze.c:14`, `irq_unfreeze.c:12`). |
|0x010|  4   | dword_50C220[0] | `sio_transfer_pending_stage` | `uint32_t` | Same pattern for `sio_transfer_pending` (0x4FD86C) (`irq_freeze.c:15`, `irq_unfreeze.c:13-14`). `data.txt` types `dword_50C220` as `dd 10h dup(?)`. |
|0x014..0x03F| 44 | (part of `dword_50C220`) | `hw_state_tail_unknown` | `uint8_t[44]` | Unexplained bytes 0x50C224..0x50C24F: inside the 0x290 blob (blob ends at 0x50C250) but referenced by nothing. |

---

## Block: IRQ/HW state container (freeze blob)  @0x50BFC0 size=0x290

evidence: `decompiled/irq_freeze.c:16` (`gzwrite(..., int_reg, 0x290)`),
`decompiled/irq_unfreeze.c:8` (`gzread(a2, int_reg, 656)`), `decompiled/sstates.c:48,97`.
This is **not** a new object — it is the address range that the IRQ block freezes, given here so the
hw fields can be placed in it without overlap.

| off | size | symbols | owner |
|-----|------|---------|-------|
|0x000|  4   | `int_reg` (0x50BFC0) | interrupt agent |
|0x004|  4   | `int_mask` (0x50BFC4) | interrupt agent |
|0x008|  4   | `dword_50BFC8` = DICR | **this report** |
|0x00C|  4   | pad (`align 10h`) | – |
|0x010| 0x40 | `rcnt[4]` (0x50BFD0) | **this report** |
|0x050| 0x140| unknown array A (0x50C010) | **this report** |
|0x190| 0xC0 | unknown array B (0x50C150) | **this report** |
|0x250|  4   | `dword_50C210` (0x50C210) | **this report** |
|0x254|  4   | `gpu_dma2_delay_counter`, `gpu_dma6_delay_counter`, `gpu_dma2_state`, pad | **this report** |
|0x258|  4   | `dword_50C218` (SIO timeout stage) | **this report** |
|0x25C|  4   | `dword_50C21C` (SIO delay stage) | **this report** |
|0x260| 0x30 | `dword_50C220[]` (SIO pending stage + 44 unknown bytes) | **this report** (SIO content) |
|0x290|  –   | end of blob = 0x50C250 | – |
|(0x50C250..0x50C25F)| 16 | unnamed; IDA lumps them into `dword_50C220`'s 0x10-dword declaration | – |
|0x2A0|  4   | `reg_pc` (0x50C260) | cpu agent |

---

## Block: SIO MMIO register shadow (referenced by the hw dispatch)  @0x526600 size=0x214

evidence: `decompiled/mem_hw_reg_write_half.c:26,29,31,34,35,39`,
`decompiled/mem_write_half.c:28,31,33,36,41`, `decompiled/hw_reg_read_half.c:88,91,94,97`,
`decompiled/sio_read_word.c:32`, `decompiled/sio_read_halfword.c:27,30,33,36`,
`decompiled/sio_reset_all.c:4-6`, `decompiled/sio_freeze.c:9` (`gzwrite(..., byte_526600, 0x214)`),
`decompiled/sio_read_data_byte.c:9` (`sio_tx_fifo[259]`), `backup/sio.c:835,841`.
This is the SIO module's own state block (0x526600..0x526813 = exactly the 0x214 bytes frozen by
`sio_freeze`); **it is not a byte image** — the hw register pairs are packed two-per-dword.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | byte_526600 | `sio_state_base_unknown[4]` | `uint8_t[4]` | Base of the frozen SIO block; its 4 bytes are never read/written individually in the decompiled subset (`sio_freeze` uses it as the blob base). Open question. |
|0x004|  4   | sio0_mode_reg | `sio0_stat_mode` | `uint32_t` | Packed pair: LOWORD == hw 0x1F801044 (JOY_STAT), HIWORD == hw 0x1F801048 (JOY_MODE). Read `hw_reg_read_half.c:88,91`; write-high `mem_hw_reg_write_half.c:26`; `BYTE1 &= ~2` and `\|= 1` at `:31,34`; reset to 5 (`sio_reset_all.c:4`). IDA's name (`mode_reg`) is misleading. |
|0x008|  4   | sio0_control_reg | `sio0_ctrl_baud` | `uint32_t` | Packed pair: LOWORD == hw 0x1F80104A (JOY_CTRL, stored `a2 & 0xFFEF`), HIWORD == hw 0x1F80104E (JOY_BAUD). Read `hw_reg_read_half.c:94,97`; writes `mem_hw_reg_write_half.c:29,39` → `sio_controller_init(a2)` at `:32`. |
|0x00C| 0x100 | sio_tx_fifo_data | `sio_tx_fifo_data` | `uint8_t[0x100]` | SIO TX FIFO (`sio_write_data_byte`). |
|0x10C| 0x104 | sio_tx_fifo | `sio_tx_fifo` | `uint8_t[0x104]` | SIO TX/RX FIFO with embedded counters (`sio_tx_fifo[0]`, `[2]` = TX flags at `mem_hw_reg_write_half.c:35-36`; `[259]` = RX count in `sio_read_data_byte.c:9`). |
|0x210|  4   | sio_rx_fifo_count | `sio_rx_fifo_count` | `uint32_t` | End of the 0x214-byte block (`sio_rx_fifo_count` is aliased as `dword_526810` in `backup/sio.c`). |

SIO globals used by the hw register path but living elsewhere (timing/delayed-IRQ cluster at
0x4FD860..0x4FD87C — likely the interrupt agent's neighbourhood, listed here because `hw.c` touches
them): `sio_transfer_timeout` 0x4FD864 (`hw_reg_read_half.c:83`, `sio_read_data_byte.c:4`),
`dword_4FD868` 0x4FD868 (pending transfer delay, `cpu_execute.c:111-115`),
`sio_transfer_pending` 0x4FD86C (`hw_reg_read_half.c:83`), and the delayed-interrupt staging trio
`dword_4FD870`/`dword_4FD874`/`dword_4FD878` (`hw_reg_write_word.c:53-58`,
`mem_hw_reg_write_half.c:42-46`, `cpu_execute.c:95-105`).

---

## Proposed packed C structs

```c
/* ---------------- DMA control / channel registers ---------------- */

/* DPCR must stay byte-addressable: hw_reg_write_word reads individual bits through
 * char-sized accesses (see evidence table). */
typedef union {
    uint32_t w;                     /* hw 0x1F8010F0 */
    uint8_t  b[4];                  /* b[0] bit3 = CH0 en, bit7 = CH1 en;
                                       b[1] bit3 = CH2 en, bit7 = CH3 en;
                                       w bit19 = CH4 en, bit23 = CH5 en, bit27 = CH6 en */
} psx_dma_dpcr_t;

typedef struct {                    /* one DMA channel, 12 bytes */
    uint32_t madr;                  /* hw 0x1F8010x0  base address            */
    uint32_t bcr;                   /* hw 0x1F8010x4  LOWORD size, HIWORD count */
    uint32_t chcr;                  /* hw 0x1F8010x8  bit24 = start/busy, bits 0-1 sync mode */
} psx_dma_ch_t;

/* @0x5164D0 (0x70 bytes total: 4 + 12 pad + 7*12 + 12 pad) */
typedef struct {
    psx_dma_dpcr_t dpcr;            /* 0x5164D0, hw 0x1F8010F0 */
    uint8_t        _pad0[12];       /* 0x5164D4 .. 0x5164DF (IDA: align 10h) */
    psx_dma_ch_t   ch[7];           /* 0x5164E0 .. 0x516533
                                       [0]=MDECin [1]=MDECout [2]=GPU [3]=CDROM
                                       [4]=SPU     [5]=PIO     [6]=OTC */
    uint8_t        _pad1[12];       /* 0x516534 .. 0x51653F (IDA: align 10h) */
} psx_dma_regs_t;

/* Freeze granularity is NOT the whole struct:
 *   hw_reg_freeze   : dpcr (4) | 0x566964 (4) | ch[0..6]+_pad1 (0x60 from 0x5164E0) | hw_regs_image
 *   => the 0x60 block starts at &dma.ch[0] (mdec_dma_src) and covers _pad1 as well. */

/* ---------------- 64 KB hardware register image ---------------- */
/* @0x516600, size 0x10000, base 0x1F800000: index = hw_addr & 0xFFFF */
typedef struct {
    uint8_t raw[0x10000];
    /* used indices only:
     *   0x1000..0x1020  memory-control dwords (hw 0x1F801000..0x1F801020) - opaque
     *   0x1014          also written/read as halfword (hw 0x1F801014)
     *   0x1060          hw 0x1F801060 (RAM_SIZE) - opaque
     *   0x2041          hw 0x1F802041 (POST) - byte
     *   0x0000..0x0FFF scratchpad range: never used (dcache[] serves 0x1F800000)
     *   0x1C00..0x1FFF SPU range: never used (callback dispatch, see negative evidence)
     */
} psx_hw_reg_image_t;

/* ---------------- interrupt/hw state blob (0x290 bytes @0x50BFC0) ---------------- */
typedef struct {                    /* 16 bytes, one root counter slot */
    uint32_t count;                 /* live value = count + (512|cpu_speed_scale) - hw_update_counter */
    uint32_t mode;                  /* stored as (written & 0x3FF) | 0x1000 (bit12 internal) */
    uint32_t target;                /* full 32-bit target write */
    uint32_t cmp;                   /* (uint16_t)target or 0xFFFF; wrap threshold */
} psx_rcnt_t;

typedef struct {
    uint32_t int_reg;               /* 0x50BFC0  <- INTERRUPT AGENT */
    uint32_t int_mask;              /* 0x50BFC4  <- INTERRUPT AGENT */
    uint32_t dma_dicr;              /* 0x50BFC8  hw 0x1F8010F4, bits24-30 write-1-to-clear */
    uint8_t  _pad0[4];              /* 0x50BFCC */
    psx_rcnt_t rcnt[4];             /* 0x50BFD0 .. 0x50C00F (slot 3 = hw 0x1F801130..) */
    uint8_t  unknownA[0x140];       /* 0x50C010 .. 0x50C14F  16 x (5 dwords), cleared-only */
    uint8_t  unknownB[0xC0];        /* 0x50C150 .. 0x50C20F  16 x (3 dwords), cleared-only */
    uint32_t spu_irq_delay_counter; /* 0x50C210 */
    int8_t   gpu_dma2_delay_counter;/* 0x50C214 */
    int8_t   gpu_dma6_delay_counter;/* 0x50C215 */
    int8_t   gpu_dma2_state;        /* 0x50C216  -2 done, 0 busy, 1 pending */
    uint8_t  _pad1;                 /* 0x50C217 */
    uint32_t sio_transfer_timeout_stage; /* 0x50C218  staging for 0x4FD864 */
    uint32_t sio_transfer_delay_stage;   /* 0x50C21C  staging for 0x4FD868 */
    uint32_t sio_transfer_pending_stage; /* 0x50C220  staging for 0x4FD86C */
    uint8_t  tail_unknown[0x2C];    /* 0x50C224 .. 0x50C24F  unexplained (extends to blob end) */
} psx_hw_state_t;                   /* sizeof == 0x290 == 656 */

/* ---------------- SIO MMIO shadow (0x526600, 0x214 bytes) ---------------- */
typedef struct {
    uint8_t  unknown0[4];           /* 0x526600 - no individual accesses found */
    uint32_t sio0_stat_mode;        /* 0x526604  LOWORD 0x1F801044, HIWORD 0x1F801048 */
    uint32_t sio0_ctrl_baud;        /* 0x526608  LOWORD 0x1F80104A, HIWORD 0x1F80104E */
    uint8_t  tx_fifo_data[0x100];   /* 0x52660C */
    uint8_t  tx_fifo[0x104];        /* 0x52670C  [0],[2] TX flags, [259] RX count */
    uint32_t rx_fifo_count;         /* 0x526810 */
} psx_sio_shadow_t;                 /* 0x214 bytes, matches sio_freeze's gzwrite size */

/* ---------------- unknown standalone item ---------------- */
uint32_t hw_state_unknown_566964;   /* @0x566964: zeroed at plugin select,
                                       saved/restored by hw_reg_freeze/unfreeze,
                                       no reader in the decompiled corpus */
```

Overlay compatibility note: if the project keeps the IDA-named singular declarations in
`src/_gen/globals.h`, only `dword_5164D0` (must be byte-addressable, see warning above) and the
4th `rcnt` slot members need attention; all other members are plain `uint32_t` and can be reached
through the struct aliases with `offsetof`/`static_assert` checks on the addresses listed above.

---

## Negative evidence: hardware register groups with NO global struct (answer to item D)

These MMIO ranges are handled entirely with locals/arguments/callbacks — the header does **not** need
structs for them:

1. **SPU registers 0x1F801C00-0x1F801EEF** — dispatched to function pointers, no shadow:
   `hw_reg_write_word.c:21-26` → `spu_write_register_cb(a1, ..)` twice (hi/lo halfword);
   `hw_reg_read_word.c:184-185` → `spu_read_register_cb(a1) | cb(a1+2)<<16`;
   `hw_reg_read_half.c:132` / `mem_hw_reg_write_half.c:66` → same callbacks. The
   `byte_516600` image is never touched at indices 0x1C00+ (see table above), so the plugin/`spucore`
   owns the state. Byte access to SPU is not even implemented (`mem_hw_reg_write_byte.c` has no SPU
   case → falls into the `REG UNK` log).
2. **GPU 0x1F801810 / 0x1F801814** — `gpu_readData`/`gpu_writeData`/`gpu_readStatus`/`gpu_writeStatus`
   callbacks (`hw_reg_write_word.c:156,171`, `hw_reg_read_word.c:31,46`). No global shadow.
3. **MDEC 0x1F801820 / 0x1F801824** — `mdec_write_command` / `mdec_handle_special_command`
   (`hw_reg_write_word.c:159,162`); the read `hw_reg_read_word.c:35-36` returns
   `mdec_param_count | mdec_status | mdec_timer_count` **and clears `mdec_timer_count` as a side
   effect of the read** — state lives in mdec globals (`mdec_command` 0x4FC4F0, `mdec_timer`
   0x4FC508, ...), not in a hw struct.
4. **CD-ROM 0x1F801800-0x1F801803** — `cdr_reg0_write`..`cdr_reg3_write(a2)` take the value as a
   plain argument (`mem_hw_reg_write_byte.c:21,30,38,41`); the CDR state is `g_cdr_*` (0x50BF58..) and
   `cdr_freeze` saves its own 0x112C-byte block. No MMIO shadow struct.
5. **Scratchpad 0x1F800000-0x1F800FFF** — a plain byte array `dcache[0x1000]`, selected by
   `(uint16_t)addr < 0x1000` (`mem_hw_reg_write_half.c:76`, `mem_hw_reg_write_byte.c:13`,
   `mem_write_half.c:78`), not by a register struct.
6. **Memory-control regs 0x1F801000-0x1F801020, 0x1F801060, 0x1F802041** — deliberately have *no*
   named fields anywhere in the binary; they exist only as locations inside the raw 64 KB image
   (`byte_516600`). This is the reason the image exists at all.
7. **Unhandled hw addresses** log `REG UNK ...` and are otherwise dropped
   (`hw_reg_write_word.c:165-167`, `hw_reg_read_word.c:39-41`, `hw_reg_read_half.c:55-56`,
   `mem_hw_reg_write_byte.c:47-56`) — a useful "no global" proof for anything not listed above.
8. **DMA-related timing globals that are plain counters, not register shadows** (do not put them in
   the hw register struct): `hw_update_counter` 0x50C270, `cpu_speed_scale` 0x455940,
   `video_scanlines` 0x45593C, `dword_50C360` (frame counter) / `dword_50C364` (scanline counter),
   `dword_50C2A4` (COP0 status, mirrors 0x1F801070 access gating), `forcepad` 0x50C378
   (ORed into every int_reg read, `hw_reg_read_word.c:156` — interrupt cluster).

---

## Open questions

1. **`dword_566964` identity.** 4 bytes, hw-state item #2, written only with 0 and never read in the
   decompiled corpus; IDA's xref list for it is truncated (`...`). *What would resolve it:* the
   complete DATA XREF list for 0x566964 from `ePSXe.exe.i64` (needs IDA — not installed here; the
   `.i64` btree pages are not raw byte-scannable, a scan for the little-endian address found 0 hits),
   or decompiling the remaining referrers.
2. **`unknownA` (0x50C010, 16×20) and `unknownB` (0x50C150, 16×12).** Write-only state inside the
   0x290 IRQ/hw freeze blob; IDA lists **no** other xref for any of their 7 base symbols. *What would
   resolve them:* either they are dead/padding, or their readers are reached through a pointer whose
   provenance IDA folded away — a full binary xref dump would settle it. Fields intentionally left
   unnamed.
3. **`0x50C004..0x50C00F` (rcnt[3].mode/target/cmp).** IDA reports the range as `align 10h`, but
   `irq_clear_hw_regs` writes it through `dword_50BFD4[12] / dword_50BFD8[12] / dword_50BFDC[12]`.
   Confirm the item definition in IDA before emitting a packed struct that relies on it.
4. **`byte_526600[4]`** (first 4 bytes of the SIO state block) — no individual read/write found.
   *What would resolve it:* SIO module reconstruction (`src/sio.c`) or the missing referrers.
5. **`hw_state_tail_unknown` (0x50C224..0x50C24F, 44 bytes)** — inside the frozen blob, referenced by
   nothing; possibly extra staging fields or padding.
6. `hw_reg_read_word`/`hw_reg_read_half` return `rcnt.mode` including the artificial bit 12
   (0x1000) and never mask the upper bits; keep that behaviour when replacing the arrays with a
   struct (a "clean" mask would change guest-visible values).
