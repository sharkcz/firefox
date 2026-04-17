# PPC64 JIT Port Plan for Firefox 151+

## Context

- **Current Firefox:** 151.0a1 at `/Users/tle/Work/firefox`
- **Old PPC64 fork:** Firefox 86.0a1 (Nov 2021, by @classilla / @chmeeedalf) at `/Users/tle/Work/gecko-dev`, commit `269883e420`
- **Target:** PPC64 little-endian, ELFv2 ABI, POWER8+ (ISA v2.07+), with POWER9 (ISA v3.0) optimizations
- **Reference backend:** LoongArch64 (LA64) — 20 files, ~24,796 lines. Added post-FF86, 64-bit RISC with link register, closest architectural match.
- **Remote test machine:** `tle@192.168.1.247` — Fedora 44, ppc64le, POWER9, 32 cores, 64GB RAM, GCC 16.0.1
- **Bug:** https://bugzilla.mozilla.org/show_bug.cgi?id=1860412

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

Release + Debug+opt: zero failures on both POWER8 and POWER9 (13,556 tests).
jstests: 21 JSPI failures only (non-PPC64, same on ARM64).
Firefox browser build: 14 seconds with `-j32`, 0 warnings.

**POWER8/POWER9 support:** Runtime detection via `getauxval(AT_HWCAP2)`. POWER9 uses native `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/moduw/modsd/modud`. POWER8 has fallback sequences for all. Test with `MOZ_PPC64_FORCE_POWER8=1`.

## Remaining Work

1. ~~Fix wasm Ion miscompilation — argon2-wasm produces wrong hash under `--wasm-compiler=optimizing`~~ **FIXED 2026-04-17**: `i64x2.extmul_{low,high}_i32x4_{s,u}` on PPC64 had a `dest == rhs` aliasing hazard (the lane-0 `mtvsrd` to `dest` clobbered DW1 of `rhs` before the lane-1 extract read it). On POWER8 the `ExtractLaneToGPR` fallback additionally trashed `ScratchSimd128Reg` between the two lane extracts. Replaced with native `vmul{e,o}{u,s}w` via `EmitVmxBinary` + `xxpermdi`, which handles both aliasing cases and works identically on POWER8 and POWER9. Regression test at `js/src/jit-test/tests/wasm/ppc64-extmul-alias.js`.
2. Extend pool-based constant loading to `loadConstantDouble`/`loadConstantFloat32`/`movePtr(ImmWord)` — blocked by `PatchConstantPoolLoad`'s implicit r12 clobber and `allocEntry`'s `enterNoPool` assertion (see details below). Simd128 pool loads are live and working.
3. Upstream submission — squash commits into reviewable patch series
4. Clang full Firefox build — blocked by NSS `ppc-gcm.s` assembly (SM shell works with clang)
5. POWER10 stubs — `HasPOWER10()` detection, `paddi`/`pld`/`plxv` fast paths (future, hardware-dependent)

## Architecture Quick Reference

- 32 GPRs (24 allocatable), 32 FPRs (mapped to VSR0-31)
- r0=NonAllocatable (not base in ld/st), r1=SP, r2=TOC, r3=ReturnReg, r11/r12=ScratchPool (2 regs), r13=TLS, r16=SavedScratch, r31=FP
- f0=ScratchDoubleReg/ScratchSimd128Reg, f1=ReturnDoubleReg
- 8 GPR args (r3-r10), 13 FPR args (f1-f13)
- 64-bit immediates: non-patchable via GCC-style lis+ori+rldimi (5 instructions, 20 bytes); patchable via PC-relative stanza mflr/bcl/mflr/mtlr/ld/b/.quad (8 instructions, 32 bytes)
- AssemblerBufferWithConstantPools: infrastructure active; `loadConstantSimd128` emits inline pool entries (Phase 4b, live). GPR64/Float64 pool-load APIs (`loadFromConstantPool`, `loadFromPoolFloat64`) are defined but not called pending a fix for `PatchConstantPoolLoad`'s implicit r12 clobber.
- Branches via trap word placeholders, resolved to short or long (load-to-CTR + bctr)
- POWER9 fast paths: cnttzd/w, xxbrd, mtvsrws, mcrxrx, modsw/moduw/modsd/modud
- POWER8 fallbacks: neg+and+cntlz+subfic+isel (ctz), stwbrx pairs (bswap), sldi+mtvsrd (float32), mfxer+rlwinm+mtcrf (overflow), div+mul+subf (mod)
- Runtime detection: `HasPOWER9()` via `getauxval(AT_HWCAP2)`; test with `MOZ_PPC64_FORCE_POWER8=1`
- Wasm SIMD via AltiVec/VMX/VSX (Tiers 0-10, ~280 methods, POWER8+POWER9 paths)

---

## Completed Phases

| Phase | Description | Status |
|-------|-------------|--------|
| 0 | Build system integration (`JS_CODEGEN_PPC64`) | DONE |
| 1 | Shared header wiring (10 headers) | DONE |
| 2 | Core backend stub files (17 files) | DONE |
| 3a-3f | Assembler, MacroAssembler, CodeGenerator, Lowering, Trampoline, MoveEmitter, SharedIC, Atomics + iterative bug fixes | DONE |
| 4 | WASM integration (baseline + Ion tiers, signal handler, tail calls, exceptions, GC) | DONE |
| 5 | RegExp + misc (no PPC64-specific code needed) | DONE |
| 6 | Simulator (91% pass rate on ARM64 Linux host) | DONE |
| SIMD | Wasm SIMD Tiers 0-10, 35+ bugs fixed, 191/191 jit-tests + all spec tests | DONE |

## Wasm SIMD

**Status:** ALL TIERS (0-10) IMPLEMENTED. 191/191 jit-tests pass on both POWER8 and POWER9.

**Implementation scope:**

| File | Methods | Role |
|------|--------:|------|
| `MacroAssembler-ppc64-inl.h` | ~280 | Emit VMX/VSX instructions |
| `CodeGenerator-ppc64.cpp` | 18 | Dispatch `simdOp()` → masm calls |
| `Lowering-ppc64.cpp` | 11 | MIR→LIR, register allocation |
| `Assembler-ppc64.h/.cpp` | ~80 | VMX/VSX instruction encodings |

**Critical infrastructure:** `Safepoints.cpp` (128-bit SetType), `RegisterContent` (v128[16]), `MoveEmitter` (SIMD128 handling), `ABIArgGenerator` (Simd128 params), `wasmLoadImpl`/`wasmStoreImpl` (Simd128), `SummarizeTrapInstruction` (lxvx/stxvx/lxvd2x/stxvd2x), `WasmBaselineCompile.cpp` (5-arg min/max).

### Architecture Lessons Learned

- **stxvx vs stfd LE byte order:** On PPC64 LE, `stxvx` places the scalar double at bytes 8-15, `stfd` at bytes 0-7. Always use `stfd`/`lfd` for scalar FP save/restore, never `stxvx`/`lxvx`.
- **VMX vs VSX register space:** VMX instructions only address VR0-31 (= VSR32-63). Our FPRs are VSR0-31. All VMX ops need copy-through-VR (+3 instructions). VSX ops work directly.
- **xxsel operand semantics:** `xxsel XT,XA,XB,XC` = `(XA & ~XC) | (XB & XC)`. Opposite of the intuitive `(XA & XC) | (XB & ~XC)`.
- **xxpermdi DM semantics:** DM bit 0 selects XA dword for result dw0, DM bit 1 selects XB dword for result dw1. DM=2 swaps both halves, not "replaces the low half".
- **VMX element-width splatting:** VMX shifts read shift count from CORRESPONDING element. `splatX4` only fills word elements — byte/halfword shifts need `splatX16`/`splatX8`.
- **PPC64 LE VMX element order swap:** VMX "high"/"low" naming is BE. On LE: `vupkhsb` unpacks the LOW Wasm lanes; `vupklsb` unpacks the HIGH.
- **Dest aliasing is a full matrix, not one case:** For every destructive SIMD helper, reason about all four cases: no-alias, `dest == lhs`, `dest == rhs`, and `lhs == rhs`. The argon2 miscompile came from handling only `dest == lhs` and assuming `dest == rhs` was fine — it wasn't, because `mtvsrd dest, RA` leaves DW1 of `dest` undefined and silently corrupts `rhs` if they alias. Prefer native VMX forms (e.g. `vmul{e,o}{u,s}w`) over extract-multiply-combine; VMX operands staged through `EmitVmxBinary`'s VR0/VR1 handle both aliasing cases for free.
- **ScratchSimd128Reg clobbering:** `ScratchSimd128Scope` and `ScratchSimd128Reg` are the same register (f0). Never use both simultaneously. The POWER8 `ExtractLaneToGPR` fallback also uses `ScratchSimd128Reg` internally — do not hold partial results in f0 across extract calls on POWER8.
- **Shuffle analysis format mismatch:** `AnalyzeSimdShuffle` transforms lane indices into specialized formats. PPC64's `vperm` expects raw byte indices (0-31). Must reconstruct from each `SimdPermuteOp`.
- **Dangling pointer from by-value return:** `ins->control()` returns `SimdConstant` by value. `.bytes()` on the temporary is a dangling pointer. Always store in a local first.
- **Verify against ISA, not comments:** Never trust AI agent analysis for PPC64 semantics. Always verify against Power ISA manual AND empirical C test programs. 16+ opcodes were initially wrong.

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

### Phase 4 — Bugs Found and Fixed

**Bug 1: Relocation offsets recorded before pool flush (CRITICAL)**
All sites recording relocation/pending-jump offsets did so BEFORE `emitLoad64Stanza`. When `enterNoPool` triggered a pool flush, the stanza shifted to a later offset. Fix: record offsets using the `BufferOffset` returned by `emitLoad64Stanza`. Affected: `movePtr(ImmGCPtr)`, `movePtr(wasm::SymbolicAddress)`, `branch(JitCode*)`, `jump(ImmPtr)`, `call(ImmPtr)`, `call(JitCode*)`, `toggledCall`, `movWithPatch`, `storeValue`, `pushValue`, `moveValue`.

**Bug 2: `flushBuffer()` was a no-op**
Wasm `FinishOffsets` calls `flushBuffer()` before `size()`. Our implementation was `{}`. Fix: `void flushBuffer() { m_buffer.flushPool(); }`

**Bug 3: `size()` called during codegen with pending pool entries**
Alignment functions call `size()` in loops during code generation. Fix: `Assembler::size()` auto-flushes the pool via `const_cast` before returning.

### enterNoPool Guard Sizes

XER-based conditions (Overflow/NotOverflow) on POWER8 emit 3 extra instructions (`mfxer`+`rlwinm`+`mtcrf`) inside `computeConditionCode`. DoubleCondition emits 1 extra (`cror`/`crorc`). POWER9 Overflow uses `mcrxrx` (1 instruction).

- `ma_b` forward ref / long branch: `enterNoPool(14)` — P8 Overflow worst case
- `toggledCall` / `call(ImmPtr)`: `enterNoPool(10)` — stanza(8)+mtctr+bctrl
- `nopPatchableToCall` / `callWithPatch`: `enterNoPool(10)` — 10 NOPs

### Code Size Optimization

| Path | Before | After | Reduction |
|------|--------|-------|-----------|
| `movePtr(ImmWord)` 64-bit | 8 insns (32 bytes) | 5 insns (20 bytes) GCC-style | 37.5% |
| `zeroDouble` / `loadConstant*(+0.0)` | 2-5 insns | 1 insn (`xxlxor`) | 50-80% |

### Pool Load Status and Constraints on Further Migration

**What's live:** Phase 4b shipped and is still in tree. `loadConstantSimd128` emits inline constant pool entries via `loadFromPoolSimd128` — around 60% code-size reduction vs the previous `movePtr × 2 + mtvsrdd` sequence. The xxlxor optimization for `zeroDouble`/`loadConstantDouble(+0.0)`/`loadConstantFloat32(+0.0f)` also shipped and is live.

**Historical note:** commit `54b768be` is titled "Revert constant pool load migration and xxlxor optimization" but actually only modified PLAN.md — no code changes. The agent that wrote it mis-diagnosed the argon2 miscompile as a pool-related issue when the real cause was an unrelated `dest == rhs` aliasing bug in the `i64x2.extmul_i32x4` helpers (fixed in commit `03a42ebec3d0`; see the "Wasm Ion i64x2.extmul_i32x4 Miscompilation" section below). Both Phase 4b and the xxlxor change are, and always have been, in tree and correct.

**What's still deferred:** `loadFromConstantPool` (GPR64) and `loadFromPoolFloat64` are defined but not yet wired into `movePtr(ImmWord)` / `loadConstantDouble` / `loadConstantFloat32`. Three real constraints block that expansion:

1. **Implicit r12 clobber:** `PatchConstantPoolLoad` uses `SecondScratchReg` (r12) for its `mflr`/`addi` without going through `UseScratchRegisterScope`. Any caller holding r12 for another purpose gets silent register corruption. Empirically produced 178 test failures when `loadConstantDouble`/`loadConstantFloat32` were naively routed to pool loads during Phase 4b development — which is why only `loadConstantSimd128` (fewer, controlled call sites) was migrated.

2. **`enterNoPool` prohibition:** `allocEntry` asserts `inhibitPools_ == 0`. `loadConstantDouble`/`loadConstantFloat32` are called from many contexts, some inside `enterNoPool` blocks (long-branch stanzas, multi-instruction patch sites). The naive migration would hit the assert on those paths.

3. **LR clobber:** `bcl 20,31,$+4` clobbers LR. Callers must not rely on LR being preserved across the pool load.

**To expand pool loads further, the mechanism needs:**
- Save/restore r12 around pool loads, or switch `PatchConstantPoolLoad` to a dedicated non-allocatable pool-base register.
- Audit all `allocEntry` call sites for `enterNoPool` conflicts; either move callers outside the no-pool region or fall back to the inline stanza there.
- Keep the argon2 reference harness (`/tmp/test_argon2_ref.js`) in the verification loop — it was blamed for Phase 4b in the previous session and is a good sanity check against similar mis-diagnosis in future migrations.

### Wasm Ion i64x2.extmul_i32x4 Miscompilation (FIXED 2026-04-17)

JetStream3 argon2-wasm produced a wrong hash under `--wasm-compiler=optimizing` because all four `i64x2.extmul_{low,high}_i32x4_{s,u}` helpers in `MacroAssembler-ppc64-inl.h` had a `dest == rhs` aliasing hazard. The old implementation:

1. Saved `lhs` to VR0 (in case `dest == lhs`), then extracted each lane pair (lane 0 and lane 1 for Low) to GPRs, multiplied, and wrote the lane-0 product to `dest` via `mtvsrd`.
2. `mtvsrd XT, RA` writes `RA` to DW0 of `XT` and **leaves DW1 undefined** (POWER9 zeros it). When `dest == rhs`, this trashed rhs's DW1 — which holds wasm i32x4 lanes 0 and 1 — so the *next* extract of rhs lane 1 returned zero.
3. On POWER8 the `ExtractLaneToGPR` fallback also used `ScratchSimd128Reg` (f0) as a temp between extract calls, independently clobbering any saved partial products held there.

**Fix:** replaced the per-lane extract+multiply with native VMX instructions (ISA 2.07, POWER8+): `vmul{o,e}uw` (unsigned) and `vmul{o,e}sw` (signed), combined with `xxpermdi`. Empirical LE layout (verified with raw asm):

- `vmulouw(a, b)` places wasm `lane0_prod` at bytes 0–7, `lane2_prod` at bytes 8–15.
- `vmuleuw(a, b)` places wasm `lane1_prod` at bytes 0–7, `lane3_prod` at bytes 8–15.

For `extmul_low_*`, merge via `xxpermdi(dest, vmule*, vmulo*, 3)` (both DW1s). For `extmul_high_*`, `xxpermdi(dest, vmule*, vmulo*, 0)` (both DW0s). `EmitVmxBinary` saves lhs/rhs to VR0/VR1 before the VMX op, so `dest == rhs` and `dest == lhs` are both handled without explicit save/restore.

**Evidence (2026-04-17, obj-sm-dbgopt, POWER9 and POWER8):**

Inputs: password `"testpassword"`, salt `[1..12]`, t=3, m=1024, p=1, argon2id, v=0x13, hashLen=24.

| Config | Raw hash (hex) |
|--------|----------------|
| Python argon2-cffi (native PPC64) reference | `60c920340f5dbf6728c1585ec0fb8614275f3c42dabf56ea` |
| `--wasm-compiler=baseline` (before + after) | matches reference |
| `--wasm-compiler=optimizing` **before** fix | `437b579d39f9ba03ab6ba4e1b48a705c4587ce81338d99a4` |
| `--wasm-compiler=optimizing` **after** fix | matches reference (POWER8 and POWER9) |
| Default tiering **after** fix | matches reference (POWER8 and POWER9) |

All 5817 wasm+simd jit-tests pass on both POWER8 and POWER9.

**Regression test:** `js/src/jit-test/tests/wasm/ppc64-extmul-alias.js` (reduced from argon2.wasm via Binaryen `wasm-reduce` with a differential baseline-vs-Ion predicate; final reducer size ≈ 486 bytes / 7 functions from 30 KB / 40 functions). Exercises all four variants with `dest == rhs` aliasing in a loop.

**Test harness (for manual verification):** `/tmp/test_argon2_ref.js` on 192.168.1.247 compares the raw 24-byte hash to `REFERENCE_HEX = 60c920340f5dbf67...` and prints `CORRECT` or `MISCOMPILED`. Use this (not the original `/tmp/test_argon2.js`), since the original's self-verify hid single-tier miscompiles.

### Remaining Phase

**Phase 5: Extend pool loads to `movePtr(ImmWord)` / `loadConstantDouble` / `loadConstantFloat32`**
- `loadConstantSimd128` already uses the pool (Phase 4b, live). This phase would route the remaining 64-bit immediate loads through it too.
- Blocked by the r12 clobber and `enterNoPool` constraints above.
- Possible fix: save/restore r12 in `PatchConstantPoolLoad`, or carve out a dedicated non-allocatable pool-base register.
- Decision: deferred — the Simd128 win is the largest single code-size improvement and it's already captured; the remaining savings don't justify the infrastructure work yet. See "Phase 5 investigation notes" below for a detailed plan if we revisit.

### Phase 5 Investigation Notes (homework, 2026-04-18)

Planning-only pass. No code changes. Summarises what we know so far so the eventual implementation starts with full context.

**Current non-pool cost (FPR constants):**

| Case | Sequence | Insns | Notes |
|------|----------|------:|-------|
| `loadConstantDouble(+0.0)` | `xxlxor dest, dest, dest` | 1 | Already optimal, no pool benefit. |
| `loadConstantDouble(16-bit)` | `li r11, v` + `mtvsrd dest, r11` | 2 | Pool would be 3 insns + 8-byte entry — worse. |
| `loadConstantDouble(32-bit signed)` | `lis r11, hi` + `ori r11, r11, lo` + `mtvsrd` | 3 | Pool neutral at best. |
| `loadConstantDouble(64-bit)` | `movePtr` 5-insn GCC stanza + `mtvsrd` | **6** | Pool = **3** insns. Clear win. Also silently uses r12 (or r16 when `dest == r12`) as `movePtr` temp today — so the pool path introduces no new r12 clobber here. |
| `loadConstantFloat32(+0.0f)` | `xxlxor` | 1 | Optimal. |
| `loadConstantFloat32(non-zero, P9)` | `lis` + `ori` + `mtvsrws` + `xscvspdpn` | 4 | Pool = 3 via `lfs` + `xscvspdpn` gone (lfs already expands to double). **1 insn saved.** |
| `loadConstantFloat32(non-zero, P8)` | `lis` + `ori` + `sldi` + `mtvsrd` + `xscvspdpn` | 5 | Pool = 2 via `lfs` alone. **3 insns saved.** |

**Pool stanza cost by hint type (already in `PatchConstantPoolLoad`):**

| Hint | Instructions | Clobbers | Notes |
|------|--------------|----------|-------|
| `PoolLoadGPR64` | `bcl` + `mflr dest` + `ld dest, disp(dest)` | LR only (dest is its own base) | Unused today. Cleanest shape — FPR doesn't have this option. |
| `PoolLoadFPR64` | `bcl` + `mflr r12` + `lfd fD, disp(r12)` | LR + r12 | Defined, never called. Target for Phase 5. |
| `PoolLoadSimd128` | `bcl` + `mflr r12` + `addi r12, r12, disp` + `lxvx/lxvd2x` + `nop`/`xxpermdi` | LR + r12 | Live in tree, 13,572 tests pass. |

**The r12 clobber is structural**, not incidental: an FPR destination cannot also be the integer base register for the subsequent `lfd`/`lxvx`, so a GPR is required. The current code hard-codes `SecondScratchReg` (r12).

**Proposed fix: switch `PatchConstantPoolLoad` pool base from `r12` to `r16` (`SavedScratchRegister`).**
- r16 is already non-allocatable (`NonAllocatableMask` includes it). Its named role is "saved scratch" — exactly this "stash a value without colliding with the scratch pool" pattern.
- Zero extra register pressure: no allocatable GPR is lost.
- `UseScratchRegisterScope`'s pool is `{r11, r12}`. Switching to r16 removes any conflict with callers that hold r12 via the scope.
- Existing r16 references are in Simulator and Trampoline (not in Ion-generated code paths), plus the `movePtr` fallback used when `dest == r12`. The pool-load stanza only runs in Ion/baseline JIT output, so the Simulator/Trampoline uses are unaffected. The `movePtr` fallback writes r16 once and consumes it once — no live-range overlap with a pool load.
- Change is local to `PatchConstantPoolLoad`'s FPR64 and Simd128 branches (~4 lines each).

**`enterNoPool` status — not currently a live issue.**
- All 17 `enterNoPool` regions in the PPC64 backend are branch/call stanzas, trap stanzas, and conditional-branch long-form veneers. None of them call `loadConstantDouble` or `loadConstantFloat32`.
- An abundance-of-caution guard in the wrapper (`if (m_buffer.isPoolInhibited()) { /* fall back to inline path */ }`) is still recommended so future no-pool regions don't silently break.

**LR clobber status — compatible with existing callers.**
- `bcl 20,31,$+4` always clobbers LR. The live Simd128 pool path already does this and passes 13,572 jit-tests plus argon2.
- Ion codegen runs LR-clobber-tolerant code because LR is saved to the frame at function prologue. Verify once during implementation that no loadConstant call happens between a prologue's raw `mflr` and the corresponding frame store (very unlikely — that's pure integer code).

**Float32 sub-decision — use `lfs` with a 4-byte pool entry.**
- Add a new hint type `PoolLoadFPR32`. Stanza: `bcl` + `mflr r16` + `lfs fD, disp(r16)`. 3 insns + 4-byte entry.
- `lfs` loads a single-precision float from memory and expands to double in the FPR, eliminating the `xscvspdpn` step entirely. Net single-instruction win over current P9 path, 3-instruction win over P8.

**Why the previous Phase 5 attempt hit 178 test failures (best inference; no original logs).**
- `PatchConstantPoolLoad` hard-codes r12. When `loadConstantDouble`/`Float32` was routed through the pool, callers that had acquired r12 via `UseScratchRegisterScope` (two sequential `Acquire()` calls) suffered silent clobber. The fix-to-r16 move eliminates this.
- A second contributor was likely `allocEntry`'s `inhibitPools_` assertion firing on at least one caller inside an `enterNoPool` region. The `isPoolInhibited()` fallback guard addresses this.
- LR clobber is less likely the main cause — Simd128 pool has the same LR clobber and works fine.

**Expected code-size impact when Phase 5 lands (back-of-envelope):**
- Wasm `f64.const` with non-canonical constants: 6 → 3 insns, saves 12 bytes per call site.
- Wasm `f32.const` with non-canonical constants: 4-5 → 3 insns, saves 4-8 bytes per call site.
- Ion codegen for arbitrary double literals in `MDiv`/range assertions/etc.: same 6 → 3 wins.
- Typical wasm module with dozens of FP constants: ~0.3–1 KB code-size reduction on Ion tier.
- No impact on the `+0.0` fast path (stays 1 insn via `xxlxor`).

**Implementation outcome (2026-04-18):**

Steps 1 and 2 landed cleanly and are in tree:

- `748e0b6c` — Step 1: switched `PatchConstantPoolLoad`'s `PoolLoadFPR64` and `PoolLoadSimd128` base from r12 to r16. 13572/13572 jit-tests on both POWER8 and POWER9.
- `ba491d9c` — Step 2: added `PoolLoadFPR32` hint + `loadFromPoolFloat32` wrapper using `lfs` (auto-expands to double). Dead code until step 3 wires it; belt-and-braces 13572/13572 on both micro-archs.

**Step 3 first attempt — `bcl + mflr + lfd/lfs` stanza — abandoned.** Built cleanly, produced correct results, but caused a ~200× runtime slowdown in hot FP-constant paths. `wasm/simd/cmp-bitselect.js` went from 0.35 s to >60 s; 53 wasm+simd tests timed out. Reverted without committing.

**Root cause — `bcl` corrupts the Return Address Stack (RAS).** The pool-load stanza's `bcl 20,31,$+4` was used to get the current PC into LR so `mflr r16` could capture it. But `bcl` is a branch-and-link: the CPU's RAS hardware treats it as a "call" and pushes a synthetic return address. Every pool load imbalanced the RAS by one entry; the surrounding function's eventual return mispredicted, costing ~20+ cycles per return. In hot loops with many FP-constant loads per iteration (typical for SIMD FP comparison/bitselect and Math-heavy code), the mispredict cost dominated.

Why `PoolLoadSimd128` doesn't hit this: SIMD constants are rare (shuffle masks, argon2's fBlaMka, etc.) — typically once per function, not once per loop iteration. The RAS hit amortizes. FP scalar constants are routine and frequently in tight loops.

**Step 3 retry — POWER9 `addpcis`-based stanza — SHIPPED 2026-04-18 (commit `3adfa647d8`).**

`addpcis rT, D` (POWER9 / ISA 3.0, DX-form) computes `rT = (CIA + 4) + EXTS(D || 0x0000)`. It is **not** a branch — no LR clobber, no RAS push. Combined with a 16-bit-displacement `lfd`/`lfs`, the POWER9 pool stanza becomes 2 real instructions plus a nop slot:

```
POWER9: addpcis r16, hi   ;  lfd/lfs fD, lo(r16)   ;  nop
POWER8: bcl 20,31,$+4     ;  mflr r16              ;  lfd/lfs fD, disp(r16)
```

The POWER8 stanza is preserved in `PatchConstantPoolLoad` for correctness but **not exercised** — the wrappers route POWER8 through the inline path to dodge the same RAS thrash. Reach is ±2 GB, trivially in range for any JIT code buffer.

Wired routes (POWER9 only; POWER8 stays inline):
- `loadConstantDouble`: `+0.0` → `xxlxor`; otherwise → pool (2 insns + nop, vs 6 inline).
- `loadConstantFloat32`: `+0.0f` → `xxlxor`; otherwise → pool via `lfs` (auto-expands single → double, drops `xscvspdpn`).

Evidence: `cmp-bitselect.js` 0.197 s (faster than the 0.35 s inline path). 13,572/13,572 jit-tests on POWER9 and POWER8. 5,825/5,825 wasm+simd. Argon2 reference hash matches under baseline, optimizing, and tiering on both micro-archs. `ppc64-extmul-alias` regression still green.

Precondition documented in the wrappers: must not be called inside an `enterNoPool` region on POWER9 (pool path hits `allocEntry`'s `inhibitPools_ == 0` assert). Audit-verified 2026-04-18 — no such call site today.

**What to NOT try again:**

- The plain `bcl + mflr + lfd/lfs` stanza for FP scalar constants in hot paths. Functionally correct, code-size win, catastrophic runtime due to RAS thrash.

**Future paths still open:**

- POWER10's `pld` / `plfd` (prefix PC-relative, ISA 3.1) — single instruction, no LR/RAS hazard. Best long-term target once hardware is broadly available. Deferred with the rest of POWER10.
- POWER8 pool migration for FP scalars — would require an alternative PC-acquisition primitive POWER8 doesn't have. No path forward without giving up RAS correctness; staying inline is the right answer.

### POWER10 (ISA v3.1) Future Path

POWER10 introduces `paddi` (8-byte prefix, 34-bit signed immediate) and `plxv`/`pstxv` (prefix vector load/store with 34-bit offset). These could dramatically reduce code size:

| Operation | Current (P8/P9) | POWER10 | Improvement |
|-----------|-----------------|---------|-------------|
| `movePtr(ImmWord)` 64-bit | 5 insns (20 bytes) | 2 `paddi` (16 bytes) | 20% |
| Pool load (GPR64) | 3 insns (12 bytes) | 1 `pld` (8 bytes, PC-relative) | 33% |
| Pool load (Simd128) | 5 insns (20 bytes) | 1 `plxv` (8 bytes, PC-relative) | 60% |
| `loadConstantSimd128` | 5 insns (20 bytes) | 1 `plxv` from pool (8 bytes) | 60% |

Implementation plan: `HasPOWER10()` via `PPC_FEATURE2_ARCH_3_1`, single `pld`/`plxv` in `PatchConstantPoolLoad`, `paddi` for 34-bit values in `movePtr`. Risk: limited hardware availability; P8/P9 paths remain primary.

---

## Performance Optimization Opportunities — Identified 2026-04-17

Audit of `MacroAssembler-ppc64-inl.h` after fixing the extmul aliasing bug surfaced a set of concrete SIMD wins. Each finding has been cross-checked against the POWER ISA reference and verified by assembling the candidate opcodes with `gcc -mcpu=power{8,9}` on the dev box. Pruned claims that turned out to rely on non-existent instructions (no `vneg{b,h}`, no `vabs{b,h,w,d}`, no VSX-direct integer add/sub/min/max).

### Tier A — concrete, low-risk wins

| # | Helper | File:line | Current | Proposed | Insns saved | Risk |
|---|--------|-----------|---------|----------|-------------|------|
| A1 | `absInt64x2` | 4055-4084 | GPR extract/arith/insert per lane (~20 insn); carries same dest==src hazard as old extmul | POWER8+: `vsubudm(0,src) + vmaxsd(src,neg)`. POWER9: `vnegd + vmaxsd`. Share VR staging. | ~13 | Low |
| A2 | `negInt32x4` | 3959-3963 | `ZeroSimd128 + EmitVmxBinary(vsubuwm)` (~5) | POWER9: `EmitVmxUnary(vnegw)` (3). POWER8 unchanged. | ~2 on P9 | Low |
| A3 | `negInt64x2` | 3965-3969 | `ZeroSimd128 + EmitVmxBinary(vsubudm)` (~5) | POWER9: `EmitVmxUnary(vnegd)` (3). POWER8 unchanged. | ~2 on P9 | Low |
| A4 | `absInt8x16` | 4033-4039 | `ZeroSimd128 + 2 × EmitVmxBinary` (~9) | Inline VR staging: `xxlor VR0=src; vsububm VR1, zero, VR0; vmaxsb VR0, VR0, VR1; xxlor dest=VR0` (~5) | ~4 | Low |
| A5 | `absInt16x8` | 4041-4046 | same pattern | inline with `vsubuhm`/`vmaxsh` | ~4 | Low |
| A6 | `absInt32x4` | 4048-4053 | same pattern | inline with `vsubuwm`/`vmaxsw` | ~4 | Low |

**Prerequisite (not yet in assembler):** `as_vnegw`, `as_vnegd`, `as_vmaxsd`, `as_vminsd`, `as_vmaxud`, `as_vminud`. All POWER8+ except `vnegw`/`vnegd` which are POWER9. Verified present in `binutils`' `-mcpu=power9` on the dev box.

### Tier B — structural pattern worth keeping in mind

`EmitVmxBinary` is called 114 times across `MacroAssembler-ppc64-inl.h`. Each call pays a 4-instruction round-trip: `xxlor VR0=lhs; xxlor VR1=rhs; vmxOp VR0,VR0,VR1; xxlor dest=VR0`. For single-VMX-op helpers this is unavoidable — the FPR-space → VR-space staging is an ISA constraint. But **whenever a higher-level op chains two or more VMX ops, the staging dominates**. The extmul fix and the abs helpers above are variations of this. When adding or reviewing any helper that does ≥ 2 VMX ops, check whether a shared VR-staging sequence can replace the pair of `EmitVmxBinary` calls.

### Tier C — applied / deferred

- **`allTrueInt8x16/16x8/32x4/64x2`:** SHIPPED 2026-04-18 (uncommitted in working tree). Rewritten to use record-form `vcmpequX. + mfocrf cr6 + rlwinm 27,31,31` (extract CR6.EQ). Roughly **12 → 6 instructions** per helper across all four element widths. Also added `as_vcmpequ{b,h,w,d}_rc` to the assembler and **fixed a pre-existing wrong `PPC_mfocrf` encoding** (was `0x7C100120` with bogus XO=144; corrected to `0x7C100026` with XO=19). The bad constant was unused before this change. Verified: 13572/13572 jit-tests on POWER9; 13571/13572 on POWER8 forced (1 unrelated `sharedbuf/growable-sab-memory-barrier-bytelength.js` flake — passed 3/3 on rerun, no SIMD or assembler involvement). Argon2 reference hash matches under default/baseline/optimizing tier.
- **`anyTrueSimd128`:** unchanged. The compare-to-zero + CR6.LT approach lands at 7 insns vs the current 6 insns (POWER9) / 7 (POWER8). No win, slight P9 regression. Left alone.
- **Pool-based `loadConstantDouble`/`loadConstantFloat32`:** SHIPPED 2026-04-18 (commit `3adfa647d8`) via POWER9 `addpcis`. POWER8 stays inline by design. See "Phase 5 Investigation Notes" above.

### Pruned — *not* opportunities despite scan suggestions

- `vneg{b,h}` — **do not exist** in any POWER ISA. Current `negInt8x16`/`negInt16x8` using `ZeroSimd128 + vsubuXm` is optimal.
- `vabs{b,h,w,d}` — **do not exist**. Abs always requires `neg + max`.
- VSX-direct integer `add`/`sub`/`min`/`max` — **do not exist**. Only logical ops (`xxland`/`xxlor`/`xxlxor`/`xxlnor`/`xxlandc`/`xxlorc`) have VSX counterparts, and those are already used (`bitwiseAndSimd128` etc.).
- Atomic barriers (compareExchange, atomicFetchOp) already correctly use `lwsync` for acq/rel and only escalate to `sync` for seqcst.

### Verification plan when applying these

1. Run full jit-tests on POWER9 **and** POWER8 (via `MOZ_PPC64_FORCE_POWER8=1`). The ExtMul bug taught us POWER8 paths can have independent issues; never ship a SIMD change verified on only one micro-arch.
2. Differential-test one representative wasm workload against baseline (e.g. argon2 via `/tmp/test_argon2_ref.js` on 192.168.1.247).
3. For each helper touched, verify all four aliasing cases: no-alias, `dest == src` (unary) or `dest == lhs` / `dest == rhs` / `lhs == rhs` (binary).

---

## Lessons Learned — Long-Branch and Stanza Bugs

Every `label->bound()` path must have both short AND long forms:
```
if (label->bound()) {
    if (inRange(offset)) { /* short branch */ return; }
    // MUST have long-range path:
    // 1. Emit load64 stanza with INVALID_OFFSET placeholder
    // 2. Call addLongJump(stanza, target) for relocation
    // 3. Emit mtctr + bctr (or bctrl for calls)
}
// Unbound: emit trap stanza for later resolution by bind()
```

PPC64-specific size constraints:
- `PatchWrite_NearCallSize = 40 bytes` (10 instructions)
- Conditional branches (BC-form): 16-bit displacement (±32KB)
- Unconditional branches (B-form): 26-bit displacement (±32MB)

---

## Lessons Learned — Detecting Ion-Only Miscompiles (argon2 post-mortem)

The `i64x2.extmul_i32x4` `dest == rhs` aliasing bug lived in tree for months while 13,000+ jit-tests passed. The technical fix was small; the detection gap is the interesting part. For future SIMD/Ion work on this backend:

- **Never trust single-tier self-verify.** `argon2_verify` internally re-runs `argon2_hash` in the same tier, so Ion's wrong computation agreed with itself and reported PASS. Any benchmark that validates its own output within one compiler tier is blind to miscompiles — you need an *external* reference. For crypto primitives, hash against a native-tool ground truth (e.g. Python `argon2-cffi`, `openssl`) before trusting a "verify succeeded" message.

- **Differential baseline-vs-Ion testing is missing and it matters.** Our SIMD spec tests assert per-tier expected values. Because both tiers passed their own assertions, the bug was invisible to CI. A smoke-test harness that runs a handful of representative wasm modules under `--wasm-compiler=baseline` and `--wasm-compiler=optimizing` and diffs observable state (memory, return values) would have flagged this on the argon2 module the first day it was checked in. Budget for this when adding new SIMD ops.

- **Cover the full aliasing matrix, not one case.** This backend had a known "dest aliasing" hazard documented in the SIMD lessons block, but only `dest == lhs` was handled. The symmetric `dest == rhs` case is equally common under Ion's linear-scan allocator, especially when the source of the op is the final destination of a local (`local.set $v (op ... (local.get $v))`). For every destructive helper, add a regression test that threads the output back through a local inside a loop — that pattern reliably steers the allocator into `dest == rhs`.

- **Label a bug by its evidence, not its hypothesis.** This was filed as "Wasm Tiering Bug" in PLAN.md, which biased follow-up investigation toward `patchFarJump`, tier-up stubs, and jump tables. None of that was involved. Costly detours disappear once you enforce: *always confirm baseline-vs-Ion agreement before building a tiering hypothesis.*

- **"Pre-existing, not caused by my change" is a triage label, not an excuse to stop.** The previous session blamed the Phase 4b pool migration for the argon2 failure and wrote a commit titled "Revert constant pool load migration…" — but the commit only edited PLAN.md, leaving the Phase 4b code in tree. A false-revert is worse than no revert: documentation and reality diverged, and the actual bug (extmul `dest == rhs` aliasing) was buried under a plausible-but-wrong story about pool data interleaving. Lesson: if you claim to revert, verify the code diff matches the commit title, and re-run the failing test against the post-revert tree before closing the investigation.

- **Always run the POWER8-forced path alongside POWER9.** POWER8 had a *second* independent bug in `ExtractLaneToGPR` (scratch clobber between extract calls). A POWER9-only verification would have declared victory after the first fix and shipped with POWER8 still broken. `MOZ_PPC64_FORCE_POWER8=1` on every SIMD-touching patch is cheap insurance.

- **`wasm-reduce` on native Binaryen + a differential predicate is the fastest path to a minimal repro.** 30 KB / 40 functions → 486 B / 7 functions in ~20 min, fully unattended. Worth the `dnf install binaryen wabt` on the dev box. Keep the harness (`/tmp/test_argon2_ref.js`, `/tmp/diff_predicate.sh`) as templates for the next Ion-only miscompile.

---

## Build Environment

### PPC64LE Build Box

- **Host:** `tle@192.168.1.247`
- **OS:** Fedora 44, ppc64le, POWER9, ELFv2 ABI
- **RAM:** 64 GiB, **CPU:** 32 cores (8 physical)
- **Shell:** fish (no heredoc — use `printf` or `bash -c`)
- **Compilers:** GCC 16.0.1, clang 22.1.1, rustc 1.96.0-nightly
- **Source path:** `/home/tle/Work/firefox`
- **No VCS on remote** — source is rsynced from local Mac.

### Build Directories

| Directory | Config | Use for |
|-----------|--------|---------|
| `obj-sm-release` | release, GCC | Primary test target |
| `obj-sm-dbgopt` | debug+opt, GCC | Debug investigation |
| `obj-ff-ppc64` | release, GCC+lld | Full Firefox browser |

### Mozconfigs

**Debug+opt SM:**
```
ac_add_options --enable-application=js
ac_add_options --enable-debug
ac_add_options --enable-optimize
ac_add_options --disable-tests
ac_add_options --disable-jemalloc
mk_add_options AUTOCONF=/usr/bin/autoconf
mk_add_options MOZ_OBJDIR=@TOPSRCDIR@/obj-sm-dbgopt
```

**Full Firefox:**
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

### Building and Testing

```sh
cd ~/Work/firefox
MOZCONFIG=obj-sm-dbgopt/.mozconfig ./mach build binaries  # C++/Rust only

JS=obj-sm-dbgopt/dist/bin/js
python3 js/src/jit-test/jit_test.py $JS --jitflags=none --format=automation -t 300 > /tmp/results.txt 2>&1
MOZ_PPC64_FORCE_POWER8=1 python3 js/src/jit-test/jit_test.py $JS --jitflags=none --format=automation -t 300 > /tmp/p8_results.txt 2>&1
```

- Use `python3 js/src/jit-test/jit_test.py` directly (not `./mach jit-test`) since we build with `--disable-tests`.
- Always save test output to a file — do not re-run slow tests to extract different information.
- **Do NOT use `obj-sm` for wasm testing** — wasm is disabled at runtime in `-O0` builds.

### Argon2-wasm Tiering Bug Reproduction

The JetStream3 argon2-wasm benchmark has a pre-existing wasm tiering bug on PPC64. Test files are at `/tmp/JetStream_argon2/` on the PPC64 machine (rsynced from the WebKit/JetStream repo `wasm/argon2/build/`).

```sh
# Setup (one-time, from local Mac):
cd /tmp && git clone --depth 1 --filter=blob:none --sparse https://github.com/WebKit/JetStream.git
cd JetStream && git sparse-checkout set wasm/argon2
python3 -c "import zlib; open('wasm/argon2/build/argon2.wasm','wb').write(zlib.decompress(open('wasm/argon2/build/argon2.wasm.z','rb').read()))"
ssh tle@192.168.1.247 "mkdir -p /tmp/JetStream_argon2"
scp wasm/argon2/build/argon2.js wasm/argon2/build/argon2.wasm tle@192.168.1.247:/tmp/JetStream_argon2/

# Run test (on PPC64):
$JS /tmp/test_argon2.js                          # default (tiering) — FAILS
$JS --wasm-compiler=baseline /tmp/test_argon2.js  # baseline only — PASSES
$JS --wasm-compiler=optimizing /tmp/test_argon2.js # Ion only — PASSES
```

The test script `/tmp/test_argon2.js` calls `argon2_hash` then `argon2_verify` with `t=3, m=1024, p=1, argon2id`. In default mode, tier-up from baseline to Ion happens between hash and verify, producing different hashes. Both compilers individually produce the correct hash (`8a97314870083b0865e6079adf63853e12a3fd1a259c66f3`, matches Python `argon2-cffi`).

The argon2 wasm module (30KB, 40 functions) uses SIMD (`i64x2.extmul_low_i32x4_u`, `i8x16.shuffle`) in its fill_block function (func 21, 11 v128 locals) and has extreme register pressure in Blake2b compress (func 3, 22 i64 locals). The isolated SIMD G-round test (`js/src/jit-test/tests/wasm/ppc64-argon2-tiering.js`) passes — the full module's complexity is needed to trigger the bug.
