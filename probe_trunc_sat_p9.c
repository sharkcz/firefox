// Probe for the lc.wasm Ion miscompile (PLAN.md Truly open #5).
//
// Hypothesis: PPC9's `xvcvspsxws` + NaN-mask `xxland` sequence (Firefox's
// `truncSatFloat32x4ToInt32x4` impl in MacroAssembler-ppc64-inl.h:4985)
// produces wrong per-lane results for some mix of subnormal/normal/NaN
// f32 inputs that the wasm spec says should clamp to 0 or saturate.
//
// Build (on the P9 box):
//   gcc -mcpu=power9 -O2 -Wall probe_trunc_sat_p9.c -o probe_trunc_sat_p9
// Run:
//   ./probe_trunc_sat_p9
//
// Each test prints input lanes, observed output, expected output, and PASS/FAIL.
// Discrepancy on real silicon is the bug.
//
// Lifetime: transient. Delete when the lc.wasm Ion miscompile is fixed.

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

typedef union {
  float    f[4];
  uint32_t u[4];
  int32_t  s[4];
} v128_t;

// Mirror of MacroAssembler::truncSatFloat32x4ToInt32x4:
//   xvcmpeqsp scratch, src, src   ; ~0 for non-NaN, 0 for NaN
//   xvcvspsxws dest,    src       ; convert with saturation; NaN -> INT32_MIN per ISA
//   xxland     dest,    dest, scratch  ; zero NaN lanes
//
// Run via inline asm.
static void wasm_trunc_sat(const v128_t *in, v128_t *out) {
  v128_t local_in = *in;
  v128_t local_out;
  asm volatile(
      "lxvx     %x[v0], 0, %[pi]\n\t"
      "xvcmpeqsp %x[vmsk], %x[v0], %x[v0]\n\t"
      "xvcvspsxws %x[vres], %x[v0]\n\t"
      "xxland   %x[vres], %x[vres], %x[vmsk]\n\t"
      "stxvx    %x[vres], 0, %[po]\n\t"
      : [vres] "=&wa"(local_out), [v0] "=&wa"(local_in), [vmsk] "=&wa"(local_in)
      : [pi] "r"(&local_in), [po] "r"(&local_out)
      : "memory");
  *out = local_out;
}

// Reference implementation per wasm spec:
//   trunc_sat_f32x4_s(NaN)        -> 0
//   trunc_sat_f32x4_s(+inf or x > INT32_MAX) -> INT32_MAX
//   trunc_sat_f32x4_s(-inf or x < INT32_MIN) -> INT32_MIN
//   otherwise                                -> trunc(x)
static int32_t spec_trunc_sat(float f) {
  if (isnan(f)) return 0;
  if (f >=  2147483648.0f) return INT32_MAX;
  if (f <  -2147483648.0f) return INT32_MIN;
  return (int32_t)f;  // C truncates toward zero
}

// Mirror of MacroAssembler::pseudoMaxFloat32x4 (3-arg form) followed by
// pseudoMinFloat32x4 followed by truncSatFloat32x4ToInt32x4 -- the full
// X-coord clamp+convert chain that lc.wasm uses.
//   pmax(lhs, rhs):  scratch = (rhs > lhs); dest = sel(lhs, rhs, scratch)
//   pmin(lhs, rhs):  scratch = (lhs > rhs); dest = sel(lhs, rhs, scratch)
//   trunc_sat: as above
static void wasm_pmax_pmin_truncsat(const v128_t *x, const v128_t *lo,
                                    const v128_t *hi, v128_t *out) {
  v128_t local_x = *x, local_lo = *lo, local_hi = *hi;
  v128_t local_out;
  asm volatile(
      "lxvx     %x[vx],  0, %[px]\n\t"
      "lxvx     %x[vlo], 0, %[plo]\n\t"
      "lxvx     %x[vhi], 0, %[phi]\n\t"
      // pmax(x, lo) -> vx
      "xvcmpgtsp %x[vmsk], %x[vlo], %x[vx]\n\t"
      "xxsel    %x[vx], %x[vx], %x[vlo], %x[vmsk]\n\t"
      // pmin(vx, hi) -> vx
      "xvcmpgtsp %x[vmsk], %x[vx], %x[vhi]\n\t"
      "xxsel    %x[vx], %x[vx], %x[vhi], %x[vmsk]\n\t"
      // trunc_sat(vx)
      "xvcmpeqsp %x[vmsk], %x[vx], %x[vx]\n\t"
      "xvcvspsxws %x[vres], %x[vx]\n\t"
      "xxland   %x[vres], %x[vres], %x[vmsk]\n\t"
      "stxvx    %x[vres], 0, %[po]\n\t"
      : [vres] "=&wa"(local_out), [vx] "=&wa"(local_x),
        [vlo] "=&wa"(local_lo), [vhi] "=&wa"(local_hi), [vmsk] "=&wa"(local_x)
      : [px] "r"(&local_x), [plo] "r"(&local_lo), [phi] "r"(&local_hi),
        [po] "r"(&local_out)
      : "memory");
  *out = local_out;
}

static int g_pass, g_fail;

static void run_test(const char *label, v128_t in) {
  v128_t got;
  v128_t expected;
  wasm_trunc_sat(&in, &got);
  for (int i = 0; i < 4; i++) {
    expected.s[i] = spec_trunc_sat(in.f[i]);
  }
  int ok = memcmp(&got, &expected, sizeof(v128_t)) == 0;
  printf("[%s] %s\n", ok ? "PASS" : "FAIL", label);
  printf("    in    = {%g, %g, %g, %g}\n", in.f[0], in.f[1], in.f[2], in.f[3]);
  printf("    in.u  = {0x%08x, 0x%08x, 0x%08x, 0x%08x}\n",
         in.u[0], in.u[1], in.u[2], in.u[3]);
  printf("    got   = {%d, %d, %d, %d}\n", got.s[0], got.s[1], got.s[2], got.s[3]);
  printf("    expect= {%d, %d, %d, %d}\n",
         expected.s[0], expected.s[1], expected.s[2], expected.s[3]);
  if (ok) g_pass++;
  else    g_fail++;
}

#define V(a,b,c,d)   ((v128_t){.f={(a),(b),(c),(d)}})
#define VU(a,b,c,d)  ((v128_t){.u={(a),(b),(c),(d)}})

int main(void) {
  printf("PPC9 trunc_sat_f32x4_s probe\n");
  printf("=============================\n");

  // Sanity tests.
  run_test("all zeros",                V(0.0f, 0.0f, 0.0f, 0.0f));
  run_test("small positive normals",   V(1.5f, 2.5f, 3.5f, 4.5f));
  run_test("small negative normals",   V(-1.5f, -2.5f, -3.5f, -4.5f));
  run_test("near-edge ints",           V(17.0f, 0.0f, 1.0f, 16.999f));

  // Special values per wasm spec.
  run_test("all NaN (qNaN)",           VU(0x7fc00000, 0x7fc00000, 0x7fc00000, 0x7fc00000));
  run_test("mixed NaN + normal",       VU(0x7fc00000, 0x40400000 /*3.0f*/,
                                          0xffc00000 /*-NaN*/, 0x3f800000 /*1.0f*/));
  run_test("+inf, -inf, max, min",     VU(0x7f800000 /*+inf*/, 0xff800000 /*-inf*/,
                                          0x4f000000 /*2^31*/, 0xcf000001 /*<INT32_MIN*/));

  // Subnormal lanes (the userscript captured these at trap time).
  run_test("all subnormals (~5e-35)",  VU(0x00007e10, 0x00007e10, 0x00009620, 0x00009620));
  run_test("the actual replay seed",   VU(0x00007e10 /*4.547e-35*/,
                                          0x00007e10 /*4.547e-35*/,
                                          0x00007e11 /*4.547e-35 (hi-bit)*/,
                                          0x00009620 /*5.427e-35*/));

  // Mixed subnormal + normal + NaN — the suspect pattern from lc.wasm.
  run_test("subn + normal + NaN + 0",  VU(0x00007e10 /*subn ~5e-35*/,
                                          0x40000000 /*2.0f*/,
                                          0x7fc00000 /*NaN*/,
                                          0x00000000 /*0*/));

  // Replay-seed: clamping to a 18-grid index range (pmax(0)+pmin(17)).
  // If the trap-captured vr1 lane 0 = 0xEE000000 came out of trunc_sat,
  // the input was an unclamped huge negative — i.e., pmax/pmin failed.
  // Test: NaN pmin with finite — should be NaN, then trunc_sat -> 0.
  run_test("post-pmin-with-NaN",       VU(0x7fc00000 /*NaN*/, 0x41880000 /*17.0f*/,
                                          0x40000000 /*2.0f*/, 0x40400000 /*3.0f*/));

  // Pattern matching the trap-captured vr1 lane 0 reverse-engineered:
  // vr1 lane 0 = 0xEE000000 = 3992977408 (signed -301989888 ish).
  // If this came from trunc_sat of an unclamped huge negative float,
  // input would be float ~-1e29, e.g., 0xEE000000 reinterpreted as
  // float = -2^93 ≈ -9.9e27.
  run_test("EE000000-reinterpret",     VU(0xEE000000, 0xEE000000, 0xEE000000, 0xEE000000));

  printf("\n--- Full pmax+pmin+trunc_sat chain (lc.wasm X-coord clamp) ---\n");

  // Wasm pmax/pmin spec:
  //   pmax(x, y) = (x < y) ? y : x  -- "if x is less, return y; else x"
  //   pmin(x, y) = (y < x) ? y : x  -- "if y is less, return y; else x"
  // For NaN: NaN-comparisons are unordered, so xvcmpgtsp returns 0,
  // and xxsel selects the FIRST argument. So pmax(NaN, x) = NaN and
  // pmax(x, NaN) = x. Wasm spec actually says NaN-propagating, so
  // pmax(x, NaN) should be NaN per spec — but PPC's xvcmpgtsp+xxsel
  // implementation gives x. THIS is a candidate bug worth flagging.
  v128_t lo  = V(0.0f, 0.0f, 0.0f, 0.0f);     // lower clamp
  v128_t hi  = V(17.0f, 17.0f, 17.0f, 17.0f); // upper clamp (grid edge)
  v128_t got, expected;

  // Test: float position values like the userscript captured.
  v128_t in_subn  = VU(0x00007e10, 0x00007e10, 0x00007e11, 0x00009620);
  wasm_pmax_pmin_truncsat(&in_subn, &lo, &hi, &got);
  printf("[?] subnormal-replay-seed clamped to [0,17] then trunc_sat:\n");
  printf("    got = {%d, %d, %d, %d}  (expected: all zeros)\n",
         got.s[0], got.s[1], got.s[2], got.s[3]);

  // Test: NaN inputs (unclamped potential).
  v128_t in_nan = VU(0x7fc00000, 0x40400000 /*3.0*/, 0xffc00000, 0x40000000 /*2.0*/);
  wasm_pmax_pmin_truncsat(&in_nan, &lo, &hi, &got);
  printf("[?] NaN+normal mix clamped+truncsat:\n");
  printf("    in (float):  {NaN, 3.0, -NaN, 2.0}\n");
  printf("    got = {%d, %d, %d, %d}  (wasm spec: NaN→0; lanes 1,3 = 3,2)\n",
         got.s[0], got.s[1], got.s[2], got.s[3]);

  // Test: VERY huge positive inputs that pmax wouldn't reject (since x > lo).
  v128_t in_huge = V(1e30f, 17.0f, -1e30f, 5.0f);
  wasm_pmax_pmin_truncsat(&in_huge, &lo, &hi, &got);
  printf("[?] huge-positive/huge-negative clamped+truncsat:\n");
  printf("    in (float):  {1e30, 17.0, -1e30, 5.0}\n");
  printf("    got = {%d, %d, %d, %d}  (expected: {17, 17, 0, 5} — clamped to [0,17])\n",
         got.s[0], got.s[1], got.s[2], got.s[3]);

  // Test: lc1's actual particle-position scenario approximation.
  // If a particle position is near a denormal/zero/NaN edge, the X-coord
  // computation might produce these values pre-clamp.
  v128_t in_lc1_like = VU(
      0xC00000FF /*-very_neg*/,
      0x00007E10 /*subn*/,
      0x40000005 /*denorm-like*/,
      0x40880000 /*4.25*/);
  wasm_pmax_pmin_truncsat(&in_lc1_like, &lo, &hi, &got);
  printf("[?] lc1-like mixed:\n");
  printf("    in.u = {0x%08x, 0x%08x, 0x%08x, 0x%08x}\n",
         in_lc1_like.u[0], in_lc1_like.u[1], in_lc1_like.u[2], in_lc1_like.u[3]);
  printf("    got = {%d, %d, %d, %d}\n",
         got.s[0], got.s[1], got.s[2], got.s[3]);

  printf("\n=============================\n");
  printf("trunc_sat-only results: %d PASS, %d FAIL\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
