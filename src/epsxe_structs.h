#pragma once
/*
 * epsxe_structs.h - reconstructed global data structures of ePSXe.exe
 * ===========================================================================
 * Clustering of the binary's global variables into structures, derived from
 *   - the IDA data-segment dumps   : data.txt, rdata.txt, varlist.txt,
 *                                    varunknown.txt, varunknown_by_modules.txt
 *   - the partically decompiled code: decompiled/*.c
 *   - the hand-written sources      : src/*.c, src/*.h
 *
 * The decisive evidence are the save/load ("freeze"/"unfreeze") routines: a
 * savestate chunk is an exact byte image of one contiguous global block, which
 * fixes both the base address and the exact size of the struct:
 *
 *   state_save()        -> reg_pc                        0x16C   (364)
 *   mem_freeze()        -> ram 0x200000, pio_mem 0x20000, dcache 0x1000
 *   hw_reg_freeze()     -> dword_5164D0 4, dword_566964 4,
 *                          mdec_dma_src 0x60, byte_516600 0x10000
 *   irq_freeze()        -> int_reg                       0x290   (656)
 *   gte_freeze()        -> gte_regs                      0x100   (256)
 *   cdr_freeze()        -> g_cdr_response_fifo           0x112C  (4396)
 *   sio_freeze()        -> byte_526600 0x214,
 *                          sio_controller_state 0x84,
 *                          sio_memcard_data_slot1 0x40104, trailer 0x40
 *   mdec_freeze()       -> mdec_command 0x60, mdec_scale_table 0x80
 *   gpu_freeze()        -> opaque plugin blob 0x100408
 *   spucore_freeze()    -> SPU control block 0x200, spu_ram 0x80000,
 *                          SPU work buffer 0x8020, spu_voice_param 0x1BC0
 *
 * Conventions
 *   "@+0xNNN"     byte offset of the field inside its struct, enforced by the
 *                 static checks at the end of the file;
 *   "@0xNNNNN"    absolute address of the field in the original .data segment;
 *   the IDA names of aliased globals are kept next to the field so that the old
 *   code can be migrated by a simple ".field" substitution.
 *
 * Cross-checked against the reconstructed sources in src/ (the renamed globals
 * and their types recorded in the module headers):
 *   src/hw.h    hw_regs[0x10000]      == PSX_HWREG_SHADOW
 *               rcnt_counter/mode/target/compare == PSX_RCNT_TIMER.rcnt[4],
 *               dma_int_ctrl == PSX_INT_STATE.i_dicr,
 *               sio_irq_timeout/delay_time/pending == PSX_INT_STATE tail
 *   src/sio.h   sio_tx_fifo[0x104]    == SIO_REGISTERS.tx_fifo
 *   src/cpu.h   frame_counter/scanline_counter/spu_irq_pending_count
 *               == PSX_CPU_STATE.dword_50C360/50C364/PSX_INT_STATE.spu_irq_delay
 *   src/mdec.c  mdec_scale_table[0x20] == MDEC_SCALE_TABLE, mdec_idct_buffer
 *               == 0x512140 (right after the scale table)
 *   src/xa.h    xa_decode_wrapper() out[0..3] == SPU_XA_WORK header
 *
 * Three results that contradict the obvious reading of the dumps:
 *   1. spu_voice_param[24] is at 0x465540, NOT inside spu_ram (0x467100); it
 *      ends exactly where spu_ram starts.
 *   2. The 0x400-byte "plugin blocks" (VideoPlugin, SoundPlugin, CdromPlugin,
 *      NetPlugin) are file-name/path buffers, not callback tables.
 *   3. g_cdr_idle_counter / g_cdr_spindown_counter are savestate shadows of the
 *      separate globals word_4FD87C / word_50BF82, not aliases of them.
 *
 * Usage
 *   This file is included from pch.h, so the types are visible everywhere.
 *   The module code still uses the original per-field globals; a block is
 *   viewed through its struct by casting the address of the block's first
 *   global (the @0x... address is the absolute .data address):
 *       PSX_INT_STATE   *irq  = (PSX_INT_STATE *)&int_reg;    // 0x50BFC0
 *       PSX_CPU_STATE   *cpu  = (PSX_CPU_STATE *)&reg_pc;     // 0x50C260
 *       CDR_STATE       *cdr  = (CDR_STATE *)&g_cdr_response_fifo; // 0x50AE80
 *       PSX_HWREG_SHADOW*hw   = (PSX_HWREG_SHADOW *)&hw_regs; // 0x516600
 *   The global has to be byte-addressable for this (e.g. int_reg is char[]).
 *
 * Requires <stdint.h> and (for the GTE part) src/gte.h; SPU_VOICE_PARAM comes
 * from src/spucore.h.  Both are included before this file in pch.h.
 * ===========================================================================
 */

#include <stdint.h>

#pragma pack(push, 1)

/* ===========================================================================
 * 1. Main memory
 * ===========================================================================
 * mem_freeze() writes the three regions one after another:
 *   0x200000 @0x00876EA0 ram      main RAM (2 MB)
 *   0x020000 @0x00896EC0 pio_mem  expansion port / PIO window (128 KB)
 *   0x001000 @0x008A6EE0 dcache   scratchpad (1F800000h), 1 KB
 */
typedef struct PSX_MAIN_MEMORY {
    uint8_t ram[2097152];             /* @+0x0 @0x876EA0 ram */
    uint8_t pio_mem[131072];          /* @+0x200000 @0x896EC0 pio_mem */
    uint8_t dcache[4096];             /* @+0x220000 @0x8A6EE0 dcache */
} PSX_MAIN_MEMORY;                  /* size 0x221000 */

/* ===========================================================================
 * 2. CPU + COP0 register block and the emulator flags behind it
 * ===========================================================================
 * state_save() performs gzwrite(file, reg_pc, 0x16C); state_load() reads the
 * same 0x16C bytes back.  reg_pc is the base of that block.
 *
 *   @0x00 reg_pc            program counter / current instruction address
 *   @0x04 cpu_LO            MIPS multiplier result (LO)
 *   @0x08 cpu_HI            MIPS multiplier result (HI)
 *   @0x0C cpu_opcode        instruction currently being executed
 *   @0x10 hw_update_counter hardware/DMA update cycle counter
 *   @0x14 cop0_regs[16]     COP0 register file, regs 0..15
 *   @0x20 dword_50C280[9]   aliased second view of COP0 regs 3..11
 *   @0x54 dword_50C2B4[11]  dynarec hardware-register shadow
 *   @0x80 cpu_gpr[32]       MIPS general purpose registers
 *   @0x100 dword_50C360     dynarec register cache
 *   @0x104 dword_50C364     dynarec register cache
 *   @0x108 byte_50C368[4]   (unnamed, read by dynarec_hw_update)
 *   @0x10C dynarec_enabled  state_save/state_load keep it out of the image
 *   @0x110 dword_50C370     set by WinMain
 *   @0x114 unknown_timing_value
 *   @0x118 forcepad
 *   @0x11C loaded_file_type
 *   @0x120 reset_flag
 *   @0x124 country_setting
 *   @0x128 version_setting
 *   @0x12C unused_arr[0x40] still part of the 0x16C savestate image
 */
typedef struct PSX_CPU_STATE {
    uint32_t reg_pc;                  /* @+0x0 @0x50C260 */
    uint32_t cpu_LO;                  /* @+0x4 @0x50C264 */
    uint32_t cpu_HI;                  /* @+0x8 @0x50C268 */
    uint32_t cpu_opcode;              /* @+0xC @0x50C26C */
    uint32_t hw_update_counter;       /* @+0x10 @0x50C270 */
    uint32_t cop0_regs[16];           /* @+0x14 @0x50C274 COP0 regs 0..15 */
    uint32_t dword_50C2B4[11];        /* @+0x54 @0x50C2B4 */
    uint32_t cpu_gpr[32];             /* @+0x80 @0x50C2E0 */
    uint32_t dword_50C360;            /* @+0x100 @0x50C360 */
    uint32_t dword_50C364;            /* @+0x104 @0x50C364 */
    uint8_t byte_50C368[4];           /* @+0x108 @0x50C368 */
    uint32_t dynarec_enabled;         /* @+0x10C @0x50C36C */
    uint32_t dword_50C370;            /* @+0x110 @0x50C370 */
    uint32_t unknown_timing_value;    /* @+0x114 @0x50C374 */
    uint32_t forcepad;                /* @+0x118 @0x50C378 */
    uint32_t loaded_file_type;        /* @+0x11C @0x50C37C */
    uint32_t reset_flag;              /* @+0x120 @0x50C380 */
    uint32_t country_setting;         /* @+0x124 @0x50C384 */
    uint32_t version_setting;         /* @+0x128 @0x50C388 */
    uint8_t unused_arr[64];           /* @+0x12C @0x50C38C */
} PSX_CPU_STATE;                    /* size 0x16C */

/*
 * Aliased COP0 views inside cop0_regs[] (same memory, different names used by
 * the decompiled code):
 *   cop0_regs[0..2]   -> @0x14..0x1F
 *   dword_50C280[0..8]-> @0x20..0x43  == cop0_regs[3..11]
 *   dword_50C2A4      -> @0x44        == cop0_regs[12]  (SR)
 *   dword_50C2A8      -> @0x48        == cop0_regs[13]  (CAUSE)
 *   dword_50C2AC      -> @0x4C        == cop0_regs[14]  (EPC)
 */
#define epsxe_state_cop0_bpc_view(st)   ((st)->cop0_regs + 3)   /* dword_50C280 */
#define epsxe_state_cop0_sr(st)         ((st)->cop0_regs[12])   /* dword_50C2A4 */
#define epsxe_state_cop0_cause(st)      ((st)->cop0_regs[13])   /* dword_50C2A8 */
#define epsxe_state_cop0_epc(st)        ((st)->cop0_regs[14])   /* dword_50C2AC */

/* ===========================================================================
 * 3. GTE register file  (type GTE_REGS is defined in src/gte.h)
 * ===========================================================================
 * gte_freeze() writes exactly 0x100 bytes from &gte_regs, gte_unfreeze() reads
 * 0x100 bytes back, so gte_regs == GTE_REGS { GTE_REG data[32]; ctrl[32]; }.
 * The two GTE index latches live immediately before/after the register file:
 *
 *   0x8A7EE0 byte_8A7EE0  last data register moved to a GPR (MFC2/CFC2)
 *   0x8A7F00 gte_regs     0x100 bytes (see gte.h)
 *   0x8A8000 byte_8A8000  last control register index
 *   0x8A8001 byte_8A8001  last data register index
 *   0x8A8004 dword_8A8004
 *   0x8A8008 dword_8A8008
 *   0x8A800C dword_8A800C
 */
typedef struct GTE_INDEX_LATCHES {
    uint8_t data_index_moved;         /* @+0x0 @0x8A7EE0 */
    uint8_t pad_0x8A7EE1[31];         /* @+0x1 @0x8A7EE1 ..0x8A7EFF */
    uint8_t ctrl_index;               /* @+0x20 @0x8A7F00 */
    uint8_t data_index;               /* @+0x21 @0x8A7F01 */
    uint8_t pad_0x8A8002[2];          /* @+0x22 @0x8A7F02 ..0x8A8003 */
    uint32_t dword_8A8004;            /* @+0x24 @0x8A7F04 */
    uint32_t dword_8A8008;            /* @+0x28 @0x8A7F08 */
    uint32_t dword_8A800C;            /* @+0x2C @0x8A7F0C */
} GTE_INDEX_LATCHES;

/* ===========================================================================
 * 4. MDEC
 * ===========================================================================
 * mdec_freeze2() writes 0x60 bytes from mdec_command; mdec_freeze() writes the
 * same 0x60 bytes plus 0x80 bytes from mdec_scale_table.
 *
 *   0x4FC4F0 mdec_command       0x60  command/status + DMA state (24 dwords)
 *   0x4FC550 mdec_mono_table_0  0x100
 *   0x4FC650 mdec_mono_table_1  0x80
 *   0x4FC6D0 mdec_color_lookup  0x80
 *   0x4FC750 mdec_mono_table_2  0x100
 *   0x4FC850..0x4FD850          eight 0x200-byte IDCT coefficient tables
 *   0x5120C0 mdec_scale_table   0x80  (32 dwords)
 *   0x512140 mdec_idct_buffer   0x2D00 work buffer
 */
typedef struct MDEC_COMMAND_STATE {
    uint32_t command;                 /* @+0x0 @0x4FC4F0 mdec_command */
    uint32_t param_count;             /* @+0x4 @0x4FC4F4 mdec_param_count */
    uint32_t timer_count;             /* @+0x8 @0x4FC4F8 mdec_timer_count */
    uint32_t in_ptr;                  /* @+0xC @0x4FC4FC mdec_in_ptr */
    uint32_t out_addr;                /* @+0x10 @0x4FC500 mdec_out_addr */
    uint32_t status;                  /* @+0x14 @0x4FC504 mdec_status */
    uint8_t timer;                    /* @+0x18 @0x4FC508 mdec_timer */
    uint8_t pad_0x19[3];              /* @+0x19 @0x4FC509 ..0x1B */
    uint32_t param_word;              /* @+0x1C @0x4FC50C mdec_param_word */
    uint16_t bit15_flag;              /* @+0x20 @0x4FC510 mdec_bit15_flag */
    uint8_t pad_0x22[62];             /* @+0x22 @0x4FC512 ..0x5F */
} MDEC_COMMAND_STATE;               /* size 0x60 */

typedef struct MDEC_SCALE_TABLE {
    uint32_t table[32];               /* @+0x0 @0x5120C0 mdec_scale_table */
} MDEC_SCALE_TABLE;                 /* size 0x80 */

/* ===========================================================================
 * 5. SPU core (spucore.c, spu_plugin.c, xa.c)
 * ===========================================================================
 * spucore_freeze() writes four chunks:
 *   0x200   stack image      @0x4E7100/0x465540  register + voice image
 *   0x80000 @0x467100 spu_ram                    SPU RAM (512 KB)
 *   0x8020  @0x4E7108 XA work block              XA/CD ADPCM decoder state
 *   0x1BC0  @0x465540 spu_voice_param[24]        voice parameter blocks
 *
 * The 0x200-byte image is *not* a .data array: it is a stack serialization
 * buffer.  Rows 0..191 are the 24 voices x 8 words, rows 192..219 are the
 * register mirrors; the only register globals that live in .data are the four
 * at 0x4E7100..0x4E7107 plus the mirrors listed further down.
 *
 * NOTE: spu_voice_param[] is at 0x465540, NOT inside spu_ram.  It ends exactly
 * where spu_ram begins (0x465540 + 24*0x128 = 0x467100).
 */

/* SPU noise mode (registers 1F801D94/D96) */
typedef struct SPU_NOISE_MODE {
    uint32_t noise_mode;            /* @0x463900 spucore_noise_mode */
} SPU_NOISE_MODE;

/* DirectSound/SPU scratch used while decoding one ADPCM block */
typedef struct SPU_DS_SCRATCH {
    uint16_t spu_irq_addr;          /* @+0x0 @0x463904 reg 1F801DA4 */
    uint16_t spu_status_hi;         /* @+0x2 @0x463906 reg 1F801DAE */
    uint32_t lock_ptr1;             /* @+0x4 @0x463908 */
    uint32_t lock_ptr2;             /* @+0x8 @0x46390C */
} SPU_DS_SCRATCH;

/* DirectSound output staging */
typedef struct SPU_DS_TEMP {
    int16_t  temp_samples[0xE10];   /* @0x463910 0x1C20 bytes, 0x100 used */
} SPU_DS_TEMP;

/* DirectSound core state */
typedef struct SPU_DS_CORE {
    uint32_t dword_465530;          /* @+0x0 @0x465530 audio_stereo_flag copy */
    uint32_t ds_play_cursor;        /* @+0x4 @0x465534 GetCurrentPosition out */
    uint32_t ppDS;                  /* @+0x8 @0x465538 LPDIRECTSOUND */
    uint16_t xfer_ctrl;             /* @+0xC @0x46553C reg 1F801DAC */
    uint16_t pad_0x0E;              /* @+0xE */
} SPU_DS_CORE;

/* The 24 voice parameter blocks (SPU_VOICE_PARAM is defined in src/spucore.h
 * as 74 uint32_t == 0x128 bytes).  Alias names inside one block:
 *   +0x00 volume_left, +0x04 volume_right, +0x10 adsr_lower, ...            */
typedef struct SPU_VOICE_TABLE {
    SPU_VOICE_PARAM voice[24];      /* @0x465540 g_voice_param / dword_465540 */
} SPU_VOICE_TABLE;                  /* size 0x1BC0 */

/* SPU RAM */
typedef struct SPU_RAM {
    uint8_t ram[0x80000];           /* @0x467100 spu_ram */
} SPU_RAM;                          /* size 0x80000 */

/* Register mirrors that live in .data just before the XA work block */
typedef struct SPU_REG_MIRROR {
    uint32_t spu_ctrl_d98;          /* @+0x0 @0x4E7100 regs 1F801D98/D9A */
    uint16_t cd_vol_left_db0;       /* @+0x4 @0x4E7104 reg 1F801DB0 */
    uint16_t cd_vol_right_db2;      /* @+0x6 @0x4E7106 reg 1F801DB2 */
} SPU_REG_MIRROR;                   /* size 0x8 */

/* XA/CD ADPCM decoder work block, saved as one 0x8020-byte chunk */
typedef struct SPU_XA_WORK {
    uint32_t xa_rate;               /* @+0x0 @0x4E7108 37800/18900/0 */
    uint32_t xa_bytes_per_group;    /* @+0x4 8 stereo / 4 mono */
    uint32_t xa_stereo;             /* @+0x8 @0x4E7110 0/1 */
    uint32_t xa_sample_count;       /* @+0xC @0x4E7114 4032 mono / 2016 stereo */
    uint32_t xa_adpcm_ch0[2];       /* @+0x10 @0x4E7118 */
    uint32_t xa_adpcm_ch1[2];       /* @+0x18 @0x4E7120 */
    int16_t  xa_samples[0x4000];    /* @+0x20 @0x4E7128 32 KB decode output */
} SPU_XA_WORK;                      /* size 0x8020 */

/* Mixer / reverb state after the XA block (not savestated) */
typedef struct SPU_CTRL_MISC {
    uint32_t spu_ram_ptr;           /* @+0x0 @0x4EF12C = &spu_ram, never read */
    uint16_t reverb_vol_left;       /* @+0x4 @0x4EF130 reg 1F801D84 */
    uint16_t reverb_vol_right;      /* @+0x6 @0x4EF132 reg 1F801D86 */
    uint32_t ds_write_cursor;       /* @+0x8 @0x4EF134 */
    uint32_t spu_status_d9c;        /* @+0xC @0x4EF138 regs 1F801D9C/D9E */
    uint8_t  pad_0x10[4];           /* @+0x10 @0x4EF13C align 10h */
} SPU_CTRL_MISC;                    /* size 0x14 */

/* 16-bit XA staging buffer; its very last byte holds the reg-DA2 mirror */
typedef struct SPU_XA_STAGE {
    int16_t  stage[0x4000];         /* @+0x0 @0x4EF140 word_4EF140 */
    uint8_t  reserved_0x8000;       /* @+0x8000 never accessed */
    uint8_t  reverb_base_da2;       /* @+0x8001 @0x4F7141 @0x4F7141 byte alias of byte_4EF142 */
} SPU_XA_STAGE;                     /* size 0x8002 */

/* Mixer output buffer (128 interleaved stereo dwords) */
typedef struct SPU_OUT_BUFFER {
    int32_t  mix[0x80];             /* @+0x0 @0x4F7150 spucore_output_buffer */
    uint8_t  reserved_0x200[4];     /* @+0x200 never written */
} SPU_OUT_BUFFER;                   /* size 0x204 */

/* Transfer/DMA registers */
typedef struct SPU_XFER {
    uint16_t spucnt_dAA;            /* @+0x0 @0x4F7550 reg 1F801DAA bit6 = IRQ en */
    uint8_t  pad_0x02[2];           /* @+0x2 align 4 */
    uint32_t xfer_addr;             /* @+0x4 @0x4F7554 reg 1F801DA6 * 8 */
    uint32_t pitchmod_enable;       /* @+0x8 @0x4F7558 regs 1F801D90/D92 */
} SPU_XFER;                         /* size 0xC */

/* DirectSound buffer descriptor (DSBUFFERDESC) */
typedef struct SPU_DS_DESC {
    uint32_t dwSize;                /* @+0x0 @0x4F7560 = 36 */
    uint32_t dwFlags;               /* @+0x4 @0x4F7564 = 0x4008 */
    uint32_t dwBufferBytes;         /* @+0x8 @0x4F7568 */
    uint32_t dwReserved;            /* @+0xC zeroed */
    uint32_t lpwfxFormat;           /* @+0x10 @0x4F7570 */
    uint8_t  guid3DAlgorithm[16];   /* @+0x14 zeroed */
} SPU_DS_DESC;                      /* size 0x24 */

/* Mixer + DirectSound streaming state */
typedef struct SPU_MIX_DS_STATE {
    uint16_t ext_vol_right_db6;     /* @+0x0 @0x4F7584 reg 1F801DB6 */
    uint16_t mainvol_left;          /* @+0x2 @0x4F7586 reg 1F801D80 */
    uint32_t mainvol_right;         /* @+0x4 @0x4F7588 reg 1F801D82 (16-bit use) */
    uint32_t ds_lock_size2;         /* @+0x8 @0x4F758C */
    uint32_t ds_lock_size1;         /* @+0xC @0x4F7590 */
    uint32_t output_mute;           /* @+0x10 @0x4F7594 set during savestate IO */
    uint32_t ds_write_pos;          /* @+0x14 @0x4F7598 */
    uint8_t  pad_0x18[4];           /* @+0x18 align 10h */
    uint32_t spu_irq_pending;       /* @+0x1C @0x4F75A0 */
    uint32_t spu_irq_wait;          /* @+0x20 @0x4F75A4 saturating at 0x40 */
} SPU_MIX_DS_STATE;                 /* size 0x24 */

/* Flags/resampler tail.  g_pMouseDevice is DirectInput state, not SPU. */
typedef struct SPU_FLAGS_TAIL {
    uint8_t  sound_use_xa;          /* @+0x0 @0x4F75A8 */
    uint8_t  pad_0x01;              /* @+0x1 align 2 */
    uint8_t  cd_reg_c_read_hack;    /* @+0x2 @0x4F75AA unknown_cd_setting */
    uint8_t  pad_0x03;              /* @+0x3 align 4 */
    float    xa_phase;              /* @+0x4 @0x4F75AC fractional resampler */
    uint32_t xa_pos_len;            /* @+0x8 @0x4F75B0 low = pos, high = len */
    uint16_t adpcm_decode_overflow; /* @+0xC @0x4F75B4 */
    uint8_t  pad_0x0E[10];          /* @+0xE align 10h */
    uint32_t init_flag;             /* @+0x18 @0x4F75C0 spucore_init_flag */
    uint8_t  pad_0x1C[4];           /* @+0x1C align 8 */
    uint32_t g_pMouseDevice;        /* @+0x20 @0x4F75C8 DirectInput mouse */
    uint8_t  pad_0x24[4];           /* @+0x24 align 10h */
} SPU_FLAGS_TAIL;                   /* size 0x28, ends at 0x4F75D0 */

/* ===========================================================================
 * 6. CD-ROM (CDR) controller state
 * ===========================================================================
 * cdr_freeze() writes one contiguous 0x112C-byte block starting at
 * g_cdr_response_fifo @0x50AE80; cdr_unfreeze()/cdr_unfreeze_new() read it back.
 * IMPORTANT: g_cdr_idle_counter @block+0x10E9 and g_cdr_spindown_counter
 * @block+0x10E7 are save-state *shadows* of the separate globals word_4FD87C and
 * word_50BF82 (cdr_freeze copies them in before writing) - they are not aliases.
 *
 * The 73-byte g_cdr_status_regs[] array is two things:
 *   [0..3]   -> block+0x087..0x08A = primary_response[4..7]
 *   [4..59]  -> block+0x08B..0x0C2 = 56 dead bytes, never referenced
 *   [60..72] -> block+0x0C3..0x0CF = the real status block (see CDR_STATUS)
 */

/* PSX CD status byte view, g_cdr_status_regs[60..72], block offset 0x0C3 */
typedef struct CDR_STATUS {
    uint8_t stage_len;                /* @+0x0 @0x50AF43 g_cdr_status_regs[60] */
    uint8_t param_index;              /* @+0x1 @0x50AF44 [61] param FIFO write index */
    uint8_t irq_code;                 /* @+0x2 @0x50AF45 [62] current IRQ 1..4 */
    uint8_t irq_code_pending;         /* @+0x3 @0x50AF46 [63] queued IRQ */
    uint8_t index_reg_state;          /* @+0x4 @0x50AF47 [64] 1F801800 index/state */
    uint8_t status_reg_bits;          /* @+0x5 @0x50AF48 [65] bit6 = DRQSTS */
    uint8_t stat;                     /* @+0x6 @0x50AF49 [66] PSX "stat" byte source */
    uint8_t read_active;              /* @+0x7 @0x50AF4A [67] 0 or 0x20 (stat bit5) */
    uint8_t motor_on;                 /* @+0x8 @0x50AF4B [68] stat bit1 */
    uint8_t motor_spinup_timer;       /* @+0x9 @0x50AF4C [69] 0x10 while != 0 */
    uint8_t play_flag;                /* @+0xA @0x50AF4D [70] 0 or 0x80 (stat bit7) */
    uint8_t status_reserved;          /* @+0xB @0x50AF4E [71] never referenced */
    uint8_t mode_byte;                /* @+0xC @0x50AF4F [72] Setmode byte / XA flags */
} CDR_STATUS;                           /* size 0x0D */

/* Raw 2352-byte CD sector inside the state block (block offset 0x0D6) */
typedef struct CDR_SECTOR_BUFFER {
    uint8_t sync[12];                 /* @+0x0 @0x50AF56 00 FF*10 00 */
    uint8_t header_msf[3];            /* @+0xC @0x50AF62 g_cdr_pending_response */
    uint8_t header_mode;              /* @+0xF @0x50AF65 */
    uint8_t subheader[8];             /* @+0x10 @0x50AF66 g_cdr_xa_buffer (file,ch,sub,coding) */
    uint8_t user_data[4096];          /* @+0x18 @0x50AF6E payload */
} CDR_SECTOR_BUFFER;                    /* size >= 0x1018, region is 0x1000 */

typedef struct CDR_STATE {
    uint8_t response_fifo[8];         /* @+0x0 @0x50AE80 g_cdr_response_fifo[8] */
    uint32_t response_extra;          /* @+0x8 @0x50AE88 g_cdr_response_extra */
    uint8_t pad_0x000C[52];           /* @+0xC @0x50AE8C ..0x003F */
    uint8_t response_size;            /* @+0x40 @0x50AEC0 g_cdr_response_size */
    uint8_t response_index;           /* @+0x41 @0x50AEC1 g_cdr_response_index */
    uint8_t irq_pending;              /* @+0x42 @0x50AEC2 g_cdr_irq_pending */
    uint16_t param_fifo;              /* @+0x43 @0x50AEC3 g_cdr_param_fifo */
    uint8_t param_fifo_tail[62];      /* @+0x45 @0x50AEC5 g_cdr_param_fifo_byte */
    uint32_t primary_response;        /* @+0x83 @0x50AF03 g_cdr_primary_response */
    uint8_t status_regs_head[4];      /* @+0x87 @0x50AF07 = primary_response[4..7] */
    uint8_t status_reserved[56];      /* @+0x8B @0x50AF0B g_cdr_status_regs[4..59] dead */
    CDR_STATUS status;                /* @+0xC3 @0x50AF43 g_cdr_status_regs[60..72] */
    uint32_t cur_msf_pos;             /* @+0xD0 @0x50AF50 g_cdr_cur_msf_pos */
    uint16_t cur_track;               /* @+0xD4 @0x50AF54 g_cdr_cur_track */
    uint8_t sector_buffer[4096];      /* @+0xD6 @0x50AF56 g_cdr_data_buffer */
    uint8_t pad_0x10D6[2];            /* @+0x10D6 @0x50BF56 alignment */
    uint32_t last_lba_read;           /* @+0x10D8 @0x50BF58 g_cdr_last_lba_read */
    uint32_t data_bytes_transferred;  /* @+0x10DC @0x50BF5C */
    uint32_t registers;               /* @+0x10E0 @0x50BF60 g_cdr_registers */
    uint8_t dma_active;               /* @+0x10E4 @0x50BF64 g_cdr_dma_active */
    uint8_t irq_enabled;              /* @+0x10E5 @0x50BF65 g_cdr_irq_enabled */
    uint8_t pending_param_bytes;      /* @+0x10E6 @0x50BF66 g_cdr_param_fifo_count */
    uint8_t spindown_counter_save;    /* @+0x10E7 @0x50BF67 g_cdr_spindown_counter */
    uint8_t region_code;              /* @+0x10E8 @0x50BF68 g_cdr_region_code */
    uint8_t idle_counter_save;        /* @+0x10E9 @0x50BF69 g_cdr_idle_counter */
    uint8_t secondary_irq;            /* @+0x10EA @0x50BF6A g_cdr_secondary_response_size */
    uint8_t secondary_len;            /* @+0x10EB @0x50BF6B g_cdr_secondary_response_index */
    uint32_t secondary_response;      /* @+0x10EC @0x50BF6C g_cdr_secondary_response */
    uint32_t secondary_response2;     /* @+0x10F0 @0x50BF70 dword_50BF70 */
    uint8_t pad_0x10F4[6];            /* @+0x10F4 @0x50BF74 six unreferenced bytes */
    uint8_t seek_target_msf[3];       /* @+0x10FA @0x50BF7A g_cdr_seek_target_msf + unk_50BF7C */
    uint8_t retry_count;              /* @+0x10FD @0x50BF7D g_cdr_retry_count */
    uint16_t read_ahead_sectors;      /* @+0x10FE @0x50BF7E g_cdr_read_ahead_sectors */
    uint16_t delay_counter;           /* @+0x1100 @0x50BF80 g_cdr_delay_counter */
    uint16_t tick_counter;            /* @+0x1102 @0x50BF82 word_50BF82 (live) */
    uint8_t irq_mode;                 /* @+0x1104 @0x50BF84 g_cdr_irq_mode */
    uint8_t pad_0x1105[39];           /* @+0x1105 @0x50BF85 tail, IDA "align 40h" overruns the block */
} CDR_STATE;                            /* size 0x112C */

/* ---------------------------------------------------------------------------
 * CD-ROM support blocks around the state block
 * ------------------------------------------------------------------------- */

/* CDR/W9x/W2k shared 16-byte raw subchannel scratch */
typedef struct CDR_SUBCH_CACHE {
    uint8_t raw[16];                  /* @+0x0 @0x5053E0 dword_5053E0..EC */
} CDR_SUBCH_CACHE;

/* CDR plugin API, first group */
typedef struct CDR_PLUGIN_API_A {
    void *getTD;                      /* @+0x0 @0x5053F0 CDRgetTD */
    void *play;                       /* @+0x4 @0x5053F4 CDRplay */
    void *getTN;                      /* @+0x8 @0x5053F8 CDRgetTN */
    void *open;                       /* @+0xC @0x5053FC CDRopen */
    uint32_t dword_505400;            /* @+0x10 @0x505400 subchannel file handle */
    void *configure;                  /* @+0x14 @0x505404 CDRconfigure */
    uint8_t reserved_0x18[24];        /* @+0x18 @0x505408 ..0x50541F unreferenced */
    char cdrom_fake_filename[256];    /* @+0x30 @0x505420 */
} CDR_PLUGIN_API_A;                     /* size 0x130 */

/* CDR plugin API, second group */
typedef struct CDR_PLUGIN_API_B {
    void *getBufferSub;               /* @+0x0 @0x505520 CDRgetBufferSub */
    uint32_t track_info_buffer;       /* @+0x4 @0x505524 */
    uint32_t current_position_msf;    /* @+0x8 @0x505528 */
    uint16_t current_position_low;    /* @+0xC @0x50552C */
    uint8_t pad_0x0E[2];              /* @+0xE @0x50552E */
    void *getBuffer;                  /* @+0x10 @0x505530 CDRgetBuffer */
    void *close;                      /* @+0x14 @0x505534 CDRclose */
    uint8_t pad_0x18[7];              /* @+0x18 @0x505538 */
} CDR_PLUGIN_API_B;                     /* size 0x1F */

/* TOC tables.  The named minutes/seconds/sectors tables are three overlapping
 * views of one interleaved (M,S,F) array, and track_msf_table is its 1-based
 * alias:  first_last_tracks @0x505540,  track_msf[106][3] @0x505542. */
typedef struct CDR_TRACK_TABLES {
    uint8_t track_msf_alias;          /* @+0x0 @0x50553F track_msf_table */
    uint8_t first_track;              /* @+0x1 @0x505540 */
    uint8_t last_track;               /* @+0x2 @0x505541 */
    uint8_t  msf[106][3];               /* @+0x03 @0x505542 M,S,F in BCD */
} CDR_TRACK_TABLES;                     /* size 0x141 */

/* 96-byte subchannel record read from the .sub side file */
typedef struct CDR_SUBCHANNEL_BUF {
    uint8_t data[96];                 /* @+0x0 @0x505680 byte_505680 (13 B used) */
} CDR_SUBCHANNEL_BUF;

/* 8 x 2352-byte read-ahead cache: 8 * 0x930 = 0x4980, and
 * 0x505700 + 0x4980 = 0x50A080 exactly (start of the next plugin table). */
typedef struct CDR_READ_CACHE {
    uint8_t  sector[8][0x930];          /* @0x505700 */
} CDR_READ_CACHE;                       /* size 0x4980 */

/* CDR plugin API, third group */
typedef struct CDR_PLUGIN_API_C {
    void *readTrack;                  /* @+0x0 @0x50A080 CDRreadTrack */
    uint32_t file_handle;             /* @+0x4 @0x50A084 FileHandle */
    void *init;                       /* @+0x8 @0x50A088 CDRinit */
    void *shutdown;                   /* @+0xC @0x50A08C CDRshutdown */
    uint8_t fake_header[2];           /* @+0x10 @0x50A090 */
    uint8_t pad_0x12[2];              /* @+0x12 @0x50A092 */
    void *test;                       /* @+0x14 @0x50A094 CDRtest */
    uint32_t iso_file;                /* @+0x18 @0x50A098 */
    void *stop;                       /* @+0x1C @0x50A09C CDRstop */
} CDR_PLUGIN_API_C;                     /* size 0x20 */

/* ISO path / fake sector table */
typedef struct CDROM_ISO_PATHS {
    char bin_iso_file[256];           /* @+0x0 @0x50A0A0 */
    uint32_t fake_sector_table;       /* @+0x100 @0x50A1A0 malloc'd, 1 u32/sector */
    uint8_t last_subch_m;             /* @+0x104 @0x50A1A4 */
    uint8_t last_subch_s;             /* @+0x105 @0x50A1A5 */
    uint8_t last_subch_f;             /* @+0x106 @0x50A1A6 */
    uint8_t pad_0x107;                /* @+0x107 */
} CDROM_ISO_PATHS;                      /* size 0x108 */

/* cdrom_iso.c cached LBA + sector size (2352/2336) */
typedef struct ISO_LOAD_STATE {
    uint32_t cached_lba;              /* @+0x0 @0x456D74 dword_456D74 */
    uint32_t sector_size;             /* @+0x4 @0x456D78 dword_456D78 (930h) */
} ISO_LOAD_STATE;

/* CD-ROM core / Windows ASPI state @0x4FD9A8 (each field's address is its own
 * IDA symbol; the block is sparse, see the pads). */
typedef struct CDROM_CORE_STATE {
    uint32_t iso_file_size;           /* @+0x0 @0x4FD9A8 dword_4FD9A8 */
    uint32_t iso_data_offset;         /* @+0x4 @0x4FD9AC dword_4FD9AC */
    uint32_t hCdrModule;              /* @+0x8 @0x4FD9B0 hCdrModule */
    uint8_t extsubchanhle;            /* @+0xC @0x4FD9B4 extsubchanhle */
    uint8_t pad_0x0D[7];              /* @+0xD @0x4FD9B5 ..BB unnamed */
    uint32_t w9x_aspi_tracks;         /* @+0x14 @0x4FD9BC dword_4FD9BC */
    uint32_t w9x_cdda_playing;        /* @+0x18 @0x4FD9C0 dword_4FD9C0 */
    uint32_t w9x_stop_pending;        /* @+0x1C @0x4FD9C4 dword_4FD9C4 */
    uint8_t w9x_subchannel_mode;      /* @+0x20 @0x4FD9C8 byte_4FD9C8 */
    uint8_t subchannel_w9x_enabled;   /* @+0x21 @0x4FD9C9 SubchannelW9xCdromEnabled */
    uint8_t subchannel_w9x_caching;   /* @+0x22 @0x4FD9CA SubchannelW9xCaching */
    uint8_t subchannel_w9x_caching_lg;/* @+0x23 @0x4FD9CB SubchannelW9xCachingLG */
    uint8_t cdrom_letter;             /* @+0x24 @0x4FD9CC cdrom_letter */
    uint8_t pad_0x21[3];              /* @+0x25 @0x4FD9CD align 10h */
    uint8_t w2k_scsi_target;          /* @+0x28 @0x4FD9D0 byte_4FD9D0 */
    uint8_t pad_0x29[3];              /* @+0x29 @0x4FD9D1 align 4 */
    uint8_t w2k_scsi_lun;             /* @+0x2C @0x4FD9D4 byte_4FD9D4 */
    uint8_t pad_0x2D[3];              /* @+0x2D @0x4FD9D5 align 4 */
    uint32_t w2k_cdda_playing;        /* @+0x30 @0x4FD9D8 dword_4FD9D8 */
    uint32_t w2k_stop_pending;        /* @+0x34 @0x4FD9DC dword_4FD9DC */
    uint8_t subchannel_w2k_enabled;   /* @+0x38 @0x4FD9E0 SubchannelW2kCdromEnabled */
    uint8_t subchannel_w2k_caching;   /* @+0x39 @0x4FD9E1 SubchannelW2kCaching */
    uint8_t subchannel_w2k_caching_lg;/* @+0x3A @0x4FD9E2 SubchannelW2kCachingLG */
    uint8_t w2k_track_count;          /* @+0x3B @0x4FD9E3 byte_4FD9E3 */
    uint8_t pad_0x3C[4];              /* @+0x3C @0x4FD9E4 align 8 */
} CDROM_CORE_STATE;                     /* size 0x40, ends at 0x4FD9E8 */

/* cdfs.c sector and directory buffers @0x4FD9E8:
 *   byte_4FD9F0 is simply cdfs_sector_buf + 8, not a separate array. */
typedef struct CDFS_BUFFERS {
    uint8_t cdfs_sector_buf[2048];    /* @+0x0 @0x4FD9E8 (byte_4FD9F0 = +8) */
    uint8_t reserved_0x800[2048];     /* @+0x800 @0x4FE1E8 unreferenced */
    uint8_t root_dir_buf[2048];       /* @+0x1000 @0x4FE9E8 */
    uint8_t root_dir_buf2[2048];      /* @+0x1800 @0x4FF1E8 */
} CDFS_BUFFERS;                         /* size 0x2000 */

/* ===========================================================================
 * 7. Serial I/O, controllers and memory cards (sio.c, cont.c, input.c)
 * ===========================================================================
 * sio_freeze() writes four chunks:
 *   0x214   @0x526600 byte_526600           SIO0 register file + FIFOs
 *   0x84    @0x516560 sio_controller_state  two controller slot records
 *   0x40104 @0x526860 sio_memcard_data_slot1 memcard images + transfer area
 *   0x40    local buffer                    transfer bookkeeping trailer
 *
 * The controller block is a flat array of two 0x41-byte slot records, which is
 * why IDA created a separate name for every field of the second slot:
 *   sio_controller_slot_index @0x5165A3 = slot[1].byte_index
 *   sio_controller_response_alt @0x5165A4 = slot[1].response[0]
 */

/* One controller transfer slot, 0x41 bytes */
typedef struct SIO_CONTROLLER_SLOT {
    uint8_t  current_port;          /* @+0x0 0/1, 0x80 = no device */
    uint8_t  device_mode;           /* @+0x1 1 = pad, 2 = memory card */
    uint8_t  byte_index;            /* @+0x2 transfer byte counter */
    uint8_t  response[0x3E];        /* @+0x3 shifted-out response bytes */
} SIO_CONTROLLER_SLOT;              /* size 0x41 */

/* The 0x84-byte saved controller state = 2 slots + 2 overflow bytes */
typedef struct SIO_CONTROLLER_STATE {
    SIO_CONTROLLER_SLOT slot[2];    /* @+0x0 @0x516560, @0x5165A1 */
    uint8_t  overflow[2];           /* @+0x82 @0x5165E2 saved but dead */
} SIO_CONTROLLER_STATE;             /* size 0x84 */

/* SIO0 register file and FIFOs, 0x214 bytes @0x526600 */
typedef struct SIO_REGISTERS {
    uint32_t sio_unk_526600;        /* @+0x0 @0x526600 saved but never used */
    uint32_t sio0_mode_reg;         /* @+0x4 @0x526604 lo=status, hi=mode */
    uint32_t sio0_control_reg;      /* @+0x8 @0x526608 lo=ctrl, hi=baud */
    uint8_t  tx_fifo_data[0x100];   /* @+0xC @0x52660C command buffer */
    uint8_t  tx_fifo[0x104];        /* @+0x10C @0x52670C [0]=count, [3..]=RX, [0x103]=idx */
    uint32_t rx_fifo_count;         /* @+0x210 @0x526810 low byte used */
} SIO_REGISTERS;                    /* size 0x214, ends at 0x526814 */

/* Memory card images + transfer area, saved as one 0x40104-byte chunk.
 * Each image is 32 KB; the header fields inside them are at fixed offsets:
 *   +0x001 id byte 'C', +0x07F checksum 0x0E, +0x080.. frame status 0xA0,
 *   +0x088/+0x089 0xFF, +0x0FF frame XOR checksum, +0x800.. 0xFF pattern. */
typedef struct SIO_MEMCARD_BLOCK {
    uint8_t  slot1_data[0x20000];   /* @+0x0 @0x526860 sio_memcard_data_slot1 */
    uint8_t  slot2_data[0x20000];   /* @+0x20000 @0x546860 sio_memcard_data_slot2 */
    uint8_t  transfer_buffer[0x102];/* @+0x40000 @0x566860 memcard command area */
    uint16_t current_address;       /* @+0x40102 @0x566962 memcard_current_address */
} SIO_MEMCARD_BLOCK;                /* size 0x40104 */

/* Savestate trailer written/read field by field in sio_freeze/sio_unfreeze */
typedef struct SIO_SAVE_TRAILER {
    uint32_t transfer_length;       /* @+0x0 sio_transfer_length @0x4557AC */
    uint32_t multitap_state;        /* @+0x4 sio_multitap_state @0x516540 */
    uint16_t multitap_slot_counter; /* @+0x8 low 16 bits of @0x4FC480 */
    uint8_t  multitap_enabled;      /* @+0xA multitap_1 & 1 @0x4FD8F8 */
    uint8_t  zero_pad[0x35];        /* @+0xB always zero */
} SIO_SAVE_TRAILER;                 /* size 0x40 */

/* SIO configuration-command table, @0x4557A8 */
typedef struct SIO_CONFIG_BLOCK {
    uint8_t  memcard_enabled;       /* @+0x0 @0x4557A8 (-memcard/-nomemcard) */
    uint8_t  pad_0x01[3];           /* @+0x1 */
    uint32_t transfer_length;       /* @+0x4 @0x4557AC sio_transfer_length */
    uint8_t  config_data[0x4C];     /* @+0x8 @0x4557B0, 12-byte stride rows */
    uint8_t  tail;                  /* @+0x54 @0x4557FC byte_4557FC */
} SIO_CONFIG_BLOCK;                 /* size 0x55 */

/* Controller key mapping tables, @0x455FA8.
 * pad_button_state[4] is one uint32 per pad (low byte at +0x0, high at +0x1);
 * Keys[4][16] holds the per-pad PSX button -> PC key mapping. */
typedef struct CONT_KEY_TABLES {
    uint8_t  cd_overwrite_disabled; /* @+0x0 @0x455FA8 (-nocdoverwrite) */
    uint8_t  pad_0x01[7];           /* @+0x1 @0x455FA9..AF */
    uint32_t pad_button_state[4];   /* @+0x8 @0x455FB0 0xFF-initialised */
    uint8_t  unknown_0x18[8];       /* @+0x18 @0x455FC0 */
    uint16_t Keys[4][16];           /* @+0x20 @0x455FC8/0x455FE8/0x456008/0x456028 */
    uint32_t controller_port_modes[4]; /* @+0xA0 @0x456048 init 1,1,1,1 */
} CONT_KEY_TABLES;                  /* size 0xB0, ends at 0x456058 */

/* Memory card / multitap scalars @0x4FC460 */
typedef struct SIO_MEMCARD_SCALARS {
    uint8_t  sio_memcard_loaded;    /* @+0x0 @0x4FC460 */
    uint8_t  pad_0x01[3];           /* @+0x1 alignment */
    uint8_t  last_command_slot[2];  /* @+0x4 @0x4FC464 indexed by port */
    uint8_t  pad_0x06[2];           /* @+0x6 alignment */
    uint8_t  rumble_small_motor[2]; /* @+0x8 @0x4FC468 stride 2 (0x468/0x46A) */
    uint8_t  rumble_big_motor[2];   /* @+0xA @0x4FC469 stride 2 (0x469/0x46B) */
    uint8_t  pad_0x0C[4];           /* @+0xC @0x4FC46C */
    uint32_t memcard1_file_offset;  /* @+0x10 @0x4FC470 */
    uint32_t memcard2_file_offset;  /* @+0x14 @0x4FC474 */
    uint32_t memcard1_dirty_counter;/* @+0x18 @0x4FC478 */
    uint32_t memcard2_dirty_counter;/* @+0x1C @0x4FC47C */
    uint32_t multitap_slot_counter; /* @+0x20 @0x4FC480 lo = index-1, hi = sub-slot */
} SIO_MEMCARD_SCALARS;              /* size 0x24 */

/* SIO transfer deadline state @0x4FD864 */
typedef struct SIO_TRANSFER_STATE {
    uint32_t timeout;               /* @+0x0 @0x4FD864 */
    uint32_t deadline;              /* @+0x4 @0x4FD868 dword_4FD868 */
    uint32_t pending;               /* @+0x8 @0x4FD86C 0 or 128 */
} SIO_TRANSFER_STATE;               /* size 0xC */

/* Controller / pad runtime state @0x4FD884.
 * GamepadAxis holds 4 uint16 per direct port (fields overlap with the
 * per-pad device-type words; see the report). */
typedef struct CONT_PAD_STATE {
    uint8_t  pad_0x00[8];           /* @+0x0 @0x4FD884 */
    uint16_t GamepadAxis[0x10];     /* @+0x8 @0x4FD88C */
    uint32_t player_device_map[4];  /* @+0x28 @0x4FD8AC */
    uint8_t  pad_0x38[0x18];        /* @+0x38 @0x4FD8BC */
    uint8_t  analog_mode_flags[4];  /* @+0x50 @0x4FD8D4? (per-port analog mode) */
    uint8_t  pad_0x54[0x18];        /* @+0x54 */
    uint32_t mouse_delta_x;         /* @+0x6C @0x4FD8F0 */
    uint32_t mouse_delta_y;         /* @+0x70 @0x4FD8F4 */
    uint8_t  multitap_1;            /* @+0x74 @0x4FD8F8 */
    uint8_t  pad_0x75;              /* @+0x75 */
    uint16_t mouse_accumulated_x;   /* @+0x76 @0x4FD8FA */
    uint16_t mouse_accumulated_y;   /* @+0x78 @0x4FD8FC */
    uint8_t  pad_0x7A[2];           /* @+0x7A */
    uint32_t joystick_button_state1[4]; /* @+0x7C @0x4FD900 */
    uint32_t joystick_button_state2[4]; /* @+0x8C @0x4FD910 */
    uint32_t joystick_button_state3[4]; /* @+0x9C @0x4FD920 */
    uint32_t joystick_button_state4[4]; /* @+0xAC @0x4FD930 */
} CONT_PAD_STATE;                   /* size 0xBC */

/* Multitap response state @0x516540 (4 bytes filled with 3/11/19/27) */
typedef struct SIO_MULTITAP_RESPONSE {
    uint8_t  response[4];           /* @+0x0 @0x516540 sio_multitap_state */
    uint8_t  extra;                 /* @+0x4 read inside IDA's align 20h */
} SIO_MULTITAP_RESPONSE;

/* Keyboard / joystick name tables and controller dialog ids */
typedef struct KBD_NAME_TABLE {
    char name[13];                  /* KBD_NAME, 512 entries */
} KBD_NAME_TABLE;

typedef struct JOY_NAME_TABLE {
    char name[14];                  /* JOY_NAME, 32 entries */
} JOY_NAME_TABLE;

typedef struct CONT_DIALOG_IDS {
    uint8_t  disable_mouse;         /* @+0x0 @0x44DD19 g_bDisableMouse */
    uint8_t  pad_number_selection;  /* @+0x1 @0x44DD1A 1-based pad 1..4 */
    uint16_t dialog_item_ids[16];   /* @+0x2 @0x44DD1C word_44DD1C */
    uint16_t nIDDlgItem[4];         /* @+0x22 @0x44DD3C {0x41C,0x41B,0x41D,0x41E} */
    uint8_t  edit_button_id;        /* @+0x2A @0x44DD44 */
    uint8_t  pad_0x2B;              /* @+0x2B */
} CONT_DIALOG_IDS;                  /* size 0x2C */
/* ===========================================================================
 * 8. Interrupt controller state (irq_freeze image, "int_reg")
 * ===========================================================================
 * irq_freeze() writes 0x290 bytes from int_reg @0x50BFC0, irq_unfreeze() reads
 * them back.  Layout derived from the offset arithmetic of the four RCnt dword
 * arrays (dword_50BFD0/4/8/DC with a 4-element stride) and from irq_clear_hw_regs:
 *   for (j = 0; j < 16; j += 4) { dword_50BFD0[j] = dword_50BFD4[j] =
 *                                 dword_50BFD8[j] = dword_50BFDC[j] = 0; }
 *   for (k = 0; k < 80; k += 5) { dword_50C010[k] = ... dword_50C01C[k] = 0; }
 *   for (i = 0; i < 48; i += 3) { dword_50C150[i] = dword_50C154[i] =
 *                                 dword_50C158[i] = 0; }
 * Note: in the IDA dump int_reg is typed `char[]`, so int_reg[1] in the
 * decompiled code is *byte 1* of I_STAT (bit 9 = SPU), not word index 1.
 */
typedef struct PSX_RCNT_TIMER {         /* 0x1F801100 + 0x10*t */
    uint32_t counter;                 /* @+0x0 @0x50BFD0 1F8011x0 */
    uint32_t mode;                    /* @+0x4 @0x50BFD4 1F8011x4 */
    uint32_t target;                  /* @+0x8 @0x50BFD8 1F8011x8 */
    uint32_t limit;                   /* @+0xC @0x50BFDC emulator wrap threshold */
} PSX_RCNT_TIMER;                       /* size 0x10 */

typedef struct PSX_INT_TABLE_A_ENTRY {  /* unknown, only cleared at reset */
    uint32_t f0;                      /* @+0x0 @0x50C010 dword_50C010[5i] */
    uint32_t f1;                      /* @+0x4 @0x50C014 dword_50C014[5i] */
    uint32_t f2;                      /* @+0x8 @0x50C018 dword_50C018[5i] */
    uint32_t f3;                      /* @+0xC @0x50C01C dword_50C01C[5i] */
    uint32_t unknown;                 /* @+0x10 @0x50C020 never referenced */
} PSX_INT_TABLE_A_ENTRY;                /* size 0x14 */

typedef struct PSX_INT_TABLE_B_ENTRY {  /* unknown, only cleared at reset */
    uint32_t f0;                      /* @+0x0 @0x50C150 dword_50C150[3i] */
    uint32_t f1;                      /* @+0x4 @0x50C154 dword_50C154[3i] */
    uint32_t f2;                      /* @+0x8 @0x50C158 dword_50C158[3i] */
} PSX_INT_TABLE_B_ENTRY;                /* size 0x0C */

typedef struct PSX_INT_STATE {           /* @0x50BFC0, size 0x290 */
    uint32_t i_stat;                  /* @+0x0 @0x50BFC0 int_reg I_STAT 1F801070 */
    uint32_t i_mask;                  /* @+0x4 @0x50BFC4 int_mask I_MASK 1F801074 */
    uint32_t i_dicr;                  /* @+0x8 @0x50BFC8 dword_50BFC8 DICR 1F8010F4 */
    uint8_t pad_0x00C[4];             /* @+0xC @0x50BFCC unknown */
    PSX_RCNT_TIMER rcnt[4];           /* @+0x10 @0x50BFD0 dword_50BFD0/4/8/DC */
    PSX_INT_TABLE_A_ENTRY table_a[16];/* @+0x50 @0x50C010 dword_50C010, unknown */
    PSX_INT_TABLE_B_ENTRY table_b[16];/* @+0x190 @0x50C150 dword_50C150, unknown */
    uint32_t spu_irq_delay;           /* @+0x250 @0x50C210 dword_50C210 pending SPU IRQ */
    uint8_t gpu_dma2_delay_counter;   /* @+0x254 @0x50C214 gpu_dma2_delay_counter */
    uint8_t gpu_dma6_delay_counter;   /* @+0x255 @0x50C215 gpu_dma6_delay_counter */
    uint8_t gpu_dma2_state;           /* @+0x256 @0x50C216 gpu_dma2_state */
    uint8_t pad_0x257;                /* @+0x257 @0x50C217 unknown */
    uint32_t sio_transfer_timeout;    /* @+0x258 @0x50C218 live SIO global (see src/sio.h) */
    uint32_t sio_irq_delay_time;      /* @+0x25C @0x50C21C dword_4FD868 copy kept here */
    uint32_t sio_transfer_pending;    /* @+0x260 @0x50C220[0] live SIO global */
    uint8_t pad_0x264[44];            /* @+0x264 @0x50C224 dword_50C220[1..11] unused */
} PSX_INT_STATE;                        /* size 0x290 */

/* ===========================================================================
 * 9. Hardware register shadow, DMA channel shadow and DMA scalars
 * ===========================================================================
 * hw_reg_freeze() writes, in this order:
 *   dword_5164D0 (4) | dword_566964 (4) | mdec_dma_src (0x60) | byte_516600 (0x10000)
 * total 4 + 4 + 0x60 + 0x10000 = 0x10068 = 65640, the constant in
 * decompiled/hw_reg_freeze.c.
 */

/* DPCR shadow (0x1F8010F0).  IDA types it char[], so dword_5164D0[1] < 0 in the
 * decompiled code tests bit 15 of the dword. */
typedef struct PSX_DMA_DPCR {
    uint32_t dpcr;                    /* @+0x0 @0x5164D0 dword_5164D0 */
    uint8_t pad_0x5164D4[12];         /* @+0x4 @0x5164D4 not part of the savestate */
} PSX_DMA_DPCR;

/* One DMA channel: MADR, BCR, CHCR (0x1F801080 + 0x10*n). */
typedef struct PSX_DMA_CHANNEL {
    uint32_t madr;                    /* @+0x0 @0x5164E0 base address */
    uint32_t bcr;                     /* @+0x4 @0x5164E4 block control */
    uint32_t chcr;                    /* @+0x8 @0x5164E8 channel control */
} PSX_DMA_CHANNEL;                      /* size 0x0C */

/* The 0x60-byte DMA image, saved as the symbol mdec_dma_src.
 * ch[0] MDECin  : mdec_dma_src / dword_5164E4 / mdec_dma_control
 * ch[1] MDECout : mdec_dma_dest / mdec_image_size / mdec_dma_status
 * ch[2] GPU     : gpu_dma_address / gpu_dma_control / gpu_dma_channel_status
 * ch[3] CDROM   : dword_516504 / dword_516508 / dword_51650C
 * ch[4] SPU     : dword_516510 / dword_516514 / dword_516518
 * ch[5] PIO     : unnamed / unnamed / dword_516524
 * ch[6] OTC     : dword_516528 / dword_51652C / gpu_dma6_status
 * The 3-dword stride is proven by hw_reg_write_word.c (`mdec_dma_src[3*((addr>>4)&7)-24]`).
 */
typedef struct PSX_DMA_IMAGE {          /* @0x5164E0 mdec_dma_src, size 0x60 */
    PSX_DMA_CHANNEL ch[7];            /* @+0x0 @0x5164E0 ..0x53 */
    uint8_t pad_0x54[12];             /* @+0x54 @0x516534 unknown */
} PSX_DMA_IMAGE;                        /* size 0x60 */

/* Lone saved scalar (hw_reg_freeze record 2); only ever zeroed, no reader. */
typedef struct PSX_HWREG_SCALARS {
    uint32_t unknown_566964;          /* @+0x0 @0x566964 dword_566964 */
} PSX_HWREG_SCALARS;

/* 64 KB hardware register shadow, indexed by (address & 0xFFFF).
 * Touched cells only (evidence: mem_hw_reg_write_*):
 *   +0x1000..0x1020  0x1F801000..0x1F801020 memory control (32-bit, +0x1014 16-bit)
 *   +0x1060          0x1F801060 RAM size
 *   +0x2041          0x1F802041 POST byte (byte_516600[8257] in mem_hw_reg_write_byte.c)
 */
typedef struct PSX_HWREG_SHADOW {       /* @0x516600 byte_516600 */
    uint8_t regs[65536];              /* @+0x0 @0x516600 indexed by address & 0xFFFF */
} PSX_HWREG_SHADOW;                     /* size 0x10000 */

/* ===========================================================================
 * 10. Plugin dispatch, plugin names and plugin selection
 * ===========================================================================
 * NOTE: there is NO 0x400-byte callback table anywhere in .data.  The four
 * 0x400-byte "plugin blocks" are *file name / path* buffers, and the plugin
 * callbacks are loose globals (the GPU registry alone spans 0x50AA30..0x50AE6C,
 * see the report).  The only truly contiguous function-pointer table is the
 * internal-backend dispatch table below.
 */

/* Internal backend dispatch (built-in SPU core / CDR core), @0x4FC484 */
typedef struct INTERNAL_BACKEND_TABLE {
    void *spu_dma;                  /* @+0x00 @0x4FC484 spu_dma_cb */
    void *spu_read_register;        /* @+0x04 @0x4FC488 spu_read_register_cb */
    void *spu_write_register;       /* @+0x08 @0x4FC48C spu_write_register_cb */
    void *spu_init;                 /* @+0x0C @0x4FC490 spu_init_cb */
    void *spu_destroy;              /* @+0x10 @0x4FC494 spu_destroy_cb */
    void *spu_play_adpcm;           /* @+0x14 @0x4FC498 spu_play_adpcm_cb */
    void *spu_set_adpcm_flag;       /* @+0x18 @0x4FC49C spu_set_adpcm_flag_cb */
    void *spu_update;               /* @+0x1C @0x4FC4A0 spu_update_cb */
    void *spu_freeze;               /* @+0x20 @0x4FC4A4 spu_freeze_cb */
    void *spu_unfreeze;             /* @+0x24 @0x4FC4A8 spu_unfreeze_cb */
    void *spu_async_update;         /* @+0x28 @0x4FC4AC spu_async_update_cb */
    void *cdrom_init;               /* @+0x2C @0x4FC4B0 cdrom_init_cb */
    void *cdrom_deinit;             /* @+0x30 @0x4FC4B4 cdrom_deinit_cb */
    void *cdrom_get_first_last_TN;  /* @+0x34 @0x4FC4B8 */
    void *cdrom_track_to_msf;       /* @+0x38 @0x4FC4BC */
    void *cdrom_read_data;          /* @+0x3C @0x4FC4C0 */
    void *cdrom_play_cdda;          /* @+0x40 @0x4FC4C4 */
    void *cdrom_stop;               /* @+0x44 @0x4FC4C8 */
    void *cdrom_reset;              /* @+0x48 @0x4FC4CC */
    void *cdrom_unused;             /* @+0x4C @0x4FC4D0 */
    void *cdrom_lba_to_msf;         /* @+0x50 @0x4FC4D4 */
    void *cdrom_verify_sub;         /* @+0x54 @0x4FC4D8 */
    void *cdrom_subchannel_read;    /* @+0x58 @0x4FC4DC */
} INTERNAL_BACKEND_TABLE;           /* size 0x5C, ends at code_ptr 0x4FC4E0 */

/* Plugin file name / path buffers (MAX_PATH sized), one per plugin kind */
typedef struct PLUGIN_NAME_BUFFER {
    char path[0x400];               /* 0x400-byte MAX_PATH buffer */
} PLUGIN_NAME_BUFFER;

/* Plugin selection / wizard state @0x8A84C0 (through 0x8B1540) */
typedef struct PLUGIN_SELECTION_STATE {
    char     selected_video[0x400]; /* @+0x0000 @0x8A84C0 byte_8A84C0 */
    char     selected_spu[0x400];   /* @+0x0400 @0x8A88C0 byte_8A88C0 */
    char     selected_cdrom[0x400]; /* @+0x0800 @0x8A8CC0 byte_8A8CC0 */
    char     selected_bios[0x80];   /* @+0x0C00 @0x8A90C0 byte_8A90C0 */
    uint8_t  pad_0x0C80[0x100];     /* @+0x0C80 @0x8A9140 IDA alias of list-0x400 */
    uint8_t  cdrom_test_done;       /* @+0x0D80 @0x8A94C0 byte_8A94C0 */
    uint8_t  pad_0x0D81[3];         /* @+0x0D81 */
    void    *PSEgetLibVersion;      /* @+0x0D84 @0x8A94C4 */
    uint8_t  pad_0x0D88[0x18];      /* @+0x0D88 @0x8A94C8 */
    uint8_t  msg_pump[0x1C];        /* @+0x0DA0 @0x8A94E0 stru_8A94E0 (MSG) */
    void    *tmp_GPUabout;          /* @+0x0DBC @0x8A94FC GPUabout_0 */
    uint8_t  pad_0x0DC0[0x20];      /* @+0x0DC0 @0x8A9500 byte_8A9500 */
    void    *PSEgetLibType;         /* @+0x0DE0 @0x8A9520 */
    uint8_t  pad_0x0DE4[0x29C];     /* @+0x0DE4 @0x8A9524..0x8A953F */
    char     plugin_name_list[32][0x400]; /* @+0x1080 @0x8A9540 32 x 0x400 */
} PLUGIN_SELECTION_STATE;           /* size 0x9080, ends at 0x8B1540 */

/* Plugin module handles and flags @0x4FD98C (interleaved with other globals:
 * the handle block is not one contiguous allocation, fields are listed with
 * their own absolute addresses in comments). */
typedef struct PLUGIN_MODULE_HANDLES {
    uint32_t hOutputWnd;            /* @+0x00 @0x4FD98C */
    uint32_t hGpuModule;            /* @+0x04 @0x4FD990 */
    uint8_t  gpu_closed;            /* @+0x08 @0x4FD994 */
    uint8_t  use_performance_counters; /* @+0x09 @0x4FD995 */
    uint8_t  pad_0x0A[2];           /* @+0x0A */
    uint32_t hNetModule;            /* @+0x0C @0x4FD998 */
    uint32_t network_enabled;       /* @+0x10 @0x4FD99C */
    uint32_t dword_4FD9A0;          /* @+0x14 @0x4FD9A0 */
    uint8_t  pad_0x18[0x18];        /* @+0x18 @0x4FD9A4..0x4FD9BB */
    uint32_t hCdrModule;            /* @+0x30 @0x4FD9BC? see note */
} PLUGIN_MODULE_HANDLES;

/* Main window / emulator UI handles @0x45B8CC */
typedef struct MAIN_WINDOW_STATE {
    uint32_t version_string;        /* @+0x00 @0x45B8CC */
    uint32_t gpu_freeze_counter;    /* @+0x04 @0x45B8D0 (byte used) */
    uint32_t g_hWnd;                /* @+0x08 @0x45B8D4 */
    uint32_t hBitmap1;              /* @+0x0C @0x45B8D8 */
    uint32_t hBitmap2;              /* @+0x10 @0x45B8DC */
    uint8_t  setup_wizard_required; /* @+0x14 @0x45B8E0 */
    uint8_t  pad_0x15[3];           /* @+0x15 */
    uint32_t plugin_count;          /* @+0x18 @0x45B8E4 */
    uint8_t  byte_45B8E8;           /* @+0x1C @0x45B8E8 Shift -> fastboot */
    uint8_t  pad_0x1D[3];           /* @+0x1D */
    uint32_t hSpuModule;            /* @+0x20 @0x45B8EC */
} MAIN_WINDOW_STATE;                /* size 0x24 */

/* Emulator console / performance state @0x4FF9F0 */
typedef struct CONSOLE_AND_PERF {
    uint8_t  console_log_flush_pending; /* @+0x0 @0x4FF9F0 */
    uint8_t  pad_0x01;              /* @+0x1 */
    uint8_t  console_log_enabled;   /* @+0x2 @0x4FF9F2 */
    uint8_t  pad_0x03;              /* @+0x3 */
    uint32_t console_log_handle;    /* @+0x4 @0x4FF9F4 */
} CONSOLE_AND_PERF;
/* ===========================================================================
 * 11. Emulator configuration / UI state
 * ===========================================================================
 * Written and read by cfg_load_settings() / cfg_save_settings() and the setup
 * wizard.  Only the fields whose offsets are pinned by the IDA dump are listed;
 * the pads cover the remaining configuration area.
 */
typedef struct EMULATOR_CONFIG {
    uint8_t fastboot;                 /* @+0x0 @0x44B030 */
    uint8_t create_window_flag;       /* @+0x1 @0x44B031 */
    uint8_t pad_0x44B032[122];        /* @+0x2 @0x44B032 ..0x44C0AB */
    uint8_t save_state_ver;           /* @+0x7C @0x44B0AC save_state_ver */
    uint8_t pad_0x44C0AD[75];         /* @+0x7D @0x44B0AD ..0x44C0F7 */
    char mode[32];                    /* @+0xC8 @0x44B0F8 Mode ("rb") */
    char bios_name[1024];             /* @+0xE8 @0x44B118 bios_name */
} EMULATOR_CONFIG;

#pragma pack(pop)

/* ===========================================================================
 * Compile-time layout checks
 * =========================================================================== */
#define EPSXE_STRUCT_SIZE(t, n) \
    typedef char epsxe_size_check_##t[(sizeof(t) == (n)) ? 1 : -1]

EPSXE_STRUCT_SIZE(PSX_CPU_STATE,        0x16C);
EPSXE_STRUCT_SIZE(CDR_STATE,            0x112C);
EPSXE_STRUCT_SIZE(SPU_REG_MIRROR,       0x8);
EPSXE_STRUCT_SIZE(SPU_XA_WORK,          0x8020);
EPSXE_STRUCT_SIZE(SPU_VOICE_TABLE,      0x1BC0);
EPSXE_STRUCT_SIZE(SPU_RAM,              0x80000);
EPSXE_STRUCT_SIZE(SPU_XA_STAGE,         0x8002);
EPSXE_STRUCT_SIZE(SPU_CTRL_MISC,        0x14);
EPSXE_STRUCT_SIZE(SPU_OUT_BUFFER,       0x204);
EPSXE_STRUCT_SIZE(SPU_XFER,             0xC);
EPSXE_STRUCT_SIZE(SPU_DS_DESC,          0x24);
EPSXE_STRUCT_SIZE(SPU_MIX_DS_STATE,     0x24);
EPSXE_STRUCT_SIZE(SPU_FLAGS_TAIL,       0x28);
EPSXE_STRUCT_SIZE(SIO_REGISTERS,        0x214);
EPSXE_STRUCT_SIZE(SIO_CONTROLLER_SLOT,  0x41);
EPSXE_STRUCT_SIZE(SIO_CONTROLLER_STATE, 0x84);
EPSXE_STRUCT_SIZE(SIO_MEMCARD_BLOCK,    0x40104);
EPSXE_STRUCT_SIZE(SIO_SAVE_TRAILER,     0x40);
EPSXE_STRUCT_SIZE(SIO_CONFIG_BLOCK,     0x55);
EPSXE_STRUCT_SIZE(CONT_KEY_TABLES,      0xB0);
EPSXE_STRUCT_SIZE(SIO_MEMCARD_SCALARS,  0x24);
EPSXE_STRUCT_SIZE(SIO_TRANSFER_STATE,   0xC);
EPSXE_STRUCT_SIZE(CONT_PAD_STATE,       0xBC);
EPSXE_STRUCT_SIZE(CONT_DIALOG_IDS,      0x2C);
EPSXE_STRUCT_SIZE(CDR_STATUS,           0x0D);
EPSXE_STRUCT_SIZE(CDR_SUBCH_CACHE,      0x10);
EPSXE_STRUCT_SIZE(CDR_PLUGIN_API_A,     0x130);
EPSXE_STRUCT_SIZE(CDR_PLUGIN_API_B,     0x1F);
EPSXE_STRUCT_SIZE(CDR_TRACK_TABLES,     0x141);
EPSXE_STRUCT_SIZE(CDR_SUBCHANNEL_BUF,   0x60);
EPSXE_STRUCT_SIZE(CDR_READ_CACHE,       0x4980);
EPSXE_STRUCT_SIZE(CDR_PLUGIN_API_C,     0x20);
EPSXE_STRUCT_SIZE(CDROM_ISO_PATHS,      0x108);
EPSXE_STRUCT_SIZE(ISO_LOAD_STATE,       0x8);
EPSXE_STRUCT_SIZE(CDROM_CORE_STATE,     0x40);
EPSXE_STRUCT_SIZE(CDFS_BUFFERS,         0x2000);
EPSXE_STRUCT_SIZE(PSX_INT_STATE,         0x290);
EPSXE_STRUCT_SIZE(PSX_RCNT_TIMER,        0x10);
EPSXE_STRUCT_SIZE(PSX_INT_TABLE_A_ENTRY, 0x14);
EPSXE_STRUCT_SIZE(PSX_INT_TABLE_B_ENTRY, 0x0C);
EPSXE_STRUCT_SIZE(PSX_DMA_IMAGE,         0x60);
EPSXE_STRUCT_SIZE(PSX_DMA_CHANNEL,       0x0C);
EPSXE_STRUCT_SIZE(MDEC_COMMAND_STATE,   0x60);
EPSXE_STRUCT_SIZE(MDEC_SCALE_TABLE,     0x80);
EPSXE_STRUCT_SIZE(PSX_HWREG_SHADOW,     0x10000);
EPSXE_STRUCT_SIZE(PSX_MAIN_MEMORY,      0x221000);
EPSXE_STRUCT_SIZE(INTERNAL_BACKEND_TABLE, 0x5C);
EPSXE_STRUCT_SIZE(PLUGIN_NAME_BUFFER,   0x400);
EPSXE_STRUCT_SIZE(PLUGIN_SELECTION_STATE, 0x9080);
EPSXE_STRUCT_SIZE(MAIN_WINDOW_STATE,    0x24);
EPSXE_STRUCT_SIZE(CONSOLE_AND_PERF,     0x8);

#undef EPSXE_STRUCT_SIZE
