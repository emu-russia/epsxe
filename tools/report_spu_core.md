# SPU core global state (ePSXe.exe, `.data`) — reconstruction report

Scope: **A** 0x4E7100..0x4E7130, **B** 0x4E7128..0x4F75B0, **C** the whole
0x4E7100..0x4F75B0 cluster, **D** 0x463904..0x467110, **E** 0x4F7550..0x4F75D0.

Sources of evidence (all inside the workspace):

* `data.txt` / `rdata.txt` — IDA data-segment listing (addresses, decls, xrefs; xref
  lists are truncated with `...`, so the decompiled bodies were used as the primary
  evidence for *how* a global is touched).
* `tools/addr_map.tsv` — address → symbol/decl/size/gap.
* `decompiled/*.c` — raw Hex-Rays output: `spucore_*.c`, `spu_*.c`, `xa_*.c`,
  `save_load_state.c`, `loader_parse_cheat_entry.c`, `spucore_init_dsound.c`.
* `src/spucore.c`, `src/xa.c`, `src/spucore.h`, `src/pch.h`, `src/_gen/globals.{h,c}`.

## 0. Anchor facts (how the addresses were pinned down)

1. **`spu_ram` = 0x467100, size 0x80000** — `tools/addr_map.tsv`:
   `00467100 data spu_ram db 80000h dup(?) size=524288 gap=524288`; the gap is exactly
   524288, so the next symbol is 0x4E7100. **`spu_ram` therefore ends exactly where the
   SPU register block begins** (0x467100 + 0x80000 = 0x4E7100).
2. **`spu_voice_param` = 0x465540, 24 × 296 (0x1BC0)** — three independent proofs:
   * `spucore_freeze()` has exactly two *address-of* (`↑o`) references to `.data`
     (`data.txt`: `00465540 ; spucore_freeze+2BB↑o ...` and
     `00465550 ; spucore_freeze+7D↑o ...`), and the decompiled function has exactly two
     address-of expressions on globals: `&spu_voice_param[0].adsr_lower`
     (`decompiled/spucore_freeze.c:33`) and `(unsigned __int8 *)spu_voice_param`
     (`:191`). Hence `spu_voice_param` = 0x465540 and `.adsr_lower` = 0x465550
     (**struct offset 0x10**).
   * `spucore_write_voice_reg()` case 4 stores the pitch float at the *absolute*
     address `296*voice + 4609456` = `296*voice + 0x4655B0`
     (`decompiled/spucore_write_voice_reg.c:48`); the same value is
     `*((float *)p + 24)` with `p = &spu_voice_param[0].adsr_lower`
     (`decompiled/spucore_unfreeze.c:94`), i.e. struct offset 0x10 + 96 = 0x70.
     0x465540 + 0x70 = 0x4655B0 ✔ (jointly proves base *and* `adsr_lower` offset).
   * `spucore_generate_samples()` walks the array as
     `for (i = (_WORD *)(spu_voice_param + 94); (int)i < 4616542; i += 148)`
     (`decompiled/spucore_generate_samples.c:127`): 4616542 = 0x46715E and
     0x46715E − 24·0x128 = 0x46559E = 0x465540 + 94 → the anchor is voice_base+0x5E and
     the loop runs exactly 24 voices of 296 bytes, the last voice ending at 0x467100
     (= `spu_ram`).
   * `spucore_freeze.c:191` writes `0x1BC0` = 24 × 296 bytes from `spu_voice_param` ✔.
3. **`dword_4E7108` is the base of a 0x8020-byte work block, not a pointer**:
   `spucore_freeze.c:190` (`gzwrite(a2, (unsigned __int8 *)dword_4E7108, 0x8020u)`) and
   `spucore_unfreeze.c:247` (`gzread(a2, dword_4E7108, 32800)`). 0x4E7108 + 0x8020 =
   0x4EF128. The block's first dword is the XA sample rate (`xa_setup_adpcm_decoder()`
   writes `*a1 = 18900/37800/0` and `spucore_play_adpcm.c:24` re-reads
   `dword_44F7A0 = *(_DWORD *)dword_4E7108`), and its `+0x20` member is the sample array
   (`xa_decode_mono_blocks.c:28`: `v20 = (_WORD *)(a1 + 32)` = output).
4. **The 0x200-byte "SPU control block" of `spucore_freeze()` is a *stack
   serialization image*, not a `.data` array**: `spucore_freeze.c:22-23` declares
   `char Buffer[384]` at `[ebp-0x200]` and `char v22` at `[ebp-0x80]`; the code fills
   words of that buffer from the real globals and finally `gzwrite(..., Buffer, 0x200)`
   (`:188`). Row index *N* = byte offset 2·N; rows 0..0xBF (0..191) are 24 × 8 words of
   voice parameters, rows 0xC0..0xFF (192..255) are copies of the register mirrors
   (row-by-row table in §2).
5. `.data` symbol order is contiguous (no overlaps), so every "align"/`db ?` run found
   between two named symbols is real padding/reserved space — except where a pointer
   expression writes through the gap (`dword_4E710C`, `byte_4EF134`, see below).

## 1. Full address map of the SPU data area (0x463900 → 0x4F75D0)

| start | end | size | block | note |
|-------|-----|------|-------|------|
|0x463900|0x463904|0x004|SPU_NOISE_MODE|`spucore_noise_mode`; follows the Gauss table exactly|
|0x463904|0x463910|0x00C|DS_SCRATCH|IRQ addr + DirectSound Lock out-params|
|0x463910|0x465530|0x1C20|TEMP_SAMPLES|temp_samples[] (only first 0x100 used)|
|0x465530|0x465540|0x010|DS_CORE|stereo flag copy, DS cursors, `ppDS`, transfer ctrl|
|0x465540|0x467100|0x1BC0|SPU_VOICE_PARAM[24]|24 × 0x128; ends exactly at `spu_ram`|
|0x467100|0x4E7100|0x80000|spu_ram|SPU RAM image|
|0x4E7100|0x4E7108|0x008|SPU_REG_MIRROR|regs 1F801D98/D9A, DB0, DB2|
|0x4E7108|0x4EF128|0x8020|XA_WORK|XA/CD decoder work block (savestated as one block)|
|0x4EF128|0x4EF12C|0x004|*unknown*|unaccessed 4 bytes (see open question Q1)|
|0x4EF12C|0x4EF140|0x014|SPU_CTRL_MISC|spu_ram base copy, reverb vols, DS write cursor, status|
|0x4EF140|0x4F7142|0x8002|XA_STAGE|16-bit XA staging buffer + reverb-base mirror byte|
|0x4F7142|0x4F7148|0x006|*pad*|`align 10h` before 0x4F7148|
|0x4F7148|0x4F714C|0x004|SAMPLE_RATE_SEL|copy of `audio_sample_rate_mode`|
|0x4F714C|0x4F7150|0x004|*pad*|`align 10h` before 0x4F7150|
|0x4F7150|0x4F7354|0x204|SPU_OUT_BUFFER|mix buffer (0x200 bytes used)|
|0x4F7354|0x4F7550|0x1FC|RESERVED_4F7354|only used as loop-end *address*|
|0x4F7550|0x4F755C|0x00C|SPU_XFER_BLOCK|SPUCNT, transfer addr, pitch-mod enable|
|0x4F755C|0x4F7560|0x004|SPU_EXT_VOL_L|reg 1F801DB4 + 2 pad|
|0x4F7560|0x4F7584|0x024|DS_BUFFER_DESC|DirectSound `DSBUFFERDESC`|
|0x4F7584|0x4F75A8|0x024|SPU_MIX_DS_STATE|ext vol right, main vols, Lock sizes, DS/IRQ state|
|0x4F75A8|0x4F75D0|0x028|SPU_FLAGS_TAIL|xa flags, resampler, init flag, DInput mouse|

**Arithmetic check.** 0x4F75D0 − 0x463900 = 0x93CD0 = 605392 =
4 + 12 + 7200 + 16 + 7104 + 524288 + 8 + 32800 + 4 + 20 + 32770 + 6 + 4 + 4 + 516 + 508 +
12 + 4 + 36 + 36 + 40 ✔ (each term is one line of the table above).
The block also follows the previous `.data` symbol exactly: the Gauss table
`byte_45B900` (`db 700h dup(0), 7900h dup(?)`, 0x8000 bytes at 0x45B900,
`tools/addr_map.tsv` gap = 32768) ends at 0x45B900 + 0x8000 = 0x463900 ✔.

---

## Block: SPU_NOISE_MODE  @0x463900 size=0x4

evidence: `decompiled/spucore_write_register.c:46-51`, `spucore_read_register.c:31-36`,
`spucore_freeze.c:132-137`, `spucore_unfreeze.c:189-194`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|4|spucore_noise_mode|noise_mode_enable|uint32_t|regs 0x1F801D94 (lo) / 0xD96 (hi) assembled per half (`spucore_write_register.c:47,51`) and read back per half (`spucore_read_register.c:32,35`); freeze rows 202/203. `data.txt`: `00463900 spucore_noise_mode dd ?` — the symbol immediately before `dword_463904` |

`sizeof = 4` (0x463900..0x463904) ✔

## Block: DS_SCRATCH  @0x463904 size=0xC

evidence: `decompiled/spucore_read_register.c:52-54,67-69`, `spucore_write_register.c:71-74,87-89`,
`spucore_read_status_hi.c:4`, `spucore_write_status_hi.c:4`,
`spucore_decode_adpcm_block.c:23-38`, `spucore_update_dsound.c:24,66-71`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|2|dword_463904 (low)|spu_irq_addr|uint16_t|reg 0x1F801DA4 write/read (`spucore_write_register.c:71-74`, `spucore_read_register.c:52-54`); compared against the current ADPCM block address to raise the SPU IRQ (`spucore_decode_adpcm_block.c:23,27,33`)|
|0x002|2|dword_463904 (high)|spu_status_hi|uint16_t|reg 0x1F801DAE (`spucore_write_status_hi.c:4`: `HIWORD(dword_463904) = a1 & 0xF800`; `spucore_read_status_hi.c:4`); freeze row 215|
|0x004|4|lock_ptr1|ds_lock_ptr1|void *|1st `IDirectSoundBuffer::Lock` out pointer (`spucore_update_dsound.c:67,74`)|
|0x008|4|lock_ptr2|ds_lock_ptr2|void *|2nd Lock out pointer (`:69,75-83`)|

`sizeof = 0xC` (0x463904..0x463910) ✔

## Block: TEMP_SAMPLES  @0x463910 size=0x1C20

evidence: `data.txt` (`temp_samples db 1C20h dup(?)`), `decompiled/spucore_update_dsound.c:47-62,74`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x0000|0x1C20|temp_samples|temp_samples|int16_t[0xE10]|scratch for one 256-byte DirectSound chunk: 128 dwords of `spucore_output_buffer` are clamped to ±32767 and stored as 128 `int16` (`spucore_update_dsound.c:47-62`), then `qmemcpy(lock_ptr1, temp_samples, lock_size1)` (`:74`). **Only the first 0x100 bytes are ever written/read**; IDA declares the array as 0x1C20 bytes (which exactly fills the gap up to 0x465530), so the remaining 0x1B20 bytes are reserved/unknown |

## Block: DS_CORE  @0x465530 size=0x10

evidence: `decompiled/spucore_init_dsound.c:15`, `spucore_update_dsound.c:24,27-34`,
`spucore_read_dma_ctrl.c:4`, `spucore_write_dma_ctrl.c:4`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00|4|dword_465530|audio_stereo|uint32_t|`dword_465530 = audio_stereo_flag` (`spucore_init_dsound.c:15`); write-only in the decompiled code (read by the hand-written SPU core, cf. `src/_gen/globals.c`)|
|0x04|4|dword_465534|ds_play_cursor|uint32_t|1st `GetCurrentPosition` out param (`spucore_update_dsound.c:24`), compared with `dword_4F7598` (`:27-34`)|
|0x08|4|ppDS|ds_object|LPDIRECTSOUND|`DirectSoundCreate(...,&ppDS,...)` (`:16`), `Release` (`spucore_destroy.c:12`)|
|0x0C|2|word_46553C|spu_xfer_ctrl|uint16_t|reg 0x1F801DAC (`spucore_write_dma_ctrl.c:4`, `spucore_read_dma_ctrl.c:4`); freeze row 214|
|0x0E|2|(none)|-|uint8_t[2]|padding to 0x465540|

`sizeof = 0x10` (0x465530..0x465540) ✔

## Block: SPU_VOICE_PARAM[24]  @0x465540 size=0x1BC0

evidence: `decompiled/spucore_write_voice_reg.c`, `spucore_unfreeze.c:61-149`,
`spucore_freeze.c:46-101`, `spucore_voice_key_on.c`, `spucore_voice_key_off.c`,
`spucore_decode_adpcm_block.c`, `spucore_read_voice_reg.c`,
`spucore_generate_samples.c:127-243`; `src/spucore.h` field order.
Stride 296 = 0x128 (`spucore_freeze.c:97` `p_adsr_lower += 74` dwords; `:191` 0x1BC0 = 24·0x128).

`p = &voice->adsr_lower` = voice + 0x10 (used as the reference in freeze/unfreeze).

| off | size | ida field | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|4|volume_left|vol_left|uint32_t|reg 0 = `a3 & 0x3FFF` (`write_voice_reg.c:23`); unfreeze `*(p-4) = W0 & 0x3FFF` (`unfreeze.c:67`)|
|0x004|4|volume_right|vol_right|uint32_t|reg 2 (`:34`); unfreeze `*(p-3)` (`:82`)|
|0x008|4|pitch|vol_left_lo7|uint32_t|reg 0 `a3 & 0x7F` (`:30`); unfreeze `*(p-2)` (`:70`) — duplicate of the low bits of 0x000|
|0x00C|4|start_addr|vol_right_lo7|uint32_t|reg 2 `a3 & 0x7F` (`:41`); unfreeze `*(p-1)` (`:88`)|
|0x010|4|adsr_lower|vol_left_sweep|uint32_t|reg 0 bit14 (`:25`); unfreeze `p[0]` (`:65`); used to invert the mixed volume (`generate_samples.c:190`)|
|0x014|4|adsr_upper|vol_right_sweep|uint32_t|reg 2 bit14 (`:36`); `generate_samples.c:195`|
|0x018|4|current_adsr_vol|vol_left_sweep2|uint32_t|same value written twice by reg 0 (`:26`), restored as `p[2]` (`unfreeze.c:66`)|
|0x01C|4|repeat_addr|vol_right_sweep2|uint32_t|`write_voice_reg.c:37`, `unfreeze.c:85`|
|0x020|4|adsr_attack_mode|adsr_lo_bit13|uint32_t|reg 0 bit13 (`:27`), `unfreeze.c:68`|
|0x024|4|adsr_attack_shift|adsr_lo_bit13b|uint32_t|reg 2 bit13 (`:38`), `unfreeze.c:86`|
|0x028|4|adsr_attack_step|adsr_lo_bit15|uint32_t|reg 0 bit15 (`:29`), `unfreeze.c:69`|
|0x02C|4|adsr_decay_shift|adsr_lo_bit15b|uint32_t|reg 2 bit15 (`:40`), `unfreeze.c:87`|
|0x030|4|adsr_sustain_mode|pitch_value|uint32_t|**reg 4 = pitch** `a3 & 0x3FFF` (`:46`); restored by `unfreeze.c:92`; read back through the float at 0x70 (`read_voice_reg.c:11`)|
|0x034|4|adsr_sustain_dir|reg6_value|uint32_t|reg 6 raw (`:53`), `unfreeze.c:98`; copied to 0x7C on key-on (`voice_key_on.c:8,11`)|
|0x038|4|adsr_sustain_shift|adsr_lo_b15|uint32_t|reg 8 bit15 (`:58`), `unfreeze.c:103`|
|0x03C|4|adsr_sustain_step|adsr_lo_b8_14|uint32_t|reg 8 bits 8-14 (`:60`), `unfreeze.c:106`|
|0x040|4|adsr_sustain_level|adsr_lo_b4_7|uint32_t|reg 8 bits 4-7 (`:67`), `unfreeze.c:108`|
|0x044|4|adsr_release_mode|adsr_lo_b0_3|uint32_t|reg 8 bits 0-3 (`:65`), `unfreeze.c:113`|
|0x048|4|adsr_release_shift|adsr_hi_b15|uint32_t|reg A bit15 (`:73`), `unfreeze.c:119`|
|0x04C|4|adsr_envelope|adsr_hi_sustain_dir|uint32_t|reg A bit14 (`:77`), `unfreeze.c:120`; tested in the mixer as `*(i-9) == 1` (`generate_samples.c:157`)|
|0x050|4|loop_start_addr|adsr_hi_b6_12|uint32_t|reg A bits 6-12 (`:81`), `unfreeze.c:125`|
|0x054|4|voice_state|adsr_hi_b5|uint32_t|reg A bit5 (`:78`), `unfreeze.c:126`|
|0x058|4|pitch_mod_factor|adsr_hi_b0_4|uint32_t|reg A bits 0-4 (`:82`), `unfreeze.c:127`|
|0x05C|4|unknown17|adsr_volume|uint32_t|reg 0xC `a3 << 9` (`:90`), `unfreeze.c:143`; game reads it `>> 9` (`read_voice_reg.c:23-35`); the mixer accumulates it to 0xFFFFFF (`generate_samples.c:137-241`)|
|0x05E|2|(alias of 0x05C)|adsr_volume_hi|uint16_t|mixer reads the high word as the 0..0xFF modulation value (`generate_samples.c:189`, `i` = voice+0x5E)|
|0x060|4|pitch_multiplier|repeat_addr|uint32_t|reg 0xE raw (`:94`), `unfreeze.c:147`; used as the loop-back ADPCM block address and compared with the current one in `decode_adpcm_block.c:42,52,55,61`|
|0x064|4|current_block_addr|adsr_phase|uint32_t|0/off, 1/attack, 2/decay, 3/sustain, 4/release: set by `voice_key_on.c:9` (1), `voice_key_off.c:9` (4), `decode_adpcm_block.c:41,48`, switched on in the mixer (`generate_samples.c:129-188,240-241`)|
|0x068|4|current_sample_addr|adpcm_state_flag|uint32_t|zeroed on key on/off (`voice_key_on.c:10`, `voice_key_off.c:14`)|
|0x06C|4|adpcm_s0|sample_pos|uint32_t|32-bit ADPCM block position accumulator, 0..0x1BFFFF (0x1C0000 = 28 samples/block) — `generate_samples.c:206-234`; zeroed on key-on (`voice_key_on.c:12`)|
|0x06E|2|(alias of 0x06C)|sample_pos_hi|uint16_t|mixer uses `>> 16` as the index of the current sample inside the decoded block (`generate_samples.c:222`, `i[8]`)|
|0x070|4|adpcm_s1|pitch_float|float|pitch/4096 (`write_voice_reg.c:48`, `unfreeze.c:94`), scaled back `* 4096.0` for reg-4 readback (`read_voice_reg.c:11`)|
|0x074|4|sample_history[0]|pitch_step_fixed|uint32_t|`(int)(pitch/4096*65536)` (`write_voice_reg.c:50`, `unfreeze.c:95`); added to 0x06C once per output sample (`generate_samples.c:227`)|
|0x078|4|sample_history[1]|adpcm_ready|uint32_t|zeroed on key on/off (`voice_key_on.c:10`, `voice_key_off.c:14`) — never read in the decompiled code|
|0x07C|4|sample_history[2]|adpcm_block_addr|uint32_t|current ADPCM block address in 8-byte units: `spu_ram[2*v2]` ⇔ byte 8·v2 (`decode_adpcm_block.c:25,63`), `+= 2` per block (`:39-40`), loaded from 0x034 on key-on (`voice_key_on.c:8,11`), compared to the IRQ address (`:27,33`)|
|0x080|4|sample_history[3]|adpcm_last|int32_t|first ADPCM predictor history sample (`decode_adpcm_block.c:73,78-87`)|
|0x084|4|sample_history[4]|adpcm_last2|int32_t|second ADPCM predictor history sample (`:73,78,83`)|
|0x088|0x70|sample_history[5..32] *and* block_status/unknown3A..unknown3D|decoded[28]|int32_t[28]|28 decoded ADPCM samples: written 2 per loop at `0x88+8*v15` and `0x88+8*v15+4` (`decode_adpcm_block.c:81,88`), fully cleared by `memset(&sample_history[5], 0, 0x70)` (`:97`), read by the mixer at `0x88 + 4*idx` (`generate_samples.c:222`). IDA splits this 0x70-byte span into `sample_history[5..28]` + `block_status`(0x0E4) + `unknown3A..unknown3D`(0x0E8..0x0F4); those five names are never referenced|
|0x0F8|4|unknown3E|decode_count|uint32_t|number of samples produced by the last decode, 2 = end-of-block (`decode_adpcm_block.c:41,48`), 0 on key-on (`voice_key_on.c:13`); the mixer decodes a new block while it is 0 and kills the voice when it is 2 (`generate_samples.c:202-220,240-241`)|
|0x0FC|4|unknown3F|?|uint32_t|not referenced anywhere in the decompiled code|
|0x100|4|unknown40|?|uint32_t|not referenced anywhere in the decompiled code|
|0x104|4|unknown41|?|uint32_t|not referenced anywhere in the decompiled code|
|0x108|4|(none)|?|uint32_t|not referenced|
|0x10C|4|(none)|?|uint32_t|not referenced|
|0x110|4|(none)|?|uint32_t|not referenced|
|0x114|4|pitch_mod_param|adsr_attack_rate|int32_t|`dword_44F208[adsr_lo_b8_14]` (`write_voice_reg.c:63`), `unfreeze.c:107`; added `<<6` to the envelope in attack phase (`generate_samples.c:137`)|
|0x118|4|pitch_mod_param2|adsr_decay_rate|int32_t|`-dword_44F408[adsr_lo_b4_7]` (`:68`), `unfreeze.c:114`; decay phase (`generate_samples.c:146`)|
|0x11C|4|unknown47|adsr_sustain_threshold|int32_t|`dword_44F648[adsr_lo_b0_3]` (`:69`), `unfreeze.c:115`; sustain level limit (`generate_samples.c:147-151`)|
|0x120|4|unknown48|adsr_sustain_rate|int32_t|`±dword_44F448[adsr_hi_b6_12]` (`:86`, sign from sustain direction), `unfreeze.c:130-138`; sustain phase (`generate_samples.c:156`)|
|0x124|4|unknown49|adsr_release_rate|int32_t|`-dword_44F688[adsr_hi_b0_4]` (`:87`), `unfreeze.c:139`; release phase (`generate_samples.c:174`)|

**Size check:** last field at 0x124 + 4 = 0x128 = 296 ✔, ×24 = 7104 = 0x1BC0 ✔
(0x465540..0x467100 = `spu_ram`).

## Block: SPU_REG_MIRROR  @0x4E7100 size=0x8

evidence: `decompiled/spucore_write_register.c:53-60,90-96`,
`spucore_read_register.c:37-42,70-75`, `spucore_freeze.c:139-143,166-170`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|4|dword_4E7100|spu_ctrl_d98|uint32_t|regs 1F801D98 (lo) / 1F801D9A (hi) assembled from two 16-bit writes (`spucore_write_register.c:54,59`) and read back per half (`spucore_read_register.c:38,41`); freeze rows 204/205|
|0x004|2|word_4E7104|cd_vol_left_db0|uint16_t|reg 0xDB0 (`:91`), read `read_register.c:71`; freeze row 216|
|0x006|2|word_4E7106|cd_vol_right_db2|uint16_t|reg 0xDB2 (`:95`), freeze row 217|

`sizeof = 8` = 0x4E7100..0x4E7108 ✔

## Block: XA_WORK  @0x4E7108 size=0x8020  (savestated as one block)

evidence: `decompiled/xa_setup_adpcm_decoder.c`, `xa_decode_wrapper.c`,
`xa_decode_mono_blocks.c:28,57,77,79`, `xa_decode_stereo_blocks.c:28,56,76,79`,
`xa_clear_adpcm_state.c`, `spucore_freeze.c:190`, `spucore_unfreeze.c:247-250`,
`spucore_play_adpcm.c`, `spu_play_adpcm.c:12-14`, `spucore_generate_samples.c:38-123`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x0000|4|dword_4E7108|xa_rate|uint32_t|`*a1 = 37800 / 18900 / 0` (`xa_setup_adpcm_decoder.c:18,24,81,83`); copied into `dword_44F7A0` (`spucore_play_adpcm.c:24`) and used as the resample step (`spucore_generate_samples.c:41`); also the block base for freeze/unfreeze|
|0x0004|4|*(IDA shows `align 10h`)*|xa_bytes_per_group|uint32_t|`a1[1] = 8` (stereo) / `4` (mono) (`xa_setup_adpcm_decoder.c:30,33,36`), checked at `:50`; IDA has no symbol because the access is `a1[1]` on a pointer|
|0x0008|4|dword_4E7110|xa_stereo|uint32_t|`a1[2] = 0/1` from XA coding info (`:38,41,56,60,64`); selects the stereo path in `spucore_generate_samples.c:46`|
|0x000C|4|dword_4E7114|xa_sample_count|uint32_t|`a1[3] = 4032` (mono) / `2016` (stereo) (`:44,52,57`); `spucore_play_adpcm.c:15,20,39`; copy length `4*count` (`generate_samples.c:56,94`); sanity-clamped to ≤ 4096 on unfreeze (`spucore_unfreeze.c:249`)|
|0x0010|8|(8 unnamed `db ?` at 0x4E7118)|xa_adpcm_ch0[2]|uint32_t[2]|`xa_clear_adpcm_state(a1 + 4)` zeroes `a1[4],a1[5]` (`:43` + `xa_clear_adpcm_state.c:4-5`); passed to the decoder as `(int *)(a1 + 16)` (`xa_decode_stereo_blocks.c:56`)|
|0x0018|8|(8 unnamed `db ?` at 0x4E7120)|xa_adpcm_ch1[2]|uint32_t[2]|`xa_clear_adpcm_state(a1 + 6)` (`:49`), decoder state passed as `(int *)(a1 + 24)` (`xa_decode_stereo_blocks.c:76`)|
|0x0020|0x8000|byte_4E7128|xa_samples|int16_t[0x4000]|decoder output base: `v20 = (_WORD *)(a1 + 32)` (`xa_decode_mono_blocks.c:28`, `xa_decode_stereo_blocks.c:28`), written 56 words per inner iteration, 18×4 iterations → at most 4032 int16 = 8064 bytes; source of the staging copy (`generate_samples.c:56,94`)|

**Size check:** 0x20 + 0x8000 = 0x8020 ✔ = the `gzwrite/gzread` size; block spans
0x4E7108..0x4EF128.

*Ambiguity:* IDA declares `byte_4E7128 db 8004h dup(?)` (0x4E7128..0x4EF12C), i.e. 4 bytes
longer than 0x8020 allows. Since the savestate block is exactly 0x8020, the sample array
must be 0x8000 and 0x4EF128..0x4EF12C (4 bytes) is either the array's unused tail or
padding (open question Q1). Only 0x1F80 of the 0x8000 bytes are ever written by the XA
decoder.

## Block: SPU_CTRL_MISC  @0x4EF12C size=0x14

evidence: `decompiled/spucore_init.c:8`, `spucore_write_register.c:21-25,61-67`,
`spucore_read_register.c:19-23,43-48`, `spucore_update_dsound.c:24`,
`spucore_freeze.c:121-124,144-149`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00|4|spu_ram_ptr|spu_ram_ptr|void *|`spu_ram_ptr = (int)spu_ram` (`spucore_init.c:8`) → holds 0x467100; **never read** in the decompiled code (only `spucore_init+D↑w`)|
|0x04|2|spucore_reverb_vol_left|reverb_vol_left|uint16_t|reg 0xD84 (`spucore_write_register.c:22`), read `read_register.c:20`, freeze row 194|
|0x06|2|spucore_reverb_vol_right|reverb_vol_right|uint16_t|reg 0xD86 (`:25`), freeze row 195|
|0x08|4|byte_4EF134|ds_write_cursor|uint32_t|2nd `GetCurrentPosition` out param (`spucore_update_dsound.c:24`). IDA only has a 1-byte symbol at 0x4EF134; the other 3 bytes (0x4EF135..0x4EF137) are unnamed because the store is 4 bytes wide|
|0x0C|4|dword_4EF138|spu_status_d9c|uint32_t|reg 0xD9C (lo) / 0xD9E (hi) (`spucore_write_register.c:62,66`), read `read_register.c:44,47`; freeze rows 206/207|
|0x10|4|`align 10h` at 0x4EF13C|(pad)|uint8_t[4]|padding so that 0x4EF140 is 16-byte aligned|

`sizeof = 0x14` = 0x4EF12C..0x4EF140 ✔

## Block: XA_STAGE  @0x4EF140 size=0x8002

evidence: `decompiled/spucore_generate_samples.c:56,73-75,94,110`,
`spucore_write_register.c:68-70`, `spucore_read_register.c:49-51`,
`spucore_freeze.c:151`, `spucore_unfreeze.c:207-209`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x0000|2|word_4EF140|xa_stage|int16_t[0x4000]|destination of `qmemcpy(word_4EF140, byte_4E7128, 4*count)` (`generate_samples.c:56,94`) and source of the resampler: stereo `word_4EF140[2*(pos&0x3FFE)]` + `byte_4EF142[2*(pos&0x3FFE)]` (`:73-74`), mono `word_4EF140[pos & 0x3FFF]` (`:110`)|
|0x0002|0x7FFE|byte_4EF142 (first 0x7FFE bytes)|xa_stage (cont.)|int16_t[0x3FFF]|same buffer; IDA starts a second symbol at +2 because the code indexes it as a byte array|
|0x8001|1|byte_4EF142[0x3FFF]|reverb_base_da2|uint8_t|reg 0x1F801DA2 write `byte_4EF142[0x3FFF] = a2` (`spucore_write_register.c:69`), read `spucore_read_register.c:50`, freeze row 209 / unfreeze `:208` — stored in the **last byte** of the buffer|
|0x8000|1|(none; part of byte_4EF142's extent)|-|uint8_t|never accessed|

`sizeof = 0x8002` = 0x4EF140..0x4F7142 ✔. 0x4F7142..0x4F7148 (6 bytes) is `align 10h` padding.

## Block: SAMPLE_RATE_SEL  @0x4F7148 size=0x4

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00|4|dword_4F7148|audio_sample_rate_mode|uint32_t|`dword_4F7148 = audio_sample_rate_mode` (`spucore_init_dsound.c:14`); global `audio_sample_rate_mode` is at 0x44F710 (`data.txt`). Write-only in the decompiled code |

0x4F714C..0x4F7150 = `align 10h` padding (4 bytes).

## Block: SPU_OUT_BUFFER  @0x4F7150 size=0x204 (0x200 used)

evidence: `decompiled/spucore_generate_samples.c:45-80,123,199-238`,
`spucore_update_dsound.c:48-62`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|4|spucore_output_buffer|mix_out|int32_t[0x81]|`memset(&spucore_output_buffer, 0, 0x200)` (`generate_samples.c:123`); the mixer writes 64 pairs at `[v-1]`/`[v]` for `v = 0x4F7154 .. 0x4F7354` step 8 (`:199-238`, `v23`), i.e. exactly 128 dwords=0x200 bytes|
|0x004|0x200|byte_4F7154|mix_out (cont.)|int32_t[0x80]|same buffer; IDA's second symbol exists because both loops start at `byte_4F7154` and write `[v-4]` + `[v]`|
|0x200|4|(none)|(never written)|uint8_t[4]|the sentinel `dword_4F7354` starts here; no loop writes this dword|

The buffer is consumed by `spucore_update_dsound()`: dwords 0..127 are clamped to
[-32767, 32767] and copied as 16-bit into `temp_samples` (`spucore_update_dsound.c:48-62`),
interleaved L,R (even index = left, odd = right).

## Block: RESERVED_4F7354  @0x4F7354 size=0x1FC

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|0x1FC|dword_4F7354 (`dd 7Fh dup(?)`)|unknown_4F7354|uint8_t[0x1FC]|referenced **only** as an address constant: `while ((int)v23 < (int)dword_4F7354)` (`spucore_generate_samples.c:80,116,238`). No read or write of its contents exists in any decompiled function → reserved/unknown |

## Block: SPU_XFER_BLOCK  @0x4F7550 size=0xC

evidence: `spucore_read_cnt.c:4`, `spucore_write_cnt.c:4`,
`spucore_set_dma_address.c:6`, `spucore_dma_read_fifo.c:6`, `spucore_dma_write_fifo.c:7-10`,
`spucore_dma.c:43-58`, `spucore_read_register.c:55-63`, `spucore_write_register.c:75-83`,
`spucore_decode_adpcm_block.c:27,33`, `spucore_freeze.c:156-164`, freeze rows 213/200/201

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00|2|word_4F7550|spucnt_dAA|uint16_t|reg 0x1F801DAA (`spucore_write_cnt.c:4` / `spucore_read_cnt.c:4`); the SPU IRQ-enable bit 6 is tested before raising the IRQ (`spucore_decode_adpcm_block.c:27,33`); freeze row 213|
|0x02|2|`align 4`|(pad)|uint8_t[2]|padding|
|0x04|4|dword_4F7554|spu_xfer_addr|uint32_t|reg 0xDA6 `= 8*a1` (`spucore_set_dma_address.c:6`), read as `>>3` (`read_register.c:56`); the transfer FIFO reg 0xDA8 reads/writes `spu_ram[spu_xfer_addr]` and advances by 2 with wrap `& 0x7FFFF` (`spucore_dma_read_fifo.c:6-7`, `spucore_dma_write_fifo.c:8-10`); DMA4 (0x1000201) bulk-writes it (`spucore_dma.c:43-58`)|
|0x08|4|spucore_pitchmod_enable|pitchmod_enable|uint32_t|regs 0xD90 (lo) / 0xD92 (hi) (`spucore_write_register.c:40,44`), read back per half (`read_register.c:26,29`); one bit per voice gates the voice from the mixer (`generate_samples.c:130`); freeze rows 200/201|

`sizeof = 0xC` = 0x4F7550..0x4F755C ✔ (0x4F7552..0x4F7554 is `align 4` padding)

## Block: SPU_EXT_VOL_L  @0x4F755C size=0x4

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00|2|word_4F755C|ext_vol_left_db4|uint16_t|reg 0xDB4 (`spucore_write_register.c:98`), read `read_register.c:77`; freeze row 218|
|0x02|2|`align 10h`|(pad)|uint8_t[2]|padding before the DirectSound struct|

## Block: DS_BUFFER_DESC  @0x4F7560 size=0x24

evidence: `decompiled/spucore_init_dsound.c:77-83`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00|4|dword_4F7560|dwSize|uint32_t|= 36 = sizeof(DSBUFFERDESC) with DX7+ headers (`spucore_init_dsound.c:80`)|
|0x04|4|dword_4F7564|dwFlags|uint32_t|= 16392 = 0x4008 (`:81`)|
|0x08|4|dword_4F7568|dwBufferBytes|uint32_t|= the DirectSound buffer size (`:78`)|
|0x0C|4|(none)|dwReserved|uint32_t|zeroed by `memset(&dword_4F7560, 0, 0x24)` (`:77`)|
|0x10|4|byte_4F7570|lpwfxFormat|LPWAVEFORMATEX|`*(_DWORD *)byte_4F7570 = &v3` — points at the local WAVEFORMATEX (`:82`)|
|0x14|0x10|byte_4F7570 (rest)|guid3DAlgorithm|GUID|zeroed by the 0x24-byte memset (`:77`)|

`sizeof = 0x24` = 0x4F7560..0x4F7584 ✔ (IDA names only 0x4F7560/64/68 as dwords and calls
the remaining 0x14 bytes `byte_4F7570`)

## Block: SPU_MIX_DS_STATE  @0x4F7584 size=0x24

evidence: `spucore_write_register.c:100-103`, `spucore_read_register.c:79-81`,
`spucore_generate_samples.c:132-133`, `spucore_update_dsound.c:25-95`,
`spucore_decode_adpcm_block.c:29,35`, `spucore_read_register.c:8`,
`spucore_write_register.c:8`, `save_load_state.c:10,43`, freeze rows 192/193/219

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00|2|word_4F7584|ext_vol_right_db6|uint16_t|reg 0xDB6 (`spucore_write_register.c:101`), freeze row 219|
|0x02|2|spucore_mainvol_left|mainvol_left|uint16_t|reg 0xD80 `a2 & 0x3FFF` (`:15`), read `read_register.c:14`; used as the master left volume (`generate_samples.c:132`); freeze row 192|
|0x04|4|spucore_mainvol_right|mainvol_right|uint32_t|reg 0xD82; **all accesses are 16-bit** — `LOWORD(spucore_mainvol_right) = a2 & 0x3FFF` (`spucore_write_register.c:18`), `LOWORD(v2) = spucore_mainvol_right` (`spucore_read_register.c:17`), `(unsigned __int16)spucore_mainvol_right` (`generate_samples.c:133`), freeze row 193 stores the low word. IDA declares the symbol as `dd ?`, so 0x4F758A..0x4F758C is either the unused high half or padding |
|0x08|4|lock_size2|ds_lock_size2|uint32_t|4th `Lock` out param (`spucore_update_dsound.c:69,79-82`)|
|0x0C|4|lock_size1|ds_lock_size1|uint32_t|3rd `Lock` out param (`:67,74,85`)|
|0x10|4|dword_4F7594|output_mute|uint32_t|1 while the save/load dialog runs (`save_load_state.c:10,43`); when set, `spucore_update_dsound()` stops generating and outputs silence (`:40-58`)|
|0x14|4|dword_4F7598|ds_write_pos|uint32_t|current DirectSound write offset, advanced by 256 per chunk and wrapped at `audio_buffer_size_bytes` (`:25-94`)|
|0x18|4|`align 10h`|(pad)|uint8_t[4]|padding|
|0x1C|4|dword_4F75A0|spu_irq_pending|uint32_t|set to 1 when the ADPCM block address hits the IRQ address (`spucore_decode_adpcm_block.c:29,35`), cleared on any register read/write (`spucore_read_register.c:8`, `spucore_write_register.c:8`), tested in the DS update loop (`spucore_update_dsound.c:16,38`)|
|0x20|4|dword_4F75A4|spu_irq_wait|uint32_t|counts the DS iterations spent while `spu_irq_pending==1`, saturating at 0x40 (`spucore_update_dsound.c:18-19,23`)|

`sizeof = 0x24` = 0x4F7584..0x4F75A8 ✔

## Block: SPU_FLAGS_TAIL  @0x4F75A8 size=0x28

evidence: `spucore_play_adpcm.c:10`, `loader_parse_cheat_entry.c:38-39`,
`spu_read_register.c:6,43`, `spucore_read_voice_reg.c:17-19`,
`spucore_generate_samples.c:44,81,117`, `spucore_decode_adpcm_block.c:95`,
`spucore_init.c:20`, `spucore_destroy.c:6-7`, `spucore_play_adpcm.c:26,38`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00|1|sound_use_xa|sound_use_xa|uint8_t|config flag; gates XA decoding (`spucore_play_adpcm.c:10`, `spu_play_adpcm.c:9`)|
|0x01|1|`align 2`|(pad)|uint8_t|padding|
|0x02|1|unknown_cd_setting|cd_reg_c_read_hack|uint8_t|per-game cheat-DB flag (`loader_parse_cheat_entry.c:38-39`); when non-zero, reads of voice register 0xC return `rand() & 1` (`spucore_read_voice_reg.c:17-19`, `spu_read_register.c:6,43`)|
|0x03|1|`align 4`|(pad)|uint8_t|padding|
|0x04|4|flt_4F75AC|xa_phase|float|fractional resampler accumulator, saved/restored around the XA fill loops (`generate_samples.c:44,81,117`)|
|0x08|4|dword_4F75B0|xa_pos_len|uint32_t|low word = integer resample position, high word = chunk length in staging units (`generate_samples.c:39-43,50,61,64,82,88,99,102,118`; `spucore_play_adpcm.c:26,38`)|
|0x0C|2|word_4F75B4|adpcm_decode_overflow|uint16_t|incremented when the ADPCM decoder bails out (sample out of range / end of block) (`spucore_decode_adpcm_block.c:95`)|
|0x0E|0xA|`align 10h`|(pad)|uint8_t[10]|padding (0x4F75B6..0x4F75C0)|
|0x18|4|spucore_init_flag|init_flag|uint32_t|set to 1 at the end of `spucore_init()` (`:20`), guards `spucore_destroy()` (`:6-7`)|
|0x1C|4|`align 8`|(pad)|uint8_t[4]|padding (0x4F75C4..0x4F75C8)|
|0x20|4|g_pMouseDevice|g_pMouseDevice|void *|DirectInput mouse device (not SPU): `diAcquireAllDevices`/`diUnacquireAllDevices` xrefs in `data.txt`|
|0x24|4|`align 10h`|(pad)|uint8_t[4]|padding (0x4F75CC..0x4F75D0); the next symbol is `g_EffectBuffer1` at 0x4F75D0 (out of scope)|

`sizeof = 0x28` = 0x4F75A8..0x4F75D0 ✔

---

## 2. `spucore_freeze()` savestate geometry (derived, cross-checked)

`int spucore_freeze(const char *name, int gz)` → `int spucore_unfreeze(int, _DWORD *gz)`
(`decompiled/spucore_freeze.c`, `spucore_unfreeze.c`).

| # | size | source | meaning |
|---|------|--------|---------|
|1|7|`sprintf(Buffer,"%s",name)`, `*(_DWORD*)&Buffer[3]=564744`|header/magic|
|2|8|`"ISPU"`|block signature (checked by `strncmp(Str1,"ISPU",4)` in unfreeze `:251`)|
|3|8|`0x89DF800000002`|version/format tag|
|4|**0x200**|stack image (`char Buffer[384]` + `char v22` at `ebp-0x80`)|serialized register/voice image, see table below|
|5|**0x80000**|`spu_ram` @0x467100|SPU RAM|
|6|**0x8020**|`dword_4E7108` @0x4E7108 (`XA_WORK`)|XA/CD decoder work block; unfreeze additionally reloads `dword_44F7A0 = *(DWORD*)dword_4E7108` and clamps `dword_4E7114 ≤ 4096` (`spucore_unfreeze.c:248-250`)|
|7|**0x1BC0**|`spu_voice_param` @0x465540|24 voice parameter blocks (read only when the ISPU tag matched)|

### 0x200 image, row N ⇒ byte offset 2·N

Rows 0..191: 24 voices × 8 word-rows (voice `v` at byte 16·v; word `k` = 2·k):
voice offsets are relative to `spu_voice_param[v]`.

| row | voice off | content | freeze | unfreeze |
|-----|-----------|---------|--------|----------|
|8v+0|0x000|vol_left (14b) \| flag(0x010\|0x018)<<14 \| flag(0x020)<<13 \| flag(0x028)<<15 \| vol_left[6:0] into 0x008|`freeze.c:46-50`|`unfreeze.c:61-71`|
|8v+1|0x004|vol_right (14b) \| (0x014\|0x01C)<<14 \| (0x024)<<13 \| (0x02C)<<15 \| (0x00C)|`freeze.c:52-57`|`unfreeze.c:80-89`|
|8v+2|0x030|reg 4 (pitch) 14 bits|`freeze.c:59-61`|`unfreeze.c:90-96` (also rebuilds 0x070 float and 0x074 fixed)|
|8v+3|0x034|reg 6 raw|`freeze.c:63-65`|`unfreeze.c:97-99`|
|8v+4|0x038..0x044|reg 8 (ADSR lo) rebuilt from 0x038/0x03C/0x040/0x044|`freeze.c:67-73`|`unfreeze.c:100-116` (rebuilds 0x114/0x118/0x11C from `dword_44F208/44F408/44F648`)|
|8v+5|0x048..0x058|reg A (ADSR hi) from 0x058/0x054/0x050/0x04C/0x048 (bit 13 not stored)|`freeze.c:74-80`|`unfreeze.c:117-140` (rebuilds 0x120/0x124 from `dword_44F448/44F688`)|
|8v+6|0x05C|`(uint16)(envelope >> 9)`|`freeze.c:81-84`|`unfreeze.c:141-145` (`p[19] = w << 9`)|
|8v+7|0x060|reg 0xE (repeat address)|`freeze.c:85-88`|`unfreeze.c:146-148`|

Rows 192..255 (bytes 0x180..0x1FF, the `v22` area) — the switch is on `v17 = 2·(row−192)`:

| row | case | global copied | freeze | unfreeze |
|-----|------|---------------|--------|----------|
|192|0|`spucore_mainvol_left` @0x4F7586|`freeze.c:114-116`|`unfreeze.c:171-173`|
|193|2|`spucore_mainvol_right` @0x4F7588 (low word)|`:117-119`|`:174-176`|
|194|4|`spucore_reverb_vol_left` @0x4EF130|`:120-122`|`:177-179`|
|195|6|`spucore_reverb_vol_right` @0x4EF132|`:123-125`|`:180-182`|
|196-199|8,10,12,14|— (not saved, remain 0)|-|-|
|200|16|`spucore_pitchmod_enable` low|`:126-128`|`:183-185`|
|201|18|`spucore_pitchmod_enable` high|`:129-131`|`:186-188`|
|202|20|`spucore_noise_mode` @0x463900 low|`:132-134`|`:189-191`|
|203|22|`spucore_noise_mode` @0x463900 high|`:135-137`|`:192-194`|
|204|24|`dword_4E7100` low|`:138-140`|`:195-197`|
|205|26|`dword_4E7100` high|`:141-143`|`:198-200`|
|206|28|`dword_4EF138` low|`:144-146`|`:201-203`|
|207|30|`dword_4EF138` high|`:147-149`|`:204-206`|
|208|32|—|-|-|
|209|34|`byte_4EF142[0x3FFF]` (reverb base, 0x4F7141)|`:150-152`|`:207-209`|
|210|36|`dword_463904` low (IRQ address)|`:153-155`|`:210-212`|
|211-212|38,40|—|-|-|
|213|42|`spucore_read_cnt()` → `word_4F7550`|`:156-158`|`:213-215` (via `spucore_write_cnt`)|
|214|44|`spucore_read_dma_ctrl()` → `word_46553C`|`:159-161`|`:216-218`|
|215|46|`spucore_read_status_hi()` → high word of `dword_463904`|`:162-164`|`:219-221`|
|216|48|`word_4E7104`|`:165-167`|`:222-224`|
|217|50|`word_4E7106`|`:168-170`|`:225-227`|
|218|52|`word_4F755C`|`:171-173`|`:228-230`|
|219|54|`word_4F7584`|`:174-176`|`:231-233`|
|220-255|56..62|— (never written)|-|-|

## 3. Proposed C structures

```c
#pragma pack(push,1)

/* -------- 0x463900, size 0x04 ------------------------------------------ */
typedef struct SPU_NOISE_MODE {
    uint32_t noise_mode_enable; /* @0x463900 spucore_noise_mode (D94/D96)      */
} SPU_NOISE_MODE;               /* sizeof == 0x04 */

/* -------- 0x463904, size 0x0C ------------------------------------------- */
typedef struct SPU_DS_SCRATCH {
    uint16_t spu_irq_addr;      /* @0x00 dword_463904 low  (reg 1F801DA4)      */
    uint16_t spu_status_hi;     /* @0x02 dword_463904 high (reg 1F801DAE)      */
    void    *ds_lock_ptr1;      /* @0x04 lock_ptr1                             */
    void    *ds_lock_ptr2;      /* @0x08 lock_ptr2                             */
} SPU_DS_SCRATCH;               /* sizeof == 0x0C */

/* -------- 0x463910, size 0x1C20 (only first 0x100 used) ----------------- */
typedef struct SPU_DS_TEMP {
    int16_t temp_samples[0xE10];/* @0x0000 temp_samples                        */
} SPU_DS_TEMP;                  /* sizeof == 0x1C20 */

/* -------- 0x465530, size 0x10 ------------------------------------------ */
typedef struct SPU_DS_CORE {
    uint32_t audio_stereo;      /* @0x00 dword_465530                          */
    uint32_t ds_play_cursor;    /* @0x04 dword_465534                          */
    void    *ds_object;         /* @0x08 ppDS                                  */
    uint16_t spu_xfer_ctrl;     /* @0x0C word_46553C (reg 1F801DAC)            */
    uint8_t  pad_0E[2];         /* @0x0E                                       */
} SPU_DS_CORE;                  /* sizeof == 0x10 */

/* -------- 0x465540, size 24*0x128 = 0x1BC0 ----------------------------- */
typedef struct SPU_VOICE_PARAM {
    uint32_t vol_left;          /* +0x000 volume_left                          */
    uint32_t vol_right;         /* +0x004 volume_right                         */
    uint32_t vol_left_lo7;      /* +0x008 pitch  (reg0 bits0-6)                */
    uint32_t vol_right_lo7;     /* +0x00C start_addr (reg2 bits0-6)            */
    uint32_t vol_left_sweep;    /* +0x010 adsr_lower                           */
    uint32_t vol_right_sweep;   /* +0x014 adsr_upper                           */
    uint32_t vol_left_sweep2;   /* +0x018 current_adsr_vol                     */
    uint32_t vol_right_sweep2;  /* +0x01C repeat_addr                          */
    uint32_t adsr_lo_bit13;     /* +0x020 adsr_attack_mode                     */
    uint32_t adsr_lo_bit13b;    /* +0x024 adsr_attack_shift                    */
    uint32_t adsr_lo_bit15;     /* +0x028 adsr_attack_step                     */
    uint32_t adsr_lo_bit15b;    /* +0x02C adsr_decay_shift                     */
    uint32_t pitch;             /* +0x030 adsr_sustain_mode (reg 4 value)      */
    uint32_t reg6;              /* +0x034 adsr_sustain_dir                     */
    uint32_t adsr_lo_b15;       /* +0x038 adsr_sustain_shift                   */
    uint32_t adsr_lo_b8_14;     /* +0x03C adsr_sustain_step                    */
    uint32_t adsr_lo_b4_7;      /* +0x040 adsr_sustain_level                   */
    uint32_t adsr_lo_b0_3;      /* +0x044 adsr_release_mode                    */
    uint32_t adsr_hi_b15;       /* +0x048 adsr_release_shift                   */
    uint32_t adsr_sustain_dir;  /* +0x04C adsr_envelope                        */
    uint32_t adsr_hi_b6_12;     /* +0x050 loop_start_addr                      */
    uint32_t adsr_hi_b5;        /* +0x054 voice_state                          */
    uint32_t adsr_hi_b0_4;      /* +0x058 pitch_mod_factor                     */
    union {                     /* +0x05C adsr_volume / unknown17 (0..0xFFFFFF) */
        uint32_t adsr_volume;
        struct { uint16_t adsr_volume_lo, adsr_volume_hi; };
    };
    uint32_t repeat_addr;       /* +0x060 pitch_multiplier (reg 0xE)           */
    uint32_t adsr_phase;        /* +0x064 current_block_addr                   */
    uint32_t adpcm_state_flag;  /* +0x068 current_sample_addr                  */
    union {                     /* +0x06C adpcm_s0 / sample position           */
        uint32_t sample_pos;    /*   0..0x1BFFFF = 28 samples << 16            */
        struct { uint16_t sample_pos_lo, sample_pos_hi; }; /* hi = sample 0..27 */
    };
    float    pitch_float;       /* +0x070 adpcm_s1 (pitch/4096)                */
    uint32_t pitch_step;        /* +0x074 sample_history[0] (pitch*16)         */
    uint32_t adpcm_ready;       /* +0x078 sample_history[1]                    */
    uint32_t adpcm_block_addr;  /* +0x07C sample_history[2] (8-byte units)     */
    int32_t  adpcm_last;        /* +0x080 sample_history[3]                    */
    int32_t  adpcm_last2;       /* +0x084 sample_history[4]                    */
    int32_t  decoded[28];       /* +0x088 sample_history[5..] + block_status.. */
    uint32_t decode_count;      /* +0x0F8 unknown3E (0 idle/1 ok/2 end)        */
    uint32_t unknown_0FC;       /* +0x0FC unknown3F  (unreferenced)            */
    uint32_t unknown_100;       /* +0x100 unknown40  (unreferenced)            */
    uint32_t unknown_104;       /* +0x104 unknown41  (unreferenced)            */
    uint32_t unknown_108;       /* +0x108            (unreferenced)            */
    uint32_t unknown_10C;       /* +0x10C            (unreferenced)            */
    uint32_t unknown_110;       /* +0x110            (unreferenced)            */
    int32_t  adsr_attack_rate;  /* +0x114 pitch_mod_param                      */
    int32_t  adsr_decay_rate;   /* +0x118 pitch_mod_param2                     */
    int32_t  adsr_sustain_lvl;  /* +0x11C unknown47                            */
    int32_t  adsr_sustain_rate; /* +0x120 unknown48                            */
    int32_t  adsr_release_rate; /* +0x124 unknown49                            */
} SPU_VOICE_PARAM;              /* sizeof == 0x128 */

typedef struct SPU_VOICE_TABLE { SPU_VOICE_PARAM v[24]; } SPU_VOICE_TABLE; /* 0x1BC0 */

/* -------- 0x467100, size 0x80000 --------------------------------------- */
typedef struct SPU_RAM { uint8_t ram[0x80000]; } SPU_RAM;

/* -------- 0x4E7100, size 0x8 ------------------------------------------- */
typedef struct SPU_REG_MIRROR {
    uint32_t spu_ctrl_d98;      /* @0x4E7100 regs 1F801D98 / D9A               */
    uint16_t cd_vol_left_db0;   /* @0x4E7104 reg 1F801DB0                      */
    uint16_t cd_vol_right_db2;  /* @0x4E7106 reg 1F801DB2                      */
} SPU_REG_MIRROR;               /* sizeof == 0x8 */

/* -------- 0x4E7108, size 0x8020 (one savestate block) ------------------ */
typedef struct XA_WORK {
    uint32_t rate;              /* +0x0000 dword_4E7108  (37800/18900/0)       */
    uint32_t bytes_per_group;   /* +0x0004 (4/8) - IDA prints "align 10h"      */
    uint32_t stereo;            /* +0x0008 dword_4E7110 (0 mono / 1 stereo)    */
    uint32_t sample_count;      /* +0x000C dword_4E7114 (4032 mono/2016 stereo)*/
    uint32_t adpcm_ch0[2];      /* +0x0010 (8 unnamed bytes)                   */
    uint32_t adpcm_ch1[2];      /* +0x0018 (8 unnamed bytes)                   */
    int16_t  samples[0x4000];   /* +0x0020 byte_4E7128 (0x8000 bytes, <=4032 used)*/
} XA_WORK;                      /* sizeof == 0x8020 */

/* -------- 0x4EF12C, size 0x14 ------------------------------------------ */
typedef struct SPU_CTRL_MISC {
    void    *spu_ram_ptr;       /* @0x4EF12C = 0x467100, never read            */
    uint16_t reverb_vol_left;   /* @0x4EF130 spucore_reverb_vol_left           */
    uint16_t reverb_vol_right;  /* @0x4EF132 spucore_reverb_vol_right          */
    uint32_t ds_write_cursor;   /* @0x4EF134 byte_4EF134 (+3 unnamed bytes)    */
    uint32_t spu_status_d9c;    /* @0x4EF138 regs 1F801D9C / D9E               */
    uint8_t  pad_13C[4];        /* @0x4EF13C align 10h                         */
} SPU_CTRL_MISC;                /* sizeof == 0x14 */

/* -------- 0x4EF140, size 0x8002 ---------------------------------------- */
typedef struct SPU_XA_STAGE {
    int16_t  stage[0x4000];     /* @0x4EF140 word_4EF140 + byte_4EF142[0..]    */
    uint8_t  reserved_last;     /* @0x4F7140 (never accessed)                  */
    uint8_t  reverb_base_da2;   /* @0x4F7141 byte_4EF142[0x3FFF] (reg 1F801DA2)*/
} SPU_XA_STAGE;                 /* sizeof == 0x8002 */

/* -------- 0x4F7148 / 0x4F7150 / 0x4F7354 ------------------------------ */
typedef struct SPU_RATE_SEL { uint32_t sample_rate_mode; } SPU_RATE_SEL;   /* 0x4 */

typedef struct SPU_OUT_BUFFER {
    int32_t  mix[0x80];         /* @0x4F7150 spucore_output_buffer|byte_4F7154 */
} SPU_OUT_BUFFER;               /* sizeof == 0x200 (IDA symbol area is 0x204)  */

typedef struct SPU_RESERVED_4F7354 {
    uint8_t  reserved[0x1FC];   /* @0x4F7354 dword_4F7354[127] - address-only  */
} SPU_RESERVED_4F7354;          /* sizeof == 0x1FC */

/* -------- 0x4F7550, size 0xC ------------------------------------------- */
typedef struct SPU_XFER {
    uint16_t spucnt;            /* @0x4F7550 word_4F7550 (reg 1F801DAA)        */
    uint8_t  pad_02[2];         /* @0x4F7552 align 4                           */
    uint32_t xfer_addr;         /* @0x4F7554 dword_4F7554 (reg 1F801DA6*8)     */
    uint32_t pitchmod_enable;   /* @0x4F7558 spucore_pitchmod_enable           */
} SPU_XFER;                     /* sizeof == 0xC */

/* -------- 0x4F755C, size 0x4 ------------------------------------------- */
typedef struct SPU_EXT_VOL_L {
    uint16_t ext_vol_left_db4;  /* @0x4F755C word_4F755C                       */
    uint8_t  pad_02[2];         /* @0x4F755E align 10h                         */
} SPU_EXT_VOL_L;                /* sizeof == 0x4 */

/* -------- 0x4F7560, size 0x24 ------------------------------------------ */
typedef struct SPU_DS_DESC {
    uint32_t dwSize;            /* @0x4F7560 = 36                              */
    uint32_t dwFlags;           /* @0x4F7564 = 0x4008                          */
    uint32_t dwBufferBytes;     /* @0x4F7568                                   */
    uint32_t dwReserved;        /* @0x4F756C                                   */
    void    *lpwfxFormat;       /* @0x4F7570 byte_4F7570                       */
    uint8_t  guid3DAlgorithm[16];/* @0x4F7574                                  */
} SPU_DS_DESC;                  /* sizeof == 0x24 */

/* -------- 0x4F7584, size 0x24 ------------------------------------------ */
typedef struct SPU_MIX_DS_STATE {
    uint16_t ext_vol_right_db6; /* @0x4F7584 word_4F7584                       */
    uint16_t mainvol_left;      /* @0x4F7586 spucore_mainvol_left              */
    uint32_t mainvol_right;     /* @0x4F7588 spucore_mainvol_right (low word)  */
    uint32_t ds_lock_size2;     /* @0x4F758C lock_size2                        */
    uint32_t ds_lock_size1;     /* @0x4F7590 lock_size1                        */
    uint32_t output_mute;       /* @0x4F7594 dword_4F7594                      */
    uint32_t ds_write_pos;      /* @0x4F7598 dword_4F7598                      */
    uint8_t  pad_18[4];         /* @0x4F759C align 10h                         */
    uint32_t spu_irq_pending;   /* @0x4F75A0 dword_4F75A0                      */
    uint32_t spu_irq_wait;      /* @0x4F75A4 dword_4F75A4                      */
} SPU_MIX_DS_STATE;             /* sizeof == 0x24 */

/* -------- 0x4F75A8, size 0x28 ------------------------------------------ */
typedef struct SPU_FLAGS_TAIL {
    uint8_t  sound_use_xa;      /* @0x4F75A8                                   */
    uint8_t  pad_01;            /* @0x4F75A9                                   */
    uint8_t  cd_reg_c_hack;     /* @0x4F75AA unknown_cd_setting                */
    uint8_t  pad_03;            /* @0x4F75AB                                   */
    float    xa_phase;          /* @0x4F75AC flt_4F75AC                        */
    uint32_t xa_pos_len;        /* @0x4F75B0 dword_4F75B0                      */
    uint16_t adpcm_decode_ovf;  /* @0x4F75B4 word_4F75B4                       */
    uint8_t  pad_0E[10];        /* @0x4F75B6 align 10h                         */
    uint32_t init_flag;         /* @0x4F75C0 spucore_init_flag                 */
    uint8_t  pad_1C[4];         /* @0x4F75C4 align 8                           */
    void    *g_pMouseDevice;    /* @0x4F75C8 (DirectInput, not SPU)            */
    uint8_t  pad_24[4];         /* @0x4F75CC align 10h                         */
} SPU_FLAGS_TAIL;               /* sizeof == 0x28 */

#pragma pack(pop)

/* ---- verification (compile with C11 or MSVC; sizes are from the listing) ---- */
_Static_assert(sizeof(SPU_NOISE_MODE)    == 0x004, "SPU_NOISE_MODE");
_Static_assert(sizeof(SPU_DS_SCRATCH)    == 0x00C, "SPU_DS_SCRATCH");
_Static_assert(sizeof(SPU_DS_TEMP)       == 0x1C20,"SPU_DS_TEMP");
_Static_assert(sizeof(SPU_DS_CORE)       == 0x010, "SPU_DS_CORE");
_Static_assert(sizeof(SPU_VOICE_PARAM)   == 0x128, "SPU_VOICE_PARAM");
_Static_assert(sizeof(SPU_VOICE_TABLE)   == 0x1BC0,"SPU_VOICE_TABLE");
_Static_assert(offsetof(SPU_VOICE_PARAM, adsr_volume)   == 0x05C, "voice+5C");
_Static_assert(offsetof(SPU_VOICE_PARAM, repeat_addr)   == 0x060, "voice+60");
_Static_assert(offsetof(SPU_VOICE_PARAM, sample_pos)    == 0x06C, "voice+6C");
_Static_assert(offsetof(SPU_VOICE_PARAM, pitch_float)   == 0x070, "voice+70");
_Static_assert(offsetof(SPU_VOICE_PARAM, decoded)       == 0x088, "voice+88");
_Static_assert(offsetof(SPU_VOICE_PARAM, decode_count)  == 0x0F8, "voice+F8");
_Static_assert(offsetof(SPU_VOICE_PARAM, adsr_attack_rate) == 0x114, "voice+114");
_Static_assert(sizeof(SPU_RAM)           == 0x80000,"SPU_RAM");
_Static_assert(sizeof(SPU_REG_MIRROR)    == 0x008, "SPU_REG_MIRROR");
_Static_assert(sizeof(XA_WORK)           == 0x8020,"XA_WORK");
_Static_assert(sizeof(SPU_CTRL_MISC)     == 0x014, "SPU_CTRL_MISC");
_Static_assert(sizeof(SPU_XA_STAGE)      == 0x8002,"SPU_XA_STAGE");
_Static_assert(sizeof(SPU_RATE_SEL)      == 0x004, "SPU_RATE_SEL");
_Static_assert(sizeof(SPU_OUT_BUFFER)    == 0x200, "SPU_OUT_BUFFER");
_Static_assert(sizeof(SPU_RESERVED_4F7354) == 0x1FC,"SPU_RESERVED_4F7354");
_Static_assert(sizeof(SPU_XFER)          == 0x00C, "SPU_XFER");
_Static_assert(sizeof(SPU_EXT_VOL_L)     == 0x004, "SPU_EXT_VOL_L");
_Static_assert(sizeof(SPU_DS_DESC)       == 0x024, "SPU_DS_DESC");
_Static_assert(sizeof(SPU_MIX_DS_STATE)  == 0x024, "SPU_MIX_DS_STATE");
_Static_assert(sizeof(SPU_FLAGS_TAIL)    == 0x028, "SPU_FLAGS_TAIL");
```

## 4. Unknown / padding fields (exhaustive for the assigned ranges)

| address | size | reason |
|---------|------|--------|
|0x4E7118..0x4E7127|16|no IDA symbol (16 × `db ?`); semantically the two XA ADPCM state pairs (`XA_WORK.adpcm_ch0/ch1`, proven by `xa_clear_adpcm_state(a1+4/+6)`), but the individual dwords have no names |
|0x4EF128..0x4EF12C|4|unnamed gap between the 0x8020 savestate block and `spu_ram_ptr`; never accessed (Q1) |
|0x4EF135..0x4EF137|3|upper bytes of the 4-byte `ds_write_cursor`; unnamed because IDA only has a byte symbol at 0x4EF134 |
|0x4EF13C..0x4EF140|4|`align 10h` padding |
|0x4F7140|1|inside `byte_4EF142`'s declared extent, never accessed (Q2) |
|0x4F7142..0x4F7148|6|`align 10h` padding |
|0x4F714C..0x4F7150|4|`align 10h` padding |
|0x4F7350..0x4F7354|4|not written by either mix loop (the loops stop at the address 0x4F7354) |
|0x4F7354..0x4F7550|0x1FC|`dword_4F7354[127]`: used only as the loop-end address constant; contents never read/written |
|0x4F7552..0x4F7554|2|`align 4` padding |
|0x4F755E..0x4F7560|2|`align 10h` padding |
|0x4F756C|4|`dwReserved` of DSBUFFERDESC, only zeroed by the memset |
|0x4F7574..0x4F7584|16|`guid3DAlgorithm`, only zeroed by the memset |
|0x4F758A..0x4F758C|2|high half of `spucore_mainvol_right`'s 4-byte slot — never accessed (see Q7) |
|0x4F759C..0x4F75A0|4|`align 10h` padding |
|0x4F75A9, 0x4F75AB|1+1|`align 2` / `align 4` padding |
|0x4F75B6..0x4F75C0|10|`align 10h` padding |
|0x4F75C4..0x4F75C8|4|`align 8` padding |
|0x4F75CC..0x4F75D0|4|`align 10h` padding (next item 0x4F75D0 `g_EffectBuffer1`) |
|0x46553E..0x465540|2|padding after `word_46553C` |
|0x463910..0x465530|0x1C20|`temp_samples`: only the first 0x100 bytes are used; the remaining 0x1B20 bytes are never touched (IDA's declared array size fills the gap up to 0x465530 exactly) |
|SPU_VOICE_PARAM +0x0FC..+0x110|0x18|six dwords with no code reference (`unknown3F/40/41` + three unnamed) — only `unknown3F/40/41` have IDA names |

## 5. Open questions (with what would resolve each)

* **Q1 (4 bytes at 0x4EF128).** IDA's `byte_4E7128 db 8004h dup(?)` ends at 0x4EF12C,
  while the savestate block 0x4E7108+0x8020 ends at 0x4EF128. Either the sample array is
  0x8000 (block size right, IDA's array size gap-filled) or 0x8004 (block truncated by 4).
  *Resolve with:* the raw bytes of the `.data` section (all `?` in the listing) or the
  disassembly of `spucore_freeze()+0x2BB` region to see the exact `push 8020h` — already
  confirmed as 0x8020 in `decompiled/spucore_freeze.c:190` — plus a look at whether
  `byte_4E7128`'s last 4 bytes are ever indexed.
* **Q2 (±1 byte of the reverb-base mirror).** Both the write
  (`spucore_write_register.c:69`) and the reads (`spucore_read_register.c:50`,
  `spucore_freeze.c:151`) are rendered as *byte* accesses at `byte_4EF142[0x3FFF]` =
  0x4F7141, which would truncate the 14-bit 1F801DA2 value. If the real variable is a
  16-bit `mBASE` at 0x4F7140, IDA's byte rendering is a type artifact of the enclosing
  byte array. *Resolve with:* the instruction at `spucore_write_register+0x2A0`
  (`mov [4F7141h], al` vs `mov [4F7140h], ax`).
* **Q3 (stereo staging read `byte_4EF142[2*(pos&0x3FFE)]`).**
  `spucore_generate_samples.c:72-76` reads the left sample as
  `word_4EF140[2*(pos&0x3FFE)]` (= byte 4·pos, frame-interleaved L) but the right sample
  as `byte_4EF142[2*(pos&0x3FFE)]`. The two expressions are only consistent if the second
  access is a 16-bit load at the same byte-4·pos address (R of the frame). *Resolve with:*
  the disassembly of the stereo branch; independent of the global layout.
* **Q4 (`dword_4E7114` units).** The savestate/freeze value is 4032 (mono) / 2016
  (stereo) and the copy length is `4*count` bytes, but the mono decoder only produces
  4032 int16 = 8064 bytes (half of the copied 16128). Either the mono half of the copy is
  intentional double-buffering or the mono count semantic differs from stereo frames.
  *Resolve with:* disassembly of `xa_decode_mono_blocks` call sites and of the copy at
  `spucore_play_adpcm+0x67`.
* **Q5 (`SPU_VOICE_PARAM +0x0FC..+0x110`).** Six dwords (IDA `unknown3F/40/41` + three
  unnamed) are never referenced by any decompiled SPU function; they might be used by a
  function whose decompilation failed (check `procs.json`/`decompiled/*.c` for
  disassembly-only dumps) or be unused padding inside the 296-byte record.
* **Q6 (register 0x1F801D98 mirror).** ePSXe keeps a 32-bit mirror for D98/D9A
  (`dword_4E7100`) in addition to the 16-bit SPUCNT at 0x4F7550 (reg 0xDAA). The
  bit-field meaning of `dword_4E7100` is not derivable from this binary; the freeze rows
  204/205 preserve it verbatim. *Resolve with:* the ePSXe SPU register documentation
  (`wiki/`) or by tracing which writes set it in real games.
* **Q7 (`spucore_mainvol_right` width).** IDA declares 4 bytes at 0x4F7588 but every
  access is 16-bit, so the variable may really be a `uint16_t` followed by 2 padding
  bytes, or a `uint32_t` whose high half is simply never used.
  *Resolve with:* the disassembly of `spucore_write_register` case 0xD82 (operand size of
  the store) or a raw dump of the 4 bytes (all `?` in the listing).

## 6. Cross-check against the pre-existing `epsxe_structs.h`

`C:\Work\epsxe\epsxe_structs.h` (lines 187-320) contains an earlier SPU proposal that
this evidence contradicts in three points:

1. It places `spu_voice_param[24]` at **0x467100**, where the listing puts **`spu_ram`**
   (`00467100 spu_ram db 80000h dup(?)`). The correct base is **0x465540** (proofs in §0.2).
2. It treats `dword_4E7108` as a pointer/field inside a struct placed at 0x4E7108 *and*
   separately lists 0x4E7110/0x4E7114/byte_4E7128 as unrelated globals; the savestate size
   0x8020, IDA's array type for `dword_4E7108` (`; char dword_4E7108[]`) and
   `dword_4E7108[0]` being the XA rate prove it is one 0x8020-byte work block
   (`XA_WORK`, §1/§3).
3. It calls the 16 unnamed bytes at 0x4E7118 "per-voice decode counters" and labels
   `dword_4E7110` "main volume left"; both are XA-decoder fields
   (`xa_setup_adpcm_decoder.c:38,43,49` → offsets 0x08 and 0x10/0x18 of `XA_WORK`).

## 7. Adjacent SPU globals outside the assigned ranges (verified addresses)

| address | size | symbol | role |
|---------|------|--------|------|
|0x44C124|0x20|byte_44C124 / dword_44C134[4] / dword_44C144|XA channel table used by `xa_decode_mono_blocks.c:35,81` and `xa_decode_stereo_blocks.c:34,81` (`0,2,8,0Ah`)|
|0x44EF8C|1|spu_use_external_plugin|selects the plugin SPU path (`spu_load_plugin.c:77-86`)|
|0x44F708|4|audio_buffer_size_bytes|DirectSound buffer size (`spucore_init_dsound.c:25-68`)|
|0x44F70C|4|audio_buffer_delay|set to 0 after opening DS (`:88`)|
|0x44F710|4|audio_sample_rate_mode|copied to 0x4F7148 (`:14`)|
|0x44F714|4|audio_stereo_flag|copied to 0x465530 (`:15`)|
|0x44F71C|1|sound_enabled|gates all SPU work|
|0x44F720|0x80|byte_44F720|Gauss table source, expanded by `spucore_init_gauss_table.c:20`|
|0x44F7A0|4|dword_44F7A0|current XA rate used by the resampler (`generate_samples.c:41`); reloaded from `XA_WORK.rate` on unfreeze|
|0x44F7CC|4|spu_adpcm_flag|set by `spu_set_adpcm_flag.c:4`, forces `XA_WORK.rate` update (`spucore_play_adpcm.c:23-25`)|
|0x45B8FC|4|pDSBuffer|`LPDIRECTSOUNDBUFFER` (`spucore_init_dsound.c:83`)|
|0x45B900|0x8000|byte_45B900|Gauss interpolation table built by `spucore_init_gauss_table()` (256 × 128 bytes)|
|0x8A8080|4|dword_8A8080|plugin-path SPU transfer pointer (reg 0xDA6/0xDA8, `spu_write_register.c:91,97`)|
|0x8A8084|0x400|word_8A8084[0x200]|plugin-path register mirror array (`spu_write_register.c:103`, `spu_read_register.c:30`)|

## 8. Address arithmetic verification (final)

* `SPU_VOICE_TABLE` 0x465540 + 0x1BC0 = 0x467100 = `spu_ram` ✔
* `spu_ram` 0x467100 + 0x80000 = 0x4E7100 = `SPU_REG_MIRROR` ✔
* `byte_45B900` (Gauss table) 0x45B900 + 0x8000 = 0x463900 = `SPU_NOISE_MODE` ✔;
  0x463900 + 4 = 0x463904 = `DS_SCRATCH` ✔; 0x463904 + 0xC = 0x463910 = `TEMP_SAMPLES` ✔;
  0x463910 + 0x1C20 = 0x465530 = `DS_CORE` ✔; 0x465530 + 0x10 = 0x465540 ✔
* 0x4E7100 + 0x8 = 0x4E7108 = `XA_WORK` ✔; 0x4E7108 + 0x8020 = 0x4EF128 ✔
* 0x4EF128 + 4 = 0x4EF12C = `SPU_CTRL_MISC` ✔; 0x4EF12C + 0x14 = 0x4EF140 = `XA_STAGE` ✔
* 0x4EF140 + 0x8002 = 0x4F7142; + 6 pad = 0x4F7148 = `SPU_RATE_SEL` ✔; +4 = 0x4F714C;
  +4 pad = 0x4F7150 = `SPU_OUT_BUFFER` ✔; +0x204 = 0x4F7354 = `RESERVED_4F7354` ✔;
  +0x1FC = 0x4F7550 = `SPU_XFER` ✔; +0xC = 0x4F755C = `SPU_EXT_VOL_L` ✔; +4 = 0x4F7560 =
  `SPU_DS_DESC` ✔; +0x24 = 0x4F7584 = `SPU_MIX_DS_STATE` ✔; +0x24 = 0x4F75A8 =
  `SPU_FLAGS_TAIL` ✔; +0x28 = 0x4F75D0 (end of scope) ✔
* whole area 0x463900..0x4F75D0 = 0x93CD0 = 605392 bytes = sum of all block sizes ✔
  (the assigned sub-range 0x463904..0x4F75D0 = 0x93CCC = 605388 bytes)
* savestate blocks: 0x200 (stack image) + 0x80000 + 0x8020 + 0x1BC0 = 0x89BC0 + 0x200 ✔
