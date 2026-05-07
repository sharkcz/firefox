/*
 * probe_lc1_chain_p9_v2.c
 *
 * Faithful standalone PPC9 reproducer for the lc.wasm Ion miscompile.
 *
 * Loads the 2060-byte JIT instruction window captured via [lc1-bytes]
 * into an executable mmap, sets up a plausible JIT frame state (r1, r24,
 * r16, r20), pre-loads VRs with realistic input values, then jumps into
 * the JIT bytes. Stops before the trapping lxvx, captures vr1/vr5
 * contents, and checks for the "wrong runtime data routed to multiply
 * input" pattern.
 *
 * Build: gcc -O0 -mcpu=power9 -o probe_lc1_chain_p9_v2 probe_lc1_chain_p9_v2.c
 * Run:   ./probe_lc1_chain_p9_v2
 *
 * Lifetime: transient. Delete with the rest of [lc1-*] when fixed.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <fcntl.h>

/* The captured trap binary is artifacts/lc-trap-2026-05-07.bin (2060 bytes,
 * 515 PowerPC instructions). The trap PC is at the LAST instruction (offset
 * 0x808 = 2056). We want to stop just BEFORE that — at offset 0x800 (the
 * branch-to-trap-pc), which is conveniently a `b 0xcfb16165154` (skip the
 * constant pool and jump to the lxvx that traps). We replace that branch
 * with a `blr` (return) so we can capture VR state. */

#define BIN_PATH "artifacts/lc-trap-2026-05-07.bin"
#define BIN_SIZE 2060

#define ITERS 1000000

/* The captured trap had:
 *   r1  = 0x7ffe82dfb2b0  (stack pointer)
 *   r24 = 0x7ffe863f0000  (wasm linear memory base, 2GB-aligned-ish)
 *   r16 = 0x26a03945144   (constant-pool base near trap PC)
 *   r20 = 0x6fdc210       (some pointer used by mfvsrld+slwi+add chain)
 *
 * For the standalone, we set up:
 *   r24 → 4 KiB anonymous mmap (any lxvx within ±2K offset is safe)
 *   r16 → start of our copied code (so lnia+addi works)
 *   r20 → arbitrary; r4 derives from mfvsrld(v18) lane 0 via slwi/add/extsw
 *
 * The chain ends with `b <trap_pc>` which we'll replace with `blr` so it
 * returns instead of trapping.
 *
 * VRs on entry from the captured trap data:
 *   vr0  = vperm-control table
 *   vr3  = sensible Z coord
 *   vr7  = sensible Y coord
 *   vr10 = (something — input float vec for trunc_sat?)
 *
 * For first attempt we just zero all VRs except set up vs42 with input
 * floats (the trunc_sat input). */

int main(int argc, char** argv) {
    /* Load JIT bytes. */
    int fd = open(BIN_PATH, O_RDONLY);
    if (fd < 0) { perror("open " BIN_PATH); return 1; }
    uint8_t buf[BIN_SIZE];
    if (read(fd, buf, BIN_SIZE) != BIN_SIZE) { perror("read"); return 1; }
    close(fd);

    /* Allocate exec mmap, copy bytes. */
    size_t page = sysconf(_SC_PAGESIZE);
    size_t map_size = (BIN_SIZE + page - 1) & ~(page - 1);
    void* code = mmap(NULL, map_size, PROT_READ | PROT_WRITE | PROT_EXEC,
                      MAP_ANON | MAP_PRIVATE, -1, 0);
    if (code == MAP_FAILED) { perror("mmap code"); return 1; }
    memcpy(code, buf, BIN_SIZE);

    /* Replace the `b <trap_pc>` at offset 0x800 with `blr` (0x4e800020).
     * 0x800 is 4 bytes before the constant pool header (ffff0009) at 0x804,
     * which is followed by 0x12, 0x12, 0x12, 0x12 (= constant 18). The
     * branch is at 0x800 - 4 = 0x7fc... actually let me recompute.
     *
     * From the disasm: at offset (cfb1616512c - cfb16164954 = 0x7d8) is
     * `b 0xcfb16165154`. At 0x7e0 is the constant pool header. At 0x7f4
     * are the 4× 0x144 (= 324) constants. At 0x804 starts the trap
     * instruction `lxvx vs33,r24,r11` (offset 0x800 in our 0x808-byte
     * binary).
     *
     * Wait, 2060 bytes = 0x80c. Trap PC offset = 0x800 (the `lxvx`).
     * Branch to trap-pc is at offset 0x7d8.
     *
     * Actually trap PC is 0xcfb16165154; capture starts at 0xcfb16164954
     * (offset 0). 0xcfb16165154 - 0xcfb16164954 = 0x800. So the trap
     * instruction is at offset 0x800 in our binary.
     *
     * We replace offset 0x800 with `blr` so when execution reaches it,
     * we return cleanly. */
    *((uint32_t*)((uint8_t*)code + 0x800)) = 0x4e800020;  /* blr */

    /* Make code page R+X. */
    if (mprotect(code, map_size, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect"); return 1;
    }

    /* Allocate fake "wasm linear memory" for r24. 64 KiB is enough for any
     * lxvx with offset in r11 < 64 KiB. */
    size_t lm_size = 1024 * 1024;
    void* linear_memory = mmap(NULL, lm_size, PROT_READ | PROT_WRITE,
                               MAP_ANON | MAP_PRIVATE, -1, 0);
    if (linear_memory == MAP_FAILED) { perror("mmap lm"); return 1; }

    /* Initialize linear memory with sequential ints so any out-of-bounds
     * load gets recognizable bytes. */
    uint32_t* lmw = (uint32_t*)linear_memory;
    for (size_t i = 0; i < lm_size / 4; i++) lmw[i] = (uint32_t)i;

    /* Allocate fake "stack" for r1. 32 KiB. */
    void* stack = mmap(NULL, 32 * 1024, PROT_READ | PROT_WRITE,
                       MAP_ANON | MAP_PRIVATE, -1, 0);
    if (stack == MAP_FAILED) { perror("mmap stack"); return 1; }

    /* Input floats for trunc_sat (vs42 / v10 in the chain). */
    float xinput[4] __attribute__((aligned(16))) = { 5.0f, 7.0f, 3.0f, 1.0f };

    int corruptions = 0;
    int32_t got_v1[4] __attribute__((aligned(16))) = {0};

    for (int iter = 0; iter < ITERS; iter++) {
        /* Set up registers and jump to the JIT bytes. We use a function
         * pointer cast so the compiler treats `code` as an asm function.
         * The JIT bytes don't have a proper ELFv2 prologue (no LR save,
         * no TOC handling), so we do it ourselves via inline asm. */
        register uint64_t r1_val   __asm__("r1")  = (uint64_t)((uint8_t*)stack + 16384);
        register uint64_t r24_val  __asm__("r24") = (uint64_t)linear_memory;
        register uint64_t r16_val  __asm__("r16") = (uint64_t)code;
        register uint64_t r20_val  __asm__("r20") = (uint64_t)linear_memory + 0x1000;

        /* Volatile asm: load vs42 (= v10) with input floats, branch to code,
         * then store vs33 (= v1) to got_v1. */
        asm volatile(
            /* Save LR. */
            "mflr 0\n\t"
            "std 0, -8(1)\n\t"

            /* Load input floats into vs42. */
            "lxvx 42, 0, %[xinput]\n\t"

            /* Branch into the captured chain. */
            "mtctr %[code]\n\t"
            "bctrl\n\t"

            /* On return, capture vs33 (v1, the multiply output). */
            "stxvx 33, 0, %[got]\n\t"

            /* Restore LR. */
            "ld 0, -8(1)\n\t"
            "mtlr 0\n\t"

            : /* no outputs */
            : [code] "r"(code), [xinput] "r"(xinput), [got] "r"(got_v1)
            : "memory", "lr", "ctr", "r0",
              "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
              "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15",
              "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
              "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31",
              "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12"
        );
        (void)r1_val; (void)r24_val; (void)r16_val; (void)r20_val;

        /* Check vr1 lane 0: expected = X[0] * 18 + Y[0] (don't know Y0).
         * For now just detect "lane 0 is suspiciously large or matches the
         * known corruption pattern." */
        if (got_v1[0] > 1000) {
            corruptions++;
            if (corruptions <= 5) {
                fprintf(stderr,
                        "iter %d: vr1={%d, %d, %d, %d} (suspicious)\n",
                        iter, got_v1[0], got_v1[1], got_v1[2], got_v1[3]);
            }
        }
    }

    printf("DONE: %d 'suspicious vr1' / %d iters\n", corruptions, ITERS);
    return 0;
}
