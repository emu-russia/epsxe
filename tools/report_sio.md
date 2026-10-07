# SIO / controllers / memory cards — .data reverse-engineering report

Scope: the `sio_freeze` blocks (A), the 0x4557xx command/config tables (B), the
controller key/port tables (C) and the memcard / multitap / pad globals (D), plus the
controller-side .data clusters (`cont.c`, `diUpdate*.c`) that are reachable from them.

## 0. How the addresses were established (important)

`data.txt` / `addr_map.tsv` use **old IDA names** (`byte_526860`, `dword_4557AC`,
`byte_516560`, …), while `decompiled/*.c` and `src/*.c` use **renamed** symbols
(`sio_memcard_data_slot1`, `sio_transfer_length`, `sio_controller_state`, …).
`backup/sio.c` and `backup/cont.c` are the *pre-rename* dumps of the very same
functions, so they give the raw↔renamed mapping directly. All addresses below are
taken from the IDA data listing (`data.txt`, `rdata.txt`) and the arithmetic was
re-checked; nothing is guessed.

Key mapping (raw IDA symbol → renamed symbol used by `src/`, address):

| raw | renamed | addr |
|-----|---------|------|
| `byte_526600` | (unk, freeze-only) | 0x526600 |
| `sio0_mode_reg` / `sio0_control_reg` | same | 0x526604 / 0x526608 |
| `byte_52660C` | `sio_tx_fifo_data` | 0x52660C |
| `byte_52670C` | `sio_tx_fifo` | 0x52670C |
| `dword_526810` | `sio_rx_fifo_count` | 0x526810 |
| `dword_4557AC` | `sio_transfer_length` | 0x4557AC |
| `dword_4557B0` | `sio_config_data` | 0x4557B0 |
| `byte_4FC460` | `sio_memcard_loaded` | 0x4FC460 |
| `byte_4FC464` | `sio_last_command_slot[]` | 0x4FC464 |
| `byte_4FC468` / `byte_4FC469` | `rumble_small_motor_state[]` / `rumble_big_motor_state[]` | 0x4FC468 / 0x4FC469 |
| `Offset` | `sio_memcard1_file_offset` | 0x4FC470 |
| `dword_4FC474` | `sio_memcard2_file_offset` | 0x4FC474 |
| `dword_4FC478` / `dword_4FC47C` | `sio_memcard1_dirty_counter` / `sio_memcard2_dirty_counter` | 0x4FC478 / 0x4FC47C |
| `dword_4FC480` | `sio_multitap_slot_counter` | 0x4FC480 |
| `dword_4FD864` / `dword_4FD868` / `dword_4FD86C` | `sio_transfer_timeout` / (unnamed) / `sio_transfer_pending` | 0x4FD864 / 0x4FD868 / 0x4FD86C |
| `dword_4FD8E0` | `pad_analog_mode_flags[]` | 0x4FD8E0 |
| `dword_4FD8F0` / `dword_4FD8F4` | `mouse_delta_x` / `mouse_delta_y` | 0x4FD8F0 / 0x4FD8F4 |
| `multitap_1` | same | 0x4FD8F8 |
| `word_4FD8FA` / `word_4FD8FC` | `mouse_accumulated_x` / `mouse_accumulated_y` | 0x4FD8FA / 0x4FD8FC |
| `dword_4FD900/910/920/930` | `joystick_button_state1..4[4]` | 0x4FD900..0x4FD93F |
| `dword_4FD980` | `guncon_position` | 0x4FD980 |
| `dword_4FD988` | `selected_slot_for_mode_switch` | 0x4FD988 |
| `dword_4FD9A0` | `netplay_reset_request` | 0x4FD9A0 |
| `dword_516540` | `sio_multitap_state` | 0x516540 |
| `byte_516560` | `sio_controller_state` | 0x516560 |
| `byte_516564` | `sio_controller_response_buffer[]` | 0x516564 |
| `byte_516565` | `sio_response_buffer_id[]` | 0x516565 |
| `byte_516566` / `byte_516567` | `sio_response_buffer_data1[]` / `data2[]` | 0x516566 / 0x516567 |
| `byte_516568` | `sio_response_buffer_analog_byte[]` | 0x516568 |
| `byte_516569/56A/56B` | `sio_response_buffer_config_byte[]/2/3` | 0x516569 / 0x51656A / 0x51656B |
| `byte_5165A3` | `sio_controller_slot_index` | 0x5165A3 |
| `byte_5165A4` | `sio_controller_response_alt[]` | 0x5165A4 |
| `byte_526860` | `sio_memcard_data_slot1` | 0x526860 |
| `byte_546860` | `sio_memcard_data_slot2` | 0x546860 |
| `byte_526820/526821` | `sio_multitap_command_buffer[]` / `sio_multitap_command_byte[]` | 0x526820 / 0x526821 |
| `word_566962` | `memcard_current_address` | 0x566962 |
| `dword_456048` | `controller_port_modes[]` | 0x456048 |
| `byte_4557A8` | memcard enabled (unnamed in `src/`) | 0x4557A8 |
| `byte_4557FC` | same | 0x4557FC |
| `byte_4FD888` | `mdec_disable_flag` (alias base) | 0x4FD888 |
| `dword_4FD884` | (alias base) | 0x4FD884 |
| `GamepadAxis` | `GamepadAxis[]` | 0x4FD88C |
| `byte_8A9500` / `dword_8B1548` / `dword_8B154C` | dialog temp copies | 0x8A9500 / 0x8B1548 / 0x8B154C |
| `byte_50AA94` | **`sio_irq_assert_request`** | 0x50AA94 |
| `byte_50AAD3` | **`toggle_sio_irq_request`** | 0x50AAD3 |
| `forcepad` | `forcepad` (SIO IRQ force flag) | 0x50C378 |
| `dword_50AB60` | `mouse_buttons_state` | 0x50AB60 |
| `byte_50AA60` | `gpu_keyboard_state` | 0x50AA60 |
| `byte_50AA7B` | `keyboard_escape_pressed` | 0x50AA7B |
| `dword_50AA91` (`byte_`) | `dynarec_clear_request` | 0x50AA91 |
| `byte_50AA92` / `byte_50AA93` | `cdr_status_command_2` / `cdr_status_command_3` | 0x50AA92 / 0x50AA93 |
| `byte_50AAD0..D7` | `save_state_request`, `increase_slot_state_request`, `load_state_request`, `toggle_sio_irq_request`, `toggle_pad_mode_request`, `switch_controller_slot_request`, `toggle_xenogears_trick_request`, `make_snapshot_request` | 0x50AAD0..0x50AAD7 |
| `Memcard1` / `Memcard2` | `Memcard1` / `Memcard2` (paths, `char[1024]`) | 0x8B3180 / 0x8B3580 |

Evidence for the mapping: `backup/sio.c:218-232` (`byte_516560` ↔ `src/sio.c:219-233`
`sio_controller_state`), `backup/sio.c:258` (`dword_4557AC` ↔ `src/sio.c:259`
`sio_transfer_length`), `backup/sio.c:975-982` ↔ `src/sio.c:990-997` (`sio_freeze`),
`backup/sio.c:717` (`byte_526860` ↔ `src/sio.c:732` `sio_memcard_data_slot1`),
`backup/cont.c:410` (`dword_50AB60` ↔ `src/cont.c:410` `mouse_buttons_state`),
`backup/cont.c:496` (`forcepad`), `backup/cont.c:431` (`byte_50AA94` ↔
`src/cont.c:443` `sio_irq_assert_request`), `backup/cont.c:481`
(`byte_50AAD3` ↔ `src/cont.c:488` `toggle_sio_irq_request`).

---

## Block: SIO0 registers + FIFOs (sio_freeze block 1)  @0x526600 size=0x214
evidence: `decompiled/sio_freeze.c:9` (`gzwrite(a2, byte_526600, 0x214)`),
`decompiled/sio_unfreeze.c:12` (`gzread(a2, byte_526600, 532)`),
`src/sio.c:833-881` (`sio_reset_all`, `sio_write_data_byte`, `sio_read_data_byte`),
`src/sio.c:2-38` (`sio_schedule_transfer`), `src/sio.c:884-981` (register reads),
data listing `data.txt:0x526600..0x526813`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  4   | byte_526600 | `sio_unk_526600` | uint32_t | only XREFs are `sio_freeze+37↑o` / `sio_unfreeze+27↑o`; no emulator code ever touches it → 4 saved-but-unused bytes (probable padding / retired variable) |
|0x004|  4   | sio0_mode_reg | `sio0_mode_reg` | uint32_t | `src/sio.c:835,849,853,857`; also read as two halves: `LOWORD` = status (bit1 RX ready, bit9 IRQ, 0x202 in `sio_trigger_rx_ready_irq`), `HIWORD` = mode (`sio_read_halfword` case 0x1F801048); init 5 |
|0x008|  4   | sio0_control_reg | `sio0_control_reg` | uint32_t | `src/sio.c:836,854,859`; bit0 = TX enable, bit10 = RX IRQ enable, bit12 = ACK/IRQ; `LOWORD` read at reg 0x1F80104A, `HIWORD` at 0x1F80104E; init 0 |
|0x00C|0x100 | byte_52660C | `sio_tx_fifo_data[0x100]` | uint8_t[0x100] | `src/sio.c:850` writes downwards (`--sio_tx_fifo[0]` as index), `src/sio.c:856` passes its base to `sio_command()` as the command buffer |
|0x10C|0x104 | byte_52670C | `sio_tx_fifo[0x104]` | uint8_t[0x104] | `src/sio.c:837-840` `[0]`=count, `[1]`,`[2]`=reset values (0,1) and `[0]=[2]` after a transfer, `[3..0x102]`=received bytes (`sio_schedule_transfer`: `tx_fifo[(uint8)rx_fifo_count + 3] = *a2`), `[0x103]` (259) = RX read index (`src/sio.c:880`) |
|0x210|  4   | dword_526810 | `sio_rx_fifo_count` | uint32_t | `src/sio.c:9-10,841,880`: only `LOBYTE` used, incremented per byte written into the RX area |

Arithmetic: `0x4+0x4+0x4+0x100+0x104+0x4 = 0x214`; `0x526600+0x214 = 0x526814`
(exactly the start of IDA's `align 10h` padding at 0x526814..0x52681F, i.e. **no**
padding is inside the frozen block).

## Block: controller transfer state, 2 slots (sio_freeze block 2)  @0x516560 size=0x84
evidence: `decompiled/sio_freeze.c:10` (`gzwrite(a2, sio_controller_state, 0x84)`),
`decompiled/sio_unfreeze.c:13` (`gzread(..., 132)`), `src/sio.c:174-628`
(`sio_command`, stride `65 * byte_516560[0]`), `src/sio.c:630-669`
(`sio_controller_init`, `sio_reset_controller_state`), `src/cont.c:2-50`
(`cont_build_controller_response_digital`), `backup/sio.c:218-232`,
data listing `data.txt:0x516560..0x5165A6` + `align 80h`

The block is **one flat array of two 0x41-byte slot records** (base 0x516560,
slot stride 65 = 0x41). Every `_index_[65*slot]` access in `sio_command` is an alias
of `sio_controller_state[65*slot + K]`, which is why IDA created a separate name at
each distinct K (0x516564, 0x516565, …, 0x51656B). Offsets are relative to 0x516560.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  1   | byte_516560 | `slot[0].current_port` | uint8_t | `src/sio.c:219` `v1 = byte_516560[0]`, used as the slot index for the whole struct array; `0x80` = "no device" (`src/sio.c:643`, signed test at `:220`); written by `sio_controller_init` (`src/sio.c:637,643`) |
|0x001|  1   | (byte_516560+1) | `slot[0].device_mode` | uint8_t | `src/sio.c:606` `=1` for pad (`cmd 0x01`), `:616` `=2` for memory card (`cmd 0x81` + `byte_4557A8`); dispatch `:227` `==1` pad / `:495` `==2` memcard / else return |
|0x002|  1   | (byte_516560+2) | `slot[0].byte_index` | uint8_t | transfer byte counter: incremented at `src/sio.c:607,617,489,595`, cleared at `:234,516,621,600`, compared with `sio_transfer_length` at `:484` |
|0x003|0x3E | (byte_516560+3) | `slot[0].response[0x3E]` | uint8_t[0x3E] | response bytes actually shifted out (`src/sio.c:485,487` use `byte_516560[counter+65*slot+3]`); response[0] reset to 0 at `src/sio.c:662` |
|0x004|  1   | byte_516564 | `slot[0].response[1]` | uint8_t | init `0x41` ('A') `src/sio.c:663`; digital reply writes it at `src/sio.c:258,264,280,302` (`cmd` echo when `!=0x42`); reset `0xF3` at `:269` |
|0x005|  1   | byte_516565 | `slot[0].response[2]` | uint8_t | init `0x5A` ('Z') `src/sio.c:664`; `:270` `=0x5A` (analog config reply) |
|0x006|  1   | byte_516566 | `slot[0].response[3]` | uint8_t | `src/sio.c:271` `=0` (config reply byte 3); also `response[3..4]` = pad buttons (see `src/cont.c:12-13`, `a2[3]=pad1_buttons_high`, `a2[4]=pad1_buttons_low`) |
|0x007|  1   | byte_516567 | `slot[0].response[4]` | uint8_t | `src/sio.c:272` `=0` |
|0x008|  1   | byte_516568 | `slot[0].response[5]` | uint8_t | analog byte 0; `cmd 0x45` sets it to 1 (`src/sio.c:344`); digital-pad path writes `0x80808080` over response[5..8] (`src/sio.c:320`), matching `a2[5..8]` in `src/cont.c:68-71,210-213` |
|0x009|  1   | byte_516569 | `slot[0].response[6]` | uint8_t | `src/sio.c:411,418,425` (multitap config echo, value 7/3) |
|0x00A|  1   | byte_51656A | `slot[0].response[7]` | uint8_t | `src/sio.c:419,426` (`=1`) |
|0x00B|  1   | byte_51656B | `slot[0].response[8]` | uint8_t | `src/sio.c:420,427` (`=30`); IDA declares `byte_51656B db 38h dup(?)` but the 0x38 is only the distance to the next named byte, **not** a real array size |
|0x00C|0x35 | — | `slot[0].response[9..61]` | uint8_t[0x35] | never referenced (largest used response index is 11) |
|0x041|  1   | (byte_516560+65 = 0x5165A1) | `slot[1].current_port` | uint8_t | **no XREF at all** — slot 1's port byte is never read or written |
|0x042|  1   | (0x5165A2) | `slot[1].device_mode` | uint8_t | no XREF (only slot 0's byte is used as the global "current device") |
|0x043|  1   | byte_5165A3 | `slot[1].byte_index` (parent's `sio_controller_slot_index`) | uint8_t | cleared together with slot 0's counter: `src/sio.c:641` (`sio_controller_init` reset branch) and `:654` (`sio_reset_controller_state`) → it is the **second slot's byte counter**, not a slot index |
|0x044|  1   | byte_5165A4 | `slot[1].response[0]` (parent's `sio_controller_response_alt`) | uint8_t | `byte_5165A4[0] = 0` at `src/sio.c:665` — same value/role as `slot[0].response[0]` (`byte_516560[3] = 0`, `:662`); indexed with stride 65 in `sio_command` |
|0x045|  1   | byte_5165A5 | `slot[1].response[1]` | uint8_t | `src/sio.c:666` `= 65` ('A') — mirrors `byte_516564[0]=65` at `:663` |
|0x046|  1   | byte_5165A6 | `slot[1].response[2]` | uint8_t | `src/sio.c:667` `= 90` ('Z') — mirrors `byte_516565[0]=90` at `:664` |
|0x047|  3   | *(IDA: `align 80h`)* | `slot[1].response[3..5]` | uint8_t[3] | **live data inside IDA padding**: `src/sio.c:657-661` loop sets `sio_controller_response_alt[i] = -1` for i=3..5 → 0x5165A7..0x5165A9 |
|0x04A|0x38 | *(IDA: `align 80h`)* | `slot[1].response[9..61]` (tail also reachable at 0x047..0x04F by the multitap echo path `src/sio.c:411-427`) | uint8_t[0x38] | `src/sio.c:411-427` writes `byte_516569/56A/56B[65*slot+v26]` with v26≤3 → for slot 1 these reach 0x5165AC..0x5165AF |
|0x082|  2   | *(IDA: `align 80h`)* | `sio_ctrl_overflow[2]` | uint8_t[2] | beyond `2*0x41 = 0x82`; still written by `sio_freeze` (which saves a full 0x84) — 0x5165E2..0x5165E3 are otherwise dead padding |

Arithmetic: `0x41 + 0x41 + 2 = 0x84`; `0x516560 + 0x84 = 0x5165E4`;
slot 1 base `0x516560+0x41 = 0x5165A1`, and `+2 = 0x5165A3`
(`sio_controller_slot_index`), `+3 = 0x5165A4` (`sio_controller_response_alt`) —
i.e. those two "independent" globals are exactly `slot[1].byte_index` and
`slot[1].response[0]`. IDA's `align 80h` starts at 0x5165A7, so 9 live bytes
(0x5165A7..0x5165AF) hide inside declared padding; `sio_freeze` additionally saves
2 bytes of real padding (0x5165E2..0x5165E3).

## Block: memory-card images + transfer area (sio_freeze block 3)  @0x526860 size=0x40104
evidence: `decompiled/sio_freeze.c:11` (`gzwrite(a2, sio_memcard_data_slot1, 0x40104)`),
`decompiled/sio_unfreeze.c:15` (`gzread(a2, v2, 262404)`), `src/sio.c:671-756`
(`sio_memcard_load`), `src/sio.c:758-787` (`sio_memcard1_save`/`sio_memcard2_save`,
both `0x20000`), `src/sio.c:392-418` (memcard command handling via `byte_547060`),
data listing `data.txt:0x526860`, `0x546860`, `0x566962`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00000|0x20000| byte_526860 / sio_memcard_data_slot1 | `sio_memcard_data_slot1` (port 0 image) | uint8_t[0x20000] | `src/sio.c:690,732,770`; memcard addressing `sio_memcard_data_slot1[128*(addr + (slot<<10))]` (`src/sio.c:555,586`) → 2 ports × 0x20000 |
|0x20000|0x20000| byte_546860 / sio_memcard_data_slot2 | `sio_memcard_data_slot2` (port 1 image) | uint8_t[0x20000] | `src/sio.c:689,746,793`; the two images are contiguous, exactly as frozen |
|0x40000|0x102 | byte_547060 + 0x1F800 (0x566860) | `memcard_transfer_buffer[0x102]` | uint8_t[0x102] | the memcard command path always uses `byte_547060[129024..]` = 0x566860.. (`src/sio.c:502-531,534,544,549,560,564,567,579,583,588,592`); used range is +0x00..+0x8D (130-byte XOR at `:562-568`, `:585-588`). IDA folds it into one big item `byte_547060 db 1F902h dup(?)` — that size is only the gap to `word_566962`, **not** a real object |
|0x40102|  2   | word_566962 | `memcard_current_address` | uint16_t | `src/sio.c:543-548,584` (`HIBYTE` = 1st address byte, `LOBIYTE` ORed with 2nd) — this 2-byte variable sits exactly at the end of the frozen block |

Aliased memory-card header fields **inside each image** (same offsets in both images,
`+0x526860` for slot 1 / `+0x546860` for slot 2; all from `src/sio.c:693-724`):

| image off | ida symbol (slot1 / slot2) | meaning | evidence |
|-----------|---------------------------|---------|----------|
|0x001| byte_526861 / byte_546861 | id byte `'C'` (0x43) | `src/sio.c:695-696` (`memcard2_id_byte = 67`) |
|0x07F| byte_5268DF / byte_5468DF | header checksum `0x0E` | `src/sio.c:697-698` (`memcard2_checksum = 14`) |
|0x080| byte_5268E0 / byte_5468E0 | directory-frame status `0xA0`, repeated every 0x80 for 0x780 bytes | `src/sio.c:701-702` |
|0x088| byte_5268E8 / byte_5468E8 | `0xFF` per frame | `src/sio.c:703-706` |
|0x089| byte_5268E9 / byte_5468E9 | `0xFF` per frame | `src/sio.c:705-706` |
|0x0FF| byte_52695F / byte_54695F | frame XOR checksum `0xA0` (=0xA0^0xFF^0xFF) | `src/sio.c:707-708` |
|0x800..0x809| byte_527060..byte_527069 / byte_547060..byte_547069 | `0xFF` pattern written every 0x80 for 0xA00 bytes | `src/sio.c:710-724` |

Note: IDA's sizes for `byte_5268E9 (76h)`, `byte_52695F (701h)`,
`byte_527069 (1F7F7h)` and `byte_547060 (1F902h)` are gap-fillers to the next named
symbol — none of them is a real array extent.

Also in this cluster (memory-card **file name** buffers, `char[1024]`):
`Memcard1 @0x8B3180`, `Memcard2 @0x8B3580` (both `db 400h dup(?)`,
`src/sio.c:684-687,725,739,766,785`; sizes confirmed by
`GetDlgItemTextA(hDlg,1082,Memcard1,1024)` in `decompiled/memcard_settings.c:42-43`).

## Block: sio_freeze trailer (0x40 bytes, built field-by-field)  @(no base address) size=0x40
evidence: `decompiled/sio_freeze.c:12-17`, `decompiled/sio_unfreeze.c:16-20`
(`v3[4]`, `v4` at +4, `v5` at +8, `v6` at +10), `src/sio.c:993-998`,
`src/sio.c:1015-1019`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x00|  4   | dword_4557AC / sio_transfer_length | `transfer_length` | uint32_t | `sio_freeze` writes `*(_DWORD*)Buffer = sio_transfer_length`; `sio_unfreeze` reads it back into `sio_transfer_length`; init 5, set to 2/5/7/9 by `sio_command` (`src/sio.c:259,265,284,290,298,303,323,322`) |
|0x04|  4   | dword_516540 / sio_multitap_state | `multitap_state` | uint32_t | `*(_DWORD*)&Buffer[4] = sio_multitap_state`; `sio_build_multitap_response` fills it as 4 **bytes** (3,11,19,27) (`src/sio.c:147-160`, `decompiled/sio_build_multitap_response.c:9-22`) |
|0x08|  2   | dword_4FC480 (low 16 bits) / sio_multitap_slot_counter | `multitap_slot_counter` | uint16_t | `*(_WORD*)&Buffer[8] = sio_multitap_slot_counter` — only 16 of the 32 bits are saved; byte0 = response index (`= counter-1`), byte1 = multitap sub-slot (`src/sio.c:241,396,400,403`) |
|0x0A|  1   | multitap_1 | `multitap_enabled` | uint8_t | `Buffer[10] = multitap_1 & 1` / `multitap_1 = v6 & 1`; cfg-loaded at `cfg_load_settings+64B↑w` |
|0x0B|0x35 | — | `zero_pad[0x35]` | uint8_t[0x35] | `memset(Buffer,0,sizeof(Buffer))` (`src/sio.c:993`) then only +0/+4/+8/+10 are filled; the remaining 53 bytes are always zero and are read back into stack locals that are unused (`sio_unfreeze` only consumes v4/v5/v6) |

Arithmetic: `4+4+2+1+0x35 = 0x40`.

## Block: SIO config-command table (item B)  @0x4557A8 size=0x55
evidence: `backup/sio.c:73-104,129-136` and `src/sio.c:40-138`
(`sio_handle_config_command`), `src/sio.c:599` (`if (byte_4557A8)`),
`decompiled/parse_command_line_options.c:153-161` (`-nomemcard`/`-memcard`),
data listing `data.txt:0x4557A8..0x4557FC`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  1   | byte_4557A8 | `memcard_enabled` | uint8_t | init `1`; `-memcard`→1 / `-nomemcard`→0 (`parse_command_line_options.c:155,160`); gates the `0x81` (memcard access) command: `src/sio.c:612-623` |
|0x001|  3   | *(none)* | `pad_4557A9[3]` | uint8_t[3] | alignment filler before the dword at 0x4557AC (no XREF) |
|0x004|  4   | sio_transfer_length (dword_4557AC) | `sio_transfer_length` | uint32_t | init 5; see trailer block |
|0x008|0x4C | sio_config_data (dword_4557B0) | `sio_config_data[0x4C]` | uint8_t[0x4C] | init `01 F3 5A 00×9 FF F3 5A 01 02 00 02 01 00 00 00 00 01 F3 5A 00 00 01 02 00 0A 00 00 00 01 F3 5A 00 00 02 00 01 00 00 00 01 F3 5A 00 00 00 04 00 00 00 00 00 01 F3 5A FF FF FF FF FF FF 00 00 00 01 F3 5A 00` (`data.txt`) |
|0x008+0|  9   | dword_4557B0/4557B4, byte_4557B8 | `sio_config_data.cmd_44` | uint8_t[9] | read for command `'D'`=0x44 (`src/sio.c:75-78`): reply bytes config[1..8] = `F3 5A 00 00 00 00 00 00` |
|0x008+0xC| 9 | dword_4557BC/4557C0, byte_4557C4 | `sio_config_data.cmd_45` | uint8_t[9] | command `'E'`=0x45 (`src/sio.c:80-85`): reply `F3 5A 01 02 00 02 01 00` (config[12..20] = `FF F3 5A 01 02 00 02 01 00`); analog flag forces reply[5]=1 |
|0x008+0x18| 9 | dword_4557C8/4557CC, byte_4557D0 | `sio_config_data.cmd_46` | uint8_t[9] | command `'F'`=0x46 (`src/sio.c:87-91`) |
|0x008+0x24| 9 | dword_4557D4/4557D8, byte_4557DC | `sio_config_data.cmd_47` | uint8_t[9] | command `'G'`=0x47 (`src/sio.c:92-96`) |
|0x008+0x30| 9 | dword_4557E0/4557E4, byte_4557E8 | `sio_config_data.cmd_4D` | uint8_t[9] | command `'M'`=0x4D (`src/sio.c:102-105`); note the table order is D,E,F,G,**M**,**L** |
|0x008+0x3C| 9 | dword_4557EC/4557F0, byte_4557F4 | `sio_config_data.cmd_4C` | uint8_t[9] | command `'L'`=0x4C (`src/sio.c:97-101`) |
|0x008+0x48|  5  | dword_4557F8 + byte_4557FC | `sio_config_data.cmd_45_digital` | uint8_t[5] | the `'E'` branch of the *digital* path (`src/sio.c:130-134`): `*(_DWORD*)&sio_config_data[72]` + `byte_4557FC` → config[72..76] = `01 F3 5A 00 00`; the table would need 12 bytes per entry, so entry 6 is truncated at 5 |
|0x054|  1   | byte_4557FC | `sio_config_data[0x4C]` (tail byte) | uint8_t | init 0, read only at `sio_handle_config_command+16B` (`src/sio.c:133`) |

Arithmetic: `1+3+4+0x4C+1 = 0x55`; `0x4557A8+0x55 = 0x4557FD`. The next named item
is at 0x4558BC, so 0x4557FD..0x4558BB is an unreferenced gap (0xBF bytes).
The table is accessed with a **12-byte stride** at offsets 0, 0x0C, 0x18, 0x24,
0x30, 0x3C and 0x48; each entry is read as two dwords + one byte (offsets 0..8).

## Block: dynarec x86 templates & constants (item B misattribution)  @0x4558BC size=0xCB
evidence: `decompiled/dynarec_compile.c:1857,1862,1899,1924,2040,2045,2138,2142,2208,2212`,
`decompiled/dynarec_init.c:208-217,262-271,317-326`, `src/dynarec.c:2018-2085,2760-2769`

**These addresses do NOT belong to `cont.c`/SIO** — every XREF comes from
`dynarec_compile` / `dynarec_init`, and the bytes are x86 machine code emitted into
the recompiler code buffer.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x4558BC| 4 | byte_4558BC | `dyn_const_00FFFFFF` | uint32_t | `*(_DWORD*)(code_ptr+29) = byte_4558BC` (`dynarec_compile.c:1857`); value 0x00FFFFFF |
|0x4558CC| 4 | byte_4558CC | `dyn_const_18` | uint32_t | `dynarec_compile.c:1862`; value 0x18 |
|0x4558DC| 4 | byte_4558DC | `dyn_const_2` | uint32_t | `dynarec_compile.c:2040` |
|0x4558EC| 4 | byte_4558EC | `dyn_const_3` | uint32_t | `dynarec_compile.c:2045` |
|0x4558FC| 4 | byte_4558FC | `dyn_const_4` | uint32_t | `dynarec_compile.c:2138` |
|0x45590C| 4 | byte_45590C | `dyn_const_5` | uint32_t | `dynarec_compile.c:2142` |
|0x45591C| 4 | byte_45591C | `dyn_const_6` | uint32_t | `dynarec_compile.c:2208` |
|0x45592C| 4 | byte_45592C | `dyn_const_7` | uint32_t | `dynarec_compile.c:2212` |
|0x45593C| 4 | video_scanlines | `video_scanlines` | uint32_t | init 0x106; `WinMain+12A↑w`, `loader_cdrom_detect_region+3B↑w` (not cont) |
|0x455940| 4 | cpu_speed_scale | `cpu_speed_scale` | uint32_t | init 0x86A; used by **SIO**: `src/sio.c:33` `dword_4FD868 = cpu_speed_scale + v2 - 505` |
|0x455944| 1 | xenogears_trick_enabled | `xenogears_trick_enabled` | uint8_t | init 1; written by `src/cont.c:523` (`toggle_xenogears_trick_request`) → **cont-owned** |
|0x455945| 1 | byte_455945 | `dyn_shift` (dynarec const, init 5) | uint8_t | `dynarec_compile.c:1899,1924` (`code_ptr[19] = -byte_455945`, `*(_DWORD*)(code_ptr+19) = &byte_455945`) → dynarec, **not** cont |
|0x455946| 1 | cpu_overclock_setting | `cpu_overclock_setting` | uint8_t | init 1; `parse_command_line_options+4A2↑w` |
|0x455947| 1 | *(db 0)* | `pad_455947` | uint8_t | alignment |
|0x455948|0x3F | byte_455948 (+ word_455984, byte_455986) | `dyn_recomp_template[0x3F]` | uint8_t[0x3F] | x86 code template: `qmemcpy(code_ptr+55, &byte_455948, 0x3Cu)` then `*v2 = word_455984` and `v2[2] = byte_455986` (`dynarec_init.c:208-217`); 5 unaligned dword patch slots are overwritten with runtime addresses: `dword_45594F`, `dword_455958`, `dword_455960`, `dword_455968`, `dword_455972` (0x45594F, 0x455958, 0x455960, 0x455968, 0x455972) |

Arithmetic: `0x4558BC+0xCB = 0x455987`; 0x455987..0x455FA7 is an unreferenced gap.
Sizes 4/4/…/4 for the eight `dyn_const` items come from the 0x10 stride of the
listing (0x4558BC, 0x4558CC, 0x4558DC, 0x4558EC, 0x4558FC, 0x45590C, 0x45591C,
0x45592C) — IDA only printed raw `db` lines because they are read as dwords.

## Block: controller key tables + pad button state + port modes (items B/C)  @0x455FA8 size=0xB0
evidence: `src/cont.c:394-602` (`cont_process_input`), `src/cont.c:604-665`
(`cont_map_axis_state`, `cont_map_button_state`, `cont_set_default`,
`cont_reset_pad_state`), `src/sio.c:381-392` (`cont_update_led_and_mode`),
`backup/cont.c:1-49` (raw `dword_455FB0`, `byte_455FB8/9`, `byte_455FBC/BD`),
`decompiled/controller_set_keyboard.c:13-46`, `decompiled/controller_set_joypad.c:12-38`,
`decompiled/parse_command_line_options.c:45` (`-nocdoverwrite` → `LOBYTE(word_455FA8[0])=1`),
`cfg_load_settings+3CA/447/4C4/541↑o` (Keys1..Keys4), `cfg_load_settings+8C8↑o`
(controller_port_modes)

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  1   | word_455FA8 (byte) | `cd_overwrite_disabled` | uint8_t | `-nocdoverwrite` sets `LOBYTE(word_455FA8[0])=1` (`parse_command_line_options.c:45`); init 1 |
|0x001|  7   | word_455FA8+1 | `unk_455FA9[7]` | uint8_t[7] | zeros; IDA groups `dw 1, 3 dup(0)` = 8 bytes |
|0x008|0x10 | byte_455FB0/B1/B4/B5/B8/B9/BC/BD (+4 unnamed bytes) | `pad_button_state[4]` (4 pads × uint32_t) | uint32_t[4] | `backup/cont.c:536` `v5 = &dword_455FB0; … v5 += 4;` for 4 pads, `*(_DWORD*)v5 = -1` then bit-clears per key (`src/cont.c:537-583`); pad N's dword = 0x455FB0+4N; digital reply sends `BYTE1(dword_455FB0)` as `a2[3]` and `dword_455FB0` as `a2[4]` (`backup/cont.c:12-13`) → byte +0 = parent's `padN_buttons_low`, +1 = `padN_buttons_high`, +2/+3 unnamed (16 bits total are used, masks 1,2,4,8,0x10..0x8000 all appear) |
|0x018|  8   | *(none)* | `unk_455FC0[8]` | uint8_t[8] | `FF FF FF 7F 01 00 00 00`, no XREF, no consumer found → unknown |
|0x020|0x20 | Keys1 | `Keys[1][16]` (pad 1) | uint16_t[16] | init `CB CD C8 D0 20 2D 2C 1F 11 12 13 14 2F 2E 10 15` = DIK_LEFT/RIGHT/UP/DOWN/SPACE/INSERT/SYSRQ/S/W/E/R/T/V/C/Q/Y (`src/cont.c:630-645`) |
|0x040|0x20 | Keys2 | `Keys[2][16]` (pad 2) | uint16_t[16] | `cfg_load_settings+447↑o`, `src/cont.c:579` (`v6 += 16`) |
|0x060|0x20 | Keys3 | `Keys[3][16]` (pad 3) | uint16_t[16] | IDA's `10000b dup(0)` = 16 words (`cfg_load_settings+4C4↑o`) |
|0x080|0x20 | Keys4 | `Keys[4][16]` (pad 4) | uint16_t[16] | `cfg_load_settings+541↑o`; `Keys1[…+65]`-style 4-pad walk in `src/cont.c:537-583` |
|0x0A0|0x10 | dword_456048 | `controller_port_modes[4]` | uint32_t[4] | init `1,1,1,1`; per-port/sub-slot device type: 0 none, 1 digital, 2 mouse?, 3 guncon?, 4/5/6 analog/mouse variants (`src/sio.c:51-57,239,253-387`, `src/sio.c:381-391`, `src/sio.c:147-159` reads 4 consecutive dwords) |

Arithmetic: `8+0x10+8+4*0x20+0x10 = 0xB0`; `0x455FA8+0xB0 = 0x456058`.
Two alias quirks worth knowing:
* the per-pad key row used by the code is `word_455FA8[16*pad]` with a **1-based**
  pad number (`src/cont.c:649,659`, `decompiled/controller_set_keyboard.c:17,35`) →
  pad 1 row = 0x455FA8+0x20 = Keys1, pad 4 row = 0x456028 = Keys4. `Keys1..Keys4`
  are therefore pad 1..4, and 0x455FA8 (the "row 0") is *not* a key row.
* `cont_map_button_state` writes `Keys1[a1]` with a1 = a *global* button index
  (`src/cont.c:620`) → Keys1 is really `uint16_t Keys1[64]` covering 0x455FC8..0x456047.
`controller_port_modes` is 4 entries, not 8 (`dd 4 dup(1)` in `data.txt`, and the
multitap loop reads exactly 4: `decompiled/sio_build_multitap_response.c:14-22`);
the parent's `controller_port_modes[8]` (gen_globals.py:188) is too large.

## Block: memory-card / multitap scalar state  @0x4FC460 size=0x24
evidence: `src/sio.c:671-831` (`sio_memcard_load`, `sio_memcard*_save`,
`sio_memcard_auto_save`, `sio_reset_all`), `src/sio.c:402-405,563-577`,
`src/sio.c:295,306,459,468` (`rumble_*_motor_state[2*slot]`),
`decompiled/memcard_settings.c:44-47`, `decompiled/save_temp_memcard1.c`,
`data.txt:0x4FC460..0x4FC483`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x4FC460| 1 | byte_4FC460 | `sio_memcard_loaded` | uint8_t | `src/sio.c:681-682,753,763,786`; cleared by the memcard dialog to force a reload (`memcard_settings.c:44-48`); also set by `save_temp_memcard1/2` |
|0x4FC461| 3 | *(none)* | `pad_4FC461[3]` | uint8_t[3] | alignment to the dword at 0x4FC464 |
|0x4FC464| 2 | byte_4FC464 | `sio_last_command_slot[2]` | uint8_t[2] | indexed by port (`src/sio.c:59,68,240,310,404,413,420,429,439,450,469`); IDA's `align 4` after it hides the 2nd byte |
|0x4FC466| 2 | *(none)* | `pad_4FC466[2]` | uint8_t[2] | alignment |
|0x4FC468| 2 | byte_4FC468 | `rumble_small_motor_state[2]` | uint8_t[2] | `rumble_small_motor_state[2*port]` (`src/sio.c:467`) → bytes at +0 and +2, i.e. 0x4FC468/0x4FC46A |
|0x4FC469| 2 | byte_4FC469 | `rumble_big_motor_state[2]` | uint8_t[2] | `rumble_big_motor_state[2*port]` (`src/sio.c:478`) → 0x4FC469/0x4FC46B |
|0x4FC46C| 4 | *(IDA: `align 10h` 0x4FC46A)* | `pad_4FC46C[4]` | uint8_t[4] | 0x4FC46A..0x4FC46B are declared padding but **are** the port-1 rumble bytes; 0x4FC46C..0x4FC46F is real padding |
|0x4FC470| 4 | sio_memcard1_file_offset (`Offset`) | `sio_memcard1_file_offset` | int32_t | `ftell()-0x20000` (`src/sio.c:730-731,769`); set to 0 by `save_temp_memcard1` |
|0x4FC474| 4 | dword_4FC474 | `sio_memcard2_file_offset` | int32_t | `src/sio.c:744-745,777` |
|0x4FC478| 4 | dword_4FC478 | `sio_memcard1_dirty_counter` | int32_t | set to 1 on write (`src/sio.c:577`), auto-save at 120 (`src/sio.c:815-824`) |
|0x4FC47C| 4 | dword_4FC47C | `sio_memcard2_dirty_counter` | int32_t | `src/sio.c:575,818-829` |
|0x4FC480| 4 | dword_4FC480 | `sio_multitap_slot_counter` | uint32_t | 16-bit dual field: `LOWORD=-256` init, `LOBYTE = counter-1` (response index), `BYTE1` = multitap sub-slot 0..3 (`src/sio.c:241-243,396,399-400,403,405,412,415,425,432,435,444`) |

Arithmetic: `1+3+2+2+2+2+4+4+4+4+4 = 0x24` (`0x4FC460..0x4FC483`);
0x4FC484 is `spu_dma_cb` (different module).

## Block: SIO transfer deadline state  @0x4FD864 size=0xC
evidence: `src/sio.c:2-38` (`sio_schedule_transfer`), `src/sio.c:873-882`
(`sio_read_data_byte`), `src/sio.c:900-908,947-956` (`sio_read_halfword`/`sio_read_word`),
`data.txt:0x4FD864..0x4FD86F`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x4FD864| 4 | dword_4FD864 | `sio_transfer_timeout` | uint32_t | compared against `hw_update_counter` in `sio_read_data_byte`/`sio_read_halfword`/`sio_read_word`; set to `hw_update_counter-505` (`src/sio.c:22`) |
|0x4FD868| 4 | dword_4FD868 | `sio_transfer_deadline` | uint32_t | `dword_4FD868 = cpu_speed_scale + v2 - 505` (`src/sio.c:33`); also read/written by `dynarec_hw_update` (loc_4239F6↑r, +15A↑w) — the dynarec equivalent of the same SIO timeout logic |
|0x4FD86C| 4 | dword_4FD86C | `sio_transfer_pending` | uint32_t | set to 128/0 (`src/sio.c:23,34`), tested and cleared in the read paths (`src/sio.c:875-877`) → not just a bool (value 128 is meaningful for the "RX ready" IRQ) |

## Block: controller / pad runtime state  @0x4FD884 size=0xBC
evidence: `src/cont.c:2-392` (response builders), `src/cont.c:394-665`,
`backup/cont.c:396-408` (`dword_4FD8F0/F4 = diGetClampedMouseX/Y`, `dword_50AB60 =
g_MouseButtons`), `backup/cont.c:87-165` (`word_4FD8FA/FC`, `dword_4FD8F0/F4` used by
the mouse/analog reply), `decompiled/diGetJoystickButtonState1..4.c:4`,
`decompiled/controller_setup_callback.c:339-341,430-431,516-531`,
`decompiled/controller_set_joypad.c:17-36`, `data.txt:0x4FD884..0x4FD93F`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x4FD884| 4 | dword_4FD884 | `pad_record_base_alias` | uint32_t | IDA's base symbol for the per-pad 8-byte records: `dword_4FD884[2*pad]` with pad 1..4 → 0x4FD88C, 0x4FD894, 0x4FD89C, 0x4FD8A4 (`controller_setup_callback.c:339,431`, `controller_set_joypad.c:17,31`); for pad 1 the address is `GamepadAxis[0]`. 0x4FD884 itself is never read with index 0 → 4 bytes with no real owner (open question) |
|0x4FD888| 4 | mdec_disable_flag | `mdec_disable_flag` | uint32_t | real variable: `LOBYTE(dword_4FD888[0]) = 1` in `mdec.c:100,135`, consumed by `src/cont.c:584-587`; the same address is used as the array base for the 2nd dword of each pad record (`mdec_disable_flag[2*pad]` = 0x4FD890+8*(pad-1)) |
|0x4FD88C|0x20 | GamepadAxis | `GamepadAxis[16]` | uint16_t[16] | written as 8 dwords by cfg (`cfg_load_settings+9B2↑o`, `cfg_save_settings+5D8↑r`; `decompiled/diGetJoystickButtonState1.c:4` reads `LOWORD(GamepadAxis[2*a1])` → dword units); layout: dwords 0..3 (0x4FD88C..0x4FD89B) = axis/button→DIK mapping for the 2 direct ports (port N = dwords 2N,2N+1: word0=btn1, word1=btn2, word2=btn3, word3=btn4 per `diGetJoystickButtonState1..4`), words 8..11 (0x4FD89C..0x4FD8A3) = per-pad device type for `pad_number_menu_selection` 1..4 (`controller_setup_callback.c:88,516-531`: 0 none, 1 DX Joy1, 2 Joy2, 3 Joy3, 4 Joy4, 5 Burutter); words 12..15 unused |
|0x4FD8AC|0x10 | g_PlayerDeviceMap1..4 | `g_PlayerDeviceMap[4]` | int32_t[4] | `src/sio.c:455,460,473,475` and `:283,288,301,303` index `g_PlayerDeviceMap1[subslot]` with subslot 0..3 → the four IDA names are the four elements of one int[4]; `diInitDirectInput.c:44-47` uses them as pad→device type (1..4 = DX Joy1..4, 5 = Burutter) |
|0x4FD8BC|0x20 | g_EffectType2, dword_4FD8C0/C4/C8, g_EffectType1(0x4FD8CC), dword_4FD8D0/D4/D8 | `force_feedback_cfg[8]` | int32_t[8] | `cfg_load_settings+A25..A75↑o`, `cfg_save_settings+64E..6A0↑r` (effect type / direction per pad, force-feedback; not SIO) |
|0x4FD8DC| 4 | point_device_enabled | `point_device_enabled` | int32_t | `diInitDirectInput.c:21` (`!point_device_enabled \|\| g_bDisableMouse`) — mouse/guncon enable |
|0x4FD8E0|0x10 | dword_4FD8E0 | `pad_analog_mode_flags[4]` | int32_t[4] | `src/sio.c:62,82,276,287,313,343,432,435,442,445`, `src/cont.c:383-385,508`; **4** entries (indexed by port 0/1 and by multitap sub-slot 0..3) |
|0x4FD8F0| 4 | dword_4FD8F0 | `mouse_delta_x` | int32_t | `= diGetClampedMouseX()` (`backup/cont.c:407`, `src/cont.c:408`); consumed by the mouse/guncon replies (`src/cont.c:88,137,250,295,296,350`) — signed, divided by 3 or multiplied by 3 then clamped to [-128,127] |
|0x4FD8F4| 4 | dword_4FD8F4 | `mouse_delta_y` | int32_t | `backup/cont.c:408`, `src/cont.c:409`; `src/cont.c:109,152,251,295,351` |
|0x4FD8F8| 1 | multitap_1 | `multitap_1` | uint8_t | `src/sio.c:237-251,395,517`; `cfg_load_settings+64B↑w`; saved in the freeze trailer as `&1` |
|0x4FD8F9| 1 | *(align 2)* | `pad_4FD8F9` | uint8_t | alignment |
|0x4FD8FA| 2 | word_4FD8FA | `mouse_accumulated_x` | int16_t | `word_4FD8FA += mouse_delta_x/3`, clamped ±127/±128 (`src/cont.c:88-105`) |
|0x4FD8FC| 2 | word_4FD8FC | `mouse_accumulated_y` | int16_t | `src/cont.c:110-133` |
|0x4FD8FE| 2 | *(align 10h)* | `pad_4FD8FE` | uint8_t[2] | alignment |
|0x4FD900|0x10 | dword_4FD900 (+ byte_4FD904/908/90C) | `joystick_button_state1[4]` | int32_t[4] | `src/cont.c:415` `joystick_button_state1[v0] = diGetJoystickButtonState1(v0)` (only v0=0,1 executed); `src/cont.c:74` reads `LOBYTE(joystick_button_state1[0])` → 4 ints, elements labelled `byte_4FD904/908/90C` by IDA |
|0x4FD910|0x10 | dword_4FD910 | `joystick_button_state2[4]` | int32_t[4] | `src/cont.c:416`, `:75` |
|0x4FD920|0x10 | dword_4FD920 | `joystick_button_state3[4]` | int32_t[4] | `src/cont.c:417`, `:76` |
|0x4FD930|0x10 | dword_4FD930 | `joystick_button_state4[4]` | int32_t[4] | `src/cont.c:418`, `:77-78` |

Arithmetic: `4+4+0x20+0x10+0x20+4+0x10+4+4+1+1+2+2+2+0x40 = 0xBC`;
`0x4FD884+0xBC = 0x4FD940`. 0x4FD940..0x4FD97F is an unreferenced gap.
Note the deliberate overlap: `GamepadAxis` words 8..11 are the per-pad device types,
and the pad records' 2nd dword indexes into that same 32-byte area — the two uses are
mutually exclusive in time (setup dialog vs. running pad), but a struct with both as
members must model the union.

## Block: multitap response state + spare ($sio_multitap_state)  @0x516540 size=0x4 (+0x1C pad)
evidence: `src/sio.c:139-171` (`sio_build_multitap_response`), `src/sio.c:398`
(`*((_BYTE*)&sio_multitap_state + (BYTE1(sio_multitap_slot_counter) + 1))`),
`decompiled/sio_freeze.c:13`, `data.txt:0x516540` + `align 20h`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x516540| 4 | dword_516540 | `sio_multitap_state[4]` | uint32_t (4 bytes) | filled with 4 **bytes** `3, 11, 19, 27` = the byte offsets of the 4 sub-slot replies in the multitap stream (`src/sio.c:147-160`); saved as a dword in the freeze trailer |
|0x516544| 1 | *(IDA: `align 20h`)* | `sio_multitap_state[4]` (5th byte) | uint8_t | `src/sio.c:398` can index +1..+4 (`BYTE1(sio_multitap_slot_counter)+1` with sub-slot 0..3) → **byte 4 at 0x516544 is read**, i.e. one live byte inside declared padding |
|0x516545|0x1B | *(IDA: `align 20h`)* | `pad_516545[0x1B]` | uint8_t[0x1B] | padding up to 0x516560; not frozen |

## Block: KBD_NAME / JOY_NAME / controller-dialog tables (item D)  @0x44C148 / 0x44DB48 / 0x44DD1C
evidence: `decompiled/controller_set_keyboard.c:17-46` (`stru_44C148[(uint16)Keys…]`,
values `>= 0x200` printed as numbers), `decompiled/controller_set_joypad.c:12-38`
(`joy_names[14 * value]`), `decompiled/controller_setup_callback.c:339-341,430-431`,
`src/input.h:3-9` (`KBD_NAME{char text[13]}`, `JOY_NAME{char text[14]}`),
`data.txt` listings for 0x44C148, 0x44DB48, 0x44DD19..0x44DD44

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x44C148|0x1A00| stru_44C148 | `KBD_NAME KbdNames[512]` | KBD_NAME[512] (13 B/elem) | entries `'NONE'`, `'ESCAPE'`, `'1'`, `'2'`, … indexed directly by DIK scancode, with `0` = "NONE"; the `>= 0x200` guard in `controller_set_keyboard.c:17` proves ≥512 entries; `0x44C148 + 512*13 = 0x44DB48` = exactly `joy_names` → the extent is proven by the next symbol |
|0x44DB48|0x1C0 | joy_names | `JOY_NAME JoyNames[32]` | JOY_NAME[32] (14 B/elem) | `'J1_NONE'`, `'J1_LX'`, `'J1_LY'`, `'J1_LZ'`, `'J1_LRY'`, `'J1_LRZ'`, `'J1_RLGSLIDER0'`, … last entry `'J4_RLGSLIDER1'` at 0x44DCFA (index 31); `>= 0x20` values printed as numbers (`controller_set_joypad.c:17`) → 32 entries; `0x44DB48+0x1C0 = 0x44DD08` |
|0x44DD08|0x11 | *(none)* | `unk_44DD08[0x11]` | uint8_t[0x11] | gap up to `g_bDisableMouse`; no XREF → unknown |
|0x44DD19|  1   | g_bDisableMouse | `g_bDisableMouse` | uint8_t | init 1 (`-nomouse` / main window) — dinput, adjacent |
|0x44DD1A|  1   | pad_number_menu_selection | `pad_number_menu_selection` | uint8_t | init 1; 1-based pad number 1..4 used for `Keys1+16*(p-1)`, `GamepadAxis[p+7]`, `dword_4FD884[2p]` (`controller_set_joypad.c:16,31`, `controller_set_keyboard.c:17,34`, `controller_setup_callback.c:88,339,516`) |
|0x44DD1C|0x20 | word_44DD1C | `controller_button_dlg_ids[16]` | uint16_t[16] | init `0x40A,0x40C,0x409,0x40B,0x412,0x413,0x414,0x415,0x408,0x407,0x411,0x410,0x40F,0x40E,0x416,0x41A`; walked as 16 dialog-item ids in `controller_set_keyboard.c:13-31` (IDA's `dw` size 18 is a gap artefact) |
|0x44DD3C|  8   | nIDDlgItem | `nIDDlgItem[4]` | uint16_t[4] | only the first word (0x41C) is named, but `*((uint16*)&nIDDlgItem + a2)` with a2 = 0..3 (`controller_set_joypad.c:35,38`) needs 4 → `0x41C, 0x41B, 0x41D, 0x41E` from the raw bytes 1C 04 / 1B 04 / 1D 04 / 1E 04 |
|0x44DD44|  1   | edit_button_id | `edit_button_id` | uint8_t | init 0xFF; set to the button being re-mapped (`controller_setup_callback.c:70E↑w`, `:431`), passed to `controller_set_joypad(hDlg, edit_button_id)` |
|0x44DD48|  4   | setup_wizard_step | (setup wizard) | int32_t | adjacent, different module |

## Block: DirectInput GUIDs (.rdata)  @0x4485D0 size=0x20
evidence: `decompiled/diInitDirectInput.c:12` (`&GUID_Keyboard` created **first**),
`:25` (`&GUID_Mouse`), `addr_map.tsv` XREFs (`diInitDirectInput+14D↑o` = 0x4485E0,
`diInitDirectInput+1B5↑o` = 0x4485D0), `rdata.txt:0x448500,0x4485D0,0x4485E0`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x4485D0| 16 | stru_4485D0 | `GUID_Mouse` | GUID | `{6F1D2B60-D5A0-11CF-BFC7-444553540000}` = canonical `GUID_SysMouse`; used at `diInitDirectInput+1B5` = the mouse `CreateDevice` call (line 25) |
|0x4485E0| 16 | stru_4485E0 | `GUID_Keyboard` | GUID | `{6F1D2B61-D5A0-11CF-BFC7-444553540000}` = canonical `GUID_SysKeyboard`; used at `diInitDirectInput+14D` = the keyboard `CreateDevice` call (line 12) |
|0x448500| 16 | stru_448500 | `GUID_JoystickEnumTemp` | GUID | `{57D7C6BC-2356-11D3-8E9D-00C04F6844\}`; the only XREF is `diEnumDevicesCallback+67↑o` (temporary buffer for `EnumDevices`), not a name table |
The parent's naming is consistent with dinput.h (0x4485E0 → Keyboard, 0x4485D0 →
Mouse); the earlier draft line `GUID_Keyboard` first / `GUID_Mouse` second in
`diInitDirectInput` confirms it.

## Block: net session flag (item C)  @0x45696C size=0x1
evidence: `decompiled/net_open.c:12` (`byte_45696C = 0`), `decompiled/net_close.c:12-16`
(`if (!byte_45696C) { NETclose(); byte_45696C = 1; }`), `data.txt:0x45696C` (`db 1`),
`src/net.c:68,184-188`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x45696C| 1 | byte_45696C | `net_session_closed` | uint8_t | init 1; 0 = netplay session open (`net_open`), 1 = closed (`net_close`); the next data symbol is 1032 bytes later (0x456D74), so 0x45696D..0x456D73 is an unreferenced gap. **Not SIO/cont** — belongs to `net.c` |

## Block: cont input request flags + keyboard state (item D / cont.c)  @0x50AA60 size≈0x100
evidence: `src/cont.c:394-602` (`cont_process_input`: `memset(gpu_keyboard_state,0,0x100)`
at `:434,597`, `keyboard_escape_pressed[0]` at `:423`, flags at `:437-535`),
`backup/cont.c:410-500` (raw names), `decompiled/gpu_output_win_callback.c:11-14` /
`src/gpu_plugin.c:35-38` (`gpu_keyboard_state[a3] = 1/0`),
`decompiled/gpu_output_win_callback.c`, `data.txt:0x50AA60..0x50AAD7`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x50AA60|0x100| byte_50AA60 (gpu_keyboard_state) | `gpu_keyboard_state[0x100]` | uint8_t[0x100] | GPU-plugin key state: `gpu_keyboard_state[key]=1/0`; `cont_process_input` memsets **0x100** bytes here, and `0x50AA60+0x100 = 0x50AB60` = `mouse_buttons_state`, which pins the extent. IDA's `db 1Bh dup(?)` is only the gap to the first flag |
|0x50AA7B| 1 | byte_50AA7B | `keyboard_escape_pressed` (alias `gpu_keyboard_state[0x1B]`) | uint8_t | `src/cont.c:423` `if (keyboard_escape_pressed[0])` → ESC handling; inside the 256-byte buffer |
|0x50AA91| 1 | byte_50AA91 | `dynarec_clear_request` | uint8_t | `src/cont.c:437-438`; `dynarec_clear_needed = 0x4FC4E4` |
|0x50AA92| 1 | byte_50AA92 | `cdr_status_command_2` | uint8_t | `src/cont.c:439-440` |
|0x50AA93| 1 | byte_50AA93 | `cdr_status_command_3` | uint8_t | `src/cont.c:441-442` |
|0x50AA94| 1 | byte_50AA94 | **`sio_irq_assert_request`** | uint8_t | `src/cont.c:443-444` `if (sio_irq_assert_request[0]) irq_sio_assert_int();` (name from `backup/cont.c:431`); the declared `int[2]` in gen_globals.py:256 is wrong — only byte 0 is ever read |
|0x50AA95|0x3B | *(IDA: `db 3Ch dup(?)`)* | `unk_50AA95[0x3B]` | uint8_t[0x3B] | no XREF (gap to 0x50AAD0) |
|0x50AAD0| 1 | byte_50AAD0 | `save_state_request` | uint8_t | `src/cont.c:456-462` |
|0x50AAD1| 1 | byte_50AAD1 | `increase_slot_state_request` | uint8_t | `src/cont.c:463-472` |
|0x50AAD2| 1 | byte_50AAD2 | `load_state_request` | uint8_t | `src/cont.c:473-487` |
|0x50AAD3| 1 | byte_50AAD3 | **`toggle_sio_irq_request`** | uint8_t | `src/cont.c:488-505` (`forcepad ^= 0x80`) |
|0x50AAD4| 1 | byte_50AAD4 | `toggle_pad_mode_request` | uint8_t | `src/cont.c:506-514` |
|0x50AAD5| 1 | byte_50AAD5 | `switch_controller_slot_request` | uint8_t | `src/cont.c:515-520` |
|0x50AAD6| 1 | byte_50AAD6 | `toggle_xenogears_trick_request` | uint8_t | `src/cont.c:521-529` |
|0x50AAD7| 1 | byte_50AAD7 | `make_snapshot_request` | uint8_t | `src/cont.c:530-535` |
|0x50AB60| 4 | dword_50AB60 | `mouse_buttons_state` | uint32_t | `= g_MouseButtons` (`backup/cont.c:410`), used as bitfield in `src/cont.c:86,108,246,248,316-321` |

Arithmetic: `0x50AA60+0x100 = 0x50AB60` exactly. The request flags (0x50AA91..0x50AAD7)
lie **inside** the 256-byte `gpu_keyboard_state` region, which is why the ESC branch's
`memset(...,0,0x100)` also drops pending requests (see open questions).

## Block: SIO-adjacent per-port mode helper state  @0x4FD980 / 0x4FD988 / 0x4FD9A0
evidence: `backup/cont.c:294-296` (`dword_4FD980` = guncon position), `:507-518`
(`dword_4FD988`), `:441-444` (`dword_4FD9A0`), `src/cont.c:295-324,508,517,429`

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x4FD980| 4 | dword_4FD980 | `guncon_position` | uint32_t | used as two 16-bit halves (x in `LOWORD`, y in `HIWORD`), clamped to 0..511 / 0..255 (`src/cont.c:295-324`) |
|0x4FD984| 1 | byte_4FD984 | `ui_feedback_timer` | uint8_t | `--byte_4FD984`, set to 25 (`src/cont.c:451-455`) → **byte**, not `int` as in gen_globals.py:261 |
|0x4FD985| 1 | *(align 2)* | `pad_4FD985` | uint8_t | alignment |
|0x4FD986| 2 | word_4FD986 | `screen_pic_display_counter` | uint16_t | `src/cont.c:445-450` |
|0x4FD988| 4 | dword_4FD988 | `selected_slot_for_mode_switch` | uint32_t | `dword_4FD8E0[BYTE(dword_4FD988)] ^= 1` (`src/cont.c:508`), incremented modulo `2*(multitap_1!=0)+2` (`:517`) → slot 0..3 |
|0x4FD98C| ... | hOutputWnd / hGpuModule / … | (plugins) | — | not SIO |
|0x4FD9A0| 4 | dword_4FD9A0 | `netplay_reset_request` | uint32_t | `src/cont.c:429,595` (`= 1` / `= 0`) |

## Block: DirectInput / joystick device state cluster (supporting data)  @0x4F776C .. 0x4F82F7
evidence: `decompiled/diUpdateDeviceStates.c:16-70,96-270`,
`decompiled/diUpdateJoystickStates.c:9-98`, `decompiled/diGetMouseState.c`,
`decompiled/diInitDirectInput.c`, `data.txt` listings

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x4F776C|0x10 | g_pJoystickDevices | `g_pJoystickDevices[4]` | void*[4] | `diInitDirectInput.c:34-37`, `diUpdateJoystickStates.c:12` |
|0x4F7784| 4 | g_MouseButtons | `g_MouseButtons` | uint32_t | `diGetMouseState+C3↑w`; copied into `mouse_buttons_state` |
|0x4F7788|0x140| g_JoystickStateBuffer | `g_JoystickStateBuffer[4]` (4×80-byte DIJOYSTATE) | uint8_t[4][80] | `diUpdateJoystickStates.c:9-18` walks it in 80-byte steps until `g_EffectBuffer2` (0x4F78C8) → `0x4F78C8-0x4F7788 = 0x140 = 4*80` |
|0x4F78C8|0x190| g_EffectBuffer2 | `g_EffectBuffer2` | DIJOYSTATE/effect buffer | `diEnumDevicesCallback+445↑o` |
|0x4F7A58| 4 | hInst_For_DInput | `hInst_For_DInput` | HINSTANCE | `diInitDirectInput.c:7` |
|0x4F7A5C| 4 | g_pKeyboardDevice | `g_pKeyboardDevice` | void* | `diInitDirectInput.c:13` |
|0x4F7A60| 4 | hDlgInput | `hDlgInput` | HWND | `diInitDirectInput.c:20` |
|0x4F7A68|0x40 | g_JoystickStateFlags | `g_JoystickStateFlags[4]` (+pad) | int32_t[4] | `diUpdateJoystickStates.c:33`; 0x40 bytes allocated |
|0x4F7E68|0x480| dword_4F7E68 … dword_4F8228 (18 names, 0x40 apart) | `joy_*_triggered[18][4]` | int32_t[18][4] | `joystick_axis_1..7_(pos|neg)_triggered`, `joystick_button_1/2_triggered` and 14 unnamed `dword_4F7EE8..dword_4F8228` flags; each name is a 4-element int array (0x40-byte stride per name, 0x10 per device) — `diUpdateDeviceStates.c:214-259`, `diUpdateJoystickStates.c:35-97` |
|0x4F82F0| 4 | g_MouseX | `g_MouseX` | int32_t | `diGetMouseState+19↑w` |
|0x4F82F4| 4 | g_MouseY | `g_MouseY` | int32_t | `diGetMouseState+23↑w` |
|0x44F878|0x10 | g_MouseMinX/MaxX/MinY/MaxY | `g_MouseLimits[4]` | int32_t[4] | init −128, 127, −128, 127 (`diGetClampedMouseX/Y`) |
|0x50ABC0|0x100| g_KeyboardStatePrev | `g_KeyboardStatePrev[0x100]` | uint8_t[0x100] | `diUpdateDeviceStates.c:33-41` loop 0..255, `src/cont.c:546-577` indexes by DIK code |
|0x50AE00| 4 | g_KeyboardState | `g_KeyboardState` | uint8_t* | `diUpdateDeviceStates.c:16` `memset(g_KeyboardState,0,0x40)` → a **pointer**, not an array |
|0x50AE04| ... | word_50AE04 … word_50AE0E | `joystick_axis_state[]` | int16_t[4][4] | `diUpdateDeviceStates.c:101-211` (`word_50AE04[8*j]` → 16-byte stride per device) |

---

## Proposed packed C struct definitions

```c
/* ------------------------------------------------------------------ */
/* SIO0 register + FIFO snapshot :  sio_freeze block 1, 0x526600..0x526813 */
typedef struct {
    uint32_t unk_526600;            /* +0x004, freeze-only, no reader      */
    uint32_t sio0_mode_reg;         /* +0x004  status/IRQ + HIWORD mode    */
    uint32_t sio0_control_reg;      /* +0x008  bit0 TXEN, bit10 RXIRQEN    */
    uint8_t  tx_fifo_data[0x100];   /* +0x00C  TX command bytes (downwards)*/
    uint8_t  tx_fifo[0x104];        /* +0x10C  [0]=count [3..0x102]=RX [0x103]=read idx */
    uint32_t rx_fifo_count;         /* +0x210  only LOBYTE used            */
} SIO0_STATE;                       /* sizeof == 0x214  (verified)          */

/* ------------------------------------------------------------------ */
/* One controller/memcard slot : stride 0x41 */
typedef struct {
    uint8_t  current_port;          /* +0x00  0/1 = port, 0x80 = no device (slot 0 only) */
    uint8_t  device_mode;           /* +0x01  0 none, 1 pad, 2 memory card */
    uint8_t  byte_index;            /* +0x02  transfer counter             */
    uint8_t  response[0x3E];        /* +0x03..0x40                          */
    /* named sub-fields of response[] (offsets = +0x03 + n):
       response[1] 0x41 'A'   response[2] 0x5A 'Z'
       response[3] buttons_high (pad)   response[4] buttons_low
       response[5..8] analog / config bytes
       response[6..8] multitap config echo (7 / 3 / 1 / 30 pattern)      */
} SIO_CONTROLLER_SLOT;             /* sizeof == 0x41 */

typedef struct {                   /* 0x516560..0x5165E3 (frozen 0x84) */
    SIO_CONTROLLER_SLOT slot[2];   /* slot[1] @0x5165A1                    */
    uint8_t overflow[2];           /* @0x5165E2, only sio_freeze touches   */
} SIO_CONTROLLER_BLOCK;            /* sizeof == 0x84                       */

/* ------------------------------------------------------------------ */
/* Memory card image (standard .mcr layout, ePSXe writes these fields) */
typedef struct {
    uint8_t data[0x20000];
} MEMCARD_IMAGE;                   /* 0x526860 (port 0), 0x546860 (port 1) */

typedef struct {                   /* 0x566860, 0x104 bytes in the freeze  */
    uint8_t  xfer[0x102];          /* command/response scratch (used 0..0x8D) */
    uint16_t current_address;      /* 0x566962, memcard_current_address      */
} MEMCARD_XFER;

/* ------------------------------------------------------------------ */
/* sio_freeze trailer : 0x40 bytes, built field by field (no base symbol) */
typedef struct {
    uint32_t transfer_length;          /* sio_transfer_length        @0x4557AC */
    uint32_t multitap_state;           /* sio_multitap_state         @0x516540 */
    uint16_t multitap_slot_counter;    /* LOWORD of @0x4FC480                  */
    uint8_t  multitap_enabled;         /* multitap_1 & 1             @0x4FD8F8 */
    uint8_t  zero_pad[0x35];
} SIO_FREEZE_TRAILER;              /* sizeof == 0x40 */

/* ------------------------------------------------------------------ */
/* SIO config command table, 0x4557A8..0x4557FC */
typedef struct {
    uint8_t  memcard_enabled;      /* 0x4557A8, -memcard/-nomemcard        */
    uint8_t  pad_4557A9[3];
    uint32_t transfer_length;      /* 0x4557AC, init 5                     */
    union {
        uint8_t bytes[0x4C];
        struct {                   /* 12-byte stride, 9 bytes used each    */
            uint8_t cmd_44[12];    /* +0x00  reply F3 5A 00..              */
            uint8_t cmd_45[12];    /* +0x0C  reply F3 5A 01 02 00 02 01 00 */
            uint8_t cmd_46[12];    /* +0x18                                */
            uint8_t cmd_47[12];    /* +0x24                                */
            uint8_t cmd_4D[12];    /* +0x30  'M'                           */
            uint8_t cmd_4C[12];    /* +0x3C  'L'                           */
            uint8_t cmd_45_dig[12];/* +0x48  only 5 bytes exist (`byte_4557FC`) */
        } entry;
    } config;                      /* sio_config_data @0x4557B0            */
    uint8_t  config_tail;          /* 0x4557FC (config[0x4C])              */
} SIO_CONFIG_BLOCK;                /* sizeof == 0x55 */

/* ------------------------------------------------------------------ */
/* Controller keys / pad button state / port modes, 0x455FA8..0x456057 */
typedef struct {
    uint8_t  cd_overwrite_disabled;/* 0x455FA8 (LOBYTE(word_455FA8))        */
    uint8_t  unk_455FA9[7];
    uint32_t pad_button_state[4];  /* 0x455FB0..0x455FBF, pad N at +4N      */
                                   /* byte0 = buttons_low, byte1 = buttons_high */
    uint8_t  unk_455FC0[8];        /* FF FF FF 7F 01 00 00 00 (no XREF)     */
    uint16_t Keys[4][16];          /* 0x455FC8 Keys1, 0x455FE8 Keys2,
                                      0x456008 Keys3, 0x456028 Keys4 == pads 1..4 */
    uint32_t controller_port_modes[4]; /* 0x456048, init {1,1,1,1}          */
} CONT_KEY_TABLES;                 /* sizeof == 0xB0 */
/* Alias view: the compiler also emits `word_455FA8[16*pad]` with a 1-based pad
   number, i.e. row(pad) == (uint16_t *)&Keys[pad-1] for pad = 1..4.  The "row 0"
   at 0x455FA8 is NOT a key row - it is cd_overwrite_disabled + unk_455FA9 +
   pad_button_state + unk_455FC0 (do not add a 5-row array to this struct). */

/* ------------------------------------------------------------------ */
/* Memory-card / multitap scalars, 0x4FC460..0x4FC483 */
typedef struct {
    uint8_t  memcard_loaded;       /* 0x4FC460                            */
    uint8_t  pad0[3];
    uint8_t  last_command_slot[2]; /* 0x4FC464, indexed by port           */
    uint8_t  pad1[2];
    struct {                       /* 0x4FC468: interleaved, 2-byte stride */
        uint8_t small;             /* rumble_small_motor_state[2*port]     */
        uint8_t big;               /* rumble_big_motor_state[2*port]       */
    } rumble[2];                   /* port 0 @0x4FC468, port 1 @0x4FC46A   */
    uint8_t  pad2[4];              /* 0x4FC46C..0x4FC46F                   */
    int32_t  memcard1_file_offset; /* 0x4FC470                            */
    int32_t  memcard2_file_offset; /* 0x4FC474                            */
    int32_t  memcard1_dirty;       /* 0x4FC478 (auto-save at 120)         */
    int32_t  memcard2_dirty;       /* 0x4FC47C                            */
    uint32_t multitap_slot_counter;/* 0x4FC480 lo=response idx hi=subslot */
} SIO_MEMCARD_SCALARS;             /* sizeof == 0x24 */

typedef struct {                   /* 0x4FD864..0x4FD86F */
    uint32_t transfer_timeout;     /* 0x4FD864                            */
    uint32_t transfer_deadline;    /* 0x4FD868 (= cpu_speed_scale + hw_counter - 505) */
    uint32_t transfer_pending;     /* 0x4FD86C (0 or 128)                 */
} SIO_TRANSFER_STATE;              /* sizeof == 0xC */

/* ------------------------------------------------------------------ */
/* Controller / pad runtime state, 0x4FD884..0x4FD93F */
typedef struct {                   /* per-pad 8-byte record (4 pads)      */
    uint32_t btn12;                /* LOWORD = g_KeyboardState idx btn1,
                                      HIWORD = idx btn2                   */
    uint32_t btn34;                /* btn3 / btn4                          */
} PAD_AXIS_RECORD;

typedef struct {
    uint32_t unk_4FD884;           /* alias base only                     */
    uint32_t mdec_disable_flag;    /* real: LOBYTE set by mdec.c, cleared by cont.c */
    union {
        uint16_t        axis[16];  /* cfg stores 8 dwords                 */
        PAD_AXIS_RECORD rec[4];    /* rec[0] @+0x00 (port 0), rec[1] @+0x08 (port 1);
                                      rec[2]/rec[3] overlap the devtype words */
        struct { uint16_t _unused[8];
                 uint16_t devtype[4]; } dev; /* words 8..11 @0x4FD89C =
                                                pad 1..4 device type       */
    } GamepadAxis;                 /* 0x4FD88C                            */
    int32_t  g_PlayerDeviceMap[4]; /* 0x4FD8AC (IDA: g_PlayerDeviceMap1..4)*/
    int32_t  force_feedback_cfg[8];/* 0x4FD8BC..0x4FD8DB                  */
    int32_t  point_device_enabled; /* 0x4FD8DC                            */
    int32_t  pad_analog_mode_flags[4]; /* 0x4FD8E0..0x4FD8EF              */
    int32_t  mouse_delta_x;        /* 0x4FD8F0                            */
    int32_t  mouse_delta_y;        /* 0x4FD8F4                            */
    uint8_t  multitap_1;           /* 0x4FD8F8                            */
    uint8_t  pad_4FD8F9;
    int16_t  mouse_accumulated_x;  /* 0x4FD8FA                            */
    int16_t  mouse_accumulated_y;  /* 0x4FD8FC                            */
    uint8_t  pad_4FD8FE[2];
    int32_t  joystick_button_state1[4]; /* 0x4FD900                       */
    int32_t  joystick_button_state2[4]; /* 0x4FD910                       */
    int32_t  joystick_button_state3[4]; /* 0x4FD920                       */
    int32_t  joystick_button_state4[4]; /* 0x4FD930                       */
} CONT_PAD_STATE;                  /* sizeof == 0xBC */

/* ------------------------------------------------------------------ */
/* Multitap response state, 0x516540 (freeze trailer saves the dword)   */
typedef struct {
    uint8_t state[5];              /* +0..+4, only +0..+3 written; +4 read
                                      by the sub-slot lookup in sio_command */
} SIO_MULTITAP_RESPONSE;

/* ------------------------------------------------------------------ */
/* Dialog / name tables */
typedef struct { char text[13]; } KBD_NAME;   /* src/input.h:3-5, 512 entries @0x44C148 */
typedef struct { char text[14]; } JOY_NAME;   /* src/input.h:7-9,  32 entries @0x44DB48 */

typedef struct {                   /* 0x44DD19..0x44DD44                  */
    uint8_t  g_bDisableMouse;      /* 0x44DD19 (adjacent, dinput)         */
    uint8_t  pad_number_menu_selection; /* 0x44DD1A, 1-based pad 1..4     */
    uint16_t controller_button_dlg_ids[16]; /* 0x44DD1C                  */
    uint16_t nIDDlgItem[4];        /* 0x44DD3C {0x41C,0x41B,0x41D,0x41E}  */
    uint8_t  edit_button_id;       /* 0x44DD44                            */
} CONT_DIALOG_IDS;

/* ------------------------------------------------------------------ */
/* cont input request flags (aliased inside the 256-byte key-state buf) */
typedef struct {
    uint8_t  gpu_keyboard_state[0x100]; /* 0x50AA60                     */
    uint32_t mouse_buttons_state;       /* 0x50AB60                     */
    uint8_t  g_KeyboardStatePrev[0x100];/* 0x50ABC0                     */
    uint8_t  unk_50ACC0[0x140];
    uint8_t *g_KeyboardState;           /* 0x50AE00 (pointer)           */
} CONT_INPUT_STATE;
/* flag aliases inside gpu_keyboard_state:
   0x50AA7B keyboard_escape_pressed
   0x50AA91 dynarec_clear_request      0x50AA92 cdr_status_command_2
   0x50AA93 cdr_status_command_3       0x50AA94 sio_irq_assert_request
   0x50AAD0 save_state_request         0x50AAD1 increase_slot_state_request
   0x50AAD2 load_state_request         0x50AAD3 toggle_sio_irq_request
   0x50AAD4 toggle_pad_mode_request    0x50AAD5 switch_controller_slot_request
   0x50AAD6 toggle_xenogears_trick_request  0x50AAD7 make_snapshot_request  */
```

## Unknown / padding fields (explicit list)

| address | bytes | status |
|---------|-------|--------|
|0x526600 | 4 | written only by freeze/unfreeze, never read by emulation code |
|0x526814 | 0xC | IDA `align 10h`, real padding (not frozen) |
|0x5165A7..0x5165AF | 9 | declared `align 80h` but **live**: slot 1 `response[3..5]` (reset loop) and `response[5..11]` reachable through the multitap echo path |
|0x5165B0..0x5165E3 | 0x34 | declared `align 80h`; 0x5165E2..0x5165E3 are frozen but unused |
|0x5165E4..0x5165FF | 0x1C | padding to the 0x80 boundary |
|0x516544 | 1 | 5th byte of `sio_multitap_state`, read by the sub-slot lookup, inside `align 20h` |
|0x4FC46A..0x4FC46B | 2 | declared `align 10h` but used by `rumble_*_motor_state[1]` |
|0x4FD884 | 4 | only an alias base for the per-pad 8-byte records; no direct use found |
|0x4FD940..0x4FD97F | 0x40 | unreferenced gap |
|0x455FA9..0x455FAF | 7 | zeros, no XREF |
|0x455FC0..0x455FC7 | 8 | `FF FF FF 7F 01 00 00 00`, no XREF, consumer unknown |
|0x4557A9..0x4557AB | 3 | alignment, no XREF |
|0x4557FD..0x4558BB | 0xBF | unreferenced gap between the config table and the dynarec constants |
|0x455987..0x455FA7 | 0x621 | unreferenced gap (dynarec template → controller keys) |
|0x44DD08..0x44DD18 | 0x11 | unreferenced gap inside the controller-dialog cluster |
|0x4485F0..0x4486FF | — | `.rdata` gap after `GUID_Keyboard` |
|0x45696D..0x456D73 | 0x407 | unreferenced gap after `byte_45696C` |
|0x50AA95..0x50AACF | 0x3B | unreferenced gap inside the 256-byte key-state buffer |
|0x566861..0x566961 | 0x102 | tail of IDA's `byte_547060` item; only 0x566860..0x5668EC is used (memcard transfer buffer), the rest is written by the freeze |
|0x8B3180/0x8B3580 | 0x400 each | `Memcard1`/`Memcard2` path strings (`char[1024]`) |

## Open questions

1. **`byte_526600` (0x526600, 4 bytes)** — frozen but never read/written by any SIO
   function. Likely a retired variable or alignment; cannot be named from evidence.
2. **RX data source.** `sio_read_data_byte` has return type `void` in the decompiled
   output, yet `sio_read_halfword`/`sio_read_word` consume its AL (`char v1` left
   uninitialised, `src/sio.c:894-897,936-945`). The byte is almost certainly
   `sio_tx_fifo[sio_tx_fifo[0x103]+3]`, but the listing does not show it — needs the
   disassembly of the function to confirm.
3. **Why 65 (0x41) bytes per slot and 0x84 for the freeze?** The stride and every
   field offset are proven, but 2*0x41 = 0x82 leaves exactly 2 extra frozen bytes
   (0x5165E2..0x5165E3). Either the original array is `[2][0x42]` with the last 2
   bytes never indexed (the code always uses 65), or the freeze size is simply 2 too
   large. Needs the original declaration / assembly to settle.
4. **`sio_controller_slot_index` (0x5165A3) is not a slot index** but slot 1's byte
   counter (always cleared together with `byte_516560[2]`). Confirm against a
   disassembly of `sio_controller_init` before renaming it in the reconstruction.
5. **`GamepadAxis` overlap.** `GamepadAxis[pad_number_menu_selection + 7]`
   (device type per pad, words 8..11) overlaps the 2nd dword of the pad records used
   by `dword_4FD884[2*pad]` / `mdec_disable_flag[2*pad]` (pads 3,4). Determine whether
   the original source was a struct (so the overlap is intentional) or an aliasing
   artefact of the "base symbol + stride" codegen (as with `word_455FA8`).
6. **`gpu_keyboard_state` extent.** The memset is 0x100 bytes and ends exactly at
   `mouse_buttons_state`, but the parent's `globals.c:526` declares `[0x1b]`, and the
   request flags sit inside the same 256 bytes. Decide whether to model it as
   `uint8_t gpu_keyboard_state[0x100]` with overlapping flag symbols (a union/struct)
   or to keep the 0x1b declaration and accept the out-of-bounds memset.
7. **`mdec_disable_flag` dual use.** 0x4FD888 is a genuine mdec flag, but it is also
   the base symbol for the 2nd dword of each pad axis record (0x4FD890+8*(pad-1)).
   Same class of problem as (5).
8. **`byte_4557FC`** is treated as an independent config byte by
   `sio_handle_config_command`; whether it belongs to `sio_config_data[0x4C]` or is a
   separate flag cannot be decided without the original source.
9. **`nIDDlgItem` and `word_44DD1C` sizes** come from indexing
   (`controller_set_joypad.c:35-38`, `controller_set_keyboard.c:26-45`) and the raw
   bytes; IDA's declared item sizes (2 / 18) are gap artefacts. A 16-entry
   `word_44DD1C` and a 4-entry `nIDDlgItem` are the smallest consistent models.
10. **unused request/flag bytes** (0x50AA95..0x50AACF, 0x455FC0..0x455FC7,
    0x4FD940..0x4FD97F): no XREFs, so their ownership cannot be assigned from .data
    alone.
