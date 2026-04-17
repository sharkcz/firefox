# PPC64 JIT Port Plan for Firefox 151+

## Context

- **Current Firefox:** 151.0a1 at `/Users/tle/Work/firefox`
- **Old PPC64 fork:** Firefox 86.0a1 (Nov 2021, by @classilla / @chmeeedalf) at `/Users/tle/Work/gecko-dev`, commit `269883e420`
- **Old fork:** 21 files, ~20,849 lines in `js/src/jit/ppc64/` -- NO build system integration, NO WASM, NO simulator
- **Target:** PPC64 little-endian, ELFv2 ABI, POWER8+ (ISA v2.07+), with POWER9 (ISA v3.0) optimizations
- **Reference backend:** LoongArch64 (LA64) -- 20 files, ~24,796 lines. Added post-FF86, 64-bit RISC with link register, closest architectural match.
- **Remote test machine:** `tle@192.168.1.247` — Fedora 44, ppc64le, POWER9, 32 cores, 64GB RAM, GCC 16.0.1

## Status (2026-04-17)

**SpiderMonkey JIT + Full Firefox: FULLY WORKING**

**Browser benchmarks (POWER9):**
- Speedometer 3.1: Runs to completion
- JetStream 3.0: Runs to completion
- Google Maps: Functional with full Wasm tiering
- Google Earth: Functional (requires WASM_SUPPORTS_HUGE_MEMORY)

**jit-test results (2026-04-17):**

| Build | POWER9 | POWER8 (forced) |
|-------|--------|-----------------|
| Release (GCC) | **PASSED ALL** | **PASSED ALL** |
| Debug+opt (GCC) | **PASSED ALL** (13,556) | **PASSED ALL** (13,556) |
| SIMD jit-tests (191) | **191/191 PASS** | **191/191 PASS** |
| SIMD spec tests | **PASSED ALL** | **PASSED ALL** |

Release + Debug+opt: zero failures on both POWER8 and POWER9 (13,556 tests with WASM_SUPPORTS_HUGE_MEMORY).
jstests: 21 JSPI failures only (non-PPC64, same on ARM64).
Firefox browser build: 14 seconds with `-j32`, 0 warnings.
jstests: 4 non-PPC64 issues (`shell/os.js` intermittent race, 3x JSPI missing web-platform files).

**POWER8/POWER9 support:** Runtime detection via `getauxval(AT_HWCAP2)`. POWER9 uses native `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/moduw/modsd/modud`. POWER8 has fallback sequences for all. Test with `MOZ_PPC64_FORCE_POWER8=1`.

**Build notes:**
- Use `-j32` for compile (fast: 14s incremental, ~4min full). 64GB RAM handles 32 GCC processes.
- After upstream merge, `touch obj-ff-ppc64/CLOBBER` before full rebuild.
- Mozconfig: `obj-ff-ppc64/.mozconfig` (release, GCC, lld, no tests, no debug)

**Remaining work:**
1. ~~Wasm SIMD support~~ — DONE (Tiers 0-10 implemented, 35+ bugs fixed, 191/191 jit-tests pass)
2. ~~Enable SIMD at runtime~~ — DONE (`wasmSimdEnabled()` returns true)
3. ~~Fix SIMD test failures~~ — DONE (191/191 jit-tests, all spec tests pass on both P8 and P9)
4. ~~WASM_SUPPORTS_HUGE_MEMORY~~ — DONE (signal handler, 4GB+32MB virtual reservation, Google Earth works)
5. ~~AssemblerBufferWithConstantPools infrastructure~~ — DONE (Phases 1-2, 6-7; enterNoPool guards, executableCopy)
6. ~~AssemblerBufferWithConstantPools pool loads~~ — DONE (Phase 3: GPR64/FPR64 API; Phase 4: Simd128 API + loadConstantSimd128 migration)
7. Phase 5 (optional movePtr pool path) — deferred, pending code size measurements
8. Upstream submission — squash commits into reviewable patch series (provide up-to-date patch for https://bugzilla.mozilla.org/show_bug.cgi?id=1860412)
9. Clang full Firefox build — blocked by NSS `ppc-gcm.s` assembly (SM shell works with clang)
10. POWER10 stubs — `HasPOWER10()` detection, `paddi`/`pld`/`plxv` fast paths (future, hardware-dependent)

### Wasm SIMD Implementation Plan

**Status (2026-04-17):** ALL TIERS (0–10) IMPLEMENTED. SIMD is runtime-enabled. **191/191 jit-tests pass (100%)** on both POWER8 and POWER9. All SIMD spec tests pass. Code size optimized: movePtr uses GCC-style lis+ori+rldimi (5 insns, 20 bytes); loadConstantSimd128 uses inline constant pool (5 insns, 20 bytes vs 11-13 insns previously).

**Critical infrastructure fixes:**
- `Safepoints.cpp`: Added PPC64 `__uint128_t` serialization for 128-bit `FloatRegisters::SetType`
- `RegisterContent`: Added `uint8_t v128[16]` to match ARM64 (16-byte `FPUArray` entries)
- `getRegisterDumpOffsetInBytes`: Uses `encoding() * sizeof(RegisterContent)` (= `encoding() * 16`)
- `PushRegsInMask`/`PopRegsInMask`/`storeRegsInMask`: Uses `stfd`/`lfd` (8-byte scalar FP store/load) for all FP registers. **NOT** `stxvx`/`lxvx` — see lesson learned below.
- `MoveEmitter`: Added `MoveOp::SIMD128` handling for Ion register moves
- `ABIArgGenerator`: Added `MIRType::Simd128` for v128 function parameters
- `wasmLoadImpl`/`wasmStoreImpl`: Added `Scalar::Simd128` with inline `lxvx`/`stxvx`
- `SummarizeTrapInstruction`: Added `lxvx`/`stxvx`/`lxvd2x`/`stxvd2x` for wasm OOB traps
- `WasmBaselineCompile.cpp`: PPC64 uses 5-arg min/max overloads (with NaN fixup temps)

**Architecture lessons learned during implementation:**
- **stxvx vs stfd LE byte order (CRITICAL):** On PPC64 LE, `stxvx` (128-bit VSR store) places the scalar double at bytes 8-15, while `stfd` (64-bit FP store) places it at bytes 0-7. The `RegisterContent` union expects `double d` at offset 0. **Always use `stfd`/`lfd` for scalar FP save/restore**, never `stxvx`/`lxvx`. This asymmetry caused the ion/bug1762343 and ion/bug1897792 bailout failures — all FP values appeared as 0 during bailout recovery.
- **VMX vs VSX register space:** VMX instructions (`vaddubm`, `vcmpequb`, etc.) can ONLY address VR0-31 (= VSR32-63), but our FloatRegisters are FPRs mapped to VSR0-31. All VMX operations require copy-through-VR: `xxlor_vsr(VSR32, src, src)` → VMX op on VR0 → `xxlor_vsr(dest, VSR32, VSR32)`. This adds 3 instructions per VMX op. VSX instructions (`xxland`, `xvaddsp`, `xvcmpeqsp`, etc.) work directly with VSR0-31.
- **xxsel operand semantics:** PPC64 `xxsel XT,XA,XB,XC` is `XC=0→XA, XC=1→XB` (i.e., `XT = (XA & ~XC) | (XB & XC)`). This is the OPPOSITE of `(XA & XC) | (XB & ~XC)`. Getting this wrong caused bugs in bitwiseSelect, laneSelect, pseudoMin/Max, and NaN fixup.
- **Dest aliasing:** When `dest == lhs` (common in baseline compiler's in-place operations), writing to `dest` clobbers `lhs`. Must save `lhs` before writing results. Affected: `mulInt64x2`, `absInt64x2`, `extMulInt32x4`, 5-arg `minFloat`/`maxFloat`.
- **ScratchSimd128Reg clobbering:** `ScratchSimd128Scope scratch(*this)` and `ScratchSimd128Reg` are the SAME register (f0). **Never use `ScratchSimd128Reg` directly when a `ScratchSimd128Scope` is active.**
- **PPC64 LE VMX element order swap:** VMX "high"/"low" naming refers to BE element order. On LE: `vupkhsb` ("unpack high") unpacks the *low* Wasm lanes; `vupklsb` ("unpack low") unpacks the *high* Wasm lanes. Same swap applies to narrow and extMul.
- **Opcode verification:** Always verify computed opcode values against `objdump` of GCC-assembled instructions. 16+ opcodes were initially wrong due to incorrect XO field computation.
- **xxpermdi DM semantics (CRITICAL):** `xxpermdi XT,XA,XB,DM` — DM bit 0 selects XA dword for result dw0 (high), DM bit 1 selects XB dword for result dw1 (low). `select(X, 0)=X[dw0]`, `select(X, 1)=X[dw1]`. When merging a scalar (in dw0) back into a SIMD vector: to replace dw1 keeping dw0, use DM=0 (both from dw0); to replace dw0 keeping dw1, use DM=1. The intuition "DM=2 replaces the low half" is WRONG — DM=2 swaps both halves. Five replaceLane functions had this bug (replaceLaneFloat64x2, replaceLaneInt64x2, replaceLaneInt8x16 dword==0, replaceLaneInt16x8 dword==0).
- **VMX element-width splatting (CRITICAL):** VMX shift instructions (`vslb`, `vsrb`, `vsrah`, `vslh`) operate on each element independently, reading the shift count from the CORRESPONDING element of the shift-amount register. `splatX4` (word splat) only places the value correctly in every 4th byte — wrong for byte and halfword shifts. `vslb` needs the count in ALL 16 bytes, `vslh` needs it in ALL 8 halfwords. Must use `splatX16`/`splatX8` for i8x16/i16x8 shifts. Same issue affects masking: `splatX4(0xff)` for i8→i16 unsigned widen masks produces `[0x000000ff]*4` which zeroes every other halfword. Verified empirically with C test programs on PPC64.
- **Verify against ISA, not comments (PROCESS):** Never trust comments or AI agent analysis for PPC64 instruction semantics. Always verify against the Power ISA manual AND empirical C test programs on real hardware. The xxpermdi, stxvx, shift splatting, and masking bugs were all caused by incorrect assumptions about instruction behavior. AI code review agents can hallucinate — their findings MUST be fact-checked against ISA documentation and tested empirically before any code changes.
- **Dangling pointer from by-value return (C++ CRITICAL):** `ins->control()` returns `SimdConstant` by value. Calling `.bytes()` on the temporary returns a pointer to its internal storage — dangling after the semicolon. This corrupted ALL Ion shuffle/permute operations with garbage lane indices. Fix: always store `SimdConstant ctrl = ins->control()` in a local variable before accessing `.bytes()`. This class of bug is invisible to ISA-level analysis — it's a C++ lifetime issue. The symptom (garbage shuffle output that was deterministic per-execution but wrong) looked like a vperm control vector encoding issue, which led to hours of debugging the wrong layer.
- **Shuffle analysis format mismatch (CRITICAL):** The shared `AnalyzeSimdShuffle` transforms `SimdConstant` control bytes from raw Wasm lane indices into specialized formats: `PERMUTE_32x4` stores 4 word indices, `PERMUTE_16x8` stores 8 halfword indices, `BROADCAST_8x16` stores a single lane, etc. PPC64's `shuffleInt8x16` expects raw byte indices (0-31). The CodeGenerator's `visitWasmPermuteSimd128` must reconstruct raw byte indices from each specialized `SimdPermuteOp` format. Other backends (x86, ARM64) have dedicated instructions for each pattern and use the specialized format directly — PPC64's `vperm` handles everything uniformly.
- **Register aliasing in scalar SIMD operations (CRITICAL):** When the register allocator assigns `dest == lhs`, `dest == rhs`, or `dest == temp`, scalar SIMD operations (mulInt64x2, etc.) that extract lanes to GPR and write back may clobber input data. Fix: save ALL input operands to VR space (VSR32-33) before any extraction, and always re-extract from VR copies for lane 1. This pattern recurred in mulInt64x2, I64x2Mul constant path, and extMul functions.

**Test status (debug+opt build, 2026-04-15, SIMD runtime-enabled):**
- Non-SIMD jit-tests: **PASSED ALL** (0 failures).
- SIMD jit-tests: **143/191 pass** (75%), 48 fail across 12 unique test files.
- SIMD spec tests: **278/413 pass** (67%), 135 fail across 21 unique spec files.

**Comprehensive code audit (2026-04-15, 11 parallel review agents + ISA verification):**

All findings fact-checked against Power ISA and/or empirical C tests on PPC64 hardware. Agent claims that contradicted ISA behavior were rejected (3 of 6 agent "critical" findings were false positives in the first round).

**SIMD bugs — active (causing test failures):**

| # | Bug | File:Line | Verified | Impact |
|---|-----|-----------|----------|--------|
| S1 | **PushRegsInMask saves only 8/16 bytes for Simd128** — `stfd` saves scalar double but Simd128 needs full 128-bit save via `storeUnalignedSimd128` | MacroAssembler-ppc64.cpp:483 | Code review | HIGH — upper 64 bits lost on bailout/GC |
| S2 | **Ion min/max calls 3-arg (no NaN fixup)** — CodeGenerator dispatches `F32x4Min`/`F32x4Max`/`F64x2Min`/`F64x2Max` to bare `xvminsp`/`xvmaxsp`. Wasm requires NaN propagation (5-arg version with temps). Lowering doesn't allocate temps. | CodeGenerator:2702,2728; Lowering:853 | ISA test | HIGH — NaN not propagated |
| S3 | **pseudoMin/Max result in wrong register** — 2-arg `pseudoMinFloat32x4(rhs, lhsDest)` writes result to `rhs` via `xxsel`, but caller expects result in `lhsDest`. All 4 variants affected. | MacroAssembler-ppc64-inl.h:4693 | Code review | HIGH — wrong values |
| S4 | **extAddPairwiseInt8x16/16x8 wrong algorithm** — computes `src[k]+src[k+8]` instead of adjacent-pair `src[2k]+src[2k+1]`. Uses widenLow+widenHigh+add (element-wise) instead of pairwise. | MacroAssembler-ppc64-inl.h:4441,4454 | Code review | HIGH — wrong results |
| S5 | **I32x4DotI16x8S calls wrong function** — dispatches to `dotInt8x16Int7x16` (i8→i16 dot) instead of `widenDotInt16x8` (i16→i32 dot). `widenDotInt16x8` is NYI. | CodeGenerator:2800 | Code review | HIGH — wrong element widths |
| S6 | **rotateRightSimd128 is a no-op** — `vsldoi` operates on `ScratchSimd128Reg` instead of `src`/VR0. Copies unmodified src to dest. | MacroAssembler-ppc64-inl.h:4904 | Code review | MEDIUM |
| S7 | **Nested ScratchSimd128Scope** in `absInt8x16`/`absInt16x8`/`absInt32x4`, all `unsignedExtMul*` variants (8+ functions) — double-acquire of same scratch register. | MacroAssembler-ppc64-inl.h:4080+ | Code review | MEDIUM — assert in debug |
| S8 | **concatAndRightShiftSimd128 wrong vsldoi operand order** — lhs/rhs swapped and shift amount should be `16-shift` | MacroAssembler-ppc64-inl.h:3710 | Code review | MEDIUM |
| S9 | **MoveEmitter SpillSlotSize=8 but SIMD128 needs 16** — cycle-breaking `storeUnalignedSimd128` writes 16 bytes into 8-byte slot → stack overflow | MoveEmitter-ppc64.cpp:130 | Code review (ARM64 uses 16) | MEDIUM — stack corruption on move cycles |
| S10 | **loadConstantSimd128 POWER8 clobber** — when `dest==ScratchSimd128Reg`, second `mtvsrd` clobbers first | MacroAssembler-ppc64-inl.h:3306 | Code review | LOW — rare case |
| S11 | **unsignedTruncSatFloat64x2ToInt32x4 missing u32 saturation** — `fctiduz` gives u64, but only low 32 bits stored. Values > 2^32 truncate instead of saturating to 0xFFFFFFFF. | MacroAssembler-ppc64-inl.h:4526 | Code review | LOW |
| S12 | **I64x2Mul in visitWasmBinarySimd128WithConstant corrupts constant** — restores lhs to ScratchSimd128Reg, overwriting the constant | CodeGenerator:2896 | Code review | LOW — constant path only |

**Non-SIMD bugs — all FIXED and verified on hardware (2026-04-15):**

| # | Bug | Fix | Verified |
|---|-----|-----|----------|
| N1 | orPtr/xorPtr zero-extends Imm32 | Sign-extend via `intptr_t` cast, guard fast path with `imm.value >= 0` | Latent — no callers use negative Imm32 |
| N2 | nearbyIntDouble frin (ties away from zero) | `fctid+fcfid` with exponent guard ≥2^52, fcpsgn for sign | 12/12 Wasm f64.nearest cases pass |
| N3 | visitUDivOrMod output==lhs aliasing | Compute division first when `isDiv()` | 4/4 Ion udiv tests pass |
| N4 | visitAsmJSLoadHeap extsw on Uint32 | Separate Uint32 case, no extsw | 4/4 Wasm i32.load tests pass |

**Latent encoding bugs — all FIXED and verified on hardware (2026-04-15):**

| # | Bug | Fix | Verified |
|---|-----|-----|----------|
| E1 | MDS-form mb field wrong for mb≥32 | Split: `((mb & 0x1f) << 6) \| (mb & 0x20)` | rldcl mb=32,48,56 all correct |
| E2 | mfocrf FXM raw CR# instead of one-hot | `(1 << (7-crfs)) << 12` | CR0, CR1 GT fields read correctly |
| E3 | as_twi negative si corrupts upper bits | Mask: `(uint16_t)si & 0xFFFF` | twi SI=-1 no trap/corruption |

**NYI stubs reachable from CodeGenerator (will MOZ_CRASH):**
- `widenDotInt16x8` (needed for I32x4DotI16x8S)
- `unsignedExtAddPairwiseInt8x16`, `unsignedExtAddPairwiseInt16x8`
- `truncSatFloat64x2ToInt32x4`
- `unsignedNarrowInt16x8`, `unsignedNarrowInt32x4`
- Relaxed min/max 3-arg overloads

**Priority for fixing (remaining SIMD bugs):**
1. **S1 (PushRegsInMask 128-bit save)** + **S9 (MoveEmitter slot size)** — infrastructure, affects all SIMD
2. **S2 (Ion min/max NaN)** + **S3 (pseudoMin/Max dest)** — affects many float tests
3. **S4 (extAddPairwise)** + **S5 (I32x4DotI16x8S wrong dispatch)** — wrong algorithms
4. **S6-S8** — rotateRight, nested scratch, concatAndRightShift
5. **NYI stubs** — implement widenDotInt16x8, unsigned narrow, truncSat

**Total bugs found in audit: 12 SIMD active + 4 non-SIMD (FIXED) + 3 latent encoding (FIXED) = 19 issues. 7 resolved, 12 SIMD remaining.**

**Target:** PPC64LE initially. On LE, register lane order matches Wasm SIMD's LE convention — standard VSX loads/stores produce correct results without byte-swap. BE support may follow — key changes: LE lane mapping (`dw0 = lane 1, dw1 = lane 0`) reverses to (`dw0 = lane 0, dw1 = lane 1`), and xxpermdi DM values, xxspltw/xxinsertw lane index formulas would need adaptation.

**CPU support:** Both POWER8 and POWER9, with runtime detection (`CPUInfo::HasPOWER9()`). POWER9-specific fast paths for lane extract/insert (`vextublx`/`vinsblx`), count trailing zeros (`vctzb`/`vctzw`). POWER8 gets fallback sequences (scalar roundtrip for lane ops, bit manipulation for ctz).

**AltiVec/VSX fitness:** Strong but requires VMX↔VSX register bridging. VSX instructions (float arith, bitwise, compare) work directly with FPR-based SIMD registers. VMX instructions (integer arith, shifts, widen/narrow) require copy to VR space (+3 instructions per op). Native FMA available (`xvmaddmsp`/`xvmaddmdp`). Main gaps: no i64x2 multiply (scalar GPR fallback), bitmask extraction needs multi-instruction sequence, min/max NaN semantics differ from Wasm (PPC returns non-NaN, Wasm wants NaN propagation — requires fixup with temp registers).

**Implementation scope (completed):**

| File | Methods | Role |
|------|--------:|------|
| `MacroAssembler-ppc64-inl.h` | ~280 | Emit VMX/VSX instructions |
| `CodeGenerator-ppc64.cpp` | 18 | Dispatch `simdOp()` → masm calls |
| `Lowering-ppc64.cpp` | 11 | MIR→LIR, register allocation |
| `Assembler-ppc64.h/.cpp` | ~80 | VMX/VSX instruction encodings |
| `Safepoints.cpp` | 1 | 128-bit SetType serialization |
| `Architecture-ppc64.h/.cpp` | — | RegisterContent v128, dump offsets |

#### Tier 0: Plumbing (load/store/move/constant) [DONE]

Everything else depends on these. 0 tests pass without them.

| Stub | PPC64 Instruction | Notes |
|------|-------------------|-------|
| `moveSimd128` | `xxlor vd,vs,vs` | VSX register copy |
| `loadUnalignedSimd128(Address)` | `lxvd2x` (P8) or `lxv` (P9) | LE byte-swap needed on P8 |
| `loadUnalignedSimd128(BaseIndex)` | same + index calc | |
| `storeUnalignedSimd128(Address)` | `stxvd2x` (P8) or `stxv` (P9) | LE byte-swap on P8 |
| `storeUnalignedSimd128(BaseIndex)` | same + index calc | |
| `loadConstantSimd128` | load from constant pool | `lxvd2x` from rodata |

#### Tier 1: Splat + Extract + Replace Lane [DONE]

Unlocks: `js-api.js`, `select.js`, partial `ad-hack` tests.

| Stub | PPC64 Instruction |
|------|-------------------|
| `splatX16` (i8) | `vspltb` or `mtvsrws`+`vspltb` |
| `splatX8` (i16) | `vsplth` |
| `splatX4` (i32, from GPR) | `mtvsrws` (P9) or `mtvsrd`+`xxspltw` |
| `splatX4` (f32) | `xscvdpspn`+`xxspltw` |
| `splatX2` (i64/f64) | `mtvsrdd rd,rs,rs` (P9) or `mtvsrd`+`xxpermdi` |
| `extractLaneInt8x16` (signed) | via `extractLaneInt32x4` + shift/extend |
| `unsignedExtractLaneInt8x16` | same, zero-extend |
| `extractLaneInt16x8` (signed) | via `extractLaneInt32x4` + shift/extend |
| `unsignedExtractLaneInt16x8` | same, zero-extend |
| `extractLaneInt32x4` | `xxsldwi`+`mfvsrwz` |
| `extractLaneInt64x2` | `mfvsrd` or `xxpermdi`+`mfvsrd` |
| `extractLaneFloat32x4` | `xxsldwi`+`xscvspdpn` |
| `extractLaneFloat64x2` | `xxpermdi` |
| `replaceLaneInt8x16` | `mtvsrd`+`vinsertb` (P9) |
| `replaceLaneInt16x8` | `mtvsrd`+`vinserth` (P9) |
| `replaceLaneInt32x4` | `mtvsrws`+`xxinsertw` |
| `replaceLaneInt64x2` | `mtvsrd`+`xxpermdi` |
| `replaceLaneFloat32x4` | `xscvdpspn`+`xxinsertw` |
| `replaceLaneFloat64x2` | `xxpermdi` |

#### Tier 2: Bitwise + Integer Add/Sub [DONE]

Unlocks: `ad-hack-simple-binops*`, more `ad-hack` variants.

| Stub | PPC64 Instruction |
|------|-------------------|
| `bitwiseAndSimd128` | `xxland` |
| `bitwiseOrSimd128` | `xxlor` |
| `bitwiseXorSimd128` | `xxlxor` |
| `bitwiseNotSimd128` | `xxlnor vd,vs,vs` |
| `bitwiseAndNotSimd128` | `xxlandc` |
| `bitwiseNotAndSimd128` | `xxlandc` (swapped operands) |
| `bitwiseSelectSimd128` | `xxsel` |
| `laneSelectSimd128` | `xxsel` |
| addInt8x16..addInt64x2 (4) | `vaddubm`, `vadduhm`, `vadduwm`, `vaddudm` |
| subInt8x16..subInt64x2 (4) | `vsububm`, `vsubuhm`, `vsubuwm`, `vsubudm` |
| addSatInt8x16, addSatInt16x8 | `vaddsbs`, `vaddshs` |
| unsignedAddSatInt8x16/16x8 | `vaddubs`, `vadduhs` |
| subSatInt8x16, subSatInt16x8 | `vsubsbs`, `vsubshs` |
| unsignedSubSatInt8x16/16x8 | `vsububs`, `vsubuhs` |

#### Tier 3: Integer Mul, Min/Max, Abs/Neg [DONE]

Unlocks: remaining `ad-hack*`, `ad-hack-extra`.

| Stub | PPC64 Instruction |
|------|-------------------|
| mulInt16x8 | `vmladduhm` (multiply-low-add, add 0) |
| mulInt32x4 | `vmuluwm` (P8) |
| mulInt64x2 | Synthetic: cross-mul + shift + add |
| minInt8x16..minInt32x4 (3) | `vminsb`, `vminsh`, `vminsw` |
| maxInt8x16..maxInt32x4 (3) | `vmaxsb`, `vmaxsh`, `vmaxsw` |
| unsignedMinInt8x16..32x4 (3) | `vminub`, `vminuh`, `vminuw` |
| unsignedMaxInt8x16..32x4 (3) | `vmaxub`, `vmaxuh`, `vmaxuw` |
| absInt8x16..absInt64x2 (4) | Sub-from-zero + max; P9 has native for some |
| negInt8x16..negInt64x2 (4) | `vnegb/h/w/d` (P9) or sub-from-zero |
| unsignedAverageInt8x16/16x8 | `vavgub`, `vavguh` |
| q15MulrSatInt16x8 | Synthetic: multiply high + adjust |

#### Tier 4: Comparisons [DONE]

Unlocks: `cmp-bitselect.js`.

| Stub | PPC64 Instruction |
|------|-------------------|
| compareInt8x16 (eq/lt/gt) | `vcmpequb`, `vcmpgtsb`, `vcmpgtub` |
| compareInt16x8 | `vcmpequh`, `vcmpgtsh`, `vcmpgtuh` |
| compareInt32x4 | `vcmpequw`, `vcmpgtsw`, `vcmpgtuw` |
| compareInt64x2 | `vcmpequd`, `vcmpgtsd`, `vcmpgtud` |
| compareFloat32x4 | `xvcmpeqsp`, `xvcmpgtsp`, `xvcmpgesp` |
| compareFloat64x2 | `xvcmpeqdp`, `xvcmpgtdp`, `xvcmpgedp` |

#### Tier 5: Shifts [DONE]

Unlocks: many compound operations, `ad-hack-simple-unops`.

| Stub | PPC64 Instruction |
|------|-------------------|
| leftShiftInt8x16..64x2 (4) | `vslb`, `vslh`, `vslw`, `vsld` |
| rightShiftInt8x16..64x2 (4) | `vsrab`, `vsrah`, `vsraw`, `vsrad` |
| unsignedRightShiftInt8x16..64x2 (4) | `vsrb`, `vsrh`, `vsrw`, `vsrd` |
| leftShiftSimd128 | `vslo`+`vsl` (128-bit shift) |
| rightShiftSimd128 | `vsro`+`vsr` |
| concatAndRightShiftSimd128 | Synthetic: concat + shift |
| rotateRightSimd128 | Synthetic via shift pair |

#### Tier 6: Float Arithmetic [DONE]

Unlocks: float-heavy `ad-hack` variants.

| Stub | PPC64 Instruction |
|------|-------------------|
| addFloat32x4/64x2 | `xvaddsp`, `xvadddp` |
| subFloat32x4/64x2 | `xvsubsp`, `xvsubdp` |
| mulFloat32x4/64x2 | `xvmulsp`, `xvmuldp` |
| divFloat32x4/64x2 | `xvdivsp`, `xvdivdp` |
| sqrtFloat32x4/64x2 | `xvsqrtsp`, `xvsqrtdp` |
| absFloat32x4/64x2 | `xvabssp`, `xvabsdp` |
| negFloat32x4/64x2 | `xvnegsp`, `xvnegdp` |
| minFloat32x4/64x2 | `xvminsp`, `xvmindp` (NaN semantics need care) |
| maxFloat32x4/64x2 | `xvmaxsp`, `xvmaxdp` (NaN semantics need care) |
| pseudoMinFloat32x4/64x2 | Synthetic: compare + select |
| pseudoMaxFloat32x4/64x2 | Synthetic: compare + select |
| ceilFloat32x4/64x2 | `xvrspip`, `xvrdpip` |
| floorFloat32x4/64x2 | `xvrspim`, `xvrdpim` |
| truncFloat32x4/64x2 | `xvrspiz`, `xvrdpiz` |
| nearestFloat32x4/64x2 | `xvrspic`, `xvrdpic` |

#### Tier 7: Conversions + Widen/Narrow [DONE]

Unlocks: conversion tests in `ad-hack`.

| Stub | PPC64 Instruction |
|------|-------------------|
| convertInt32x4ToFloat32x4 | `xvcvsxwsp` |
| unsignedConvertInt32x4ToFloat32x4 | `xvcvuxwsp` |
| convertInt32x4ToFloat64x2 | `xvcvsxwdp` (widen low 2) |
| unsignedConvertInt32x4ToFloat64x2 | `xvcvuxwdp` |
| convertFloat32x4ToFloat64x2 | Synthetic: extract + convert |
| convertFloat64x2ToFloat32x4 | Synthetic: narrow + merge |
| truncSatFloat32x4ToInt32x4 | `xvcvspsxws` (clamp NaN→0) |
| unsignedTruncSatFloat32x4ToInt32x4 | `xvcvspuxws` |
| truncSatFloat64x2ToInt32x4 | Synthetic: convert + narrow |
| unsignedTruncSatFloat64x2ToInt32x4 | Synthetic |
| widenLow/HighInt8x16 (2) | `vupkhsb`, `vupklsb` |
| widenLow/HighInt16x8 (2) | `vupkhsh`, `vupklsh` |
| widenLow/HighInt32x4 (2) | `vupkhsw`, `vupklsw` |
| unsignedWidenLow/High (6) | `vmrghb`+mask, `vmrglb`+mask, etc. |
| narrowInt16x8, narrowInt32x4 | `vpkshss`, `vpkswss` |
| unsignedNarrowInt16x8/32x4 | `vpkshus`, `vpkswus` |
| zeroExtend variants (6) | `vmrg*` + zero vector |

#### Tier 8: Shuffle/Swizzle/Permute [DONE]

Unlocks: `ad-hack` shuffle variants, `baseline-bug1636235.js`.

| Stub | PPC64 Instruction |
|------|-------------------|
| shuffleInt8x16 | `vperm` (the VMX powerhouse) |
| swizzleInt8x16 | `vperm` with OOB→0 handling |
| blendInt8x16, blendInt16x8 | `xxsel` with mask |
| permuteInt8x16 | `vperm` |
| permuteInt16x8 | `vperm` |
| reverseInt16x8/32x4/64x2 | `vperm` with reverse pattern |
| interleaveHigh/LowInt* (8) | `vmrghb/h/w`, `vmrglb/h/w`, `xxmrghd`, `xxmrgld` |

#### Tier 9: Extended Multiply + Pairwise + Dot + Reduce [DONE]

Unlocks: `ion-bug1688262.js`, `simd-partial-oob-store.js`.

| Stub | PPC64 Instruction |
|------|-------------------|
| extMulLow/HighInt8x16 (2) | `vmulesb`/`vmulosb` |
| extMulLow/HighInt16x8 (2) | `vmulesh`/`vmulosh` |
| extMulLow/HighInt32x4 (2) | `vmulesw`/`vmulosw` |
| unsigned extMul variants (6) | `vmuleub`, `vmuleuh`, `vmuleuw`, etc. |
| extAddPairwiseInt8x16/16x8 | `vsum4sbs`/`vsum2sws` or synthetic |
| unsignedExtAddPairwise (2) | `vsum4ubs` or synthetic |
| dotInt8x16Int7x16 | Synthetic: multiply + add pairs |
| dotInt8x16Int7x16ThenAdd | Synthetic: dot + accumulate |
| anyTrueSimd128 | `vcmpequb.` + check CR6 |
| allTrueInt8x16..64x2 (4) | `vcmpequ*.` + check CR6 |
| bitmaskInt8x16..64x2 (4) | Synthetic: shift + pack bits to GPR |
| popcntInt8x16 | `vpopcntb` (P8) |
| loadLaneSimd128 | Load scalar + insert into lane |
| storeLaneSimd128 | Extract lane + store scalar |

#### Tier 10: Relaxed SIMD [DONE]

Unlocks: `relaxed-fma.js`, `bug1946618.js`.

| Stub | PPC64 Instruction |
|------|-------------------|
| fmaFloat32x4/64x2 | `xvmaddmsp`, `xvmaddmdp` (native FMA) |
| fnmaFloat32x4/64x2 | `xvnmsubmsp`, `xvnmsubmdp` |
| minFloat32x4Relaxed / maxRelaxed | Same as min/max (PPC semantics match) |
| truncFloat32x4ToInt32x4Relaxed | Same as non-relaxed (PPC saturates) |
| unsignedTruncRelaxed variants | Same as non-relaxed |
| swizzleInt8x16Relaxed | `vperm` (no OOB check needed) |
| q15MulrInt16x8Relaxed | Same as saturating version |

#### Lowering + CodeGenerator [DONE]

**Lowering (11/11 methods):** All implemented. Each creates an LIR node with register constraints.

| Method | LIR Node(s) | Implemented |
|--------|-------------|-------------|
| `visitWasmTernarySimd128` | `LWasmTernarySimd128` | Tier 2 |
| `visitWasmBinarySimd128` | `LWasmBinarySimd128` | Tier 2 |
| `visitWasmBinarySimd128WithConstant` | `LWasmBinarySimd128WithConstant` | Final |
| `visitWasmShiftSimd128` | `LWasmConstantShiftSimd128` / `LWasmVariableShiftSimd128` | Tier 5 |
| `visitWasmShuffleSimd128` | `LWasmShuffleSimd128` | Tier 8 |
| `visitWasmReplaceLaneSimd128` | `LWasmReplaceLaneSimd128` / `LWasmReplaceInt64LaneSimd128` | Tier 1 |
| `visitWasmScalarToSimd128` | `LWasmScalarToSimd128` / `LWasmInt64ToSimd128` | Tier 1 |
| `visitWasmUnarySimd128` | `LWasmUnarySimd128` | Tier 3 |
| `visitWasmReduceSimd128` | `LWasmReduceSimd128` / `LWasmReduceSimd128ToInt64` | Tier 1 |
| `visitWasmLoadLaneSimd128` | `LWasmLoadLaneSimd128` | Final |
| `visitWasmStoreLaneSimd128` | `LWasmStoreLaneSimd128` | Final |

**CodeGenerator (18/18 methods):** All implemented. Each switches on `ins->simdOp()` or `ins->mir()->simdOp()` and calls the corresponding `masm.*()` method. Total ~50 SimdOp dispatch cases across all handlers.

#### Implementation history

| Commit | Tier | Operations |
|--------|------|-----------|
| `d2fea0ed` | 0 | Load/store/move/constant + foundation fixes |
| `037c0b62` | 1 | Splat, extract lane, replace lane |
| `1a70920f` | 2 | Bitwise ops + integer add/sub |
| `001396ee` | 3 | Integer mul, min/max, abs/neg, avg, q15 |
| `9a608576` | 4 | Integer and float comparisons |
| `9ba1e18c` | 5 | Element and whole-vector shifts |
| `9562ee9e` | 6+7 | Float arithmetic + conversions/widen/narrow |
| `b81964fd` | 8+9 | Shuffle/swizzle/permute + extended ops |
| `fa7ead1f` | 10 | Relaxed SIMD + FMA/FNMA |
| `08fecf63` | — | Complete Lowering + CodeGenerator (loadLane, storeLane, binaryWithConstant, signReplication, reduceAndBranch, visitSimd128) |

### Known debug-only issues (not blocking)
- bug1532265 (oomTest reentrancy): FIXED — pre-reserve assembler buffer space in movePtr to avoid Vector reallocation reentrancy during OOM testing.
- ion/bug1269756: FIXED (no longer reproduces).

### Lessons Learned — PPC64 Long-Branch and Stanza Bugs (2026-04-13)

**Root cause:** PPC64's `ma_b()`, `call(Label*)`, and `jump(Label*)` had no long-range path for already-bound labels. When a label was bound but beyond the instruction's displacement range, the code either wrote raw buffer offsets into load64 stanzas (never relocated to absolute addresses) or fell through to the unbound-label trap path (never resolved). This caused browser crashes (Wasm), infinite loops (Ion OSI), and stale code offsets across all JIT tiers.

**Why other backends don't have this bug:**

| Backend | How bound out-of-range is handled |
|---------|-----------------------------------|
| x86/x64 | N/A — `rel32` covers all JIT code (process-wide 2GB limit) |
| ARM64 | Trusts 128MB process limit for `B`/`BL`; conditional branches use `LabelIsOutOfRange` + invert-and-skip |
| LA64/MIPS64 | **Always** emit long form for bound labels (`ma_liPatchable + addLongJump`), never attempt short |
| RISC-V64 | `isNear()` / `BranchShort()` return-value check, fallback to `auipc+jalr` |
| PPC64 (was buggy) | Only handled unbound labels with trap stanzas; bound out-of-range silently produced wrong code |

**Why jit-tests didn't catch it:**
1. Shell tests compile single functions — labels within one function are always in range
2. Wasm test modules are small (<100 functions); browser loads 3000+ function modules (Google Maps)
3. OSI invalidation overlap requires Ion invalidation under type pressure — rare in synthetic tests
4. The bug is data-dependent: only manifests when code size exceeds ~32KB (conditional) or ~64MB (unconditional)

**Audit pattern for future porting work:** Every `label->bound()` path must have both short AND long forms:
```
if (label->bound()) {
    if (inRange(offset)) { /* short branch */ return; }
    // MUST have long-range path here:
    // 1. Emit load64 stanza with INVALID_OFFSET placeholder
    // 2. Call addLongJump(stanza, target) to register for relocation
    // 3. Emit mtctr + bctr (or bctrl for calls)
}
// Unbound: emit trap stanza for later resolution by bind()
```

**PPC64-specific size assumptions to audit:**
- `PatchWrite_NearCallSize = 40 bytes` (10 instructions) — any padding or spacing that assumes smaller call sizes (e.g., `sizeof(void*)` = 8) will be insufficient
- `ensureOsiSpace` pads 40 bytes between OSI points — but the invalidation epilogue also needs 40 bytes of clearance
- Conditional branches (BC-form) have only 16-bit displacement (±32KB); unconditional branches (B-form) have 26-bit (±32MB)

### Key Fixes (2026-04-09 — 2026-04-10)

| Commit | Fix | Impact |
|--------|-----|--------|
| `6bc67a94b9b9` | Zero-extend wasm i32 args in builtin thunks | -116 failures |
| `6f641d003177` | fcpsgn for copysign (replaces broken branch-based impl) | -1 |
| `bed5f07badaa` | QEMU-style FlushICache (dcbst+sync+icbi+sync+isync) | testFloat32 intermittent fix |
| `c2ee4bf17d90` | Eliminate ScratchRegister (r0) — pool-based only | Enables literal pool, fixes testFloat32 |
| `ae37ee0b016f` | Literal pool load64 (atomic 8-byte data patching) | -2 (waitAsync) |
| `3bc72508f754` | Fix DoubleCondition branch offset in ma_b | -12 (conversion/trunc_sat) |

---

## Existing PPC64 Support in Firefox (non-JIT)

Firefox already builds for ppc64 in interpreter-only mode:
- `xpcom/reflect/xptcall/md/unix/xptcstubs_ppc64_linux.cpp` and `xptcinvoke_ppc64_linux.cpp`
- Profiler LUL (ELF machine detection)
- Breakpad/crashreporter ELF headers
- `toolkit/moz.configure` lists `ppc64`
- `xpcom/glue/FileUtils.cpp` has `__ppc64__` check

## Architecture Quick Reference

- 32 GPRs (24 allocatable), 32 FPRs
- r0=NonAllocatable (not base in ld/st), r1=SP, r2=TOC, r3=ReturnReg, r11/r12=ScratchPool (2 regs), r13=TLS, r16=SavedScratch, r31=FP
- f0=ScratchDoubleReg, f1=ReturnDoubleReg
- 8 GPR args (r3-r10), 13 FPR args (f1-f13)
- 64-bit immediates: non-patchable via GCC-style lis+ori+rldimi (5 instructions, 20 bytes); patchable via PC-relative stanza mflr/bcl/mflr/mtlr/ld/b/.quad (8 instructions, 32 bytes)
- AssemblerBufferWithConstantPools: active (Phases 1-2, 6-7 done), pool load API pending (Phase 3)
- Branches via trap word placeholders, resolved to short or long (load-to-CTR + bctr)
- POWER9 fast paths: cnttzd/w, xxbrd, mtvsrws, mcrxrx, modsw/moduw/modsd/modud
- POWER8 fallbacks: neg+and+cntlz+subfic+isel (ctz), stwbrx pairs (bswap), sldi+mtvsrd (float32), mfxer+rlwinm+mtcrf (overflow), div+mul+subf (mod)
- Runtime detection: `HasPOWER9()` via `getauxval(AT_HWCAP2)`; test with `MOZ_PPC64_FORCE_POWER8=1`
- Wasm SIMD via AltiVec/VMX/VSX (Tiers 0-10, ~280 methods, POWER8+POWER9 paths)

---

## Phase 0: Build System Integration [DONE]

Get `JS_CODEGEN_PPC64` recognized so ppc64 JIT files compile (even as stubs).

| File | Change | Status |
|------|--------|--------|
| `js/moz.configure` | Added `ppc64` to `jit_default()`, `jit_codegen()`, `set_config`/`set_define` for `JS_CODEGEN_PPC64` | Done (46d817a) |
| `js/src/jit/moz.build` | Added `elif CONFIG['JS_CODEGEN_PPC64']:` block listing 8 source files | Done (1ebe18b) |
| `js/src/jit/moz.build` | Removed `Bailouts-ppc64.cpp` (no modern backend has it) | Done (7ee357e) |

## Phase 1: Shared Header Integration [DONE]

Added `#elif defined(JS_CODEGEN_PPC64)` / `#include` blocks to all shared dispatch headers.

| Header | What was added | Status |
|--------|----------------|--------|
| `jit/Registers.h` | `#include "jit/ppc64/Architecture-ppc64.h"` | Done (e8b8310) |
| `jit/MacroAssembler.h` | Include + ALL_ARCH/ALL_SHARED_ARCH + DEFINED_ON machinery + ppc64 in DEFINED_ON lists (PopStackPtr, push/popReturnAddress, patchFarJump, move32WithPatch, patchMove32, mul64) | Done (2309834) |
| `jit/MoveEmitter.h` | Include | Done (158c888) |
| `jit/SharedICHelpers.h` | Include | Done (bebe721) |
| `jit/SharedICHelpers-inl.h` | Include | Done (f9fd5b0) |
| `jit/SharedICRegisters.h` | Include | Done (b26ac7e) |
| `jit/Lowering.h` | Include | Done (08d210a) |
| `jit/CodeGenerator.h` | Include | Done (bed929a) |
| `jit/FlushICache.h` | PPC64 added to extern FlushICache group + inline no-op FlushExecutionContext group | Done (aec159c) |
| `config/check_macroassembler_style.py` | `"ppc64"` added to both arch name sets | Done (b20eb15) |

## Phase 2: Core Backend Stub Files [DONE]

Created 17 stub files in `js/src/jit/ppc64/` with MOZ_CRASH implementations, committed in 4 groups.

| Commit Group | Files | Status |
|-------------|-------|--------|
| Architecture + Assembler | `Architecture-ppc64.h/cpp`, `Assembler-ppc64.h/cpp` | Done (4bac77e) |
| MacroAssembler | `MacroAssembler-ppc64.h`, `-inl.h`, `.cpp` | Done (7ff266d) |
| CodeGenerator + LIR + Lowering | `CodeGenerator-ppc64.h/cpp`, `LIR-ppc64.h`, `Lowering-ppc64.h/cpp` | Done (e47a348) |
| MoveEmitter + SharedIC + Trampoline | `MoveEmitter-ppc64.h/cpp`, `SharedICHelpers-ppc64.h`, `-inl.h`, `SharedICRegisters-ppc64.h`, `Trampoline-ppc64.cpp` | Done (2e23d3f) |

### Key API Delta (Old Fork -> Current)

- **~50-100 new MacroAssembler methods**: Float16, megamorphic cache, Spectre mitigations, runtime fuses, resizable array buffers, conditional moves/loads, flexible shift/arith, pointer arithmetic, 128-bit wasm, date math helpers, iterator inline ops, fallible unbox, patching helpers
- **LIR system now YAML-based**: LIR-ppc64.h shrinks dramatically; only truly PPC64-unique LIR nodes remain
- **Warp replaced IonBuilder**: CodeGenerator visit methods changed significantly
- **InterpreterEntryTrampoline**: New generateInterpreterEntryTrampoline needed in Trampoline
- **Shared Trampoline.cpp**: Common logic extracted; per-arch files only implement generateEnterJIT, generateInvalidator, generateBailoutHandler, generateBailoutTailStub, handleFailureWithHandlerTail, generateFreeStub, generateLazyLinkStub, generateVMWrapper, generateArgumentsRectifier, generateInterpreterEntryTrampoline
- **SIMD**: Fully implemented for PPC64 via AltiVec/VMX/VSX (Tiers 0-10)

## Phase 3: Flesh Out Implementations

Now that all stub files exist and shared headers are wired, the next step is to flesh out
the MOZ_CRASH stubs with real implementations. Priority order:

| File | Lines | Status |
|------|------:|--------|
| `Assembler-ppc64.h/cpp` | 3,525 | **Done** |
| `MacroAssembler-ppc64.h` | ~1,100 | **Done** |
| `MacroAssembler-ppc64-inl.h` | ~5,300 | **Done** (incl. ~280 SIMD methods) |
| `MacroAssembler-ppc64.cpp` | ~3,300 | **Done** |
| `CodeGenerator-ppc64.cpp` | ~1,873 | **Done** |
| `Lowering-ppc64.cpp` | ~450 | **Done** |
| `Trampoline-ppc64.cpp` | ~500 | **Done** |
| `MoveEmitter-ppc64.cpp` | ~200 | **Done** |
| `SharedICHelpers-ppc64.h/-inl.h` | ~170 | **Done** |
| `AtomicOperations-ppc64.h` | ~200 | **Done** (GCC builtins) |

### Phase 3b: MacroAssembler/CodeGen/Lowering Stubs + Style Compliance [DONE]

Committed as `6e30bad2a310`. All files compile and link, binary produced, all 3 style checks pass (0 warnings).

Key work:
- **MacroAssembler-ppc64.cpp**: Real implementations for stack ops (Push ImmWord/ImmPtr/ImmGCPtr, PushBoxed), calls (5-instr load64 + mtctr + bctrl), ABI (callWithABIPre/Post), flexibleDivMod32 (divw+mullw+subf), clampDoubleToUint8, convertInt64ToDouble (mtvsrd+fcfid), nearbyIntDouble/Float32 (friz/frip/frim), farJumpWithPatch, branchTestNaNValue, wasm marker methods. Plus MOZ_CRASH stubs for all remaining PER_SHARED_ARCH/PER_ARCH methods.
- **MacroAssembler-ppc64-inl.h**: 1,604 lines of MOZ_CRASH stubs for all inline methods
- **MacroAssembler-ppc64.h**: 695 lines of MOZ_CRASH stubs for helper methods
- **CodeGenerator-ppc64.cpp**: ~100 visit* MOZ_CRASH stubs
- **Lowering-ppc64.cpp**: ~40 visit* MOZ_CRASH stubs
- **LIR-ppc64.h**: PPC64-specific LIR node definitions
- **Style fixes**: `/* static */` → `// static` for 5 methods, moved clampDoubleToUint8/subFromStackPtr outside style markers
- **Shared headers**: Wasm baseline compiler PPC64 scaffolding, various `#ifdef JS_CODEGEN_PPC64` additions

### Phase 3c: Trampoline + Critical Path Implementations [DONE]

First `./mach run` crashes at `Trampoline-ppc64.cpp:55` (`generateBailoutTailStub`), called from `JSRuntime::createJitRuntime` → `JS::InitSelfHostedCode`. The trampoline is the bootstrap code that must exist before any JIT compilation can happen.

**Priority order for getting the shell to boot:**

1. **Trampoline-ppc64.cpp** — Implement `generateEnterJIT`, `generateInvalidator`, `generateBailoutHandler`, `generateBailoutTailStub`, `generateVMWrapper`, `generatePreBarrier`. These are called during JIT runtime creation before any JS executes. Reference: `loong64/Trampoline-loong64.cpp` (~500 lines).

2. **MacroAssembler core methods** — As trampolines are implemented, they will call into MacroAssembler methods that are currently MOZ_CRASH stubs. Implement these on demand:
   - Stack: `Push(Register)`, `Pop(Register)`, `PushRegsInMask`, `PopRegsInMask`, `PopStackPtr`
   - Memory: `load32`, `store32`, `loadPtr`, `storePtr`, `load64`, `store64`
   - Branch: `branch32`, `branchPtr`, `branchTest32`, `jump`
   - Arithmetic: `add32`, `sub32`, `addPtr`, `subPtr`
   - Move: `move32`, `movePtr`, `mov`

3. **SharedICHelpers-ppc64.h/-inl.h** — Baseline IC helpers needed once the interpreter starts running

4. **MoveEmitter-ppc64.cpp** — Register/stack move resolution for parallel moves

5. **CodeGenerator visit methods** — Replace MOZ_CRASH stubs with real codegen as the shell exercises more code paths

**Iterative approach:** Run `./mach run`, crash on MOZ_CRASH, implement that method, rebuild, repeat until the shell boots and can evaluate `print("hello")`.

Implemented in 8 commits across `Assembler-ppc64.h` (1,693 lines) and `Assembler-ppc64.cpp` (1,832 lines):

1. `9256dc2107f9` -- Opcode enum (`PPCOpcodes`), `Instruction`/`InstImm`/`InstNOP` bit-field classes
2. `7979dd5e65d4` -- `Imm8`/`Imm16`/`BOffImm16`/`JOffImm26` offset classes, `Operand`
3. `18e58e17e4b7` -- `Assembler` class skeleton with `TrapTag`/`LinkBit`/`BranchBits` enums, `ABIArgGenerator`
4. `815b044a1dfe` -- Core infrastructure: `ABIArg`, conditions, buffer ops, nop/sync/trap
5. `fcc027769f57` -- Branch emission (`as_b`/`as_bc`/`as_bctr`/`as_blr`), condition codes, SPR/CR ops, compares, FP helpers
6. `119266036027` -- ALU ops, bit ops, load/store, FP/FPSCR/VSX instructions, traps, pseudo-instructions
7. `87700489d2a4` -- Label binding (3-param `bind` with trap tag stanzas), `retarget`, `invertBranch`, `processCodeLabels`, 5-instruction `WriteLoad64`/`ExtractLoad64Value`/`UpdateLoad64Value`, `PatchWrite_NearCall` (fixed old fork bugs), `PatchDataWithValueCheck`, `ToggleCall`/`ToggleToJmp`/`ToggleToCmp`, `Bind`, `TraceJumpRelocations`/`TraceDataRelocations` (modern 4-param), `UseScratchRegisterScope`
8. `ad40ab850516` -- `BOffImm16`/`JOffImm26` getDest helpers, `Imm16`/`Imm8` default constructors

Key design decisions:
- 5-instruction load64 sequence: `lis`/`ori`/`rldicr`/`oris`/`ori` (PPC64 canonical)
- Branch resolution uses trap word (`tw`) placeholders with `TrapTag` (BCTag/CallTag/BTag), resolved to short `bc`/`b`/`bl` or long load-to-CTR+`bctr` stanzas
- Fixed old fork bugs: `ExtractLoad64Value` asserting wrong opcode (`rldicl` vs `rldicr`), `PatchWrite_NearCall` emitting nops instead of `mtctr`+`bctrl`
- Modern trace APIs (4-param `TraceOneDataRelocation` with `Maybe<AutoWritableJitCode>&`)
- No `FlushICache` calls (matching LA64 pattern)

### Phase 3d: CodeGenerator, Lowering, and MacroAssembler Stubs [DONE]

All non-wasm MOZ_CRASH stubs implemented and building cleanly. Committed as `649f8414133f`.
5 files changed, 1,821 insertions(+), 157 deletions(-).

**Files modified:**
- `CodeGenerator-ppc64.cpp` — ~1,873 lines. All infrastructure methods + ~70 non-wasm visit* methods implemented.
- `CodeGenerator-ppc64.h` — `branchToBlock` templates (3 overloads + FP dispatch).
- `Lowering-ppc64.cpp` — ~450 lines. All helper methods + visitor stubs.
- `MacroAssembler-ppc64-inl.h` — ~2,666 lines. Batch 5 stubs (min/maxFloat/Double, branchTruncate*, branchAddPtr/MulPtr/NegPtr, wasmAddSubI128HI64).
- `MacroAssembler-ppc64.cpp` — speculationBarrier changed to `MOZ_CRASH()` (matching LA64).

**CodeGenerator visitors implemented:**
- Box/Unbox, integer arithmetic (Add/Sub/Mul/Div/Mod + IntPtr/I64 variants), bitwise (Not/Op + I64), shifts (I/IntPtr/I64), FP arithmetic (MathD/F, MinMax, Neg, PowHalf), FP compare/branch (CompareD/F, CompareDAndBranch/FAndBranch, TestDAndBranch/FAndBranch), truncation (TruncateD/FToInt32), int64/wasm conversions (ExtendInt32ToInt64, WrapInt64ToInt32, SignExtendInt64, WasmExtendU32Index, WasmWrapU32Index, WasmTruncateToInt32/Int64, Int64ToFloatingPoint, WasmUint32ToDouble/Float32, WasmBuiltinTruncateD/FToInt32), effective address (EA2/EA3), wide multiply (WasmMulI64WideHI64), UrshD, BigIntPtrDiv/Mod, OutOfLineTableSwitch, generateInvalidateEpilogue.

**Typed array atomics + wasm truncate visitors:** Stubbed as MOZ_CRASH("NYI") — PPC64 MacroAssembler lacks `compareExchangeJS`/`atomicExchangeJS`/`atomicFetchOpJS`/`atomicEffectOpJS` and 64-bit atomic variants. Deferred to Phase 4.

**MacroAssembler Batch 5 implementations:**
- `minFloat32`/`minDouble`/`maxFloat32`/`maxDouble` — `as_fcmpu` + branch + `as_fmr`, NaN via `as_fadds`/`as_fadd`
- `branchTruncateFloat32MaybeModUint32`/`branchTruncateDoubleMaybeModUint32` — `as_fctidz` + `as_mfvsrd` + INT64_MIN check + `as_rldicl`
- `branchTruncateFloat32ToInt32`/`branchTruncateDoubleToInt32` — delegates to `convertFloat32ToInt32`/`convertDoubleToInt32`
- `branchAddPtr(Overflow)` — sign-based overflow detection
- `branchMulPtr` — `as_mulldo` (sets XER[OV]) + `ma_b(Overflow)`
- `branchNegPtr` — `negPtr` + `branchPtr(Equal, INTPTR_MIN)`
- `wasmAddSubI128HI64` — carry chain: `as_addc`/`as_adde` or `as_subfc`/`as_subfe`

**Remaining intentional MOZ_CRASH stubs:**
- "Not supported for this target" (3), branchAdd32/branchSub32 defaults (2), float16 (2), wasm truncate checks (4), wasm atomics (4), typed array atomics (8), unreachable switch cases (2)

### Phase 3e: Runtime Bug Fixes [DONE]

Iterative bug fixing from test runs on real ppc64le hardware.

#### All Committed Fixes

| Commit | Fix | Root Cause |
|--------|-----|-----------|
| `cf0f0fadae36` | Implement CarryClear/CarrySet for branchAdd32/branchAddPtr, simplify branchNeg32 | branchAdd32 CarrySet/CarryClear hit MOZ_CRASH("NYI"); branchNeg32 used non-standard overflow check |
| `102fbf9655b4` | Fix float32 GPR<->FPR moves | `moveGPRToFloat32` used `mtvsrws` without `xscvspdpn` conversion; `moveFloat32ToGPR` used wrong extraction. Added explicit single<->double format conversion instructions |
| `7b9f2d375ede` | Fix branchRshift32 to compare against zero instead of self | `ma_cmp(dest, dest, cond)` always evaluates to Equal, making NonZero branches never fire. Broke pow32 exponentiation-by-squaring loop |
| `b6968b3c5281` | Save/restore LR in irregexp native prologue/epilogue | PPC64 LR is caller-saved; irregexp native code clobbered it without save/restore |
| `455e1b10795d` | Fix branchTruncate*MaybeModUint32 positive overflow check | Wrong overflow boundary for truncation to uint32 |
| `565272e26a0d` | Fix clampDoubleToUint8 banker's rounding | Incorrect rounding mode for clamping doubles to [0,255] |
| `db683154f010` | Fix Math.min/max -0 handling and fctidz positive overflow | min/max didn't handle -0 vs +0 correctly; fctidz overflowed on large positive values |
| `efdd0de4be9a` | Mask shift amount to 5 bits for 32-bit shifts | 32-bit shifts used full shift amount instead of masking to 0-31 |
| `c97ae049f13c` | Add Overflow/NotOverflow and CarrySet/CarryClear to InvertCondition | InvertCondition hit MOZ_CRASH for these condition codes |
| `449dc1f34ab8` | TOC corruption in `call(Register)` | r12 must hold target address for ELFv2 global entry |
| `2ec9e4803fd9` | `CallTempReg0` collision with non-allocatable r8 | Fixed register assignment |
| `2bf38ea0e8c3` | LR clobber in inline string concat IC stub | LR used as scratch in baseline IC path |
| `97a32d9df09f` | `ICTailCallReg`/`CallTempReg0` collision | Disable inline string concat stub until resolved |
| `382e2f9ea45e` | `tagValue` upper 32 bits for Int32/Boolean/Magic | 64-bit OR left garbage in upper bits |
| `5bc85b9708bf` | `pushFakeReturnAddress` patchable load64 | Used `mov(CodeLabel*)` instead of non-patchable sequence |
| `5fb5e1a525e9` | `visitModMaskI` + `ma_mod_mask` implementation | Missing entirely |
| `3527bde1ae7c` | `visitUDivOrMod` div-by-zero + bailout logic | Incorrect bailout conditions |
| `e8f1e2f1422b` | Ion visitor register clobber | All 2-operand visitors (`visitBitOpI`, `visitAddI`, `visitSubI`, `visitMulI`, `visitShiftI`, etc.) did `move32(lhs, dest); op(rhs, dest)` which clobbers rhs when rhs==dest. Converted to 3-operand PPC64 instructions (`as_or_`, `as_add`, `as_subf`, `as_mullw`, `as_slw`, etc.) |
| `37145d05a26c` | `branchSubPtr` Overflow handling | Missing case — fell through to NonZero/Zero path |
| `9dd32f9a829b` | 32-bit sign extension | `move32(Reg,Reg)` did full 64-bit copy; `add32`/`sub32`/`mul32` left upper bits dirty; `branchAdd32`/`branchSub32`/`branchMul32`/`branchNeg32` overflow detection used wrong approach |

#### Test Results (2026-04-15)

**jit-test results — GCC release build (`obj-sm-release`): 0 failures.** Both POWER9 and POWER8 (via `MOZ_PPC64_FORCE_POWER8=1`).

**jit-test results — clang debug+opt build (`obj-sm-dbgopt`):**
- Non-SIMD: **PASSED ALL** (1060/1060 ion tests). Ion bailout bugs, nearbyInt rounding, UDivOrMod aliasing, AsmJS Uint32 load, encoding bugs all FIXED.
- SIMD jit-tests (runtime-enabled): **143/191 pass** (75%), 48 fail across 12 unique test files.
- SIMD spec tests (runtime-enabled): **278/413 pass** (67%), 135 fail across 21 unique spec files.
- 2 pre-existing debug-only failures: bug1532265 (oomTest), ion/bug1269756. Not PPC64-specific.

**jstest results (debug+opt):** PASS except pre-existing non-PPC64 regressions (JSPI feature flag, Intl locale data, RegExp unicode data).

---

### Phase 3f: WASM Bug Fixes [DONE]

Iterative bug fixing for wasm test failures on real ppc64le hardware.

| Commit | Fix | Root Cause | Tests Fixed |
|--------|-----|-----------|-------------|
| `3b3f9fb95394` | Wasm baseline and Ion support (21 files, 2577+/1013-) | Initial wasm implementation | Baseline |
| Signal handler fix | kWasmTrapSignal SIGTRAP + FP_sig r31 | PPC64 tw trap = SIGTRAP not SIGILL; FP = r31 not r1 | 591→1236 |
| `callWithPatch` offset fix | Return offset AFTER 7-NOP stanza | lookupCallSite binary search failed | 443→591 |
| `ed689e5193ac` | storeImmediatePtrToStack sign-ext + needRotate64Temp | LA64 gating gaps | 438→448 |
| `d1c4fefff500` | ICTailCallReg (r8) allocatable | Wasm Ion with 6+ int args couldn't allocate r8 | 315→438 |
| `15e1bf56456b` | ABIArgGenerator >= check + MoveResolver aliases | intRegIndex_ overflow; aliased FPR no-op moves | 254→315 |
| `c47fe3a29a1c` | loadConstantFloat32 sNaN bit-preserving load | C++ double(f) cast quiets sNaN to qNaN | 254→285 |
| `f897e31f0d51` | patchFarJump register mismatch + wasm tail-call LR restore | Wrong register in far jump patching; LR not restored in tail calls | 285→206 |
| `975fc298d5ab` | Guard all synthesized division/remainder against INT_MIN/-1 | PPC64 divw(INT_MIN,-1) is UNDEFINED per Power ISA | 206→204 |
| `1a74400f5295` | i64 shift masking, float NaN comparison, truncation overflow, f32 push/pop format | Multiple: 7-bit shift field, SO bit in CR, FPSCR VXCVI, stfs/lfs for Single format | 204→119 |
| `61704233d777` | visitSubI64 Imm32 truncation | `Imm32(ToInt64(rhs))` truncated 64-bit constants to 32 bits | 119→116 |
| `7925d44e373d` | convertFloat32ToDouble NaN canonicalization + missing as_extsw in 32-bit ops + wasm inlining threshold | sNaN not quieted on promote; and32/or32/xor32/wasmLoadImpl/visitAsmJSLoadHeap/mulHighUnsigned32 missing sign-extension; PPC64 needs higher inlining limit | 116→105 |
| `11326dfe34f7` | WasmTailCallRAScratchReg = r14 | `WasmTailCallRAScratchReg` was `ABINonArgReg0` (r19), same register used by `wasmReturnCallImport`/`Indirect`/`Ref` for callee address. `CollapseWasmFrame*` overwrote it with RA. Changed to `ABINonVolatileReg` (r14). Other link-register archs use `ra`/`lr` GPR; PPC64's LR is an SPR. | 105→15 |
| `147b074d1572` | ICStubReg r7→r26, ICTailCallReg r8→r27, remove dead ArgumentsRectifierReg | PPC64 ELFv2 has no volatile non-arg GPRs (r3-r10 are all arg regs). Using arg registers for IC regs risked clobbering by ABI calls with 5+/6+ args. Moved to callee-saved regs matching MIPS64/RISC-V strategy. No test count change but eliminates a class of potential register conflicts. | 15→15 |
| `fe328a59bd2c` | CallTempReg4 r5→r8 (Bug 1 fix) | `CallTempReg4=r5=JSReturnReg`. `LMegamorphicLoadSlotPermissive` uses `tempFixed(CallTempReg4)` AND `defineReturn(JSReturnOperand=r5)` — same register. Megamorphic cache lookup clobbers saved receiver. | 15→15 |
| `4f34e6f4f78a` | visitAddI/SubI missing extsw | Overflow-checking path did as_add/as_subf + extsw(scratch) + cmpd + branch but did NOT sign-extend dest after check passed. Left garbage in upper 32 bits. | 15→15 |
| `bcc1afea5889` | FlushExecutionContext isync | PPC64 was no-op for FlushExecutionContext. After off-thread Ion compilation, main thread needs isync to discard stale prefetched instructions. icbi is broadcast (coherent) but isync is core-local. | 15→15 |
| Removed WasmBuiltins linkage area adjustment | Was WRONG, caused 62 exception/exnref failures | - | - |
| IsPlausibleStackMapKey return true | Debug-only assertion, match MIPS64/LA64 | - | - |
| PopcntTemp → Invalid() | PPC64 has native popcntd/popcntw | - | - |
| RabaldrScratchI32 = r25 | r10 conflicted with IntArgReg7 | - | - |

**How to run tests (on `tle@192.168.1.247`):**
```bash
cd ~/Work/firefox
python3 js/src/jit-test/jit_test.py obj-sm-release/dist/bin/js --timeout 300
python3 ./mach jstests --timeout 300  # needs mozconfig pointing at target build
```

## Phase 4: WASM Integration [DONE]

Fresh implementation modeled on LA64 (old fork had zero WASM support). Modified ~25 shared wasm files + PPC64-specific `WasmBCDefs.h`, `WasmBCRegDefs.h`. Includes baseline + Ion tiers, signal handler (SIGTRAP), tail calls, exception handling, GC integration.

## Phase 5: RegExp + Misc [DONE]

No PPC64-specific code needed — default paths work (CanReadUnaligned=true, register arg passing).

## Phase 6: Simulator [DONE]

Enables cross-development and testing on x86_64/ARM64 hosts.

| File | Est. Lines |
|------|------:|
| `Simulator-ppc64.h` | ~380 |
| `Simulator-ppc64.cpp` | ~4,400 |
| `GenerateABIFunctionType.py` additions | ~80 |
| Build system / integration changes | ~50 (across 10 files) |

---

## Execution Status

1. **Phase 0** — Build system [DONE]
2. **Phase 1** — Shared header wiring [DONE]
3. **Phase 2** — Stub files in `js/src/jit/ppc64/` [DONE]
4. **Phase 3a** — Assembler-ppc64.h/cpp [DONE]
5. **Phase 3b** — MacroAssembler/CodeGen/Lowering stubs [DONE]
6. **Phase 3c** — Trampoline + critical path implementations [DONE]
7. **Phase 3d** — CodeGenerator, Lowering, MacroAssembler stubs [DONE]
8. **Phase 3e** — Runtime Bug Fixes [DONE]
9. **Phase 4** — WASM implementation [DONE]
10. **Phase 3f** — WASM bug fixes [DONE]
11. **Phase 5** — RegExp + Misc [DONE]
12. **Full Firefox build** — [DONE — GCC + lld]
13. **0 jit-test failures on GCC release** — [DONE]
14. **0 jstest PPC64-specific regressions** — [DONE]
15. Debug build testing — [DONE — 2 pre-existing upstream failures only]
16. **Wasm SIMD** — [DONE — Tiers 0-10, 35+ bugs fixed, 604 tests pass on P8+P9]
17. Clang support — [TODO — NSS ppc-gcm.s]
18. **Enable SIMD at runtime** — [DONE — `wasmSimdEnabled()` returns true]
19. Fix SIMD runtime failures — [IN PROGRESS — 51+142 variants failing, 9 bug categories]
20. Upstream submission — [IN PROGRESS — cleanup done, squashing pending]
20. **Phase 6** — Simulator [DONE — 91% jit-test pass rate]

### Phase 6 Status: Simulator

**Builds on:** macOS aarch64, ARM64 Linux (Fedora 43). Zero warnings.

**jit-test results (ARM64 Linux, 2026-04-11):** 1,149 failures / ~13,400 tests (**91.4% pass rate**)
- 619 wrong results (exit code 3)
- 532 crashes (SIGSEGV)
- 0 timeouts

**Working:** Arithmetic, strings, objects, arrays, closures, classes, arrow functions, regex, Map/Set, Promises, generators, try/catch, switch, loops (local & let), template literals, destructuring, spread, async/await, Proxy, recursion, conditionals, bitwise ops.

**Known remaining issues:**
- FP-intensive loops with mixed int/float operations crash (suspected additional instruction decode issue)
- Some complex baseline-compiled code paths crash (stack corruption from recursive `callInternal`)
- ~619 tests produce wrong results (likely FP precision or specific instruction behavior)

**Critical bugs fixed:**
- `end_sim_pc` must be 4-byte aligned (blr masks `& ~3`)
- MD-form split bit fields: mb[0:4] in bits 10:6, mb[5] in bit 5 → decode as `bits(10,6) | (bit(5) << 5)`. **Not** `bits(10,5)` directly.
- MD-form SH: sh[0:4] in bits 15:11, sh[5] in bit 1 → `bits(15,11) | (bit(1) << 5)`.
- Same split pattern in `sradi` (XS-form).
- Always verify simulator field decode against the assembler's `DEF_MDFORM` / `DEF_XSFORM` encode macros.

## Remote Build/Test Environment

### PPC64BE Build box

- **Host:** `tle@192.168.122.255 via tle@192.168.1.247`
- **Architecture:** ppc64be (POWER9+, ISA v3.0B, ELFv2 ABI)
- **OS:** Debian Sid , Linux (64-bit, 65536-byte pages)
- **RAM:** 8 GiB
- **CPU:** 16 cores
- **Shell:** bash
- **Source path:** `/home/tle/Work/firefox`
- **No VCS on remote** — source is rsynced from local Mac. No git/hg/jj.

### PPC64LE Build Box

- **Host:** `tle@192.168.1.247`
- **Architecture:** ppc64le (POWER9+, ISA v3.0B, ELFv2 ABI)
- **OS:** Fedora 44, Linux (64-bit, 65536-byte pages)
- **RAM:** 64 GiB
- **CPU:** 32 cores (8 physical)
- **Shell:** fish (no heredoc — use `printf` or `bash -c`)
- **Compilers:** GCC 16.0.1, clang 22.1.1, rustc 1.96.0-nightly
- **Linkers:** ld.bfd 2.46, lld (LLVM 22), mold (incomplete PPC64 support)
- **Source path:** `/home/tle/Work/firefox`
- **No VCS on remote** — source is rsynced from local Mac. No git/hg/jj.

### Build directories:

| Directory | Config | Compiler | Wasm? | Use for |
|-----------|--------|----------|-------|---------|
| `obj-sm-release` | release, `-O2` | clang (C++), GCC (Rust/asm) | Yes | **Primary test target (Goal 1)** |
| `obj-sm-dbgopt` | debug+opt | clang | Yes | Debug investigation |
| `obj-sm-O1` | release, `-O1` | clang | Yes | Optimization level bisect |
| `obj-sm` | debug, `-O0` | clang | **NO** (disabled at runtime) | Non-wasm debugging only |
| `obj-ff-ppc64` | release, GCC+lld | GCC | Yes | Full Firefox browser |

### Syncing Source to Remote

```sh
# From local Mac — rsync changes (excludes build dirs and git)
rsync -az --delete --exclude='.git' --exclude='obj-*' \
  /Users/tle/Work/firefox/ tle@192.168.1.247:/home/tle/Work/firefox/
```

**WARNING:** `--delete` removes `mozconfig` on remote. Recreate after each rsync.

### Mozconfigs

**Release SM (Goal 1 target):**
```
ac_add_options --enable-application=js
ac_add_options --enable-optimize
ac_add_options --disable-debug
ac_add_options --disable-tests
ac_add_options --enable-jit
mk_add_options AUTOCONF=/usr/bin/autoconf
mk_add_options MOZ_OBJDIR=@TOPSRCDIR@/obj-sm-release
```

**Debug+opt SM (for debugging):**
```
ac_add_options --enable-application=js
ac_add_options --enable-debug
ac_add_options --enable-optimize
ac_add_options --disable-tests
ac_add_options --disable-jemalloc
mk_add_options AUTOCONF=/usr/bin/autoconf
mk_add_options MOZ_OBJDIR=@TOPSRCDIR@/obj-sm-dbgopt
```

**Full Firefox (Goal 3):**
```
mk_add_options MOZ_OBJDIR=@TOPSRCDIR@/obj-ff-ppc64
mk_add_options AUTOCONF=/usr/bin/autoconf
export CC=gcc
export CXX=g++
ac_add_options --enable-application=browser
ac_add_options --enable-optimize
ac_add_options --disable-debug
ac_add_options --enable-release
ac_add_options --disable-tests
ac_add_options --enable-jit
ac_add_options --with-ccache
ac_add_options --with-libclang-path=/usr/lib64
ac_add_options --without-wasm-sandboxed-libraries
ac_add_options --enable-linker=lld
```

### Building

```sh
cd ~/Work/firefox
python3 ./mach build           # full build (~2.5 min SM, ~20 min Firefox)
python3 ./mach build binaries  # C++/Rust only (skip front-end)
```

### Running Tests

```sh
JS=obj-sm-release/dist/bin/js  # or obj-sm-dbgopt/dist/bin/js

# jit-tests — save output for comparison
python3 js/src/jit-test/jit_test.py $JS --timeout 300 2>&1 > /tmp/jittest.log
grep '^FAIL ' /tmp/jittest.log | sort | uniq -c | sort -rn

# jit-tests — specific test or directory
python3 js/src/jit-test/jit_test.py $JS wasm/spec/spec/memory_fill.wast.js
python3 js/src/jit-test/jit_test.py $JS ion/

# jstests — requires mozconfig pointing at the build
python3 ./mach jstests --timeout 300

# Interactive shell
$JS
$JS --baseline-eager --no-ion
```

### Notes

- Use `python3 js/src/jit-test/jit_test.py` directly (not `./mach jit-test`) since we build with `--disable-tests`.
- `./mach build` output is saved automatically; use `./mach show-log` to review.
- Remote uses fish shell — no heredocs. Use `printf` for multi-line file creation.
- **Do NOT use `obj-sm` for wasm testing** — wasm is disabled at runtime in `-O0` builds.
- Known GCC 16 issues with DOM bindings don't affect standalone SM builds (clang is used).

---

## AssemblerBufferWithConstantPools Migration

**Status (2026-04-17):** All phases complete except Phase 5 (optional). `loadConstantSimd128` migrated to inline constant pool. All 13,556 tests pass on both POWER8 and POWER9.

### Completed Phases

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | Switch PPCBuffer to AssemblerBufferWithConstantPools | DONE |
| 2 | Implement callbacks (InsertIndexIntoTag, PatchConstantPoolLoad, WritePoolGuard, WritePoolHeader, PatchShortRangeBranchToVeneer) | DONE |
| 3 | Pool load API: loadFromConstantPool (GPR64), loadFromPoolFloat64 (FPR64), loadFromPoolSimd128 (Simd128) | DONE |
| 4 | Migrate loadConstantSimd128 to pool + fix relocation offsets and pool flush | DONE |
| 6 | Add enterNoPool/leaveNoPool guards to all multi-instruction stanzas | DONE |
| 7 | Remove executableCopy/appendRawCode overrides (inherit parent's pool-flush assertions) | DONE |

### Phase 4 Details — Bugs Found and Fixed

Three bugs were discovered and fixed during the loadConstantSimd128 migration:

**Bug 1: Relocation offsets recorded before pool flush (CRITICAL)**
All sites that recorded relocation/pending-jump offsets (`writeDataRelocation`, `addPendingJump`) did so BEFORE calling `emitLoad64Stanza`. When `enterNoPool` inside `emitLoad64Stanza` triggered a pool flush, pool data (guard branch + header + constants) was inserted, shifting the stanza to a later offset. The relocation table then pointed at pool data instead of the stanza, causing `ExtractLoad64Value` / `PatchDataWithValueCheck` to read garbage.

Fix: record all relocation offsets using the `BufferOffset` returned by `emitLoad64Stanza`, not `nextOffset()` before it. Affected sites: `movePtr(ImmGCPtr)`, `movePtr(wasm::SymbolicAddress)`, `branch(JitCode*)`, `jump(ImmPtr)`, `call(ImmPtr)`, `call(JitCode*)`, `toggledCall`, `movWithPatch`, `storeValue` (2 overloads), `pushValue`, `moveValue`.

**Bug 2: `flushBuffer()` was a no-op**
The wasm `FinishOffsets` calls `masm.flushBuffer()` before `masm.size()`, but our `flushBuffer()` was `{}`. Pool entries remained unflushed, triggering `pool_.numEntries() == 0` assertion in `size()`.

Fix: `void flushBuffer() { m_buffer.flushPool(); }`

**Bug 3: `size()` called during codegen with pending pool entries**
Alignment functions (`haltingAlign`, `nopAlign`) call `size()` in a loop during code generation. With pool entries pending, this triggered the pool-empty assertion.

Fix: `Assembler::size()` now flushes the pool via `const_cast` before calling `m_buffer.size()`.

### Phase 6 Details — enterNoPool Guard Sizes

XER-based conditions (Overflow/NotOverflow) on POWER8 emit 3 extra instructions (`mfxer` + `rlwinm` + `mtcrf`) inside `computeConditionCode`. DoubleCondition emits 1 extra (`cror`/`crorc`). POWER9 Overflow uses `mcrxrx` (1 instruction).

Worst-case `ma_b` enterNoPool sizes:
- Forward ref BCTag stanza: `enterNoPool(14)` — P8 Overflow: mfxer+rlwinm+mtcrf+bc+trap+chain+8NOPs = 14
- Long bound-label branch: `enterNoPool(14)` — P8 Overflow: mfxer+rlwinm+mtcrf+bc+stanza(8)+mtctr+bctr = 14
- `toggledCall`: `enterNoPool(10)` — stanza(8)+mtctr+bctrl = 10
- `nopPatchableToCall`/`callWithPatch`: `enterNoPool(10)` — 10 NOPs
- `call(ImmPtr)`: `enterNoPool(10)` — stanza(8)+mtctr+bctrl = 10

### Code Size Optimization

**movePtr(ImmWord):** GCC-style 5-instruction lis+ori+rldimi (20 bytes) instead of 8-instruction stanza (32 bytes). 37.5% reduction for non-patchable 64-bit loads.

**loadConstantSimd128:** Pool-based 5 instructions (20 bytes) instead of 11-13 instructions (44-52 bytes). ~60% reduction. P9: bcl+mflr+addi+lxvx+nop. P8: bcl+mflr+addi+lxvd2x+xxpermdi. Duplicate SIMD constants share a single 16-byte pool entry.

### Remaining Phase

**Phase 5: Optional movePtr(ImmWord) Pool Path**
- Could reduce non-patchable 64-bit loads from 5 instructions (GCC-style) to 3 (pool load)
- 40% further reduction on top of the 37.5% already achieved
- Key constraint: `movePtr(ImmWord)` is called from many places including `UseScratchRegisterScope` blocks where pool flushes might trigger pool guard assertions
- Approach: add `loadFromPool64` as an alternative code path, use in contexts where pool allocation is safe (not inside enterNoPool regions). Leave the 5-instruction format as the default/fallback.
- Risk: pool overhead (guard branch + header per pool) may not pay off for functions with few constants. Net positive for >=3 pool entries per function.
- Decision: deferred pending empirical code size measurements

### POWER10 (ISA v3.1) Future Path

POWER10 introduces `paddi` (prefix load-immediate, 8 bytes, 34-bit signed immediate) and `plxv`/`pstxv` (prefix vector load/store with 34-bit offset). These could dramatically reduce code size:

| Operation | Current (P8/P9) | POWER10 | Improvement |
|-----------|-----------------|---------|-------------|
| `movePtr(ImmWord)` 64-bit | 5 insns (20 bytes) | 2 `paddi` (16 bytes) or pool | 20% |
| `movePtr(ImmWord)` 34-bit | 3 insns (12 bytes) | 1 `paddi` (8 bytes) | 33% |
| Pool load (GPR64) | 3 insns (bcl+mflr+ld, 12 bytes) | 1 `pld` (8 bytes, PC-relative) | 33% |
| Pool load (Simd128) | 3-4 insns (12-16 bytes) | 1 `plxv` (8 bytes, PC-relative) | 50-75% |
| `loadConstantSimd128` | 8-10 insns (32-40 bytes) | 1 `plxv` from pool (8 bytes) | 75-80% |

Key ISA v3.1 instructions:
- `paddi RT,RA,SI,R` — prefix add-immediate with 34-bit signed value (covers ±8GB)
- `pld RT,D(RA)` / `plxv XT,D(RA)` — prefix loads with 34-bit offset (PC-relative when RA=0, R=1)
- `pcrel` forms eliminate the bcl+mflr PC-capture sequence entirely

Implementation plan:
- Add `HasPOWER10()` detection via `getauxval(AT_HWCAP2)` checking `PPC_FEATURE2_ARCH_3_1`
- `PatchConstantPoolLoad` for P10: emit single `pld`/`plxv` with PC-relative offset
- `movePtr(ImmWord)` for P10: use `paddi` for values fitting 34 bits, pool for larger
- Stanza format: could potentially shrink from 8 instructions to 4 (`paddi` pair + data) but 41+ patching sites would need audit
- Risk: POWER10 hardware availability is limited; must keep P8/P9 paths as primary

---

## Estimated Total Effort

| Category | Lines |
|---------|------:|
| Build system + shared headers | ~100-150 |
| Core backend (Phase 2) | ~18,000 (adapting ~14,000 from old fork + ~4,000 new) |
| IC/MoveEmitter/Atomics (Phase 3) | ~800 (mostly from old fork) |
| WASM (Phase 4) | ~500-1,000 |
| **Total** | **~19,000-20,000** |

The old fork provides roughly 60-70% of the core backend code, but essentially everything needs review/updating for API changes. WASM and LIR system integration are entirely new work.

## Key Files for Reference

### LA64 backend (primary reference)
- `js/src/jit/loong64/` -- 20 files, 24,796 lines
- Shares all key traits: 64-bit RISC, link register, hardware div/float, added post-FF86

### Old PPC64 fork
- `/Users/tle/Work/gecko-dev/js/src/jit/ppc64/` -- 21 files, 20,849 lines
- Based on Firefox 86.0a1, derived from TenFourFox IonPower 32-bit PPC JIT

### Current backend list
x86, x64, arm, arm64, mips64, loong64, **ppc64**, riscv64, wasm32, none
