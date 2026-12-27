#pragma once

/**
 * \file cpu.h
 * \brief MIPS R3000 CPU core: register state and interpreter entry points.
 *
 * Declares the emulated CPU state (GPRs, HI/LO, PC, COP0, timing counters)
 * and the interpreter loop used to execute the BIOS shell and the main
 * program, including cheat handling, IRQ servicing and per-scanline
 * timing updates.
 */

/** \brief The opcode currently being decoded/executed by the interpreter. */
extern uint32_t cpu_opcode;

/** \brief The 32 general-purpose registers of the MIPS CPU. */
extern uint32_t cpu_gpr[32];

/** \brief HI register: high word of multiply/divide results. */
extern uint32_t cpu_HI;

/** \brief LO register: low word of multiply/divide results. */
extern uint32_t cpu_LO;

/**
 * \brief Pointer to the PC word; the 32-bit value it points to is the PC, with
 * the low/high 16-bit halves indexing the memory hook tables.
 *
 * In the original .data the PC word sits at 0x50C260 and IDA types it as
 * "char reg_pc[]"; the decompiled code dereferences it like a pointer.  Here
 * it points to reg_pc_storage (see cpu.c), which is the first field of
 * PSX_CPU_STATE in epsxe_structs.h.
 */
extern unsigned char *reg_pc;
/** \brief Backing storage of the PC word (PSX_CPU_STATE.reg_pc). */
extern uint32_t reg_pc_storage;
/* Decompiled globals (previously generated in src/_gen) */

/** \brief Counts scanline updates to pace the SPU async update callback (fired every 32 updates). */
extern unsigned int spu_async_update_counter;

/** \brief Scheduled timeout (in timing ticks) for the next SIO transfer. */
extern unsigned int sio_scheduled_transfer_timeout;

/** \brief Current count of root counter 1 (PSX timer). */
extern unsigned int rcnt1_counter;

/** \brief Mode register of root counter 1. */
extern unsigned int rcnt1_mode;

/** \brief Compare/target value of root counter 1. */
extern unsigned int rcnt1_compare;

/** \brief Current count of root counter 2 (PSX timer). */
extern unsigned int rcnt2_counter;

/** \brief Current count of root counter 3 (incremented once per frame). */
extern unsigned int rcnt3_counter;

/** \brief Number of SPU IRQs currently pending delivery. */
extern unsigned int spu_irq_pending_count;

/** \brief Number of completed frames since emulation start. */
extern unsigned int frame_counter;

/** \brief Scanline counter within the current frame. */
extern unsigned int scanline_counter;

/* Function prototypes (previously generated in src/_gen) */

/**
 * \brief Resets the CPU register state and timing counters.
 *
 * Sets the PC to the BIOS uncached base, zeroes the GPRs, the COP0
 * registers, HI/LO and the frame/scanline timing counters.
 *
 * \return 0.
 */
int cpu_clear_regs();

/**
 * \brief Runs the CPU interpreter loop until a reset is requested.
 *
 * Fetches and dispatches one instruction per iteration (with cheat
 * patching applied), services interrupts and updates the scanline/frame
 * timing counters, invoking the per-scanline hardware updates (SPU,
 * MDEC, GPU DMA, CD-ROM, SIO, root counters) and calling the frame
 * update at the end of each frame.
 *
 * \return Non-zero if emulation was reset, 0 otherwise.
 */
int cpu_execute();

/**
 * \brief Runs the BIOS shell code from the boot location.
 *
 * Executes instructions from the current PC through the main dispatch
 * table until the PC reaches 0x80030000, at which point control passes
 * to the loaded game.
 *
 * \return The opcode of the last instruction fetched before the shell
 *         end address was reached.
 */
unsigned int cpu_load_bios_shell();
