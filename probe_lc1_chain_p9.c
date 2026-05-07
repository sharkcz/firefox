/*
 * probe_lc1_chain_p9.c
 *
 * Standalone PPC9 reproducer for the lc.wasm Ion miscompile chain.
 * Replays the pattern: trunc_sat output written to VR, ~300 VSU ops
 * later that VR is read by vmuluwm. Tests whether the corruption
 * reproduces outside Firefox/wasm/JIT.
 *
 * Build:  gcc -O2 -mcpu=power9 -o probe_lc1_chain_p9 probe_lc1_chain_p9.c
 * Run:    ./probe_lc1_chain_p9
 *
 * Lifetime: transient. Delete with the rest of [lc1-*] when fixed.
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* Inputs that match the lc.wasm pattern: small float values that
 * trunc_sat to small ints (X coord in [0..17]). */
static float xinput[4]  __attribute__((aligned(16))) = { 5.0f, 7.0f, 3.0f, 1.0f };

/* The expected trunc_sat output (i32x4) for xinput, after NaN mask. */
static const int32_t xexpect[4] = { 5, 7, 3, 1 };

/* NaN mask all-ones (since none of xinput is NaN). */
static const int32_t allones[4] __attribute__((aligned(16))) = { -1, -1, -1, -1 };

/* Constants 18 and 324 used in the multiply chain. */
static const int32_t c18[4]  __attribute__((aligned(16))) = { 18, 18, 18, 18 };
static const int32_t c324[4] __attribute__((aligned(16))) = { 324, 324, 324, 324 };

/* Padding/dummy float vectors for the filler VSU ops. */
static float dummy0[4] __attribute__((aligned(16))) = { 1.0f, 2.0f, 3.0f, 4.0f };
static float dummy1[4] __attribute__((aligned(16))) = { 5.0f, 6.0f, 7.0f, 8.0f };

#define ITERS 10000000

int main(void) {
    int corruptions = 0;
    int32_t got[4] __attribute__((aligned(16))) = {0};

    for (int iter = 0; iter < ITERS; iter++) {
        asm volatile(
            /* Load NaN mask (all-ones) into vs32 (= v0 / ScratchSimd128). */
            "lxvx 32, 0, %[allones]\n\t"

            /* Load xinput into vs42 (= v10). */
            "lxvx 42, 0, %[xinput]\n\t"

            /* trunc_sat: vs33 = trunc_sat(vs42); xxland with NaN mask. */
            "xvcvspsxws 33, 42\n\t"
            "xxland 33, 33, 32\n\t"

            /* ~300 instructions of "filler" VSU work that doesn't touch vs33.
             * We use vs34..vs50 and pure VSU ops (xvaddsp, xvmulsp, xvsubsp)
             * to mimic the dependency-chain pressure of the lc.wasm chain. */
            "lxvx 34, 0, %[dummy0]\n\t"
            "lxvx 35, 0, %[dummy1]\n\t"

            /* 100 of `xvaddsp` chain on vs34/vs35 → keeps VSU busy. */
            ".rept 100\n\t"
            "xvaddsp 36, 34, 35\n\t"
            "xvmulsp 37, 36, 34\n\t"
            "xvsubsp 38, 37, 35\n\t"
            "\n\t.endr\n\t"

            /* Load constant 18 into vs34 (= v2). */
            "lxvx 34, 0, %[c18]\n\t"

            /* The trapping multiply pattern: v1 = v1 * v2.
             * vmuluwm uses VR field (5 bits), so v1 = VR1 = VSR33 ✓. */
            "vmuluwm 1, 1, 2\n\t"

            /* Store vs33 (= v1, post-multiply) to memory for verification. */
            "stxvx 33, 0, %[got]\n\t"

            : /* no outputs */
            : [allones] "r"(allones), [xinput] "r"(xinput),
              [dummy0]  "r"(dummy0),  [dummy1] "r"(dummy1),
              [c18]     "r"(c18),     [got]    "r"(got)
            : "memory",
              "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
              "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15",
              "v16", "v17", "v18", "v19"
        );

        /* Expected: got[i] = xexpect[i] * 18. */
        int wrong = 0;
        for (int i = 0; i < 4; i++) {
            int32_t expect = xexpect[i] * 18;
            if (got[i] != expect) wrong = 1;
        }
        if (wrong) {
            corruptions++;
            if (corruptions <= 5) {
                fprintf(stderr,
                        "iter %d: got={%d, %d, %d, %d}, "
                        "expected={%d, %d, %d, %d}\n",
                        iter, got[0], got[1], got[2], got[3],
                        xexpect[0]*18, xexpect[1]*18,
                        xexpect[2]*18, xexpect[3]*18);
            }
        }
    }

    printf("DONE: %d corruptions / %d iters (%.4f%%)\n",
           corruptions, ITERS, 100.0 * corruptions / ITERS);
    return corruptions > 0 ? 1 : 0;
}
