# CD-ROM subsystem `.data` layout (ePSXe.exe, IDA database)

All addresses are `.data` virtual addresses as printed in `data.txt` / `tools/addr_map.tsv`.
Sizes are **derived from code usage**, not from IDA item gaps (IDA sizes in `addr_map.tsv` are
"gap to the next defined symbol" and are provably wrong for big buffers — see §5).

## Corrections to the task's assumed ranges (important)

| task said | reality (evidence) |
|---|---|
| A: freeze block "roughly 0x4FD870 .. 0x4FEA00" | **0x50AE80 .. 0x50BFAC** (`cdr_freeze.c:10` writes `g_cdr_response_fifo`, 0x112C bytes; `addr_map.tsv:0050AE80`; `0x50AE80+0x112C = 0x50BFAC`, which is exactly the last byte before IDA's `align 40h`/`int_reg`) |
| A: `g_cdr_idle_counter = word_4FD87C`, `g_cdr_spindown_counter = word_50BF82`, `dword_50C218 = sio_transfer_timeout` are aliases into the block | they are **not aliases**. `g_cdr_idle_counter`@0x50BF69 and `word_4FD87C`@0x4FD87C are two different objects (`cdr_freeze.c:9` copies one into the other); `cdr_process_delays.c:9-16` shows `word_4FD87C` is the *live* idle counter. `g_cdr_spindown_counter`@0x50BF67 vs `word_50BF82`@0x50BF82 are likewise two objects (`cdr_freeze.c:10`). `dword_50C218` is **not** touched by CDR at all — it belongs to `irq_freeze`/`irq_unfreeze` (`irq_freeze.c:13`, `irq_unfreeze.c:11`) |
| B: 0x50BF70..0x50C100 is "cdr_reg1_write / cdr_init_report_mode / cdr_process_delays state" | the CDR part of that range is 0x50BF70..0x50BF84, which is **inside block A** (the freeze block). 0x50BFC0..0x50C250 is a *different* subsystem (IRQ/timers/DMA/SPU-IRQ), saved by `irq_freeze.c:16` (`gzwrite(..., int_reg, 0x290)` = 0x50BFC0..0x50C250) |
| C: 0x456D74, 0x4FD9A8, 0x4FD9C0, 0x4FD9D8, 0x4FD9E8, 0x4FF1E8, 0x5053E0, 0x505400, 0x505680, 0x50A090 | confirmed; `CDRinit` is at **0x50A088**, `CDRshutdown` 0x50A08C, `CDRreadTrack` 0x50A080 (not 0x505408..0x50541F, which is unreferenced) |

---

## Block: cdr_state (CDR controller state = the single 0x112C-byte freeze block)  @0x50AE80 size=0x112C
evidence: `decompiled/cdr_freeze.c:9-10` (`gzwrite(a2, g_cdr_response_fifo, 0x112C)`, and the two
pre-copies `g_cdr_idle_counter = word_4FD87C; g_cdr_spindown_counter = word_50BF82;`),
`decompiled/cdr_unfreeze.c:7-14`, `decompiled/cdr_unfreeze_new.c:7-12` (`gzread(..., g_cdr_response_fifo, 4396)`
= 0x112C), `tools/addr_map.tsv` rows for every symbol below, `data.txt:3036-3081`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000|  8   | g_cdr_response_fifo | `rsp_fifo[8]` | uint8_t[8] | read side of the data/response FIFO: `mem_hw_reg_read_byte.c:27-32` (index/size, clears `irq_pending` at end); written by `cdr_reg1_write.c:146,200,208,215-218,254-257,261,469,492`, `cdr_play_tick.c:26,33-38,55,98`, `cdr_spinup_motor.c:16`; `qmemcpy(g_cdr_response_fifo, &g_cdr_primary_response, n<=8)` in `cdr_reg3_write.c:23,37`, `cdr_queue_response.c:8,23`. Max n used = 8 (`cdr_reg1_write.c:257,291`) |
|0x004|  4   | g_cdr_response_extra | `rsp_fifo_hi` (alias of `rsp_fifo[4..7]`) | uint32_t | `0x50AE84-0x50AE80 = 4`; `cdr_reg1_write.c:219` (`LOWORD(g_cdr_response_extra)=0`), `:254` (`= *(DWORD*)g_cdr_xa_buffer`); `cdr_play_tick.c:39-40` writes `rsp_fifo[4],[5]` as separate bytes; only the low 2 bytes are ever used |
|0x008|  0x38 | *(align 40h, no symbol)* | `pad0[0x38]` | uint8_t[0x38] | `data.txt` `align 40h` between `g_cdr_response_extra` and `g_cdr_response_size`; no xref anywhere. Saved/restored verbatim by freeze |
|0x040|  1   | g_cdr_response_size | `rsp_size` | uint8_t | byte count of the FIFO payload: `cdr_reg3_write.c:19,24`, `cdr_queue_response.c:9`, `mem_hw_reg_read_byte.c:27,31`; values 1,6,8 |
|0x041|  1   | g_cdr_response_index | `rsp_index` | uint8_t | FIFO read cursor: `mem_hw_reg_read_byte.c:27,31`, `cdr_reg3_write.c:19`, `cdr_queue_response.c:10`; `cdr_spinup_motor.c:18` |
|0x042|  1   | g_cdr_irq_pending | `irq_pending` | uint8_t | `mem_hw_reg_read_byte.c:29,32` (cleared when FIFO drained); set in `cdr_reg0_write.c:12`, `cdr_reg3_write.c:27,39`, `cdr_reg1_write.c:438`, `cdr_play_tick.c:44,58,101`, `cdr_spinup_motor.c:19` |
|0x043|  2   | g_cdr_param_fifo | `param_fifo[0..1]` | uint16_t | first 2 bytes of the 64-byte parameter FIFO; read as `g_cdr_param_fifo` (u16 LE = 2 param bytes, `cdr_reg1_write.c:54-56,199,206,360,390`) and written byte-wise through the alias `*((_BYTE*)&g_cdr_param_fifo + g_cdr_status_regs[61]++)` (`cdr_reg2_write.c:29`) |
|0x045|  0x3E | g_cdr_param_fifo_byte[0x3E] | `param_fifo[2..63]` | uint8_t[0x3E] | index 2..63 of the same 64-byte param FIFO; `g_cdr_param_fifo_byte[0]` read at `cdr_reg1_write.c:56`; FIFO = 0x043..0x082 inclusive (= 64 bytes) and `g_cdr_primary_response` starts exactly at 0x083 |
|0x083|  4   | g_cdr_primary_response | `primary_response[0..3]` | uint8_t[4] | staging buffer for the next response; `qmemcpy(g_cdr_response_fifo, &g_cdr_primary_response, rsp_len)` (`cdr_reg3_write.c:23`, `cdr_queue_response.c:8`); LOBYTE/BYTE1/BYTE2/HIBYTE written in `cdr_reg1_write.c:44,64,100,111,136,159,182,188,197,354,365,388,416,445,480` |
|0x087|  1   | g_cdr_status_regs[0] | `primary_response[4]` | uint8_t | `cdr_reg1_write.c:243` (`g_cdr_status_regs[0] = g_cdr_xa_buffer[0]`) — bytes 4..7 of the same 8-byte staged response (see interior table) |
|0x088|  1   | g_cdr_status_regs[1] | `primary_response[5]` | uint8_t | `cdr_reg1_write.c:242`, `:315` |
|0x089|  1   | g_cdr_status_regs[2] | `primary_response[6]` | uint8_t | `cdr_reg1_write.c:245` |
|0x08A|  1   | g_cdr_status_regs[3] | `primary_response[7]` | uint8_t | `cdr_reg1_write.c:246` |
|0x08B|  0x38 | g_cdr_status_regs[4..59] | `status_reserved[0x38]` | uint8_t[0x38] | **never referenced** (grep of all `decompiled/cdr_*.c`, `mem_hw_reg_read_byte.c`): 56 dead bytes |
|0x0C3|  1   | g_cdr_status_regs[60] | `rsp_stage_len` | uint8_t | byte count staged in `primary_response`: `cdr_reg3_write.c:21,24,26,38`, `cdr_queue_response.c:6,9,11,24`, `cdr_play_tick.c:20,90`, `cdr_reg1_write.c:46,65,101,120,137,160,198,247,340,357,369,389,417,455,481` |
|0x0C4|  1   | g_cdr_status_regs[61] | `param_index` | uint8_t | param-FIFO write index (`cdr_reg2_write.c:29`) and "params pending" flag (`cdr_reg2_write.c:12`, `cdr_reg1_write.c:22`) |
|0x0C5|  1   | g_cdr_status_regs[62] | `irq_code` | uint8_t | current IRQ: `cdr_get_response_status.c:7`; `cdr_reg3_write.c:16,18,29`; `cdr_play_tick.c:13,15,25,54,82,84,97`; `cdr_process_delays.c:6,7`. Values 0..4 observed (1=INT1 data-ready,2=INT2 complete,3=INT3 ack,4=INT4 data-end) |
|0x0C6|  1   | g_cdr_status_regs[63] | `irq_code_pending` | uint8_t | queued IRQ number, promoted to `irq_code`: `cdr_reg3_write.c:19,29,30,42`, `cdr_queue_response.c:4,14,15,27`, `cdr_play_tick.c:18,86,88,95`, `cdr_reg1_write.c:35,43,63,99,117,135,158,181,187,196,244,341,353,364,375,387,415,452,479` |
|0x0C7|  1   | g_cdr_status_regs[64] | `index_reg_state` | uint8_t | 0x1F801800 index/state machine: `cdr_reg0_write.c:20,24` (`= a1 & 1`), `cdr_reg3_write.c:12` (1 -> 2), `cdr_reg2_write.c:9,10,16,21,25,30` |
|0x0C8|  1   | g_cdr_status_regs[65] | `status_reg_bits` | uint8_t | status-register bits 2..7; bit6 DRQSTS is set/cleared here: `cdr_reg3_write.c:11` (`|= 0x40`), `cdr_reg1_write.c:113,133,153,172,204,447,459` (`|=0x40`/`&=0x3F`), `cdr_play_tick.c:61`; reset value 0x11 (`cdr_reset_controller.c:21`) => PRMWRDY (bit4) set |
|0x0C9|  1   | g_cdr_status_regs[66] | `stat` | uint8_t | PSX "stat" byte source: built in `cdr_reg1_write.c:28-34,53,110,134,144,156,180,186,195,205,213,225,266,351,363,374,414,444,467,478,490`, returned via `cdr_reg1_write.c:38,44,182,188,388,416,445,480` |
|0x0CA|  1   | g_cdr_status_regs[67] | `read_active` | uint8_t | 0 or 0x20 (stat bit5 "read"): `cdr_reg1_write.c:449` (only non-zero assignment); read as the "reading" branch selector in `cdr_play_tick.c:69` and OR-ed into stat: `cdr_reg1_write.c:38,44,180,205,266,354,363` |
|0x0CB|  1   | g_cdr_status_regs[68] | `motor_on` | uint8_t | 0/1; `cdr_update_motor_status.c:9`, `cdr_spinup_motor.c:4`; contributes stat bit1: `cdr_reg1_write.c:28` |
|0x0CC|  1   | g_cdr_status_regs[69] | `motor_spinup_timer` | uint8_t | countdown 2->1->0 that sets `motor_on`: `cdr_update_motor_status.c:6-15`, `cdr_spinup_motor.c:5`; while !=0 the stat byte gets bit4 (0x10, "shell open"/not ready): `cdr_reg1_write.c:30-34` |
|0x0CD|  1   | g_cdr_status_regs[70] | `play_flag` | uint8_t | 0 or 0x80 (stat bit7 "play"): `cdr_play_tick.c:6,19,26,63`, `cdr_reg1_write.c:38,44,52,72,97,115,128,143,155,176,266,289,315,338,413,450,473`, `cdr_unfreeze.c:12`, `cdr_unfreeze_new.c:9` |
|0x0CE|  1   | g_cdr_status_regs[71] | `status_reserved1` | uint8_t | **never referenced** |
|0x0CF|  1   | g_cdr_status_regs[72] | `mode_byte` | uint8_t | PSX Setmode byte (cmd 0x0E param) + XA/mode flags: `cdr_reg1_write.c:173` (`= 0` on cmd 0x0A), `:206` (`= g_cdr_param_fifo` on cmd 0x0E), read at `:122,226,267,459` and `cdr_play_tick.c:10,11,17,27,46,77,80`, `cdr_read_data_sector.c:13,14,17,18`, `cdr_init_report_mode.c:11,13` (bit7 = "model/region" selector) |
|0x0D0|  4   | g_cdr_cur_msf_pos | `cur_msf[4]` (M,S,F,mode) | uint8_t[4] | M/S/F in BCD: `cdr_reg1_write.c:54-58,74-92`; incremented by `cdr_increment_msf.c:7-17`; `cdr_play_tick.c:50-51` compares M with `seek_target_msf[0]` and `*(WORD*)(cur_msf+1)` with the 3-byte seek target; read as dword in `cdr_unfreeze.c:14` / `cdr_read_data_sector.c:8` |
|0x0D4|  2   | g_cdr_cur_track | `cur_track` (file<<8\|channel) | uint16_t | set by cmd 0x0D Setfilter from the 2 param bytes (`cdr_reg1_write.c:199`); used for XA filtering (`cdr_read_data_sector.c:20-21`) and GetlocP/track report (`cdr_reg1_write.c:218`) |
|0x0D6|  0x1000 | g_cdr_data_buffer | `sector_buffer[0x1000]` | uint8_t[0x1000] | raw 2352-byte sector buffer, see interior table. Region 0x0D6..0x10D7 = 0x1002; `g_cdr_last_lba_read` is dword-aligned at 0x10D8, so the array is 0x1000 bytes + 2 pad bytes. Must be >= 2364 because `ext_CDR_read.c:37` writes 2352 bytes at `buffer+12` |
|0x0E2|  4   | g_cdr_pending_response | `sector_buffer[12..15]` (sector header M,S,F,mode) | uint32_t | `0x50AF62-0x50AF56 = 12`; written through the buffer by `iso_read_data.c:66-73` (`*(DWORD*)(buf+13)`, `buf[12..15]`) and by the plugin path; read in `cdr_reg1_write.c:232,241,255` (GetlocL/GetlocP response) |
|0x0E6|  0xFF2 | g_cdr_xa_buffer | `sector_buffer[16..]` (subheader + payload) | uint8_t[0xFF2] | `0x50AF66-0x50AF56 = 16`; XA subheader (file,channel,submode,coding) at `[0..3]`: `cdr_read_data_sector.c:15-23`, `cdr_play_tick.c:80`, `spu_play_adpcm_cb(xa_buffer)`; also read as 4-byte header by `cdr_reg1_write.c:233,242-246,254`. IDA's 0xFF2 is a gap artefact; only 16+ bytes are required by the decompiled code (>= 2352-16 for a full sector) |
|0x10D6|  2   | *(no symbol)* | `pad1` | uint8_t[2] | alignment padding before the following dword |
|0x10D8|  4   | g_cdr_last_lba_read | `last_lba_read` | int32_t | last decoded LBA (de-dup of sector reads): `cdr_read_data_sector.c:9,12`; reset `cdr_reset_controller.c:12`, `cdr_spinup_motor.c:6` |
|0x10DC|  4   | g_cdr_data_bytes_transferred | `data_bytes_transferred` | int32_t | read pointer into `sector_buffer` for the data FIFO/DMA: `cdr_dma.c:20-22`, `cdr_read_data_sector.c:14`, `cdr_play_tick.c:77`, `mem_hw_reg_read_byte.c:16` (`++` per 1F801802 read); 12/24/255/0 |
|0x10E0|  4   | g_cdr_registers | `regs` (byte0=nocd mode, byte1=last command, byte2=?, byte3=?) | uint8_t[4] | `cdr_set_nocd.c:4` (`LOBYTE = nocd`), `cdr_reset_controller.c:14` (`HIBYTE = 0`), `cdr_reg1_write.c:21` (`BYTE1 = command`), `cdr_reg1_write.c:420,422` (`(_BYTE)g_cdr_registers` == 0/2 selects the "for SCEA" variant); byte2 (0x50BF62) unreferenced |
|0x10E4|  1   | g_cdr_dma_active | `dma_active` | uint8_t | set by `cdr_dma.c:30`, cleared `cdr_init_report_mode.c:9`, `cdr_reset_controller.c:16`; never read in the decompiled set |
|0x10E5|  1   | g_cdr_irq_enabled | `irq_enabled` | uint8_t | only `cdr_init_report_mode.c:6` (`= 1`); never read in the decompiled set |
|0x10E6|  1   | g_cdr_param_fifo_count | `pending_param_bytes` | uint8_t | `cdr_reg0_write.c:6,7,19`, `cdr_reg2_write.c:7`, `cdr_reg3_write.c:4,7`, `cdr_reg1_write.c:19` (command is ignored while != 0), reset `cdr_reset_controller.c:19` |
|0x10E7|  1   | g_cdr_spindown_counter | `spindown_counter_save` | uint8_t | save-state shadow of `word_50BF82` (0x1102): `cdr_freeze.c:10`, `cdr_unfreeze.c:13`, init `cdr_init_report_mode.c:8` |
|0x10E8|  1   | g_cdr_region_code | `region_code` | uint8_t | 0x68/'h' or 0xD0/0xD1 depending on `country_setting` and `mode_byte` bit7: `cdr_init_report_mode.c:10-17`; re-seeds read-ahead after unfreeze (`cdr_unfreeze.c:8-9`) |
|0x10E9|  1   | g_cdr_idle_counter | `idle_counter_save` | uint8_t | save-state shadow of the **external** `word_4FD87C`: `cdr_freeze.c:9`, `cdr_unfreeze.c:12`, `cdr_unfreeze_new.c:10` |
|0x10EA|  1   | g_cdr_secondary_response_size | `secondary_irq` | uint8_t | queued 2nd-stage IRQ number (1..3), not a byte count: `cdr_reg3_write.c:33,42`, `cdr_queue_response.c:19,27`, `cdr_process_delays.c:7`, `cdr_play_tick.c:106`, `cdr_reg1_write.c:37,163,234,318,376,407,418,482` |
|0x10EB|  1   | g_cdr_secondary_response_index | `secondary_len` | uint8_t | byte count to copy from `secondary_response` (1,4,8): `cdr_reg3_write.c:35,37,38,40`, `cdr_queue_response.c:21,23,24,25`, `cdr_reg1_write.c:39,165,235,317,381,394,404,425,433,484` |
|0x10EC|  4   | g_cdr_secondary_response | `secondary_response[4]` | uint8_t[4] | staged 2nd response (`qmemcpy(&g_cdr_primary_response, &g_cdr_secondary_response, secondary_len)`): `cdr_reg3_write.c:37`, `cdr_queue_response.c:23`, `cdr_reg1_write.c:38,164,232,306,314,378,395,419,424,431,483`; literals `"for SCEA"`/`"SCEA"` at `cdr_reg1_write.c:400,403` |
|0x10F0|  4   | dword_50BF70 | `secondary_response2` | uint32_t | 4 more response bytes staged alongside `secondary_response` (`cdr_reg1_write.c:233,410`) — same role as `primary_response` bytes 4..7 |
|0x10F4|  6   | *(6 x `db ?`)* | `pad2` | uint8_t[6] | `data.txt` shows six unnamed `db ?` at 0x50BF74..0x50BF79 with **no DATA XREF**; IDA did not emit `db`/`align` entities for the 16-byte counter structs elsewhere, so this is genuinely unreferenced space in the saved block |
|0x10FA|  3   | g_cdr_seek_target_msf (dw) + unk_50BF7C (db) | `seek_target_msf[3]` | uint8_t[3] | 3-byte MSF filled by `cdrom_lba_to_msf_cb(&seek_target_msf, &seek_target_msf[1], &byte_50BF7C)` (`cdr_reg1_write.c:76,90`, `src/cdr.c:113`) and compared byte-wise in `cdr_play_tick.c:50-51` (`MEMORY[0x50BF7B]` = second byte) |
|0x10FD|  1   | g_cdr_retry_count | `retry_count` | uint8_t | incremented on read retry, decremented on INT1 ack: `cdr_play_tick.c:74,91,103,109`, `cdr_reg3_write.c:16,17`, `cdr_reg1_write.c:121,458`, reset `cdr_reset_controller.c:20` |
|0x10FE|  2   | g_cdr_read_ahead_sectors | `read_ahead_sectors` | uint16_t | sector pre-read distance; seed value = `region_code` (`cdr_init_report_mode.c:16`, `cdr_unfreeze.c:8`); reloaded into `delay_counter` at `cdr_play_tick.c:79`; compared `cdr_reg1_write.c:226,267` |
|0x1100|  2   | g_cdr_delay_counter | `delay_counter` | uint16_t | frames between sector reads; seeded from `region_code` (×3 when not playing): `cdr_init_report_mode.c:17-21`; used `cdr_play_tick.c:8,71,79`, `cdr_reg1_write.c:226,267` |
|0x1102|  2   | word_50BF82 | `tick_counter` | uint16_t | live 16-bit frame counter for play/read ticks: `cdr_play_tick.c:8,65,71,73`, `cdr_init_report_mode.c:7`; its 8-bit mirror in the save block is 0x10E7 |
|0x1104|  1   | g_cdr_irq_mode | `irq_mode` | uint8_t | written from reg2 when index!=0 (`cdr_reg2_write.c:24`), value 0x18 means "do not assert CD IRQ": `cdr_get_response_status.c:4`, `cdr_queue_response.c:16`, `cdr_reg3_write.c:31`, `cdr_reg1_write.c:439` |
|0x1105|  0x27 | *(align 40h, no symbol)* | `pad3[0x27]` | uint8_t[0x27] | tail of the freeze block: `0x112C-0x1105 = 0x27`. IDA's `align 40h` runs from 0x50BF85 to 0x50BFC0, i.e. it *crosses* the block end (0x50BFAC); the last 0x14 bytes (0x50BFAC..0x50BFBF) are **outside** the freeze block and are not saved |

**Arithmetic check:** 0x38+1+1+1+2+0x3E+4+0x49+4+2+0x1000+2+4+4+4+1+1+1+1+1+1+1+1+1+1+4+4+6+3+1+2+2+2+1+0x27
over the fixed offsets = 0x112C exactly (`0x50AE80+0x112C = 0x50BFAC`).

---

## Block: cdr_sector_buffer (interior view of block-A offset 0x0D6: raw 2352-byte CD sector)  @0x50AF56 size=0x1000
evidence: `decompiled/cdfs_read_data.c:4,17` (`_BYTE v8[4704]` = 2*2352, `qmemcpy(a4, &v8[24], 0x800)`),
`decompiled/iso_read_data.c:47-73`, `decompiled/ext_CDR_read.c:31-37`, `decompiled/cdr_read_data_sector.c:11`,
`decompiled/cdr_dma.c:20-28`.

| off (rel. buffer) | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|+0x00|  12  | g_cdr_data_buffer | `sync[12]` | uint8_t[12] | 12-byte sync; written by the ISO path (`iso_read_data.c:48` copies the whole raw .bin sector to `buf+0`) and left untouched by the plugin path (`ext_CDR_read.c:37` copies to `buf+12`) |
|+0x0C|  3   | `sector_buffer[12..14]` | `hdr_msf[3]` (BCD M,S,F) | uint8_t[3] | `iso_read_data.c:70-73`: `buf[12]=bcd(m)`, `buf[13]=bcd(s)`, `buf[14]=bcd(f)` if `*(DWORD*)(buf+13)==0` |
|+0x0F|  1   | `sector_buffer[15]` | `hdr_mode` (=2) | uint8_t | `iso_read_data.c:69` (`*(BYTE*)(buf+15) = 2`) |
|+0x10|  8   | g_cdr_xa_buffer[0..7] | `subheader[8]` (file,chan,submode,coding ×2) | uint8_t[8] | XA filter: `cdr_read_data_sector.c:15,20,21` (`xa[2]&0xF==4`, `xa[0]`/`xa[1]` vs `cur_track`); passed to `spu_play_adpcm_cb`; GetlocL bytes 4..7 |
|+0x18|  0x800| g_cdr_xa_buffer[8..] | `user_data[2048]` | uint8_t[2048] | `cdfs_read_data.c:17` copies from raw offset 24 (`16 hdr + 8 subheader`) for 0x800 bytes; data-FIFO reads start at +12 or +24 (`cdr_read_data_sector.c:14`) |
|+0x818|  -   | *(rest of region)* | `user_data2/...` | - | remainder of the 0x1000-byte region: used when `data_bytes_transferred` = 24 + up to 2048 DMA bytes (`cdr_dma.c:19-28`) |

---

## Block: irq_timer_state (the `irq_freeze` block; contains the "0x50BF70..0x50C100" range asked for)  @0x50BFC0 size=0x290
evidence: `decompiled/irq_freeze.c:10-16` (`gzwrite(..., int_reg, 0x290)`, plus copies of
`sio_transfer_timeout`, `dword_4FD868`, `sio_transfer_pending` into 0x50C218/0x50C21C/0x50C220),
`decompiled/irq_unfreeze.c:6-13`, `decompiled/irq_clear_hw_regs.c:8-37`, `decompiled/irq_rcnt_write_reg.c`,
`decompiled/hw_reg_read_half.c:18-128`, `decompiled/irq_dma_assert_int.c:7-10`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 (0x50BFC0)| 4 | int_reg | `i_stat` | uint32_t | I_STAT: `irq_cdrom_assert_int.c:4` (`|= 4` = CD IRQ), `hw_reg_read_half.c:102,105`, `irq_cpu_interrupt.c:6,7` |
|0x004 (0x50BFC4)| 4 | int_mask | `i_mask` | uint32_t | I_MASK: `hw_reg_read_half.c:108`, `irq_cpu_interrupt.c:7` |
|0x008 (0x50BFC8)| 4 | dword_50BFC8 | `dicr` | uint32_t | DMA interrupt control: bits16-23 written from 0x1F8010F6 (`mem_hw_reg_write_byte.c:27`, `hw_reg_write_word.c:183`), bits24-30 per-channel flags (`irq_dma_assert_int.c:7,10`), read back for 0x1F8010F4 (`hw_reg_read_word.c:78`, `hw_reg_read_half.c` (default path)) |
|0x00C (0x50BFCC)| 4 | *(align 10h)* | `pad_50BFCC[4]` | uint8_t[4] | IDA alignment before `dword_50BFD0` |
|0x010 (0x50BFD0)| 0x40 | dword_50BFD0/D4/D8/DC + E0/E4/EC + F0/F4/FC + C000 | `root_cnt[4]` = {value,mode,target,effective} at 16-byte stride | struct[4] | `rcnt_write_reg` indexes with `16*((a1>>4)&3)` (`irq_rcnt_write_reg.c:16-47`), reads/writes via `dword_50BFD0+16k`, `dword_50BFD4+16k`, `dword_50BFD8+16k`, `dword_50BFDC+16k`; `hw_reg_read_half.c:25-65`, `hw_reg_read_word.c:82-108`, `cpu_execute.c:119-144`, `dynarec_hw_update.c:67-95`. **This explains the "6 unnamed `db ?`" at 0x50BFE8..0x50BFEB and 0x50BFF8..0x50BFFB and `align 10h` at 0x50C004**: they are the `target` dwords of counters 1, 2 and 3, only ever addressed through pointer arithmetic |
|0x050 (0x50C010)| 0x140 | dword_50C010/14/18/1C[0x4D] | `dma_or_spu_state_16x20` | uint8_t[0x140] | only `irq_clear_hw_regs.c:21-27` references it: `for(k=0;k<80;k+=5){ dword_50C010[k]=dword_50C014[k]=dword_50C018[k]=dword_50C01C[k]=0; }` => 16 records of 5 dwords (20 bytes) spanning 0x50C010..0x50C150. Purpose unresolved (never read elsewhere in the decompiled set) — **open question** |
|0x190 (0x50C150)| 0xC0 | dword_50C150/154/158 | `state_16x12` | uint8_t[0xC0] | `irq_clear_hw_regs.c:8-13`: `for(i=0;i<48;i+=3){ dword_50C150[i]=dword_50C154[i]=dword_50C158[i]=0; }` => 16 records of 3 dwords (12 bytes) spanning 0x50C150..0x50C210. Purpose unresolved — **open question** |
|0x250 (0x50C210)| 4 | dword_50C210 | `spu_irq_delay` | uint32_t | `irq_spu_registered_callback.c:4` (`++`), decremented until the SPU IRQ bit clears: `cpu_execute.c:90-93`, `dynarec_hw_update.c:38-41`, cleared `irq_clear_hw_regs.c:28` |
|0x254 (0x50C214)| 1 | gpu_dma2_delay_counter | `gpu_dma2_delay` | uint8_t | `irq_clear_hw_regs.c:29` (`= -1`) |
|0x255 (0x50C215)| 1 | gpu_dma6_delay_counter | `gpu_dma6_delay` | uint8_t | `irq_clear_hw_regs.c:30` |
|0x256 (0x50C216)| 1 | gpu_dma2_state | `gpu_dma2_state` | uint8_t | `hw_reg_read_word.c` (GPUSTAT), `gpu_dma2_interrupt` |
|0x257 (0x50C217)| 1 | *(align 4)* | `pad` | uint8_t | alignment |
|0x258 (0x50C218)| 4 | dword_50C218 | `sio_transfer_timeout_save` | uint32_t | `irq_freeze.c:13`, `irq_unfreeze.c:11` — save slot for the live `sio_transfer_timeout` |
|0x25C (0x50C21C)| 4 | dword_50C21C | `sio_rx_delay_save` (dword_4FD868) | uint32_t | `irq_freeze.c:14`, `irq_unfreeze.c:12` |
|0x260 (0x50C220)| 4 | dword_50C220[0] | `sio_transfer_pending_save` | uint32_t | `irq_freeze.c:15`, `irq_unfreeze.c:13` |
|0x264 (0x50C224)| 0x2C | dword_50C220[1..] | `unknown[0x2C]` | uint8_t[0x2C] | inside the 0x290 saved block, never referenced; note IDA sizes `dword_50C220` as 16 dwords (0x50C220..0x50C25F, gap to `reg_pc`) so the last 0x10 bytes (0x50C250..0x50C25F) are **outside** the saved block |

**Arithmetic check:** 4+4+4+4(pad)+0x40+0x140+0xC0+4+1+1+1+1+4+4+4+0x2C = 0x290, i.e. 0x50BFC0+0x290 = 0x50C250
(matches `gzwrite(..., 656)`).

---

## Block: cdr_iso_state (ISO/.bin loader)  @0x456D74 size=0x8
evidence: `decompiled/iso_load.c` (whole), `decompiled/iso_read_data.c:29-64`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 (0x456D74)| 4 | dword_456D74 | `cached_lba` | int32_t | sector-cache window base, init -1 (`iso_load.c:17`); window is 8 sectors (`iso_read_data.c:29` `v4 < cached || v4 >= cached+8`) |
|0x004 (0x456D78)| 4 | dword_456D78 | `sector_size` | uint32_t | bytes per sector: 2352 default (`addr_map.tsv` initialiser `930h`), set to 2336 for NRG2336/CDI2336 (`iso_load.c:38,50`); used for file offsets and cache addressing |

---

## Block: cdrom_core_state (shared CDR/core/W9x/W2k + ISO flags)  @0x4FD9A8 size=0x40
evidence: `decompiled/iso_load.c:12,16`, `decompiled/iso_close.c`, `decompiled/ext_cdrom_load_plugin.c`,
`decompiled/W9x_*.c`, `decompiled/W2k_*.c`, `decompiled/cfg_load_settings.c:26-54,154`,
`decompiled/parse_command_line_options.c:33-35,193`, `decompiled/cfg_cdrom_set_letter.c:6`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 (0x4FD9A8)| 4 | dword_4FD9A8 | `iso_file_size` | uint32_t | `ftell` after `fseek(...,2)` (`iso_load.c:15-16`); bounds check `iso_read_data.c:34` |
|0x004 (0x4FD9AC)| 4 | dword_4FD9AC | `iso_data_offset` | uint32_t | NRG/CDI header offset (`iso_load.c:26,51`), added to every `fseek` (`iso_read_data.c:37`) |
|0x008 (0x4FD9B0)| 4 | hCdrModule | `hCdrModule` | HMODULE | `ext_cdrom_load_plugin.c:39,46,...` (LoadLibrary of the CDR plugin) |
|0x00C (0x4FD9B4)| 1 | extsubchanhle | `extsubchanhle` | uint8_t | `-extsubchanhle` cmdline (`parse_command_line_options.c:33-35`), read in `ext_CDR_verify_subchannel_data.c:19` |
|0x00D (0x4FD9B5)| 7 | *(7 x `db ?`)* | `unknown_4FD9B5[7]` | uint8_t[7] | no DATA XREF in `data.txt`/`addr_map.tsv`; `cdr_plugin.c:460` (the CDR module's own unknown list) does not mention them either — **open question** (would be resolved by an IDA "unused bytes" listing of 0x4FD9B5..0x4FD9BB) |
|0x014 (0x4FD9BC)| 4 | dword_4FD9BC | `w9x_aspi` {u8 track_count; u8 adapter_count; u8 device_count; u8 drive_count} | uint8_t[4] | LOBYTE=track count (`W9x_cdrom_gettrackinfo.c:33`, `W9x_find_track_by_msf.c:8`), BYTE1=`ASPI32SupportInfo` (`W9x_init_aspi.c:22`), BYTE2=device bytes (`:36,40`), HIBYTE=number of ASPI devices (`W9x_add_cdrom_device_info.c:34-54`, `w9x_cdrom_settings.c:18,42`) |
|0x018 (0x4FD9C0)| 4 | dword_4FD9C0 | `w9x_cdda_playing` | uint32_t | set in `W9x_play_cdda.c:40`, cleared/queried in `W9x_cdrom_stop.c:12-15`, `W9x_reset_cdrom_state.c:4` |
|0x01C (0x4FD9C4)| 4 | dword_4FD9C4 | `w9x_stop_pending` | uint32_t | set by `W9x_cdrom_stop.c:36`, consumed by `W9x_cdrom_read_data.c:59-63` |
|0x020 (0x4FD9C8)| 1 | byte_4FD9C8 | `w9x_subchannel_mode` | uint8_t | subchannel mode flag: `W9x_read_cd_sectors.c:17-21`, `W9x_read_cd_with_subchannel.c:23-27`, `W9x_disable_subchannel_mode.c:20`, `W9x_cdrom_deinit.c:10` |
|0x021 (0x4FD9C9)| 1 | SubchannelW9xCdromEnabled | `cfg_subchannel_w9x` | uint8_t | config: `cfg_load_settings.c:29`, `W9x_cdrom_subchannel_read.c:190-191` |
|0x022 (0x4FD9CA)| 1 | SubchannelW9xCaching | `cfg_subchannel_w9x_caching` | uint8_t | `cfg_load_settings.c:34` |
|0x023 (0x4FD9CB)| 1 | SubchannelW9xCachingLG | `cfg_subchannel_w9x_caching_lg` | uint8_t | `cfg_load_settings.c:39`, `W9x_cdrom_subchannel_read.c:108` |
|0x024 (0x4FD9CC)| 1 | cdrom_letter | `cdrom_letter` | char | drive letter, config (`cfg_load_settings.c:154`, `cfg_cdrom_set_letter.c:6`) |
|0x025 (0x4FD9CD)| 3 | *(align 10h)* | `pad_4FD9CD[3]` | uint8_t[3] | IDA alignment padding |
|0x028 (0x4FD9D0)| 1 | byte_4FD9D0 | `w2k_scsi_target` | uint8_t | `W2k_get_scsi_address(..., &byte_4FD9D0, &byte_4FD9D4)` (`W2k_cdrom_init.c:26`), used in every SRB (`W2k_send_scsi_command.c:9`) |
|0x029 (0x4FD9D1)| 3 | *(align 4)* | `pad_4FD9D1[3]` | uint8_t[3] | alignment |
|0x02C (0x4FD9D4)| 1 | byte_4FD9D4 | `w2k_scsi_lun` | uint8_t | `W2k_cdrom_init.c:26`, `W2k_send_scsi_command.c:11` |
|0x02D (0x4FD9D5)| 3 | *(align 4)* | `pad_4FD9D5[3]` | uint8_t[3] | alignment |
|0x030 (0x4FD9D8)| 4 | dword_4FD9D8 | `w2k_cdda_playing` | uint32_t | `W2k_cdrom_play_cdda.c:40`, `W2k_cdrom_stop.c:12-15`, `W2k_reset_cdda_state.c:4` |
|0x034 (0x4FD9DC)| 4 | dword_4FD9DC | `w2k_stop_pending` | uint32_t | `W2k_cdrom_stop.c:36`, `W2k_cdrom_read_data.c:59-63` |
|0x038 (0x4FD9E0)| 1 | SubchannelW2kCdromEnabled | `cfg_subchannel_w2k` | uint8_t | `cfg_load_settings.c:44` |
|0x039 (0x4FD9E1)| 1 | SubchannelW2kCaching | `cfg_subchannel_w2k_caching` | uint8_t | `cfg_load_settings.c:49` |
|0x03A (0x4FD9E2)| 1 | SubchannelW2kCachingLG | `cfg_subchannel_w2k_caching_lg` | uint8_t | `cfg_load_settings.c:54` |
|0x03B (0x4FD9E3)| 1 | byte_4FD9E3 | `w2k_track_count` | uint8_t | written `W2k_cdrom_gettrackinfo.c:52`, read `W2k_get_first_last_track.c:7`, `W2k_lba_to_msf.c:25-37`, `W2k_track_to_msf.c:8-14` |
|0x03C (0x4FD9E4)| 4 | *(align 8)* | `pad_4FD9E4[4]` | uint8_t[4] | alignment before the 0x800-byte buffers |

---

## Block: cdfs_buffers (ISO9660 / SYSTEM.CNF sector buffers)  @0x4FD9E8 size=0x2000
evidence: `decompiled/cdfs_read_data.c`, `cdfs_read_root_directory.c`, `cdfs_parse_system_cnf_for_exec.c`,
`cdfs_find_file.c`; `data.txt:004FD9E8/004FD9F0/004FE9E8/004FF1E8`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 (0x4FD9E8)| 0x800 | byte_4FD9E8 | `cdfs_sector_buf[0x800]` | uint8_t[2048] | `cdfs_read_data(a1, 24, 0x800, byte_4FD9E8)` (`cdfs_parse_system_cnf_for_exec.c:13`) fills 2048 bytes; scanned at `:18-41` |
|0x008 (0x4FD9F0)| - | byte_4FD9F0 | *(alias of `cdfs_sector_buf + 8`)* | uint8_t | `0x4FD9F0 = 0x4FD9E8 + 8`; `byte_4FD9F0[v5]` at `cdfs_parse_system_cnf_for_exec.c:23` therefore reads `cdfs_sector_buf[v5+8]`. IDA created the second symbol because of this xref; it is **not** a separate array |
|0x800 (0x4FE1E8)| 0x800 | *(no symbol)* | `unknown_4FE1E8[0x800]` | uint8_t[2048] | no DATA XREF; unused half of the 0x1000-byte region IDA attributed to `byte_4FD9F0` (`db 0FF8h dup`) |
|0x1000 (0x4FE9E8)| 0x800 | byte_4FE9E8 | `root_dir_buf[0x800]` | uint8_t[2048] | `cdfs_read_root_directory.c:6,8` (`cdfs_read_data(16,24,0x800,...)`, then `cdfs_read_data(le32,...)`), scanned by `cdfs_find_file.c:10-24` (`v3>=4096` bound) |
|0x1800 (0x4FF1E8)| 0x800 | byte_4FF1E8 | `root_dir_buf2[0x800]` | uint8_t[2048] | `cdfs_read_root_directory.c:9` (`cdfs_read_data(le32+1, 24, 0x800, byte_4FF1E8)`); ends exactly at `dword_4FF9E8` (`data.txt:004FF9E8`, dynarec) => the 0x800 size is exact |

---

## Block: cdr_rsp_cache (subchannel-response scratch used by cdr_reg1_write on Setloc)  @0x5053E0 size=0x10
evidence: `decompiled/cdr_reg1_write.c:59-68` (`dword_5053E0=E4=E8=0` then `dword_5053EC=0` in cmd 2
"Setloc"), `decompiled/W9x_verify_subchannel_data.c:17,39-42`, `W2k_check_subchannel_data.c:17,39-42`,
`W9x_cdrom_read_data.c:71-296` (filled from ASPI subchannel data), `varunknown_by_modules.txt` "## cdr.c".

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 (0x5053E0)| 4 | dword_5053E0 | `subch_raw[0..3]` | uint8_t[4] | first dword of the cached 16-byte subchannel block; `(_BYTE)dword_5053E0` used as "subchannel data valid" (`W9x_verify_subchannel_data.c:17`), `*(int*)((char*)&dword_5053E0+1)` = absolute MSF (`:39`) |
|0x004 (0x5053E4)| 4 | dword_5053E4 | `subch_raw[4..7]` (relative MSF) | uint8_t[4] | `BYTE1(dword_5053E4)` (`:40`), `*(WORD*)((char*)&dword_5053E4+3)` (`:41`) |
|0x008 (0x5053E8)| 4 | dword_5053E8 | `subch_raw[8..11]` (track/index) | uint8_t[4] | `BYTE1(dword_5053E8)` (`:42`) |
|0x00C (0x5053EC)| 4 | dword_5053EC | `subch_raw[12..15]` (AMSF/x) | uint8_t[4] | `W9x_cdrom_read_data.c:78,95,132,...` |

---

## Block: cdr_plugin_api_a (plugin entry points, ISO handles, .sub handle)  @0x5053F0 size=0x30
evidence: `decompiled/ext_cdrom_load_plugin.c:42-83` (GetProcAddress order), `src/psemu.h:78-88`
(plugin prototypes), `decompiled/iso_load.c:65`, `iso_read_data.c:21-24`, `iso_close.c:4-7`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 (0x5053F0)| 4 | CDRgetTD | `CDRgetTD` | fnptr | `ext_cdrom_load_plugin.c:70-71`, called `:122,132` |
|0x004 (0x5053F4)| 4 | CDRplay | `CDRplay` | fnptr | `:82`, called `ext_CDRplay.c:10-15` |
|0x008 (0x5053F8)| 4 | CDRgetTN | `CDRgetTN` | fnptr | `:66-67`, called `:111` |
|0x00C (0x5053FC)| 4 | CDRopen | `CDRopen` | fnptr | `:58-59`, called `:101` |
|0x010 (0x505400)| 4 | dword_505400 | `subchannel_file` | FILE* | opened as `<iso>.sub` (`iso_load.c:65`), read at 96 bytes/sector (`iso_read_data.c:21-24` (`fseek(96*v4)`)), closed `iso_close.c:6` |
|0x014 (0x505404)| 4 | CDRconfigure | `CDRconfigure` | fnptr | `:42-43` |
|0x018 (0x505408)| 0x18 | *(no symbols; not even `db`)* | `unknown_505408[0x18]` | uint8_t[0x18] | `data.txt` jumps straight from 0x505404 to 0x505420; 24 bytes with **no IDA item and no XREF**. The three plugin pointers that must exist somewhere are `CDRinit`/`CDRshutdown`/`CDRreadTrack`, but IDA places them at 0x50A088/0x50A08C/0x50A080 (`addr_map.tsv`), so these 24 bytes stay unexplained — **open question** (resolve with an IDA "undefined bytes" listing / relocation scan of 0x505408..0x50541F) |

---

## Block: cdrom_fake_filename + fake-cdrom state  @0x505420 size=0x100 / @0x5056E0 size=0x4
evidence: `decompiled/parse_command_line_options.c` (writes the paths), `decompiled/cdrom_fake_*.c`,
`decompiled/ext_CDR_read.c:10-13`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x505420| 0x100 | cdrom_fake_filename | `cdrom_fake_filename` | char[256] | `.fake` file name from the cmdline (`addr_map.tsv` XREF `parse_command_line_options+459`); passed to `cdrom_fake_create_file`/`cdrom_fake_load_file` (`ext_cdrom_load_plugin.c:22,153`) |
|0x5056E0| 4 | dword_5056E0 | `fake_sector_offset` | uint32_t | byte offset of the next appended sector; `cdrom_fake_create_file.c:15` (=0), `cdrom_fake_write_portion.c:14-16` (+2352 per new sector) |
|0x5056E4| 0x1C | *(align 20h)* | `pad_5056E4[0x1C]` | uint8_t[0x1C] | alignment before the ISO cache |

---

## Block: cdr_plugin_api_b (buffer/subchannel plugin pointers + track info scratch)  @0x505520 size=0x18 (+7 unknown)
evidence: `decompiled/ext_cdrom_load_plugin.c:78-93,109-137`, `decompiled/ext_cdrom_deinit.c:10-16`,
`decompiled/ext_CDR_read.c:34-35`, `decompiled/W2k_lba_to_msf.c:25` (encodes the 0x504C08 base as
`5241928` = 0x4FFC08 for the track data table of the driver, unrelated to 0x505520).

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 (0x505520)| 4 | CDRgetBufferSub | `CDRgetBufferSub` | fnptr | `:86-92`; called `ext_CDR_verify_subchannel_data.c:19` |
|0x004 (0x505524)| 4 | track_info_buffer | `track_info_scratch` | uint32_t | output of `CDRgetTD` (`ext_cdrom_load_plugin.c:121-137`), decoded as BYTE0/1/2 = MSF |
|0x008 (0x505528)| 4 | current_position_msf | `getTN_scratch` | uint32_t | in/out of `CDRgetTN` (`:109-113`); LOBYTE=first track, BYTE1=last track (`first_last_tracks = current_position_msf`) |
|0x00C (0x50552C)| 2 | current_position_low | `getTN_scratch_hi` | uint16_t | `addr_map.tsv` XREF `ext_cdrom_load_plugin-DF↑w` (part of the same scratch dword) |
|0x00E (0x50552E)| 2 | *(align 10h)* | `pad_50552E[2]` | uint8_t[2] | alignment |
|0x010 (0x505530)| 4 | CDRgetBuffer | `CDRgetBuffer` | fnptr | `:78-79`; called `ext_CDR_read.c:35` |
|0x014 (0x505534)| 4 | CDRclose | `CDRclose` | fnptr | `:62-63`; called `ext_cdrom_deinit.c:11-12` |
|0x018 (0x505538)| 7 | *(7 x `db ?`)* | `unknown_505538[7]` | uint8_t[7] | no DATA XREF; immediately before `track_msf_table`. **open question** |

---

## Block: track_tables (CD TOC cache built from CDRgetTN/getTD)  @0x50553F size=0x141
evidence: `decompiled/ext_cdrom_load_plugin.c:27-137`, `decompiled/ext_CDR_track_to_msf.c:6-21`,
`decompiled/ext_CDR_lba_to_msf.c:19-52`, `decompiled/ext_CDR_lba_to_msf_with_track.c:18-58`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x50553F| - | track_msf_table | *(1-based alias of `track_msf[][3]`, see 0x505542)* | uint8_t | `ext_CDR_track_to_msf.c:10`: `track_msf_table[3*a1]` for track `a1` (1-based) == `0x50553F+3*a1` == `0x505542+3*(a1-1)` |
|0x505540| 2 | first_last_tracks | `first_last_track` {u8 first; u8 last} | uint8_t[2] | `= current_position_msf` (`ext_cdrom_load_plugin.c:113`), `= 257` for the fake-ISO path (`:29`); `HIBYTE` = last track used as the loop bound everywhere (`:129,133-137`, `ext_CDR_lba_to_msf.c:20-26`) |
|0x505542| 0x13E | track_msf_minutes/seconds/sectors, track_minutes/seconds/sectors_table[313] | `track_msf[106][3]` (interleaved M,S,F, BCD) | uint8_t[0x13E] | filled at `ext_cdrom_load_plugin.c:123-137` (`track_msf_minutes[3*i]=BYTE2(td)`, `track_msf_seconds[3*i]=BYTE1(td)`, `track_msf_sectors[3*i]=LOBYTE(td)`); read with the same stride in `ext_CDR_track_to_msf.c:10-20`, `ext_CDR_lba_to_msf.c:30-42`, `ext_CDR_lba_to_msf_with_track.c:32-53`. The named sub-arrays (`track_msf_minutes`@0x505542, `track_minutes_table`@0x505545, `track_seconds_table`@0x505546, `track_sectors_table`@0x505547) are **overlapping views of the same stride-3 table** at different base offsets |

---

## Block: iso_subchannel_buf (96-byte subchannel sector buffer)  @0x505680 size=0x60
evidence: `decompiled/iso_read_data.c:21-27` (`fseek(sub_file, 96*lba); fread(byte_505680, 1, 0x60, sub_file)`),
`decompiled/iso_verify_sub.c:17-52` (fields at +13/+17/+19/+21),
`decompiled/ext_CDR_verify_subchannel_data.c:42-45` (same field offsets on the plugin's own buffer:
`*(DWORD*)(v4+13)`, `*(BYTE*)(v4+17)`, `*(WORD*)(v4+19)`, `*(BYTE*)(v4+21)`).

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 (0x505680)| 0x60 | byte_505680 (IDA: 0xD) | `subchannel_sector[0x60]` | uint8_t[96] | 96 bytes read per sector from the `.sub` file; `0x505680+0x60 = 0x5056E0` = next symbol, so 0x60 is exact. IDA's 0xD is the gap to the next *named* field |
|0x00D (0x50568D)| 4 | dword_50568D | `subch_amsf` (absolute MSF, BCD) | uint32_t | `iso_verify_sub.c:21` (`*(DWORD*)a4 = dword_50568D`), compared byte-wise vs BCD M/S/F at `:28,39,46` |
|0x011 (0x505691)| 1 | byte_505691 | `subch_frame` | uint8_t | `iso_verify_sub.c:22,52` |
|0x012 (0x505692)| 1 | *(no symbol)* | `subch_unknown1` | uint8_t | gap between the two named fields |
|0x013 (0x505693)| 2 | word_505693 | `subch_rmsf` (relative MSF, BCD) | uint16_t | `iso_verify_sub.c:23,27,31,42` |
|0x015 (0x505695)| 0x4B | byte_505695[0x4B] | `subch_tail[0x4B]` | uint8_t[75] | `iso_verify_sub.c:24` (`a4+7 = byte_505695[0]`); 0x15+0x4B = 0x60 exactly |

---

## Block: iso_read_cache (8-sector .bin read-ahead cache)  @0x505700 size=0x4980
evidence: `decompiled/iso_read_data.c:29-64` (`v15 = 8*dword_456D78`, `fread(byte_505700, 1, v16)`,
`memset(byte_505700, 0, 4*(v15>>2))`, `byte_505700[dword_456D78*(v4-dword_456D74)]`),
`data.txt:00505700`/`00506860`, `decompiled/sio_for_netplay.c:4`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x000 (0x505700)| 0x4980 | byte_505700 (IDA: 0x1160) + byte_506860 (IDA: 0x3820) | `iso_cache[8*2352]` | uint8_t[0x4980] | window = 8 sectors × `sector_size` (`iso_read_data.c:33,35`: max 8*2352 = 0x4980; index up to `7*2352`); `0x505700+0x4980 = 0x50A080` = `CDRreadTrack`, and `0x4980 = 8*0x930` exactly. **IDA's split at 0x506860 is a phantom**: `sio_for_netplay(a1)` returns `&byte_506860[0x20000*a1]` (`sio_for_netplay.c:4`) and callers pass 1 and 2 (`net_netplay_handler.c:61,69`) with 0x20000-byte transfers, which resolve to `sio_memcard_data_slot1`@0x526860 and `sio_memcard_data_slot2`@0x546860 (`addr_map.tsv`, `sio_memcard_load.c:63,77`). The constant 0x506860 is therefore the compiler-folded base `0x526860 - 0x20000`, i.e. an interior address of the ISO cache, not a second array (`data.txt` gives `byte_506860` only 0x3820 bytes = the gap to 0x50A080) |

---

## Block: cdr_plugin_api_c + fake-cdrom data  @0x50A080 size=0x20 / @0x50A0A0 size=0x110
evidence: `decompiled/ext_cdrom_load_plugin.c:46-95`, `decompiled/ext_cdrom_deinit.c:13-15`,
`decompiled/ext_CDR_read.c:34`, `decompiled/cdrom_fake_*.c`, `decompiled/parse_command_line_options.c`
(`-bin_iso`/`-fake` paths), `decompiled/iso_load.c:12,16`, `iso_read_data.c:25-27`.

| off | size | ida symbol | proposed field name | C type | evidence / meaning |
|-----|------|-----------|---------------------|--------|--------------------|
|0x50A080| 4 | CDRreadTrack | `CDRreadTrack` | fnptr | `ext_cdrom_load_plugin.c:74-75`; called `ext_CDR_read.c:34` |
|0x50A084| 4 | FileHandle | `fake_file` | FILE* | `.fake` file handle (`cdrom_fake_create_file.c:9`, `cdrom_fake_load_file.c:8`, `cdrom_fake_write.c:11-17`) |
|0x50A088| 4 | CDRinit | `CDRinit` | fnptr | `:50-51`, called `:95` |
|0x50A08C| 4 | CDRshutdown | `CDRshutdown` | fnptr | `:54-55`, called `ext_cdrom_deinit.c:13-15` |
|0x50A090| 1 | byte_50A090 | `fake_hdr0` | uint8_t | 2-byte header written/read at the start of the `.fake` file (`cdrom_fake_create_file.c:12`, `cdrom_fake_write.c:12`, `cdrom_fake_load_file.c:11`); both bytes = 1 on creation |
|0x50A091| 1 | byte_50A091 | `fake_hdr1` | uint8_t | idem |
|0x50A092| 2 | *(align 4)* | `pad_50A092[2]` | uint8_t[2] | alignment |
|0x50A094| 4 | CDRtest | `CDRtest` | fnptr | `:46-47` (first mandatory export) |
|0x50A098| 4 | dword_50A098 | `iso_file` | FILE* | `.bin/.img/.nrg/.cdi` handle (`iso_load.c:12`, `iso_read_data.c:37`, `iso_close.c:4`) |
|0x50A09C| 4 | CDRstop | `CDRstop` | fnptr | `:83`, called `ext_CDRstop.c:10-11` |
|0x50A0A0| 0x100 | bin_iso_file | `bin_iso_file` | char[256] | ISO path from the cmdline (`iso_load(bin_iso_file)` at `ext_cdrom_load_plugin.c:25`) |
|0x50A1A0| 4 | cdrom_fake_data | `fake_sector_table` | void* (uint32_t*) | `malloc(0x145320)` = 1332000 bytes = one u32 offset per sector (333000 sectors) (`cdrom_fake_create_file.c:6-7`, `cdrom_fake_read_portion.c:6`); file payload starts at 1332002 = 2 + 0x145320 (`cdrom_fake_create_file.c:14`) |
|0x50A1A4| 1 | byte_50A1A4 | `last_subch_m` | uint8_t | MSF of the sector whose subchannel is in `byte_505680`: set in `iso_read_data.c:25-27`, compared in `iso_verify_sub.c:25-58` |
|0x50A1A5| 1 | byte_50A1A5 | `last_subch_s` | uint8_t | idem |
|0x50A1A6| 1 | byte_50A1A6 | `last_subch_f` | uint8_t | idem |
|0x50A1A7| 1 | *(align 4)* | `pad_50A1A7` | uint8_t | alignment |

---

## Proposed packed structs

```c
#include <stdint.h>
#pragma pack(push,1)

/* ---------- A. CDR controller state: exactly the 0x112C-byte freeze block ---------- */
typedef struct {                    /* off 0x000, 8 bytes: response FIFO + 4-byte overlay */
    uint8_t  rsp_fifo[8];           /* 0x000 ; bytes 4..7 are also g_cdr_response_extra  */
} cdr_rsp_fifo_t;

typedef struct {                    /* the 64-byte parameter FIFO */
    uint16_t param_word;            /* 0x043 (g_cdr_param_fifo, 2 param bytes)           */
    uint8_t  param_byte[62];        /* 0x045 (g_cdr_param_fifo_byte)                     */
} cdr_param_fifo_t;

typedef struct {                    /* 73-byte "status_regs" register file              */
    uint8_t  rsp_ext[4];            /* [0..3]   : response bytes 4..7 (0x087)            */
    uint8_t  reserved0[56];        /* [4..59]  : unreferenced (0x08B)                   */
    uint8_t  rsp_stage_len;        /* [60] 0x0C3                                        */
    uint8_t  param_index;          /* [61] 0x0C4                                        */
    uint8_t  irq_code;             /* [62] 0x0C5 : current INT1..INT4 code              */
    uint8_t  irq_code_pending;     /* [63] 0x0C6 : queued INT code                      */
    uint8_t  index_reg_state;      /* [64] 0x0C7 : 1F801800 index / request state       */
    uint8_t  status_reg_bits;      /* [65] 0x0C8 : bits2..7 of the status reg (0x40=DRQSTS) */
    uint8_t  stat;                 /* [66] 0x0C9 : PSX "stat" byte                      */
    uint8_t  read_active;          /* [67] 0x0CA : 0 or 0x20 (stat bit5)                */
    uint8_t  motor_on;             /* [68] 0x0CB : 0/1                                  */
    uint8_t  motor_spinup_timer;   /* [69] 0x0CC : 2..0; !0 => stat bit4 (0x10)         */
    uint8_t  play_flag;            /* [70] 0x0CD : 0 or 0x80 (stat bit7)                */
    uint8_t  reserved1;            /* [71] 0x0CE : unreferenced                         */
    uint8_t  mode_byte;            /* [72] 0x0CF : Setmode byte / XA mode flags         */
} cdr_status_regs_t;               /* sizeof == 73                                      */

typedef struct cdr_state {          /* @0x50AE80, sizeof == 0x112C                       */
    uint8_t  rsp_fifo[8];          /* 0x000  g_cdr_response_fifo / g_cdr_response_extra */
    uint8_t  pad0[0x38];           /* 0x008  alignment (IDA: align 40h)                 */
    uint8_t  rsp_size;             /* 0x040  g_cdr_response_size                        */
    uint8_t  rsp_index;            /* 0x041  g_cdr_response_index                       */
    uint8_t  irq_pending;          /* 0x042  g_cdr_irq_pending                          */
    uint16_t param_word;           /* 0x043  g_cdr_param_fifo  (word, but byte-indexed) */
    uint8_t  param_byte[62];       /* 0x045  g_cdr_param_fifo_byte[0x3E]                */
    uint8_t  primary_response[4];  /* 0x083  g_cdr_primary_response                     */
    cdr_status_regs_t status;      /* 0x087  g_cdr_status_regs[0x49]                    */
    uint8_t  cur_msf[4];           /* 0x0D0  g_cdr_cur_msf_pos (BCD M,S,F,mode)         */
    uint16_t cur_track;            /* 0x0D4  g_cdr_cur_track (file<<8 | channel)        */
    union {                        /* 0x0D6  one raw 2352-byte sector + slack           */
        uint8_t sector[0x1000];    /*        g_cdr_data_buffer (>= 2364 needed)         */
        struct {
            uint8_t sync[12];                       /* +0x00                    */
            uint8_t hdr_msf[3];                     /* +0x0C  BCD M,S,F         */
            uint8_t hdr_mode;                       /* +0x0F  == 2              */
            uint8_t subheader[8];                   /* +0x10  g_cdr_xa_buffer   */
            uint8_t user_data[2048];                /* +0x18                    */
            uint8_t rest[0x1000-24-2048];           /* +0x818                   */
        } sector_view;
        struct { uint32_t unused; uint32_t pending_response; uint8_t xa[0xFF2]; } ida_view;
    } buf;                         /* @0x50AF62 = buf+12 (g_cdr_pending_response)       */
                                   /* @0x50AF66 = buf+16 (g_cdr_xa_buffer)              */
    uint8_t  pad1[2];              /* 0x10D6  alignment                                 */
    int32_t  last_lba_read;        /* 0x10D8  g_cdr_last_lba_read                       */
    int32_t  data_bytes_transferred;/*0x10DC  g_cdr_data_bytes_transferred             */
    union {                        /* 0x10E0  g_cdr_registers                           */
        uint32_t regs;
        struct { uint8_t nocd; uint8_t command; uint8_t unk; uint8_t unk2; } reg;
    };
    uint8_t  dma_active;           /* 0x10E4  g_cdr_dma_active                          */
    uint8_t  irq_enabled;          /* 0x10E5  g_cdr_irq_enabled                         */
    uint8_t  param_fifo_count;     /* 0x10E6  g_cdr_param_fifo_count                    */
    uint8_t  spindown_counter_save;/* 0x10E7  g_cdr_spindown_counter                    */
    uint8_t  region_code;          /* 0x10E8  g_cdr_region_code                         */
    uint8_t  idle_counter_save;    /* 0x10E9  g_cdr_idle_counter                        */
    uint8_t  secondary_irq;        /* 0x10EA  g_cdr_secondary_response_size             */
    uint8_t  secondary_len;        /* 0x10EB  g_cdr_secondary_response_index            */
    uint8_t  secondary_response[4];/* 0x10EC  g_cdr_secondary_response                  */
    uint32_t secondary_response2;  /* 0x10F0  dword_50BF70                              */
    uint8_t  pad2[6];              /* 0x10F4  6 unreferenced bytes                      */
    uint8_t  seek_target_msf[3];   /* 0x10FA  g_cdr_seek_target_msf + unk_50BF7C        */
    uint8_t  retry_count;          /* 0x10FD  g_cdr_retry_count                         */
    uint16_t read_ahead_sectors;   /* 0x10FE  g_cdr_read_ahead_sectors                  */
    uint16_t delay_counter;        /* 0x1100  g_cdr_delay_counter                       */
    uint16_t tick_counter;         /* 0x1102  word_50BF82                               */
    uint8_t  irq_mode;             /* 0x1104  g_cdr_irq_mode (0x18 = no CD IRQ)         */
    uint8_t  pad3[0x27];           /* 0x1105  tail of the saved block                   */
} cdr_state_t;                     /* 0x50AE80 + 0x112C == 0x50BFAC                     */

/* ---------- B. IRQ / root-counter / DMA / SPU-IRQ state (irq_freeze block) ---------- */
typedef struct { uint32_t value, mode, target, target_eff; } root_counter_t;   /* 16 bytes */
typedef struct { uint32_t f[5]; } dma_record_t;                                /* 20 bytes */
typedef struct { uint32_t f[3]; } sub_record_t;                                /* 12 bytes */

typedef struct {                    /* @0x50BFC0, sizeof == 0x290                        */
    uint32_t i_stat;                /* 0x50BFC0 int_reg                                  */
    uint32_t i_mask;                /* 0x50BFC4 int_mask                                 */
    uint32_t dicr;                  /* 0x50BFC8 dword_50BFC8                             */
    uint8_t  pad_50BFCC[4];         /* 0x50BFCC (align 10h)                              */
    root_counter_t rcnt[4];         /* 0x50BFD0 .. 0x50C00F (dword_50BFD0/D4/D8/DC + …)  */
    dma_record_t  rec20[16];        /* 0x50C010 .. 0x50C14F (dword_50C010/14/18/1C)      */
    sub_record_t  rec12[16];        /* 0x50C150 .. 0x50C20F (dword_50C150/154/158)       */
    uint32_t spu_irq_delay;         /* 0x50C210 dword_50C210                             */
    uint8_t  gpu_dma2_delay;        /* 0x50C214                                          */
    uint8_t  gpu_dma6_delay;        /* 0x50C215                                          */
    uint8_t  gpu_dma2_state;        /* 0x50C216                                          */
    uint8_t  pad0;                  /* 0x50C217                                          */
    uint32_t sio_transfer_timeout_save; /* 0x50C218 dword_50C218 (irq_freeze alias)      */
    uint32_t sio_rx_delay_save;     /* 0x50C21C dword_50C21C (dword_4FD868)              */
    uint32_t sio_transfer_pending_save; /* 0x50C220 dword_50C220[0]                      */
    uint8_t  unknown[0x2C];         /* 0x50C224 .. 0x50C24F (inside the saved block)     */
} irq_state_t;                      /* 0x50BFC0 + 0x290 == 0x50C250                      */

/* ---------- C. ISO / plugin / fake-cdrom clusters ---------- */
typedef struct { int32_t cached_lba; uint32_t sector_size; } iso_state_t;      /* 0x456D74 */

typedef struct {                    /* @0x4FD9A8, sizeof == 0x40                         */
    uint32_t iso_file_size;         /* 0x4FD9A8 */
    uint32_t iso_data_offset;       /* 0x4FD9AC */
    void    *hCdrModule;            /* 0x4FD9B0 */
    uint8_t  extsubchanhle;         /* 0x4FD9B4 */
    uint8_t  unknown_4FD9B5[7];     /* 0x4FD9B5 .. 0x4FD9BB (no xref) */
    union { uint32_t raw;           /* 0x4FD9BC */
            struct { uint8_t tracks, adapters, devices, drives; } w9x_aspi; };
    uint32_t w9x_cdda_playing;      /* 0x4FD9C0 */
    uint32_t w9x_stop_pending;      /* 0x4FD9C4 */
    uint8_t  w9x_subchannel_mode;   /* 0x4FD9C8 */
    uint8_t  cfg_subchannel_w9x;    /* 0x4FD9C9 */
    uint8_t  cfg_subchannel_w9x_cache;   /* 0x4FD9CA */
    uint8_t  cfg_subchannel_w9x_cache_lg;/* 0x4FD9CB */
    uint8_t  cdrom_letter;          /* 0x4FD9CC */
    uint8_t  pad0[3];               /* 0x4FD9CD */
    uint8_t  w2k_scsi_target;       /* 0x4FD9D0 */
    uint8_t  pad1[3];               /* 0x4FD9D1 */
    uint8_t  w2k_scsi_lun;          /* 0x4FD9D4 */
    uint8_t  pad2[3];               /* 0x4FD9D5 */
    uint32_t w2k_cdda_playing;      /* 0x4FD9D8 */
    uint32_t w2k_stop_pending;      /* 0x4FD9DC */
    uint8_t  cfg_subchannel_w2k;    /* 0x4FD9E0 */
    uint8_t  cfg_subchannel_w2k_cache;   /* 0x4FD9E1 */
    uint8_t  cfg_subchannel_w2k_cache_lg;/* 0x4FD9E2 */
    uint8_t  w2k_track_count;       /* 0x4FD9E3 */
    uint8_t  pad3[4];               /* 0x4FD9E4 */
} cdrom_core_state_t;

typedef struct {                    /* @0x4FD9E8, sizeof == 0x2000                       */
    uint8_t cdfs_sector_buf[0x800]; /* 0x4FD9E8 (byte_4FD9F0 aliases +8)                 */
    uint8_t unknown_4FE1E8[0x800];  /* 0x4FE1E8 (unreferenced)                           */
    uint8_t root_dir_buf[0x800];    /* 0x4FE9E8                                          */
    uint8_t root_dir_buf2[0x800];   /* 0x4FF1E8                                          */
} cdfs_buffers_t;

typedef struct { uint8_t raw[0x10]; } cdr_subch_cache_t;                       /* 0x5053E0 */

typedef struct {                    /* @0x5053F0 -> 0x505423                              */
    void *CDRgetTD;                 /* 0x5053F0 */
    void *CDRplay;                  /* 0x5053F4 */
    void *CDRgetTN;                 /* 0x5053F8 */
    void *CDRopen;                  /* 0x5053FC */
    void *subchannel_file;          /* 0x505400 (FILE*)                                  */
    void *CDRconfigure;             /* 0x505404 */
    uint8_t unknown_505408[0x18];   /* 0x505408 .. 0x50541F (no xref)                    */
    char    fake_filename[0x100];   /* 0x505420                                          */
} cdr_plugin_api_a_t;

typedef struct {                    /* @0x505520 .. 0x50553E                             */
    void    *CDRgetBufferSub;       /* 0x505520 */
    uint32_t track_info_scratch;    /* 0x505524 */
    uint32_t getTN_scratch;         /* 0x505528 */
    uint16_t getTN_scratch_hi;      /* 0x50552C */
    uint8_t  pad0[2];               /* 0x50552E */
    void    *CDRgetBuffer;          /* 0x505530 */
    void    *CDRclose;              /* 0x505534 */
    uint8_t  unknown_505538[7];     /* 0x505538 .. 0x50553E (no xref)                    */
} cdr_plugin_api_b_t;

typedef struct {                    /* @0x50553F .. 0x50567F                              */
    uint8_t  msf_alias;             /* 0x50553F track_msf_table (1-based alias)          */
    union { uint16_t raw;           /* 0x505540 first_last_tracks                        */
            struct { uint8_t first, last; } t; };
    uint8_t  track_msf[0x13E];      /* 0x505542 interleaved M,S,F (0x13E = to 0x505680)  */
} track_tables_t;

typedef struct {                    /* @0x505680, exactly 96 bytes                       */
    uint8_t  data[0x60];            /* subchannel sector;  named fields at +0x0D..+0x15  */
} iso_subchannel_buf_t;

typedef struct {                    /* @0x505700 .. 0x50A07F                              */
    uint8_t  iso_cache[0x4980];     /* 8 * 2352-byte read-ahead cache                    */
} iso_read_cache_t;

typedef struct {                    /* @0x50A080 .. 0x50A0A0                              */
    void    *CDRreadTrack;          /* 0x50A080 */
    void    *fake_file;             /* 0x50A084 (FILE*)                                  */
    void    *CDRinit;               /* 0x50A088 */
    void    *CDRshutdown;           /* 0x50A08C */
    uint8_t  fake_hdr0;             /* 0x50A090 */
    uint8_t  fake_hdr1;             /* 0x50A091 */
    uint8_t  pad0[2];               /* 0x50A092 */
    void    *CDRtest;               /* 0x50A094 */
    void    *iso_file;              /* 0x50A098 (FILE*)                                  */
    void    *CDRstop;               /* 0x50A09C */
} cdr_plugin_api_c_t;

typedef struct {                    /* @0x50A0A0 .. 0x50A1A8                              */
    char     bin_iso_file[0x100];   /* 0x50A0A0 */
    uint32_t *fake_sector_table;    /* 0x50A1A0 (malloc 0x145320)                        */
    uint8_t  last_subch_m;          /* 0x50A1A4 */
    uint8_t  last_subch_s;          /* 0x50A1A5 */
    uint8_t  last_subch_f;          /* 0x50A1A6 */
    uint8_t  pad0;                  /* 0x50A1A7 */
} cdrom_iso_paths_t;

#pragma pack(pop)
```

## Unknown / padding summary

| address | size | status |
|---|---|---|
|0x50AE88| 0x38 | `align 40h`, unreferenced, inside the freeze block (saved) |
|0x50AF56+0x1000 (0x50BF56)| 2 | alignment before `g_cdr_last_lba_read`, inside the freeze block |
|0x50AF62 / 0x50AF66 | – | not padding: interior aliases (`sector_buffer+12`, `+16`) |
|0x50BFC0 block: 0x50BFE8 and 0x50BFF8 | 4 each | **not** padding: `target` dwords of root counters 1 and 2, only reached through `dword_50BFD8 + 16*k` |
|0x50C004 | 0xC | **not** padding despite `align 10h`: `mode`/`target`/`target_eff` of root counter 3 (`dword_50BFD4/D8/DC + 16*3`) |
|0x50BFCC | 4 | `align 10h` before `dword_50BFD0` |
|0x50C010 | 0x140 | cleared by `irq_clear_hw_regs`, never read/written elsewhere — purpose unknown (16 × 20-byte records) |
|0x50C150 | 0xC0 | cleared only (16 × 12-byte records) — purpose unknown |
|0x50C224 | 0x2C | inside the saved IRQ block, unreferenced |
|0x50BF85 | 0x27 | tail of the CDR freeze block, `align 40h`, unreferenced |
|0x4FD9B5 | 7 | unreferenced, between `extsubchanhle` and `dword_4FD9BC` |
|0x4FE1E8 | 0x800 | unreferenced, between `cdfs_sector_buf` and `root_dir_buf` |
|0x505408 | 0x18 | completely undefined in `data.txt` (no item, no xref) |
|0x505538 | 7 | unreferenced, before the TOC tables |
|0x50A092 / 0x50A1A7 | 2 / 1 | alignment |
|0x5056E4 | 0x1C | `align 20h` before the ISO cache |
|0x50BFAC..0x50BFBF | 0x14 | IDA's `align 40h` continues past the end of the freeze block; **not** saved |

## Open questions / what would resolve them

1. **`g_cdr_data_buffer` exact size.** The region is 0x1002 bytes (0x50AF56..0x50BF58). Two dword-align
   bytes imply 0x1000; code requires >= 2364 (`ext_CDR_read.c:37` writes 2352 bytes at `buffer+12`).
   *Resolve with the original declaration or an IDA "array size" for `g_cdr_data_buffer`.*
2. **`g_cdr_xa_buffer` real size.** IDA says 0xFF2 (= the whole remaining region); the code only needs
   `sector_buffer[16..]`. Same resolution path.
3. **0x505408..0x50541F (24 bytes).** The three plugin pointers `CDRinit`/`CDRshutdown`/`CDRreadTrack`
   are at 0x50A088/0x50A08C/0x50A080, so these bytes stay unexplained. *Resolve with an IDA listing of
   undefined bytes in `.data` (0x505408..0x50541F) — `data.txt` has no item there at all.*
4. **0x50C010 (0x140) and 0x50C150 (0xC0) arrays.** Only ever zeroed (`irq_clear_hw_regs.c:8-27`).
   *Resolve by finding the writer/reader that indexes them; likely DMA channel state reached through a
   different symbol in a function not yet decompiled.*
5. **`g_cdr_irq_enabled` (0x10E5) and `g_cdr_dma_active` (0x10E4)** are only ever written inside the CDR
   module. *Resolve by searching for raw reads at 0x50BF64/0x50BF65 (none in `decompiled/`).*
6. **`g_cdr_status_regs[4..59]` (0x08B..0x0C2) and `[71]`** are never referenced; either dead space in
   the original struct (padding to keep the interesting fields at fixed indices) or used by code not yet
   decompiled.
7. **`sio_for_netplay` phantom base (0x506860).** Interpreted as a compiler-folded base inside the ISO
   cache (see the ISO cache block). If instead a real 0x20000-stride array started at 0x506860, then
   `iso_read_data` would overflow it — *resolve by checking whether 0x526860/0x546860 (= the real
   memcard slot buffers referenced by `sio_memcard_load`) are the only buffers netplay touches, which the
   decompiled callers already indicate.*
8. **`byte_4FD9F0`** is not a separate array but `byte_4FD9E8 + 8`; the 0x800 bytes after the 0x800-byte
   SYSTEM.CNF buffer (0x4FE1E8) are unreferenced.
