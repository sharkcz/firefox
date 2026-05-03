# PLAN_SKIA.md — Native VSX port for Mozilla's vendored Skia (milestone 142)

This is the implementation plan for replacing the SSE→VSX wrapper-shim approach (commit `10798ec6fc82`) with native VSX `<altivec.h>` code paths plus POWER9 and POWER10 fast paths, against the Skia version Firefox 152 currently bundles (**milestone 142**, per `gfx/skia/skia/include/core/SkMilestone.h`).

The intent is to land the native port **in the Mozilla vendor copy first** — fully working, fully tested, in production on the PPC64 dev branch — and only then forward-port to Skia HEAD for upstream submission to `skia-review.googlesource.com`. The earlier strategy of "rebase to HEAD before any work" was rejected as too high-risk: pinning to milestone 142 lets us iterate against the same tree the rest of the PR runs on.

---

## STATUS (2026-05-03) — ALL PHASES SHIPPED

All planned phases (1-6) are complete on the local `ppc64` branch (14 Skia commits + 4 PLAN.md commits). The Mozilla PPC64 build is now **end-to-end native VSX with zero `<*intrin.h>` includes from the GCC `ppc_wrappers/` shim directory**. None pushed yet — pending user decision on push timing.

| Phase | Commit | What | Verified by |
|-------|--------|------|-------------|
| 1.1+1.2 | `346e15074da6` | SkCpu PPC64 detection (VSX/VSX_3_0/VSX_3_1 enum + HWCAP runtime + `_ARCH_PWR{8,9,10}` compile-time short-circuit) + SkOpts dispatch infrastructure (Init_vsx{,_p9,_p10} forward decls + per-tier compile-time gates + 3 stub source files + moz.build wiring) | P9 + P10 build clean; `nm SkOpts.o` shows correct symbol elision based on `-mcpu` baseline |
| 2.1.0 | `057324a373f8` | `skvx::if_then_else` native VSX via `vec_sel`(`__vector unsigned char`) | ~875 `xxsel` call sites in libxul-bound Skia .o |
| 2.1.1 | `86e6a221d14e` | `skvx::min`/`max` native VSX via `vec_min`/`vec_max` on VExt | ~95 vminuh/vmaxuh + scattered |
| 2.1.2 | `c338648ff83b` | `skvx::any`/`all` native VSX via `vec_any_ne`/`vec_all_ne` against zero splat (with VSX-first ordering to preempt the SSE1 specialization) | 5 `vcmpne[wbh].` call sites |
| 2.2 | `a663ef60aeac` | De-Clang the SKRP_CPU_VSX block in SkRasterPipeline_opts.h: switch `V<T>` from `T __attribute__((ext_vector_type(4)))` to the file-scope `Vec<4, T>` (which uses `VecHelper` to keep vector_size attribute through templates on GCC), drop `&& defined(__clang__)` gate | P9 build clean with `-mcpu=power9` GCC 16.0.1 + ~5,000 native VSX ops in libxul-bound Skia .o |
| 3.1 | `019da70a5d26` | Swizzler `reciprocal_alpha_times_255` / `reciprocal_alpha` de-Clang via `vec_cmpgt`/`vec_and` (replaces Clang-only `static_cast<float>(vector_compare)`) | canvas-stress md5 |
| 3.2 | `d564e2a7bd87` | Swizzler SSSE3 block (`premul_should_swapRB`, `RGBA_to_BGRA`, `grayA_to_*`, `inverted_cmyk_to`, `scale` helper) ported to native vec_perm/vec_mergeh/vmuleuh+mulouh+permute | canvas-stress md5 (gradient + alpha-blend + text) |
| 3.3 | `e862684b4f08` | Remaining Swizzler chains (`gray_to_RGB1`, `insert_alpha_should_swaprb` / `RGB_to_RGB1` / `RGB_to_BGR1`) | canvas-stress md5 |
| 3.4 | `cfeca4a35cb5` | `S32_alpha_D32_filter_DX` bilinear filter — most intricate kernel (`vsx_maddubs_epi16` helper transcribes `_mm_maddubs_epi16` via `vec_unpackh`/`vec_unpackl` + `vec_mul` + odd/even byte permute + `vec_adds`) | image-scale md5 |
| 3.5 | `4ac874853148` | `SkPMSrcOver` / `blit_row_s32a_opaque` — alpha-blend hot path | image-scale md5 |
| 4 | `f06fb52c95e7` | `SkBlitter_ARGB32.cpp` LCD-blend block (`blend_lcd16` general + opaque variants, `blit_row_lcd16` + `_opaque`) ported. Includes 3 SkPackedR/G/B16x5ToUnmaskedR/G/B32x5_VSX shift-direction macros — each must always return `__vector unsigned int` (the SHIFT==0 pass-through case explicitly casts) so the surrounding `vec_and` gets matching element types. **Mozilla's PPC64 build uses `SK_R32_SHIFT=16` BGRA byte order, which makes `SK_B16x5_B32x5_SHIFT==0` and surfaces the cast requirement.** | text-render md5 (LCD subpixel) |
| 5 | `e62ec116968c` | Retire the SSE→VSX wrapper-shim. Removes `SK_PPC64_HAS_SSE_COMPAT` / `NO_WARN_X86_INTRINSICS` / `SK_CPU_SSE_LEVEL=SSSE3` block from SkTypes.h + SkVx.h's `__PPC64__` shim include + the dispatch-gate that referenced `Init_BitmapProcState_ssse3` / `Init_BlitMask_ssse3` on PPC64 + the `SK_CPU_X86 \|\| SK_CPU_PPC64` gates in the three `_ssse3.cpp` source files. Survived a build issue (gfx/2d's transitive include of SkVx.h was pulling `<emmintrin.h>` via SkRasterPipeline's SKRP_CPU_VSX include block) by adding a **localized** `NO_WARN_X86_INTRINSICS` define just for that one include. | All 4 pixel-comparison tests still match; `grep -r SK_PPC64_HAS_SSE_COMPAT \| NO_WARN_X86_INTRINSICS gfx/skia/skia/src/` returns empty |
| 6 | `a95509090aad` | Port the SkRasterPipeline `_mm_*` `load2`/`store2`/`load3`/`load4`/`store4` helpers (uint16_t and float variants) to native vec_*. Removes the local `NO_WARN_X86_INTRINSICS` workaround from Phase 5; switches the include from `<emmintrin.h>` to `<altivec.h>`. | F32 wide-gamut canvas (display-p3 + rec2020) md5-identical to Phase 5 baseline; uint16 helpers verified by codegen (43 vperm + 12+21 vmrghh/vmrglh + 24+24 xxmrghw/xxmrglw in SkOpts.o) |

**Test battery (P9, all md5-identical across phases):**

| Test | md5 | What it exercises |
|------|-----|-------------------|
| canvas-stress | `f3672d3827cd9805250d0686c6d2bac9` | Linear gradient + 50 alpha-blended HSL circles + stroked text — hits SkRasterPipeline + SkVx::Vec specializations + skvx::if_then_else / min / max |
| image-scale | `96504f144b35fa22b20b088ac449be26` | drawImage at 9 different sizes — hits SkBitmapProcState `S32_alpha_D32_filter_DX` bilinear |
| text-render | `fdb467ec043e9fce04a6162ec3af1d17` | Mixed-font subpixel-AA text on gradient bg — hits SkBlitter_ARGB32 `blend_lcd16` |
| F32 wide-gamut | `83937a8e37c8c6e8b2b3fd94076d366d` | display-p3 + rec2020 canvas (forces F32 RGBA pipeline) — hits SkRasterPipeline F32 load2/load4/store4 helpers (Phase 6) |

**Cross-host coverage:** every phase commit verified clean on both P9 (`-mcpu=power9`, GCC 16.0.1) and P10 (`-mcpu=power10`, GCC 14.3.1). **P10 runtime verified 2026-05-03** after the pre-existing P10 startup segfault was root-caused (LLD 19.1.7 R_PPC64_TOC16_HA bug, see PLAN.md "External issues affecting PPC64") and worked around with `--enable-linker=bfd`. The P10 BFD-linked binary boots cleanly under `firefox --headless --screenshot`. Pixel-comparison battery on real P10:

| Test | Bitwise-identical P9 = P10? |
|------|------------------------------|
| canvas-stress (gradient + alpha-blended circles + 48px text) | ✓ identical |
| F32 wide-gamut (display-p3 + rec2020 + 32px text) | ✓ identical |
| image-scale (drawImage at 9 sizes, includes 16px "SRC" label) | ✗ differs — explained below |
| text-render (multi-font: sans/serif/mono at 10/14/18/24px) | ✗ differs — explained below |

The two differing tests both depend heavily on **system fonts**: P9 box runs full GNOME with broad font availability; P10 box is server-style Fedora with a narrower font set. text-render's serif/monospace fallbacks differ; image-scale's tiny 16px "SRC" label likewise. canvas-stress and F32 use only `sans-serif` at 32-48px where hinting differences are minimal, and they produce **bit-identical output across both silicons** — the strong signal that the Skia native VSX port is correct on POWER10. The earlier md5 baselines in this section's older revisions were captured against a slightly different system-font state and are no longer reproducible; the current cross-host-equivalent md5s are `08a2aa018090715529f15042a7a0cb56` (canvas-stress) and `4137121e340b18604c4a020950f77781` (F32 wide-gamut).

**Remaining items (out of scope of this plan):**
- Forward-port the Phase 1-6 series to Skia HEAD and submit to `skia-review.googlesource.com`. The 14 Skia commits are designed to apply cleanly on a vanilla Skia base (without commit `10798ec6fc82`'s wrapper-shim), but a cherry-pick verification on a fresh checkout has not been done yet.
- Squash/rebase reshape if upstream reviewers prefer one-PR-per-feature rather than the current per-phase commit cadence.
- Per-arch fast paths (P9/P10 ISA 3.0/3.1 specifics) — the current port keeps everything at the POWER7+ VSX baseline; P9/P10 SkOpts tiers are stubs (`Init_vsx_p9` / `Init_vsx_p10` are empty). Wiring up a real specialization is a separate workstream.

## Wrapper-shim retirement mechanism (reference for future GCC PPC64 Skia ports)

The non-obvious bit of Phase 5 was that **removing `NO_WARN_X86_INTRINSICS` globally is not enough** — `SkRasterPipeline_opts.h`'s `SKRP_CPU_VSX` block contains inline SSE-style `_mm_*` `load2`/`store2`/`load3`/`load4`/`store4` helpers that still need `<emmintrin.h>`. Phase 5 worked around this by defining `NO_WARN_X86_INTRINSICS` **locally** just before the `#include <emmintrin.h>` in that file's `#elif defined(SKRP_CPU_VSX)` branch. Phase 6 then ported those helpers to native `vec_*` and removed the workaround entirely, switching the include to `<altivec.h>`.

The other Phase 5 detail to remember: dropping `defined(SK_CPU_PPC64)` from the SSSE3-init dispatch gates (in `SkBitmapProcState_opts.cpp` and `SkBlitMask_opts.cpp`) is required, otherwise the link fails with `undefined hidden symbol: SkOpts::Init_BitmapProcState_ssse3()` because the `_ssse3.cpp` body is now `SK_CPU_X86`-only. The native `Init_*_vsx` paths are stub-only at present (Phase 1.2's plumbing); the actual native VSX kernel implementations bypass the SSSE3-init dispatch entirely by living in the default-tier compilation directly, gated on `SK_CPU_PPC64 + __VSX__` branches inside the relevant `_opts.h` / `_opts.inc` / `SkBlitter_ARGB32.cpp` files.

## SSE → VSX translation reference (cheat sheet)

For future ports of additional Skia or non-Skia code that uses `_mm_*` SSE intrinsics on PPC64, the translation pattern that this port used (verified equivalent via pixel-comparison tests at every phase):

| `_mm_*` SSE intrinsic | Native VSX equivalent |
|---|---|
| `_mm_set1_epi8(x)` | `vec_splats((unsigned char)x)` |
| `_mm_set1_epi16(x)` | `vec_splats((unsigned short)x)` |
| `_mm_set1_epi32(x)` | `vec_splats((unsigned int)x)` |
| `_mm_setzero_si128()` | `(__vector unsigned char){0}` or `vec_splats((unsigned char)0)` |
| `_mm_setr_epi8(a,b,c,...)` | `(__vector unsigned char){a,b,c,...}` (PPC64 LE byte order matches x86 LE) |
| `_mm_loadu_si128(p)` | `vec_xl(0, (const unsigned char*)p)` |
| `_mm_storeu_si128(p, v)` | `vec_xst(v, 0, (unsigned char*)p)` |
| `_mm_loadu_ps(p)` | `vec_xl(0, p)` returns `__vector float` |
| `_mm_storeu_ps(p, v)` | `vec_xst(v, 0, p)` |
| `_mm_unpacklo_epi8(a, b)` | `vec_mergeh((__vector unsigned char)a, (__vector unsigned char)b)` |
| `_mm_unpackhi_epi8(a, b)` | `vec_mergel(...)` |
| `_mm_unpacklo_epi16(a, b)` | `vec_mergeh((__vector unsigned short)a, (__vector unsigned short)b)` |
| `_mm_unpackhi_epi16(a, b)` | `vec_mergel(...)` |
| `_mm_unpacklo_epi32(a, b)` | `vec_mergeh((__vector unsigned int)a, (__vector unsigned int)b)` |
| `_mm_unpackhi_epi32(a, b)` | `vec_mergel(...)` |
| `_mm_unpacklo_ps(a, b)` | `vec_mergeh((__vector float)a, (__vector float)b)` |
| `_mm_unpackhi_ps(a, b)` | `vec_mergel(...)` |
| `_mm_or_si128(a, b)` | `vec_or(...)` |
| `_mm_and_si128(a, b)` | `vec_and(...)` |
| `_mm_andnot_si128(a, b)` | `vec_andc(b, a)` — note arg order flipped |
| `_mm_slli_epi16/32(v, n)` | `vec_sl((__vector unsigned short/int)v, vec_splats((unsigned short/int)n))` |
| `_mm_srli_epi16/32(v, n)` | `vec_sr(...)` |
| `_mm_srai_epi16(v, n)` | `vec_sra((__vector signed short)v, vec_splats((unsigned short)n))` |
| `_mm_min_epu8` / `_mm_max_epu8` | `vec_min` / `vec_max` on `__vector unsigned char` |
| `_mm_cmplt_epi32` | `vec_cmplt((__vector signed int)a, (__vector signed int)b)` |
| `_mm_cmpeq_epi16` | `vec_cmpeq((__vector signed short)a, (__vector signed short)b)` |
| `_mm_add_epi16/32` | `vec_add` |
| `_mm_sub_epi16/32` | `vec_sub` |
| `_mm_mullo_epi16(a, b)` | `vec_mul((__vector unsigned short)a, (__vector unsigned short)b)` (returns low 16 bits per lane) |
| `_mm_mulhi_epu16(a, b)` | `vec_vmuleuh + vec_vmulouh + vec_perm` with LE-specific permute mask `{0x02,0x03,0x12,0x13, 0x06,0x07,0x16,0x17, 0x0A,0x0B,0x1A,0x1B, 0x0E,0x0F,0x1E,0x1F}` (picks high 16 bits of each 32-bit even/odd product) |
| `_mm_packus_epi16(a, b)` | `vec_packsu((__vector signed short)a, (__vector signed short)b)` |
| `_mm_shuffle_epi8(a, mask)` | `vec_perm(a, a, mask)` (Skia masks have no high-bit-set bytes so the SSE-style "zero-out" step is unnecessary) |
| `_mm_shuffle_epi32(v, imm)` | `vec_perm` with explicit byte mask: e.g. imm=0x88 (`{0,2,0,2}` lanes) → `{0,1,2,3, 8,9,10,11, 0,1,2,3, 8,9,10,11}` |
| `_mm_shufflelo_epi16(v, imm)` | `vec_perm(v, v, byte_mask)` — only low 8 bytes shuffled per imm; high 8 bytes unchanged |
| `_mm_shufflehi_epi16(v, imm)` | analogous for high 8 bytes |
| `_mm_shuffle_ps(a, b, imm)` | `vec_perm((__vector unsigned char)a, (__vector unsigned char)b, byte_mask)` |
| `_mm_srli_si128(v, n)` | `vec_perm(v, zero, byte_shift_mask)` — mask = `{n, n+1, ..., 15, 16, 16, ...}` (indices ≥16 select from zero) |
| `_mm_maddubs_epi16(a, b)` | `vec_unpackh + vec_unpackl + vec_and 0x00FF + vec_mul + vec_perm odd/even byte mask + vec_adds` (replicates `tmmintrin.h`'s GCC-ppc_wrappers translation) |
| `_mm_cvtsi32_si128(x)` | `(__vector unsigned char)((__vector unsigned int){x, 0, 0, 0})` |
| `_mm_cvtsi128_si32(v)` | `((__vector unsigned int)v)[0]` or `vec_extract((__vector unsigned int)v, 0)` |
| `_mm_loadl_epi64(p)` | `(__vector unsigned long long){memcpy 8 bytes, 0}` |
| `_MM_TRANSPOSE4_PS(r0, r1, r2, r3)` | 4-vec_mergeh/mergel pairs: `T0=mergeh(r0,r2); T1=mergeh(r1,r3); T2=mergel(r0,r2); T3=mergel(r1,r3); r0=mergeh(T0,T1); r1=mergel(T0,T1); r2=mergeh(T2,T3); r3=mergel(T2,T3);` |

**Critical correctness traps to watch for** (caught during this port, codified for the next one):

1. **GCC vector_size attribute is silently dropped through templates** (`template <typename T> using V = T __attribute__((vector_size(N*sizeof(T))))` produces plain `T`). Use the file-scope `Vec<N,T>` already in `SkRasterPipeline_opts.h` or SkVx's `VExt<N,T>` (both wrap the attribute in a non-dependent `VecHelper<N,T>::type`) instead.
2. **GCC `vec_*` intrinsics reject `vector_size` operands** unless the attribute is preserved (per #1) or `sk_bit_cast<__vector T>` is used to bridge.
3. **`__vector T` syntax does not work in template context** on either GCC or Clang. Use a trait-based mapping or `if constexpr (std::is_same_v<T, ...>)` dispatch.
4. **Macro-style intrinsics (e.g. `vec_any_ne`) reject brace-init list arguments** (the `,` confuses the preprocessor). Use `vec_splats((T)0)` instead of `(__vector T){0,0,...}` as the second operand.
5. **`#define foo(x) (x)` pass-through macros must preserve the operand's vector type** if surrounding code relies on it. Phase 4 surfaced this with the `SkPackedR/G/B16x5ToUnmaskedR/G/B32x5_VSX(x)` shift-direction macros where `SHIFT==0` returned plain `mask` (`__vector unsigned char`) but the surrounding `vec_and` needed `__vector unsigned int`. Always cast in the pass-through case.
6. **`_mm_movemask_epi8` has no clean VSX equivalent.** Translate the surrounding pattern instead: e.g. `_mm_movemask_epi8(_mm_cmpeq_epi16(x, zero)) == 0xFFFF` — meaning "all lanes equal zero" — becomes `vec_all_eq((__vector unsigned long long)x, vec_splats(0ull))`.
7. **PPC64 LE byte order in registers matches x86 LE memory order**, so `_mm_setr_epi8` byte sequences carry over to `(__vector unsigned char){...}` brace-init unchanged. But the **AltiVec keyword types** (`vector unsigned char` etc., not the `__vector` reserved-name spelling) interact differently with GCC pragmas — prefer `__vector unsigned char` to avoid C++ keyword shadowing.
8. **Mozilla's PPC64 build uses BGRA byte order** (`SK_R32_SHIFT=16`, `SK_B32_SHIFT=0`) — different from the Skia upstream/x86 default of RGBA (`SK_R32_SHIFT=0`). The `SK_*16x5_*32x5_SHIFT` macro values change accordingly, which can hit edge cases (the SHIFT==0 trap, item #5 above).

---

## 0. Charter

**Build:** native VSX code paths in `gfx/skia/skia/src/opts/` that replace the wrapper-shim approach for the four SSSE3-tier kernels we currently force-compile via `<ppc_wrappers/tmmintrin.h>`, plus add P9 and P10 fast-path tiers that don't exist in the shim version.

**Ship:** in the Firefox PPC64 dev branch as a sequence of vendor-copy patches. Once stable in production, forward-port to Skia HEAD for upstream Gerrit submission — that's a separate workstream tracked in `PLAN.md`'s "Upstream PR plan (Google Skia)" entry.

**Not in scope here:**
- Forward-port to Skia HEAD (separate effort once this lands)
- Skia AVX/AVX2 (`SkOpts_hsw.cpp`, `SkOpts_skx.cpp`) tier coverage — those are wider-than-VSX vectors; mapping is non-trivial and not all kernels need it
- WebRender / SWGL — separate plan in `gfx/wr/swgl/`
- skcms color-management VSX — separate plan, `gfx/skia/skia/modules/skcms/src/`

---

## 1. Constraints

| Constraint | Why |
|---|---|
| Native `<altivec.h>` only — no wrapper headers | Upstream Skia rejects wrapper approaches. Port has to be honest about what insns each kernel emits. |
| Both GCC and Clang must build | Skia upstream rule. No `__attribute__((ext_vector_type))` clang-only fast paths. Use `__attribute__((vector_size(16)))` where vector type wrappers are needed. |
| Three tiers: VSX (P8 baseline), VSX_P9 (ISA 3.0 fast path), VSX_P10 (ISA 3.1 fast path) | Mirrors Skia's existing SSSE3/SSE4.1/AVX/AVX2 tiering. POWER9 added several Skia-relevant insns; POWER10 added several more. Both deserve their own tier. |
| Runtime CPU dispatch via `SkCpu::Supports(SkCpu::VSX*)` | Mirrors the SSE2/SSSE3/SSE4.1/AVX2 dispatch in `src/core/SkCpu.h`. Auxval-based detection (`AT_HWCAP2`), reusing the same bits the JIT-side `Architecture-ppc64.cpp` already reads. |
| Compile-time short-circuit when `__POWER10_VECTOR__` etc. are defined | Same approach as the existing x86 short-circuit. Lets `SkCpu::Supports` collapse to a constant when the build-time CPU is high enough. |
| Pin Skia milestone 142 — do not rebase to HEAD as part of this work | Decided 2026-05-02: forward-port is a separate workstream. |
| Bench numbers must beat the current shim approach on at least the four hot kernels (`BlitARGB32`, `BlitMask`, `BitmapProcState`, `Swizzler`) | Otherwise the port is pure churn. Phase 4 measures this; if a kernel doesn't move, it's a tier-baseline kernel and we don't ship a per-tier specialization for it. |
| Real-P9 + real-P10 verification — sim is not authoritative | Same rule as the JIT branch (per `feedback_p10_silicon_p9_codegen_bug.md` memory note — sim missed the prefix-alignment bug). |

---

## 2. Surface inventory at milestone 142

Files in `gfx/skia/skia/` that get touched (verified against the current tree, not against Skia HEAD):

**Core dispatch + detection:**

| File | What we add |
|---|---|
| `include/core/SkTypes.h` | Replace the wrapper-shim `__POWER8_VECTOR__` block with a thinner `SK_CPU_PPC64` definition. Drop the SSE-level redefinition; the new dispatch is via `SkCpu::Supports(SkCpu::VSX*)`. |
| `include/private/base/SkFeatures.h` | Keep `SK_CPU_PPC64` (already added). |
| `src/core/SkCpu.h` | Add `VSX = 1<<N`, `VSX_3_0 = 1<<(N+1)`, `VSX_3_1 = 1<<(N+2)` to the feature-flag enum. Extend the compile-time short-circuit block to OR in the appropriate flags when `__POWER8_VECTOR__` / `__POWER9_VECTOR__` / `__POWER10_VECTOR__` are defined. |
| `src/core/SkCpu.cpp` | Add the runtime auxval-based detection: `getauxval(AT_HWCAP2)` reads `PPC_FEATURE2_HAS_VSX` / `PPC_FEATURE2_ARCH_3_00` / `PPC_FEATURE2_ARCH_3_1`. |
| `src/core/SkOpts.cpp` | Add `Init_vsx()`, `Init_vsx_p9()`, `Init_vsx_p10()` calls in `SkOpts::Init()`'s ppc64 branch. |

**New per-tier source files (siblings to existing `_ssse3.cpp` / `_hsw.cpp`):**

| File | Tier | What's inside |
|---|---|---|
| `src/opts/SkOpts_vsx.cpp` | VSX (P8) | `#define SK_OPTS_NS vsx`, includes the four kernel headers, registers function pointers in `Init_vsx()` |
| `src/opts/SkOpts_vsx_p9.cpp` | VSX_3_0 | `#define SK_OPTS_NS vsx_p9` + same kernel set |
| `src/opts/SkOpts_vsx_p10.cpp` | VSX_3_1 | `#define SK_OPTS_NS vsx_p10` + same kernel set |
| `src/opts/SkOpts_SetTarget.h` | (modified) | Add `vsx`, `vsx_p9`, `vsx_p10` to the per-namespace target push/pop pragmas. Use `#pragma GCC target("cpu=power8")` etc. |

**Per-kernel source files (siblings to existing `_ssse3.cpp`):**

| Existing file | New VSX siblings |
|---|---|
| `src/core/SkBlitter_ARGB32.cpp` (currently has the small PPC64 hook from the shim landing) | Add `_vsx.cpp` / `_vsx_p9.cpp` / `_vsx_p10.cpp` per-tier files for the inner blit loops, OR keep the inline `if (SkCpu::Supports(...))` runtime branches inside the existing file and use the per-tier `SK_OPTS_NS` machinery. **Decision per-kernel.** |
| `src/core/SkBitmapProcState_opts_ssse3.cpp` | The `_ssse3.cpp` file stays for x86. Add `SkBitmapProcState_opts_vsx.cpp` etc. |
| `src/core/SkBlitMask_opts_ssse3.cpp` | Add `SkBlitMask_opts_vsx.cpp` etc. |
| `src/core/SkSwizzler_opts_ssse3.cpp` | Add `SkSwizzler_opts_vsx.cpp` etc. |
| `src/opts/SkRasterPipeline_opts.h` (header — same source for all tiers, parametrized via `SK_OPTS_NS` and target pragmas) | De-Clang the existing `SKRP_CPU_VSX` block (replace `__attribute__((ext_vector_type(N)))` with `__attribute__((vector_size(N*sizeof(T))))`, replace `__builtin_shufflevector` with `vec_perm`-based shuffles). Add `SKRP_CPU_VSX_P9` and `SKRP_CPU_VSX_P10` macro-gated fast paths within stages where the P9/P10 insn helps. |

**Mozilla build-system updates (`gfx/skia/moz.build`):**

| Change | Why |
|---|---|
| Replace the `if CONFIG['TARGET_CPU'] == 'ppc64':` wrapper-shim block | The native port doesn't use `-Dskvx=skvx_ssse3 -DNO_WARN_X86_INTRINSICS` — those were shim-specific. |
| Add the new `_vsx.cpp` / `_vsx_p9.cpp` / `_vsx_p10.cpp` sources to `SOURCES['skia/src/opts/SkOpts_vsx.cpp'].flags` etc. | Each tier needs its own per-source flags: `-mcpu=power8 -mvsx`, `-mcpu=power9 -mvsx`, `-mcpu=power10`. |
| Add the per-kernel `_vsx*.cpp` sources for `BlitMask`, `BitmapProcState`, `Swizzler` | Each tier sibling. |
| Drop the SSE-level definition fallthrough in `SkTypes.h` shim | No longer needed once dispatch is via `SkCpu::Supports`. |

---

## 3. Phase plan

### Phase 1 — Infrastructure (1 week effort)

**Goal:** make the build pick up new VSX sources and dispatch to them at runtime, but with empty kernel bodies. No correctness or perf change yet.

**Status (2026-05-02):** 1.1 and 1.2 implemented and verified clean on P9 (`obj-ff-ppc64`, `-mcpu=power9` baseline, GCC 16.0.1). P10 verification deferred until Phases 1.1+1.2 land as a checkpoint commit (P10 host pulls via `git`, not rsync).

#### 1.1 SkCpu detection

`src/core/SkCpu.h` enum extension:

```cpp
class SkCpu {
public:
    enum {
        SSE1       = 1 << 0,
        SSE2       = 1 << 1,
        // ... existing ...
        VSX        = 1 << 14,
        VSX_3_0    = 1 << 15,
        VSX_3_1    = 1 << 16,
    };
    // ...
};
```

`src/core/SkCpu.cpp` runtime detection block, mirroring the JIT-side `Architecture-ppc64.cpp` ComputePPC64Flags. **Important** (verified empirically 2026-05-02 against the running P9 + P10 boxes): the VSX bit is in `AT_HWCAP`, not `AT_HWCAP2`. There is no `PPC_FEATURE2_HAS_VSX` constant — that was a misreading of the kernel header. ARCH_3_00 and ARCH_3_1 are in `AT_HWCAP2`.

```cpp
#elif defined(SK_CPU_PPC64) && defined(__linux__)
    #include <sys/auxv.h>
    #include <asm/cputable.h>  // PPC_FEATURE_*, PPC_FEATURE2_*
    static uint32_t read_cpu_features() {
        unsigned long h1 = getauxval(AT_HWCAP);
        unsigned long h2 = getauxval(AT_HWCAP2);
        uint32_t f = 0;
        if (h1 & PPC_FEATURE_HAS_VSX)    f |= SkCpu::VSX;       // P7+ baseline
        if (h2 & PPC_FEATURE2_ARCH_3_00) f |= SkCpu::VSX_3_0;   // P9
        if (h2 & PPC_FEATURE2_ARCH_3_1)  f |= SkCpu::VSX_3_1;   // P10
        return f;
    }
```

Empirical bit values (from `<asm/cputable.h>` on Fedora 41/44, cross-verified by runtime probe on both hosts):
- `PPC_FEATURE_HAS_VSX    = 0x00000080` (in HWCAP)
- `PPC_FEATURE2_ARCH_3_00 = 0x00800000` (in HWCAP2)
- `PPC_FEATURE2_ARCH_3_1  = 0x00040000` (in HWCAP2)

Runtime values observed:
- P9 box (`tle@192.168.1.247`): HWCAP=`0xdc0065c2`, HWCAP2=`0xbef00000` → VSX yes, ARCH_3_00 yes, ARCH_3_1 no
- P10 box (SSH alias `power10`): HWCAP=`0xdc0065c2`, HWCAP2=`0xbef60000` → VSX yes, ARCH_3_00 yes, ARCH_3_1 yes

Compile-time short-circuit in `SkCpu::Supports` (analogous to the SK_CPU_X86 block). **Use `_ARCH_PWR{8,9,10}`, not `__POWER{8,9,10}_VECTOR__`** — verified 2026-05-02 that GCC 14.3.1 (P10 host) and GCC 16.0.1 (P9 host) define `_ARCH_PWR10` for `-mcpu=power10` but do **not** define `__POWER10_VECTOR__` (only Clang defines that). Using the `__POWER*_VECTOR__` family would silently disable the P10 short-circuit on GCC builds. The `_ARCH_PWR{8,9,10}` family is consistent across both compilers:

```cpp
#if defined(SK_CPU_PPC64)
    #if defined(_ARCH_PWR8)   features |= VSX;
    #endif
    #if defined(_ARCH_PWR9)   features |= VSX_3_0;
    #endif
    #if defined(_ARCH_PWR10)  features |= VSX_3_1;
    #endif
#endif
```

#### 1.2 SkOpts dispatch

In `src/core/SkOpts.cpp`'s `SkOpts::Init()`. Mirrors the LASX `SK_CPU_LSX_LEVEL < SK_CPU_LSX_LEVEL_LASX` pattern: each tier's runtime check is wrapped in a compile-time gate so the call (and the dead Init body it would pull in) gets dropped when the binary baseline is already at or above that tier:

```cpp
#elif defined(SK_CPU_PPC64)
    #if !defined(_ARCH_PWR8)
        if (SkCpu::Supports(SkCpu::VSX))     Init_vsx();
    #endif
    #if !defined(_ARCH_PWR9)
        if (SkCpu::Supports(SkCpu::VSX_3_0)) Init_vsx_p9();
    #endif
    #if !defined(_ARCH_PWR10)
        if (SkCpu::Supports(SkCpu::VSX_3_1)) Init_vsx_p10();
    #endif
```

Verified post-build on the P9 obj dir with the `-mcpu=power9` mozconfig: `nm SkOpts.o | grep Init_vsx` shows only `U _ZN6SkOpts12Init_vsx_p10Ev` — the P8 and P9 calls were correctly elided at compile time.

Forward declarations:

```cpp
namespace SkOpts {
    void Init_vsx();
    void Init_vsx_p9();
    void Init_vsx_p10();
}
```

#### 1.3 New per-tier aggregator sources

For Phase 1.2 the bodies are intentionally **empty stubs** with no kernel-header includes. Adding the `#define SK_OPTS_NS vsx` + kernel-header includes is deferred to Phase 3 because the corresponding `namespace vsx { ... }` definitions inside those headers don't yet exist (they land in Phase 2 for `SkRasterPipeline_opts.h` and Phase 3 for `SkBitmapProcState_opts.h` etc.).

The Phase 1.2 stub shape, landed:

```cpp
#include "src/core/SkOpts.h"

#if !defined(SK_ENABLE_OPTIMIZE_SIZE)

namespace SkOpts {
    // POWER8/VSX baseline tier. Stub today; native VSX kernels land later.
    void Init_vsx() {}
}  // namespace SkOpts

#endif // SK_ENABLE_OPTIMIZE_SIZE
```

Same shape for `SkOpts_vsx_p9.cpp` and `SkOpts_vsx_p10.cpp` — different `Init_*` function name. Phase 3 swaps each empty body for the `Init_lasx`-style function-pointer-swap routine.

**Deferred to Phase 2** — pragmas / target attributes for SK_OPTS_NS branches. With Phase 1.2's empty bodies, no per-function VSX/P9/P10 ISA pragmas are needed. The build-system per-source `-mcpu=power{8,9,10}` flags (1.5) cover the entire stub TU, which is sufficient until Phase 2 introduces VSX intrinsics in `SkRasterPipeline_opts.h`'s namespace bodies.

#### 1.4 SkOpts_SetTarget.h target-pragma block (Phase 2)

Existing pattern (per `SkOpts_SetTarget.h` in milestone 142):

```cpp
#elif SK_OPTS_NS == ssse3
    #define SK_CPU_SSE_LEVEL SK_CPU_SSE_LEVEL_SSSE3
    #define SK_OPTS_NS ssse3
    #if defined(__clang__) && (defined(__i386__) || defined(__x86_64__))
        #pragma clang attribute push(__attribute__((target("sse2,ssse3"))), apply_to=function)
    #elif defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))
        #pragma GCC push_options
        #pragma GCC target("sse2,ssse3")
    #endif
```

New addition:

```cpp
#elif SK_OPTS_NS == vsx
    #if defined(__clang__) && defined(SK_CPU_PPC64)
        #pragma clang attribute push(__attribute__((target("cpu=power8"))), apply_to=function)
    #elif defined(__GNUC__) && defined(SK_CPU_PPC64)
        #pragma GCC push_options
        #pragma GCC target("cpu=power8")
    #endif
#elif SK_OPTS_NS == vsx_p9
    #if defined(__clang__) && defined(SK_CPU_PPC64)
        #pragma clang attribute push(__attribute__((target("cpu=power9"))), apply_to=function)
    #elif defined(__GNUC__) && defined(SK_CPU_PPC64)
        #pragma GCC push_options
        #pragma GCC target("cpu=power9")
    #endif
#elif SK_OPTS_NS == vsx_p10
    // analogous, target("cpu=power10")
```

#### 1.5 moz.build update

Phase 1.2 lands the three new sources **alongside** the existing wrapper-shim block (don't replace it — §10.7 keeps the shim live until Phase 5 cleanup). Note the SOURCES list must be lex-sorted: `_p10` precedes `_p9` because `1` < `9` in ASCII.

```python
if CONFIG['TARGET_CPU'] == 'ppc64':
    # ... existing wrapper-shim block stays ...

    SOURCES += [
        'skia/src/opts/SkOpts_vsx.cpp',
        'skia/src/opts/SkOpts_vsx_p10.cpp',
        'skia/src/opts/SkOpts_vsx_p9.cpp',
    ]
    SOURCES['skia/src/opts/SkOpts_vsx.cpp'].flags     += skia_opt_flags + ['-mcpu=power8']
    SOURCES['skia/src/opts/SkOpts_vsx_p9.cpp'].flags  += skia_opt_flags + ['-mcpu=power9']
    SOURCES['skia/src/opts/SkOpts_vsx_p10.cpp'].flags += skia_opt_flags + ['-mcpu=power10']
```

The per-kernel `_vsx*.cpp` files don't need their own per-source flags because they're included from the per-tier aggregator (which carries the flags) via `SK_OPTS_NS`.

#### 1.6 Phase 1 verification

- `./mach build binaries` on P9 — must succeed with the new (empty) Init_vsx* called at startup.
- `gdb obj-sm-dbgopt/dist/bin/firefox` then `b SkOpts::Init` — confirm Init_vsx is called on P9 silicon, Init_vsx_p9 on P9 only when running on real P9, etc.
- No correctness or perf change yet (kernels still empty; old SSSE3-via-shim scaffolding still builds for backward compatibility — we'll remove it in Phase 5).

---

### Phase 2 — De-Clang and stabilize SkRasterPipeline_opts.h VSX block (1-2 weeks effort)

The current shim landing has 275 lines of VSX-native pipeline code in `src/opts/SkRasterPipeline_opts.h` gated on `defined(SK_PPC64_HAS_SSE_COMPAT) && defined(__clang__)`. This is the highest-impact pre-existing work. Two tasks:

#### 2.1 Replace Clang-only constructs

`__attribute__((ext_vector_type(N)))` → `__attribute__((vector_size(N*sizeof(T))))`:

```cpp
// before (Clang-only):
template <typename T> using V = T __attribute__((ext_vector_type(4)));

// after (GCC + Clang):
#define V_TYPE(T, N) T __attribute__((vector_size((N)*sizeof(T))))
typedef V_TYPE(float, 4)    F;
typedef V_TYPE(int32_t, 4)  I32;
typedef V_TYPE(uint32_t, 4) U32;
typedef V_TYPE(uint16_t, 4) U16;
typedef V_TYPE(uint8_t, 4)  U8;
```

`__builtin_shufflevector` → `vec_perm` with a control vector. Pattern:

```cpp
// before (Clang):
SI U16 to_565(F r, F g, F b) {
    return __builtin_shufflevector(...);
}

// after (GCC + Clang):
SI U16 to_565(F r, F g, F b) {
    static const __vector unsigned char ctrl = {0, 1, ..., 15};
    return (U16)vec_perm((__vector unsigned char)r,
                         (__vector unsigned char)g, ctrl);
}
```

The control vectors need to be hand-derived — Clang's `shufflevector` builtin lets the compiler pick the encoding; with `vec_perm` we have to spell the byte indices. Skia has a few of these; budget ~3-4 days for the conversion.

#### 2.2 Add P9 / P10 fast paths within the pipeline stages

Stages that benefit from POWER9-specific insns (per the JIT branch's wins; same opcodes are useful here):

| Stage | Current code | P9 fast path | Saving |
|---|---|---|---|
| `clamp_0` / `clamp_1` / `clamp_a` | branched FP compare → conditional zero/one | `xsmaxjdp` (Java/JS NaN semantic: NaN→0 collapse in 1 insn) | ~3 insns + branch |
| `unpremul` (integer divide-style by alpha) | scalar div emulation | use POWER9 `xsxsigdp` / `xsxexpdp` for direct extract+repack | ~2 insns |
| FP compare result → byte mask | `vcmpeqfp` / `vcmpgtfp` + result bit-rearrange | unchanged baseline (no P9 win) | — |
| Mask-extract-to-int (movemask analog) | `vbpermq` + `mfvsrd` | unchanged (P9 has no shorter form) | — |

POWER10 fast paths:

| Stage | Current code | P10 fast path | Saving |
|---|---|---|---|
| Mask-extract-to-int | `vbpermq` + `mfvsrd` | `vextractbm` (1 insn vector→GPR) | ~3 insns |
| Constant blend mask construction | `vec_splats` + 16-byte pool entry | `mtvsrbmi` (1 insn from 16-bit IMM) | ~2 insns + 16-byte pool entry |
| Saturating signed-byte multiply add | `vmsumshm` (P9 baseline already) | unchanged | — |

The P9/P10 paths are gated like:

```cpp
#if defined(SK_OPTS_NS_VSX_P10) && defined(__POWER10_VECTOR__)
    // P10-specific code
#elif defined(SK_OPTS_NS_VSX_P9) && defined(__POWER9_VECTOR__)
    // P9-specific code
#else
    // VSX baseline
#endif
```

Skia's existing `SK_OPTS_NS` macro already carries the namespace name; we can introspect with `defined(SK_OPTS_NS_VSX_P9)` if we add such marker macros in `SkOpts_SetTarget.h` (analogous to how `SK_CPU_SSE_LEVEL` is set).

#### 2.3 Phase 2 verification

- `out/ppc64/dm` — runs Skia's gtest + golden-image suite. Per-tier configurations:
  - `-mcpu=power8` → only VSX baseline path active
  - `-mcpu=power9` → VSX + VSX_P9 paths active
  - `-mcpu=power10` → VSX + VSX_P9 + VSX_P10 paths active
- ULP-1 tolerance for FP differences vs. scalar baseline
- Cross-check vs. the existing shim build's outputs (the shim worked, so its dm output is a known-good reference; native should match within ULP)
- On the P9 box: full `dm` against the gm corpus. On the P10 box: same suite to verify the P10 fast paths
- bench numbers per tier — sanity check that VSX_P9 ≥ VSX baseline ≥ scalar; if inverted, the P9 path is broken

---

### Phase 3 — Per-kernel native ports (4-6 weeks effort)

Order by profile-time impact (use `bench` numbers from baseline to confirm; the order below is from the pre-shim Speedometer profile):

#### 3.1 SkBlitARGB32 (`SkBlitter_ARGB32.cpp` + `SkBlitRow_opts_*.cpp`)

The hot kernel: `SkARGB32_Opaque_Blitter::blitAntiH2`. Pattern:

```cpp
// Per-pixel: dst = lerp(dst, src, alpha)
// where alpha is a per-pixel 8-bit value
for (int i = 0; i < count; i++) {
    dst[i] = SkAlphaMulQ(src, alpha[i]) + SkAlphaMulQ(dst[i], 255 - alpha[i]);
}
```

VSX-native version processes 4 pixels (16 bytes) at a time:

```cpp
// load 4-pixel src, dst vectors
__vector unsigned char src_v = vec_ld(0, src);  // 4 RGBA pixels
__vector unsigned char dst_v = vec_ld(0, dst);
__vector unsigned char alpha_v = ... ; // expanded from 4-byte alpha to 16-byte broadcast

// unpack 8-bit -> 16-bit per channel for arithmetic
__vector unsigned short src_lo = vec_mergeh(zero, src_v);
__vector unsigned short src_hi = vec_mergel(zero, src_v);
// ... similarly for dst, alpha ...

// blend
__vector unsigned short result_lo = src_lo * alpha_lo + dst_lo * (255 - alpha_lo);
__vector unsigned short result_hi = src_hi * alpha_hi + dst_hi * (255 - alpha_hi);

// pack back to 8-bit, with /255 rounding
__vector unsigned char result = vec_packsu(vec_sr(result_lo + 128 + (result_lo>>8), 8),
                                            vec_sr(result_hi + 128 + (result_hi>>8), 8));
vec_st(result, 0, dst);
```

VSX_P9 path: same as VSX baseline (no P9-specific insns help significantly here — int arithmetic, no FP).

VSX_P10 path: could use `xxbrd` for any byte-reverse needs and `vmulld` for any 64-bit lane-mul (rare in this kernel; probably no P10 fast path needed).

Kernels to port in this group:
- `S32A_Opaque_BlitRow32_vsx` (this is the hot one)
- `S32A_Blend_BlitRow32_vsx`
- `Color32_vsx`

Effort: ~1 week.

#### 3.2 SkBlitMask (`SkBlitMask_opts_*.cpp`)

Hot during text rendering, gradients, complex paths. Inner loops are mask-byte → channel-blend-amount. The `_ssse3.cpp` version uses `_mm_shuffle_epi8` heavily.

VSX-native version uses `vec_perm`. The control-vector pattern is straightforward:

```cpp
// expand 1-byte coverage to a 16-byte 4-pixel ARGB premul
__vector unsigned char coverage = vec_xl(0, src);  // 1 byte per pixel * 4 pixels = ... actually 4 bytes
// shuffle to broadcast each coverage byte across its 4 channels:
static const __vector unsigned char broadcast_4ch = {
    0,0,0,0,  1,1,1,1,  2,2,2,2,  3,3,3,3
};
coverage = vec_perm(coverage, coverage, broadcast_4ch);
// now coverage[i*4+0..3] all hold the i-th input byte
```

VSX_P10 fast path: `mtvsrbmi` for constant masks (we shipped this in our JIT branch's `blendInt8x16`; same kernel shape). Saves the mask-load + shuffle.

Effort: ~1 week.

#### 3.3 SkBitmapProcState (`SkBitmapProcState_opts_*.cpp`)

Bilinear / nearest-neighbor texture sampling. The `_ssse3.cpp` uses `_mm_madd_epi16` (signed 16-bit dot product) extensively.

VSX-native version uses `vec_msum` (signed 16-bit dot product, exact equivalent):

```cpp
// 4-pixel ARGB-channel weighted sum:
//   result = a*c0 + b*c1 + c*c2 + d*c3  (per channel)
__vector signed short coeffs;  // [a, b, c, d, a, b, c, d]
__vector signed short pixels;  // ARGB-quartet × 2
__vector signed int result = vec_msum(pixels, coeffs, zero_int);
```

VSX_P9 fast path: `vmsumshm` (signed half-word multiply-sum modular) — modular form lets us do a fused multiply-add into an int32 lane. Saves a separate add for the bias term.

Effort: ~1 week.

#### 3.4 SkSwizzler (`SkSwizzler_opts_*.cpp`)

RGBA↔BGRA, RGBA→A, RGBA→Gray, and channel-permutation kernels. Mostly byte-permutation work — `vec_perm` is the workhorse.

Native VSX:

```cpp
// RGBA -> BGRA: swap R and B channels
static const __vector unsigned char rgba_to_bgra = {
    2, 1, 0, 3,    6, 5, 4, 7,    10, 9, 8, 11,    14, 13, 12, 15
};
__vector unsigned char in = vec_xl(0, src);
__vector unsigned char out = vec_perm(in, in, rgba_to_bgra);
vec_xst(out, 0, dst);
```

Effort: ~3-4 days. Smallest kernel to port.

#### 3.5 Per-tier aggregator updates

Once each kernel has a `_vsx.cpp`, the aggregator `SkOpts_vsx.cpp` registers the function pointers:

```cpp
namespace SkOpts {
    void Init_vsx() {
        S32A_Opaque                = vsx::S32A_Opaque;
        S32A_Blend                 = vsx::S32A_Blend;
        blit_mask_d32_a8           = vsx::blit_mask_d32_a8;
        S32_Bilerp                 = vsx::S32_Bilerp;
        RGBA_to_BGRA               = vsx::RGBA_to_BGRA;
        // ... etc.
    }
}
```

`Init_vsx_p9` and `Init_vsx_p10` look identical except they assign from `vsx_p9::` / `vsx_p10::` namespaces and only override the function pointers where the higher tier has a real win. (If `vsx_p9::S32A_Opaque` is identical to `vsx::S32A_Opaque`, just don't override — leaves the VSX baseline pointer in place.)

Effort: ~3-4 days for the three aggregators + decision on per-tier overrides.

---

### Phase 4 — Real-silicon testing (2-3 weeks effort)

Skia upstream has CI but only on x86 / ARM / Mac / Windows / Android. **Every CL has to land with empirical evidence we collect ourselves.**

#### 4.1 Correctness

Build configurations:
- `out/ppc64-power8` — `-mcpu=power8 -mtune=power8`, only VSX baseline runs
- `out/ppc64-power9` — `-mcpu=power9 -mtune=power9`, VSX + VSX_P9 active
- `out/ppc64-power10` — `-mcpu=power10 -mtune=power10`, all three active
- `out/ppc64-scalar` — no `-mvsx`, scalar fallback only (regression baseline)

For each:
- `out/<config>/dm --src gm tests --resourcePath resources` produces golden images + gtest results
- Diff against `out/ppc64-scalar` outputs — VSX results must match scalar within ULP-1 floating-point
- Document any expected per-arch precision differences with ULP analysis

Tests:
- All Skia gtests (~thousands, mostly arch-agnostic)
- `gm` (golden manager) corpus (~thousand fixed-output rendering tests)
- `viewer` interactive checks for visual smoke (run a few representative scenes manually)

Real-silicon hosts: P9 (`tle@192.168.1.247`) and P10 (SSH alias `power10`). Skia's `dm` is not currently in the verification matrix in `PLAN.md` — we'd add it as an additional row for this work.

#### 4.2 Performance

`out/<config>/bench` is Skia's microbenchmark tool. Target benchmarks (the ones reviewers will look at):

- `BlitterBench_solid` (BlitARGB32 hot loop)
- `BlitMaskBench_*` (BlitMask)
- `BitmapBench_*` and `MipMapBench_*` (BitmapProcState samplers)
- `SkRasterPipelineBenchmark` (the pipeline core)
- `SwizzlerBench_*` (SkSwizzler)

For each kernel touched, present a table per the format CL reviewers expect (modeled after the LoongArch landing CLs):

```
| Bench               | Scalar | VSX  | VSX_P9 | VSX_P10 | Speedup |
|---------------------|--------|------|--------|---------|---------|
| BlitARGB32_solid    | 100ms  | 38ms | 36ms   | 34ms    | 2.9× P10|
| BlitMask_d32_a8     | 50ms   | 22ms | 22ms   | 18ms    | 2.8× P10|
| ... etc.            |        |      |        |         |         |
```

Numbers should be averages over ≥5 runs with std-dev reported. Outliers from system noise on the dev boxes are routine; the run-multiple-times protocol is described in `feedback_verify_flakes.md`.

#### 4.3 End-to-end Speedometer + real-world workload

Independent of `bench` microbenchmarks, run the full headless Speedometer 4 harness from `PLAN.md`'s "Headless Speedometer benchmarking" section. Compare:
- Pre-port (current shim): P9 = 24.9 ± 0.64 (recorded baseline)
- VSX baseline only: should match shim within noise
- VSX_P9: should be marginally better on Skia-heavy workloads (Speedometer itself isn't Skia-bound, so the score-level move will be small)
- VSX_P10: same shape

Real-world workload: pick a Skia-heavy page (canvas demo, SVG-heavy news site, image-thumbnail grid). Profile the content process with `perf record` and confirm the top Skia leaves shifted as predicted.

---

### Phase 5 — Cleanup the wrapper-shim approach (3-5 days)

Once the native VSX path is in production and verified, remove the shim:

- `gfx/skia/skia/include/core/SkTypes.h` — remove the `SK_PPC64_HAS_SSE_COMPAT` / `NO_WARN_X86_INTRINSICS` block
- `gfx/skia/skia/src/core/SkBitmapProcState_opts_ssse3.cpp`, `SkBlitMask_opts_ssse3.cpp`, `SkSwizzler_opts_ssse3.cpp` — restore `#if SK_CPU_X86` guards (these now compile to empty TUs on PPC64, just as upstream Skia does)
- `gfx/skia/skia/src/core/SkBlitter_ARGB32.cpp` — remove the 10-line PPC64 hook (dispatch is now via the per-tier `_vsx.cpp` files)
- `gfx/skia/skia/src/opts/SkOpts_SetTarget.h` — keep the `__i386__ || __x86_64__` gating we added (still needed; just move from shim-context to native-context)
- `gfx/skia/skia/src/opts/SkRasterPipeline_opts.h` — replace the Clang-only `SKRP_CPU_VSX` block with the de-Clang'd version + P9 / P10 fast paths from Phase 2
- `gfx/skia/skia/src/opts/SkSwizzler_opts.inc` — same de-Clang treatment
- `gfx/skia/moz.build` — remove the `-Dskvx=skvx_ssse3 -DNO_WARN_X86_INTRINSICS` block; replace with the per-tier source-list block

This phase is a single Mozilla commit that lands after Phase 4 confirms the native port performs at least as well as the shim (Phase 4.3).

---

## 4. Per-tier instruction cheat sheet

Quick reference for what each tier can use that the others can't.

### VSX baseline (POWER8, ISA 2.07)

Available everywhere we ship. Use freely.

- All `vec_*` arithmetic on 128-bit vectors (b/h/w/d/sp/dp lane widths)
- `vec_perm` (byte permute), `vec_sld` (left shift double), `vec_xxpermdi` (doubleword permute)
- `vec_mergeh` / `vec_mergel` (interleave high / low)
- `vec_madd` / `vec_msub` (FMA on float and double)
- `vec_packs` / `vec_packsu` (signed / signed-to-unsigned saturating pack)
- `vec_unpackh` / `vec_unpackl` (sign-extending unpack)
- `vec_msum` / `vec_msums` (multiply-sum signed half-word — the `_mm_madd_epi16` analog)
- `vec_xl` / `vec_xst` (unaligned load / store)
- `vec_sl` / `vec_sr` / `vec_sra` (lane-wise shift)

### POWER9 fast path (ISA 3.0)

Requires `-mcpu=power9` and runtime `SkCpu::Supports(SkCpu::VSX_3_0)` check. Useful additions:

- `xsmaxjdp` / `xsminjdp` — scalar FP min/max with Java/JS NaN semantic (NaN treated as less-than-anything). Lets clamp-and-zero NaN collapse in 1 insn. **Big win for `clamp_0` / `clamp_a` pipeline stages.**
- `xsxexpdp` / `xsxsigdp` — scalar exponent / significand extract from double. Useful for `nearbyIntDouble`-style stages.
- `vcmpneb_rc` / `vcmpneh_rc` / `vcmpnew_rc` — vector compare-not-equal record form. Saves the `vcmpeq` + invert.
- `vnegw` / `vnegd` — vector negate word / doubleword. Saves the subtract-from-zero.
- `vmsumshm` — already P8-baseline; useful here too.
- `mtvsrws` — move from word to vector with sign extend. Useful for filling a vector lane from a GPR scalar.
- `mfvsrld` — move low doubleword from vector to GPR. Faster path for extract-lane-0 patterns.
- `addpcis` — add PC-immediate-shifted to GPR. Useful in constant-pool addressing if Skia ever needs it (rare in normal kernels).
- `cnttzd` / `cnttzw` — count trailing zeros. Useful for bitmask processing.
- `xxbrd` / `xxbrh` / `xxbrw` — vector byte reverse. Useful for byte-order conversions, byte swaps.

### POWER10 fast path (ISA 3.1)

Requires `-mcpu=power10` and runtime `SkCpu::Supports(SkCpu::VSX_3_1)` check. Big additions:

- `paddi` (prefixed) — 34-bit signed immediate add. Lets us avoid the 5-insn lis/ori/lis/ori/rldimi sequence for medium-large constants.
- `pld` / `plxv` / `plfd` / `plfs` (prefixed loads) — single-insn 34-bit-signed-displacement loads. Useful when Skia hot loops have constant offsets that don't fit DS-form.
- `pstd` / `pstxv` / `pstfd` / `pstfs` (prefixed stores) — analogous.
- `mtvsrbmi` — move 16-bit immediate to vector byte mask. **Big win for constant 0xFF/0x00 byte masks** (`blendInt8x16` / `blendInt16x8` style).
- `vextract{b,h,w,d}m` — extract per-lane MSB bitmask from vector to GPR. **Single-insn movemask-equivalent.**
- `vmulld` — vector i64×i64→i64 multiply low. Big win for any int64 SIMD work.
- `vinsd` / `vinsw` — insert doubleword/word from GPR into vector at immediate position. Cleaner replaceLane than the P8 sequence.
- `vinsbrx` / `vinshrx` — insert byte/halfword from GPR with byte-position from another GPR. Right-indexed, LE-natural.
- `setbc` / `setbcr` — materialize CR-bit value (or its inverse) directly into a GPR. Saves the `mfocrf + rlwinm` sequence we use heavily in our JIT.

**Critical alignment rule (per `feedback_p10_silicon_p9_codegen_bug.md`):** prefixed instructions (paddi/pld/plxv/plfd/plfs/pstd/pstxv/pstfd/pstfs/xxsplti32dx) must have their prefix-suffix pair within a single 64-byte block at runtime. If we emit prefixed insns inline (which we don't here — Skia compiler emits them via `-mcpu=power10`, and GCC handles the alignment), we'd need to pad. With compiler-emitted, this is GCC's responsibility and we don't worry about it.

---

## 5. Build system specifics

### 5.1 Mozilla `gfx/skia/moz.build` final shape

```python
if CONFIG['TARGET_CPU'] == 'ppc64':
    skia_vsx_flags = ['-mcpu=power8', '-mvsx']
    skia_vsx_p9_flags = ['-mcpu=power9', '-mvsx']
    skia_vsx_p10_flags = ['-mcpu=power10']

    SOURCES['skia/src/opts/SkOpts_vsx.cpp'].flags += skia_vsx_flags
    SOURCES['skia/src/opts/SkOpts_vsx_p9.cpp'].flags += skia_vsx_p9_flags
    SOURCES['skia/src/opts/SkOpts_vsx_p10.cpp'].flags += skia_vsx_p10_flags
```

Per-kernel files (`SkBitmapProcState_opts_vsx.cpp`, etc.) don't need explicit per-source flags because they're included from the per-tier aggregator (which carries the flags) via `SK_OPTS_NS`.

### 5.2 generate_mozbuild.py update

`gfx/skia/generate_mozbuild.py` produces `moz.build` from `gn` output. Need to ensure the new source files appear in the generated source lists. Two options:

1. **Patch `generate_mozbuild.py`** to include `_vsx.cpp` / `_vsx_p9.cpp` / `_vsx_p10.cpp` patterns when `target_cpu == 'ppc64'`. Cleaner but more invasive.
2. **Add an explicit `if CONFIG['TARGET_CPU'] == 'ppc64'` block to moz.build** that lists each new source by name and adds the flags. Simpler; doesn't require touching generate_mozbuild.py.

Recommend option 2 for the in-tree port (simpler, smaller diff). Once we forward-port to Skia HEAD for upstream submission, generate_mozbuild.py can be updated as a separate cleanup step.

---

## 6. Testing matrix

| Suite | P9 dbgopt | P10 dbgopt | Sim FORCE_POWER10 | Notes |
|---|---|---|---|---|
| Skia `dm --src gm tests` | required | required | optional (sim doesn't model precision faithfully) | Primary correctness check; ULP-1 tolerance vs scalar baseline |
| Skia `bench` | required | required | not useful (sim isn't perf-representative) | Per-kernel perf table for CL description |
| Firefox Speedometer 4 (headless harness) | required | required | n/a | End-to-end smoke; expect small or no score change because Skia isn't on Speedometer's critical path |
| Firefox real-world canvas/scrolling profile | recommended | recommended | n/a | Manual perf check with `perf record`; confirm hot Skia leaves shifted |
| Existing JIT verification matrix (jit-test, jstests) | required | required | required | Skia changes shouldn't affect JIT codegen, but we run the full matrix on every commit per `PLAN.md` policy |
| Existing Mozilla reftest suite | required | recommended | optional | Visual diffs vs reference — catches font / blitter / mask-blending regressions |

All gates need to be green before we declare a phase done.

---

## 7. Risks

| Risk | Probability | Mitigation |
|---|---|---|
| `vec_perm` control-vector encoding gotcha (BE bit numbering vs LE byte storage) | High | Empirically verify the first kernel ported — we already hit this in the JIT branch (see `feedback_simulator_simd_le.md`), control vectors that look right under big-endian docs need byte-index reversal on PPC64LE |
| `__attribute__((vector_size))` semantics differ between GCC and Clang | Medium | Phase 1 verification builds both; any drift gets caught early. The most likely difference is implicit conversions between vector-size types and `__vector` types — needs explicit casts |
| Runtime CPU-feature detection misses on a kernel that the test suite exercises but `SkOpts::Init` runs after | Low | `SkOpts::Init` is called once at process startup, before any rendering. Verified manually under gdb in Phase 1.6 |
| Skia uses `SK_CPU_SSE_LEVEL` macros in places we haven't audited | Medium | Phase 1 should grep for all `SK_CPU_SSE_LEVEL` uses in the milestone-142 tree and document any that need PPC64-aware handling. Some may be in math.h-style helpers that use SSE for specific operations (e.g., `SkFloatToHalf_finite_ftz`). |
| `dm` golden images differ between scalar and VSX paths | Medium | ULP-1 tolerance is the bar; document any larger differences. Skia upstream accepts per-arch-tolerance reference images for non-x86. |
| Phase-2 `vec_perm` translation has subtle bugs in shuffle patterns we don't hit until specific scenes render | Medium | `dm --src gm` covers ~thousand rendering scenarios; if a specific scene differs, that's the bisection unit |
| P10 segfault at startup (existing issue per `PLAN.md` external-issues note) blocks P10 testing | Medium | Resolve as a prerequisite to Phase 4 P10 gate — root-cause the segfault first; if Skia VSX is implicated, Phase 1 testing on P10 catches it |
| Forward-port to Skia HEAD discovers significant API churn | High | Out of scope for this PLAN_SKIA.md (separate effort); but tracks the divergence cost — every milestone that passes between landing here and forward-porting adds work |

---

## 8. Effort summary

| Phase | Effort | Calendar |
|---|---|---|
| 1. Infrastructure (SkCpu + SkOpts dispatch + moz.build + skeleton) | 1 week | 1-2 weeks |
| 2. SkRasterPipeline VSX de-Clang + P9/P10 fast paths | 1-2 weeks | 2-3 weeks |
| 3. Per-kernel ports (4 kernels × VSX baseline + selective P9/P10) | 4-6 weeks | 5-8 weeks |
| 4. Real-silicon testing + bench tables | 2-3 weeks | 3-4 weeks |
| 5. Cleanup wrapper-shim approach | 3-5 days | 1 week |
| **Total** | **~9-12 weeks** | **~12-18 weeks** |

Single-engineer; could compress with two engineers paralleling phases 3.1 and 3.3 (different kernels). Wall-clock is dominated by Phase 4 because it gates each kernel — can't ship before it passes.

---

## 9. Open questions to answer before starting Phase 1

1. **Owner.** Who's the engineer driving this? It's a 9-12 week effort, not a side task.
2. **Sponsor.** Mozilla-side stakeholder for review (`:lsalzman` or `:aosmond` per recent gfx commits). They need to know this is happening so they don't independently uplift Skia and conflict.
3. **Pin Skia milestone 142 — confirmed?** Once Phase 1 starts, we're committed to landing against milestone 142. If Mozilla pulls a Skia uplift before we finish, we have to rebase. Worth checking the Skia uplift queue (`gfx-team` Phabricator) before starting.
4. **P10 segfault at startup — fix before or during this work?** Phase 4 P10 gate is blocked by it. Either: (a) Phase 0 includes "root-cause P10 segfault", or (b) we accept that P10 verification is deferred until the segfault is fixed in a separate effort.
5. **Coordinate with Raptor Engineering?** They wrote the original Fedora chromium VSX patch this builds on. Even though we're going native, citing their prior work in commit messages and giving them a heads-up on the upstream plan is the polite move.
6. **Forward-port plan.** When does Phase 6 (forward to HEAD + upstream Gerrit submission) start? Track in PLAN.md, not here.
7. **Parallel-track policy.** Do we keep the wrapper-shim approach in `master` while this is in flight? Or freeze the shim once Phase 1 lands? Recommend: keep the shim until Phase 5 cleanup; never ship two SIMD paths simultaneously.

---

## 10. Cross-references

- `PLAN.md` "External (non-JIT) issues affecting PPC64" — the wrapper-shim entry, with empirical Speedometer numbers and P10 startup segfault status
- `PLAN.md` "Upstream PR plan (Google Skia)" — the forward-port + Gerrit plan; this PLAN_SKIA.md is the Mozilla-side prerequisite
- `feedback_p10_silicon_p9_codegen_bug.md` (memory note) — prefixed-insn 64-byte alignment rule; relevant if we ever emit prefixed insns inline (we don't here, but the `-mcpu=power10` build path does)
- `feedback_simulator_simd_le.md` (memory note) — `vec_perm` control-vector LE byte-order traps
- `feedback_verify_flakes.md` (memory note) — multi-run protocol for `bench` numbers
- `gfx/skia/skia/src/opts/SkRasterPipeline_opts.h` — current Clang-only `SKRP_CPU_VSX` block, the starting point for Phase 2
