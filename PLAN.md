# PPC64 JIT Port Plan for Firefox 151+

## Context

- **Current Firefox:** 151.0a1 at `/Users/tle/Work/firefox`
- **Old PPC64 fork:** Firefox 86.0a1 (Nov 2021, by @classilla / @chmeeedalf) at `/Users/tle/Work/gecko-dev`, commit `269883e420`
- **Target:** PPC64 little-endian, ELFv2 ABI, POWER8+ (ISA v2.07+), with POWER9 (ISA v3.0) optimizations
- **Reference backend:** LoongArch64 (LA64) — 20 files, ~24,796 lines. Added post-FF86, 64-bit RISC with link register, closest architectural match.
- **Remote test machine:** `tle@192.168.1.247` — Fedora 44, ppc64le, POWER9, 32 cores, 64GB RAM, GCC 16.0.1
- **Bug:** https://bugzilla.mozilla.org/show_bug.cgi?id=1860412

## Status (2026-04-19)

**SpiderMonkey JIT + Full Firefox: FULLY WORKING. Phase 2.1 + full-port correctness audit + 9 SIMD VR-clobber fixes all landed.**

**Browser benchmarks (POWER9):**
- Speedometer 3.1: Runs to completion
- JetStream 3.0:
  - **Firefox browser, POWER9 default: 37.05 pts** (2026-04-19, post-audit fixes)
  - SM shell, POWER9 default = 36.82 pts; POWER8 forced = 35.50 pts (2026-04-18, pre-audit baseline)
  - The ~3.6% POWER9→POWER8 gap is from the VR-staged abs/neg fallbacks, inline FP constant loads, and rldimi-based replaceLane.
- Google Maps: Functional with full Wasm tiering
- Google Earth: Functional (requires WASM_SUPPORTS_HUGE_MEMORY)

**jit-test results (2026-04-19, post Phase 2.1 stragglers fix):**

| Build / suite | POWER9 default | POWER8 forced |
|-------|--------|--------|
| Release (GCC) | **PASSED ALL** | **PASSED ALL** |
| `wasm/simd` (--jitflags=all) | **PASSED ALL** | **PASSED ALL** |
| `wasm/spec/spec/simd` (--jitflags=ion) | **PASSED ALL** | — |
| Full `wasm/` (--jitflags=ion) | **PASSED ALL** | — |
| `wasm/ppc64-simd-vr-clobber` regression | **PASSED ALL** | **PASSED ALL** |

<sup>* POWER8-forced occasionally shows 1 sporadic failure in `sharedbuf/growable-sab-memory-barrier-bytelength.js` unrelated to PPC64 (passes 30/30 in isolation; only fails under heavy concurrent load). See `feedback_verify_flakes.md`.</sup>

Release + Debug+opt: zero PPC64-specific failures on both POWER8 and POWER9 (13,572 tests).
jstests: 21 JSPI failures only (non-PPC64, same on ARM64).
Firefox browser build: 14 seconds with `-j32`, 0 warnings.

**Known pre-existing failure** (not from PPC64 work): `gc/oomInRegExp2.js` under `--jitflags=ion` (`--baseline-eager` and `--ion-eager` configs only) — `double free or corruption (!prev)` in `BaselineCompile` teardown. PPC64-specific (ARM64 passes), exists at every git checkpoint we can build (Phase 1.1 onward). Only fires under OOM simulation; production code paths unaffected. Investigation deferred — see also "Detecting Ion-Only Miscompiles" lessons section below.

**Important caveat about "POWER8 forced" testing:** `MOZ_PPC64_FORCE_POWER8=1` only flips runtime gating (`HasPOWER9()` returns false); the underlying CPU still executes whatever instructions are in the code stream. Our dev box is POWER9, so any path that emits a POWER9-only instruction *unconditionally* would silently pass our "POWER8 forced" suite and crash on real POWER8 silicon. The original four such cases (ungated `xxinsertw` in SIMD `replaceLane*` / `convertFloat64x2ToFloat32x4` helpers) were caught by the PR Review and **FIXED 2026-04-18** with explicit POWER8 fallbacks. The general gap remains: acquiring POWER8 hardware (or a QEMU-power8 CI lane) is the way to validate the fallbacks against real silicon.

**POWER8/POWER9 support:** Runtime detection via `getauxval(AT_HWCAP2)`. POWER9 uses native `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/moduw/modsd/modud`. POWER8 has fallback sequences for all. Test with `MOZ_PPC64_FORCE_POWER8=1`.

## Remaining Work

**All HIGH-severity correctness items are closed.** PR Review HIGH-1 through HIGH-13 (22 findings) and the 9 Phase 2.1 stragglers (audit 2026-04-19) all landed. The PR Review section below has full per-item status; this list is just the forward-looking residue.

1. ~~Wasm Ion `i64x2.extmul_i32x4` argon2 miscompilation~~ **FIXED 2026-04-17** (`03a42ebec3`).
2. ~~Pool-based `loadConstantDouble`/`loadConstantFloat32`~~ **PARTIALLY DONE** via POWER9 `addpcis` (`3adfa647d8`). POWER8 stays inline by design.
3. ~~Wasm trap-site / constant-pool ordering bug~~ **FIXED 2026-04-18** (`369119f68c`).
4. ~~PR Review HIGH-1 through HIGH-13 (22 findings)~~ **ALL CLOSED 2026-04-18/19.** See PR Review section for per-item status.
5. ~~Phase 2.1 stragglers — 9 SIMD helpers (negInt*x*, extAddPairwise*, unsignedWidenHighInt32x4) clobbering allocatable VR1-VR5~~ **FIXED 2026-04-19** (commits `af04d3f67c`, `6bb62d7e07`, `8f90d81858`, `99858efb56`). Regression test `wasm/ppc64-simd-vr-clobber.js` (`4f87f7aaf7`).
6. ~~Full-port correctness audit (5 categories: branch/cmp, load/store, arithmetic/shifts, float/NaN, atomics+SIMD+frame)~~ **DONE 2026-04-19** (`b555008139`). Plus move32-callers cross-arch audit — clean.

**Open / deferred:**

- **MED items from the audit** (no observed miscompile, callers re-normalize):
  - `cmp8Set`/`cmp16Set` Eq/NEq goes through signed-extend path while sibling `branch8`/`branch16` uses zero-extend (audit M1; bitwise-equivalent for Eq/NEq, stylistic inconsistency).
  - `compareExchange` 32-bit unconditionally sign-extends output vs ARM64 zero-extends (CompareExchangeJS callers re-normalize).
  - `branchTruncateFloat32MaybeModUint32` fallible vs ARM64/RISC-V infallible (deopt only).
  - `branchAdd32`/`branchSub32` Overflow path uses `SecondScratchReg` directly (brittle, no observed bug).
  - `pushReturnAddress`/`popReturnAddress` and `EmitPreBarrier push(r0)` decrement SP by 8 — breaks 16-byte JitStackAlignment, currently masked by `setupUnalignedABICall` realigning before C calls.
  - `mulHighUnsigned32` sign-extends vs cross-arch zero-extends; `lshiftPtr`/`rshiftPtr` Register variant doesn't mask shift count — both LOW-severity latent API hazards with no current callers.
- **Compare-exchange-fail-path reservation leak** (PR Review MED). Three workarounds evaluated; all pessimise the success path. **Deferred** — hazard is narrow per ISA (interrupts/context switches/other stwcx clear reservations).
- **`computeConditionCode` r0 clobber on POWER8 overflow path** (PR Review MED). Refactor identified but ~30 LOC cross-file change; no current code path hits it. **Deferred.**
- **`gc/oomInRegExp2.js` under `--jitflags=ion`** — pre-existing PPC64-specific double-free in BaselineCompile teardown under OOM simulation. Exists at every git checkpoint we can build. Production code paths unaffected. **Deferred.**
- **Upstream submission** — squash commits into reviewable patch series.
- **Clang full Firefox build** — blocked by NSS `ppc-gcm.s` assembly (SM shell works with clang).
- **POWER10 stubs** — `HasPOWER10()` detection, `paddi`/`pld`/`plxv` fast paths (future, hardware-dependent).
- **Acquire POWER8 hardware** (or QEMU-power8 CI lane) to close the test gap that `MOZ_PPC64_FORCE_POWER8=1` doesn't cover.

## Architecture Quick Reference

- 32 GPRs (24 allocatable), 32 FPRs (mapped to VSR0-31)
- r0=NonAllocatable (not base in ld/st), r1=SP, r2=TOC, r3=ReturnReg, r11/r12=ScratchPool (2 regs), r13=TLS, r16=SavedScratch, r31=FP
- f0=ScratchDoubleReg/ScratchSimd128Reg, f1=ReturnDoubleReg
- 8 GPR args (r3-r10), 13 FPR args (f1-f13)
- 64-bit immediates: non-patchable via GCC-style lis+ori+rldimi (5 instructions, 20 bytes); patchable via PC-relative stanza mflr/bcl/mflr/mtlr/ld/b/.quad (8 instructions, 32 bytes)
- AssemblerBufferWithConstantPools: infrastructure active. `loadConstantSimd128` emits inline pool entries (Phase 4b, live). `loadConstantDouble`/`loadConstantFloat32` route through pool on POWER9 via `addpcis`-based stanza (Phase 5 retry, commit `3adfa647d8`); POWER8 stays inline by design (RAS-thrash hazard). `loadFromConstantPool` (GPR64) is defined but unused — `movePtr(ImmWord)` migration is gated on lower expected payoff vs. the FP constant work.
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

**Status (2026-04-18):** Phases 1-4b complete. Phase 5 step 1+2 complete (r12→r16 base switch and `PoolLoadFPR32` hint). Phase 5 step 3 retry **shipped** via POWER9 `addpcis` for `loadConstantDouble`/`loadConstantFloat32` (commit `3adfa647d8`); the original `bcl`-based attempt was abandoned after a ~200× runtime regression (RAS thrash). `movePtr(ImmWord)` is still inline. All 13,572 jit-tests pass on both POWER8 forced and POWER9.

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

**What shipped since the original blocker analysis:**

- **r12 clobber resolved** (commit `748e0b6c`, Phase 5 step 1): `PatchConstantPoolLoad` now uses r16 (`SavedScratchRegister`, non-allocatable) instead of r12. No more conflict with `UseScratchRegisterScope`.
- **POWER9 `addpcis` removes the LR/RAS hazards** (commit `3adfa647d8`, Phase 5 step 3 retry): the new POWER9 stanza is `addpcis r16, hi; lfd/lfs fD, lo(r16); nop` — no `bcl`, no LR clobber, no RAS push. POWER8 stays inline by design (no equivalent PC-acquisition primitive without RAS thrash).
- **`enterNoPool` audit:** All 17 `enterNoPool` regions in the PPC64 backend are branch/call/trap stanzas — none of them call `loadConstantDouble`/`loadConstantFloat32`, so the `inhibitPools_ == 0` assert isn't reachable today. The wrappers document the precondition for future call sites.

**What's still inline (not pool-migrated):**

- `movePtr(ImmWord)` 64-bit values: 5-insn GCC-style `lis+ori+rldimi` stanza. Pool migration would save 2 instructions on POWER9 but adds an LR-free PC-acquisition requirement (we'd need addpcis at every site). Not yet attempted — payoff smaller than FP constants since GPR64 immediates are less hot in typical JS.
- `loadConstantDouble`/`loadConstantFloat32` on POWER8: stays inline (5–6 insns) because no RAS-safe PC primitive exists pre-POWER10. Re-evaluate when POWER10 (`pld`/`plfd`) becomes a target.

**Verification harness:** keep `/tmp/test_argon2_ref.js` on 192.168.1.247 in the loop for any future pool-migration work — the previous session blamed Phase 4b for an unrelated bug, and a differential native-vs-Ion check catches that class of mistake.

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

**Phase 5 status (2026-04-18):** SHIPPED for `loadConstantDouble`/`loadConstantFloat32` on POWER9 via `addpcis` (commit `3adfa647d8`). POWER8 stays inline by design (RAS-thrash). The investigation notes below capture the design path and the `bcl` postmortem.

**Still open within Phase 5 (low priority):** route `movePtr(ImmWord)` through the pool too. Would save ~2 insns per 64-bit GPR immediate load on POWER9. Not yet attempted — payoff smaller than FP constants and `movePtr` is widely called (more risk for less benefit).

### Phase 5 Investigation Notes (historical, 2026-04-18)

This section is the pre-implementation design analysis. **The outcome (which differs in some details from the planning) is documented at the bottom of the section: "Implementation outcome (2026-04-18)" and "Step 3 retry — POWER9 `addpcis`-based stanza — SHIPPED".** Read those first if you only care about the current state. The rest of this section is preserved for the design rationale and the `bcl`-stanza postmortem.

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
| `PoolLoadGPR64` | `bcl` + `mflr dest` + `ld dest, disp(dest)` | LR only (dest is its own base) | Still unused today. `movePtr(ImmWord)` could route through this on POWER9 if rewritten via `addpcis` to drop the LR clobber. |
| `PoolLoadFPR64` | (POWER9, current) `addpcis r16, hi` + `lfd fD, lo(r16)` + `nop` | none (no LR, no RAS) | **LIVE since 2026-04-18.** Used by `loadConstantDouble` non-zero path. Replaced the original `bcl + mflr r12 + lfd r12` design after the RAS-thrash postmortem. |
| `PoolLoadFPR32` | (POWER9, current) `addpcis r16, hi` + `lfs fD, lo(r16)` + `nop` | none | **LIVE since 2026-04-18.** Used by `loadConstantFloat32` non-zero path. `lfs` auto-expands single → double, dropping `xscvspdpn`. |
| `PoolLoadSimd128` | `bcl` + `mflr r16` + `addi r16, r16, disp` + `lxvx/lxvd2x` + `nop`/`xxpermdi` | LR + RAS push (rare hit, amortizes) | Live since Phase 4b. Base register switched from r12 to r16 in commit `748e0b6c` (Phase 5 step 1). |

**The r12 clobber was structural** (now resolved): an FPR destination cannot also be the integer base register for the subsequent `lfd`/`lxvx`, so a GPR is required. The original code hard-coded `SecondScratchReg` (r12); commit `748e0b6c` switched to r16 (`SavedScratchRegister`, non-allocatable, no `UseScratchRegisterScope` conflict).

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

### Tier A — concrete, low-risk wins (SHIPPED 2026-04-17, commit `d6f53caea3`)

All six items landed in a single commit — "Optimize SIMD abs and neg helpers with native VMX and shared VR staging". The required emitters (`as_vnegw`/`vnegd`/`vmaxsd`/`vminsd`/`vmaxud`/`vminud`) were already present in `Assembler-ppc64.{h,cpp}`.

| # | Helper | File:line (current) | Old | New | Insns saved |
|---|--------|---------------------|-----|-----|-------------|
| A1 | `absInt64x2` | `MacroAssembler-ppc64-inl.h:4175` | GPR extract/arith/insert per lane (~20 insn); carried same `dest==src` hazard as the old extmul | POWER9: `vnegd + vmaxsd` inline VR-staged (4 insn). POWER8: `vsubudm + vmaxsd` inline VR-staged (~7 insn) | ~13 on P9; ~13 on P8 |
| A2 | `negInt32x4` | `:4045` | `ZeroSimd128 + EmitVmxBinary(vsubuwm)` (~5) | POWER9: `EmitVmxUnary(vnegw)` (3); POWER8 fallback unchanged | ~2 on P9 |
| A3 | `negInt64x2` | `:4058` | `ZeroSimd128 + EmitVmxBinary(vsubudm)` (~5) | POWER9: `EmitVmxUnary(vnegd)` (3); POWER8 fallback unchanged | ~2 on P9 |
| A4 | `absInt8x16` | `:4137` | `ZeroSimd128 + 2 × EmitVmxBinary` (~9) | Inline VR staging: `xxlxor zero; xxlor VR0=src,VR1=0; vsububm VR1; vmaxsb VR0; xxlor dest=VR0` (~6) | ~3-4 |
| A5 | `absInt16x8` | `:4147` | same pattern | inline with `vsubuhm`/`vmaxsh` | ~3-4 |
| A6 | `absInt32x4` | `:4157` | same pattern | POWER9: `vnegw + vmaxsw` inline (4); POWER8: `vsubuwm + vmaxsw` inline (~6) | ~3-4 on P8; ~5 on P9 |

### Tier B — structural pattern worth keeping in mind

`EmitVmxBinary` is called 114 times across `MacroAssembler-ppc64-inl.h`. Each call pays a 4-instruction round-trip: `xxlor VR0=lhs; xxlor VR1=rhs; vmxOp VR0,VR0,VR1; xxlor dest=VR0`. For single-VMX-op helpers this is unavoidable — the FPR-space → VR-space staging is an ISA constraint. But **whenever a higher-level op chains two or more VMX ops, the staging dominates**. The extmul fix and the abs helpers above are variations of this. When adding or reviewing any helper that does ≥ 2 VMX ops, check whether a shared VR-staging sequence can replace the pair of `EmitVmxBinary` calls.

### Tier C — applied / deferred

- **`allTrueInt8x16/16x8/32x4/64x2`:** SHIPPED 2026-04-18 (uncommitted in working tree). Rewritten to use record-form `vcmpequX. + mfocrf cr6 + rlwinm 27,31,31` (extract CR6.EQ). Roughly **12 → 6 instructions** per helper across all four element widths. Also added `as_vcmpequ{b,h,w,d}_rc` to the assembler and **fixed a pre-existing wrong `PPC_mfocrf` encoding** (was `0x7C100120` with bogus XO=144; corrected to `0x7C100026` with XO=19). The bad constant was unused before this change. Verified: 13572/13572 jit-tests on POWER9; 13571/13572 on POWER8 forced (1 unrelated `sharedbuf/growable-sab-memory-barrier-bytelength.js` flake — passed 3/3 on rerun, no SIMD or assembler involvement). Argon2 reference hash matches under default/baseline/optimizing tier.
- **`anyTrueSimd128`:** unchanged. The compare-to-zero + CR6.LT approach lands at 7 insns vs the current 6 insns (POWER9) / 7 (POWER8). No win, slight P9 regression. Left alone.
- **Pool-based `loadConstantDouble`/`loadConstantFloat32`:** SHIPPED 2026-04-18 (commit `3adfa647d8`) via POWER9 `addpcis`. POWER8 stays inline by design. See "Phase 5 Investigation Notes" above.
- **`min/maxDouble`, `min/maxFloat32` POWER9 J-form:** SHIPPED 2026-04-19 (commit `a3f0bbd372`). Added `as_xsmaxjdp` / `as_xsminjdp` (XX3-form, XO=144/152, encodings verified against binutils) and short-circuit `HasPOWER9()` paths in all four helpers. Per-call shrinks from 12-15 insns of `fcmpu` + branch + sign-bit fixup down to **1 instruction**. The Float32 helpers reuse the double-precision J-form because PPC stores f32 in FPRs as f64 — semantics-equivalent for normal/inf/NaN/±0 values that already round-tripped through f32. Verified all 19 ECMA-262 corner cases (±0, NaN-either-side, ±Inf, ordinary ints/floats) bit-identical between J-form and `fcmpu` fallback; new regression test at `js/src/jit-test/tests/math-min-max-corner-cases.js` exercises both Baseline and Ion. 13573/13573 jit-tests on POWER9 default AND POWER8 forced.
- **`SplatImm8` → POWER9 `xxspltib`:** SHIPPED 2026-04-19 (commit `e7f809bf00`). Replaced the `loadConstantSimd128(SimdConstant::CreateX16(...))` 3-insn inline-pool dance with a single `xxspltib VT, IMM8`. Saves ~2 insns per call across `leftShift`/`rightShift`/`unsignedRightShiftInt8x16(Imm32, ...)`. Encoding `0xF00002D0` (XX1-form, XO=360) verified against binutils; splat semantics empirically verified across {0, 0x80, 0xab, 0xff}.
- **`compareInt{8,16,32}x*(NotEqual)` → POWER9 `vcmpne{b,h,w}`:** SHIPPED 2026-04-19 (same commit `e7f809bf00`). Short-circuit `HasPOWER9() && cond == NotEqual` in the three compare helpers; uses `EmitVmxBinary` with native vcmpne instead of `EmitVmxBinaryNot` (compare-then-xxlnor). 5 → 4 insns per NE call × 3 widths. Encodings `0x10000007/47/87` (VX-form, XO=7/71/135) verified against binutils; semantics empirically verified (vcmpne XOR vcmpequ = all-ones for every element). No `vcmpned` exists, so `compareInt64x2(NotEqual)` still uses the xxlnor fallback.
- **Sub-word atomics native `lbarx`/`lharx`/`stbcx.`/`sthcx.`:** SHIPPED 2026-04-19 (commit `ccc8029575`). Replaced the round-down-to-word + mask + RMW dance in CompareExchange / AtomicExchange / AtomicFetchOp / AtomicEffectOp sub-word paths with native byte/half load-reserve and store-conditional (POWER7+, well below our baseline). Per-call drops from ~13-15 insns down to ~5-7. lXarx zero-extends, so unsigned canonical is free; stXcx. only stores low 8/16 bits of RS, so no pre-mask needed. Cross-arch `valueTemp`/`offsetTemp`/`maskTemp` parameters kept in the signature (still allocated by lowering) but only `valueTemp` is used now. Required `WasmSummarizeInsn.cpp` to learn the four new XO codes (lbarx 52, lharx 116, stbcx. 694|Rc, sthcx. 726|Rc) — debug builds fire `MOZ_ASSERT(valid)` on every wasm sub-word atomic without it. Encodings verified against binutils. 13573/13573 jit-tests on POWER9 default AND POWER8 forced; argon2-wasm reference hash matches bit-identical. Also closes the MED-3 "round-down dance is awkward" reviewer concern.

### POWER9 round 2 assessment (2026-04-19)

Empirically tested against binutils + POWER9 silicon on dev box:

- **`lwat / stwat / ldat / stdat`** (atomic fetch-and-op, ISA 3.0 §4.4.2). **NO-GO.** Verified on dev box: `lwat` with FC=0 (Fetch&Add) executed without SIGILL but did **not** perform the add — POWER9 silicon implements unsupported FC values as no-ops per ISA footnote. Cannot be relied upon cross-implementation.
- **`vextsb2w / vextsh2w / vextsb2d / vextsh2d / vextsw2d`** (in-lane sign-extend, ISA 3.0). Encodings verified via binutils. **DEFERRED — no callers.** Our widening helpers use `vupklsb/h/w` which **widen lane count** (different op family). No current code has the "low N bits meaningful, sign-extend within same lane" pattern.
- **`xxbrh / xxbrw / xxbrq`** (VSX byte-reverse, ISA 3.0). Encodings verified (`xxbrh = 0xF007076C`, `xxbrw = 0xF00F076C`, `xxbrq = 0xF01F076C` base, matching `PPC_xxbrd = 0xF017076C` pattern). **DEFERRED — no callers.** Only byte-reverse caller is `byteSwap64` which already uses `xxbrd`; `byteSwap32` is GPR-only and POWER9 lacks GPR-direct byte-reverse (added in POWER10 as `brw`).
- **`xststdcdp / xvtstdcdp`** (test data class, ISA 3.0). **MARGINAL.** Could collapse fused NaN/Inf/Zero/Subnormal checks. Current NaN-only checks are 2 insns (`fcmpu` + `ma_b`); xststdcdp variant would also be 2 insns. Win only emerges if multiple data classes need OR-checking — not a current pattern.
- **`setb`** (set boolean from CR, ISA 3.0). **NO USE.** The −1/0/+1 tristate pattern doesn't appear in our codegen; CR-to-int needs are met by `isel`.

### Structural Phase: move Simd128 allocation to VR-namespace

Current state: `FloatRegister` of kind `Simd128` shares encoding 0-31 with FPRs (Single/Double). VMX ops cannot address VSR0-31, so every VMX-op call (`EmitVmxBinary`/`Unary`/`Ternary`/`BinaryNot`) pays a 4-insn VR-staging round-trip: `xxlor_vsr VR0 ← src1; xxlor_vsr VR1 ← src2; vmxOp VR0,VR0,VR1; xxlor_vsr dest ← VR0`. There are **94** such call-sites in `MacroAssembler-ppc64-inl.h` plus 148 raw `as_xxlor_vsr` uses inside helpers — substantial dynamic cost across SIMD codegen.

Goal: move Simd128 encoding to VR-namespace (32-63 = VR0-31 = VSR32-63) so VMX ops emit directly with no staging. Per-call savings: ~3-4 insns per VMX op. ABI side-benefit: v20-v31 are callee-saved per ELFv2, so SIMD values surviving function calls no longer always need spill (currently every Simd128 is treated as volatile).

| Phase | Scope | Behavior change | Risk |
|---|---|---|---|
| **1.0** ✅ SHIPPED 2026-04-19 (commit `15652ad540`) | Unify `XX3Form` helper to handle 6-bit VSR encoding (TX/TA/TB bits). Covers `xxlor`/`xxland`/`xxlxor`/`xxlnor`/`xxlandc` + `DEF_VSX_CMP` macro callers. | NOOP (encoding stays 0-31 today; high-bit terms evaluate to 0) | Low — verified 13573/13573 on P9 default + P8 forced |
| **1.1** ✅ SHIPPED 2026-04-19 (commit `9b03c1f83a`) | Added `XX1Form`/`XX1FormMfvsr`/`XX2Form`/`XX4Form` helpers; migrated 17 inline VSX encoders (`xxsel`, `xxpermdi`, `xxspltw`, `xxinsertw`, `xxextractuw`, `mtvsrd`, `mfvsrd`, `mtvsrdd`, `mfvsrld`, `mtvsrws`, `mtvsrwz`, `xsmaxjdp`, `xsminjdp`, `xxbrd`, `xscvdp*`/`xscvsp*`, `lxvx/stxvx`, `lxvd2x/stxvd2x`, `DEF_VSX_UN` macro for `xvabs*/xvneg*/xvsqrt*/xvr*/xvcv*`). All NOOP today — same encoded bytes as before. | NOOP — verified 13573/13573 P9 + P8 forced | Low |
| **1.2** ✅ SHIPPED 2026-04-19 (bundled in `9b03c1f83a`) | Added `& 31` masks to VMX `FloatRegister`-taking encoders (`vspltb`, `vsplth`, `vsldoi`) so VR fields stay 5-bit under Phase 2's wider Simd128 encoding. NOOP today. | NOOP | Low |
| **2.0a (attempted, REVERTED 2026-04-19, commit `f87bb89e7a`)** | Refactor PushRegsInMask/PopRegsInMaskIgnore/storeRegsInMask Simd128 paths to use single `stxvx`/`lxvx` instead of `storeDouble + xxpermdi + storeDouble + xxpermdi` dance | **NOT SAFE in isolation** — broke 4 bailout tests. See lesson below. | High — must land with the rest of Phase 2 atomically |
| **2.0** ✅ SHIPPED 2026-04-19 (commit `60647b071c`) | Architecture: Simd128 encoding → 32-63, allocation pool moves to VR-namespace, `ScratchSimd128Reg` → v0 (separate from f0), `NonVolatileMask` includes v20-31 for Simd128, `NonAllocatableMask` for Simd128 separate from FPR. Bailout `AllRegs` excludes Simd128 (Ion never has SIMD live). `RegisterContent` shrunk to 8 bytes (drop v128 union member). `SpillSlotSize` hardcoded to 16. `PushRegsInMask`/`PopRegsInMaskIgnore`/`storeRegsInMask` use natural per-kind sizes via `stxvx`/`lxvx` for Simd128. `PatchConstantPoolLoad` PoolLoadSimd128 sets TX bit. `loadFromPoolSimd128` masks dest to 5 bits. | **Semantic change** | Shipped — every helper that did inline `xxlor_vsr` to VR1+ became latently-buggy, fixed in 2.1. |
| **2.1** ✅ SHIPPED 2026-04-19 (13 commits) | Rewrite all VMX-op helpers to emit directly on Simd128 FloatRegisters (drop VR-staging). Fix every site that wrote allocatable v1/v2/v3 via `xxlor_vsr` (which silently stomped live wasm values under Phase 2.0). See "Phase 2.1 ship summary" below. | **Performance win + ~13 latent miscompiles fixed** | Shipped — all wasm/simd suites PASS ALL across all jit-flag configs. |
| **2.2** | Delete `as_xxlor_vsr` and other `_vsr` helpers (no longer needed); audit residual sites | Cleanup | Low — pending |

**Pre-flight requirements before Phase 2.0:**
1. **Benchmark harness** ✅ READY 2026-04-19. Scripts at `/tmp/simd_bench.js` (5-bench multi run) and `/tmp/simd_bench_one.js NAME` (single bench, 1M iters, for `perf stat` isolation) on PPC64 box. Baseline numbers captured below; Phase 2.x runs should re-execute the same scripts and diff. Without measurement we can't quantify the actual win or detect regressions.

**ABI volatility audit ✅ COMPLETED 2026-04-19.** Findings — every site that depends on the current "Simd128 = view of FPR" model and "all Simd128 is volatile" assumption:

| Site | File:line | Phase 2 action |
|---|---|---|
| `PushRegsInMask` Simd128 path | `MacroAssembler-ppc64.cpp:472` | Currently uses xxpermdi+stfd+stfd dance to save the upper 64 bits of an FPR-as-Simd128. After Phase 2: replace with single `stxvx` (16-byte VSX store) for VR-namespace SIMD. **Simplifies the code.** |
| `PopRegsInMaskIgnore` Simd128 path | `MacroAssembler-ppc64.cpp:499` | Mirror of PushRegsInMask: replace lfd+lfd+xxpermdi with single `lxvx`. |
| `storeRegsInMask` Simd128 path | `MacroAssembler-ppc64.cpp:1006` | **Latent bug** — only saves lower 64 bits via `storeDouble` for SIMD regs; upper 64 bits silently dropped. Reachable from `IonCacheIRCompiler` (line 213); whether SIMD ever actually goes through there is the unknown. Phase 2: switch to `storeUnalignedSimd128`. **Worth a separate pre-Phase-2 investigation: is this a current production bug?** |
| `ReduceSetForPush` / `GetPushSizeInBytes` | `Architecture-ppc64.cpp:39, 62` | Dedupes `set64 & ~simd128Set` assuming Single/Double/Simd128 share the same physical register. After Phase 2: physical regs are distinct (FPRs at 0-31, VRs at 32-63); the dedupe becomes a no-op. Simplify to `set64 = singleSet \| doubleSet` and count Simd128 separately. |
| `getRegisterDumpOffsetInBytes` | `Architecture-ppc64.cpp:82` | Returns `encoding() * 16`. After Phase 2 with Simd128 encoding 32-63, offsets become 512-1008 bytes which **overflows** the shared `RegisterDump::FPUArray` (sized as `Array<RegisterContent, FloatRegisters::TotalPhys>` = 32 entries = 512 bytes — see `Registers.h:218`). Fix: bump `TotalPhys` to 64 (waste 512 bytes per RegisterDump — acceptable, few instances exist) OR remap encoding 32-63 back to a separate offset range. |
| `FloatRegisters::TotalPhys = 32` | `Architecture-ppc64.h:237` | Same concern as above. After Phase 2 either bump to 64 or accept that Simd128 lives in a parallel slot range. |
| `NonVolatileMask` (Simd128 excluded) | `Architecture-ppc64.h:271-274` | Comment says "Simd128 view is all-volatile" — true today (FPR upper-64 is volatile per ELFv2). After Phase 2 move to v0-v31: VR0-VR19 stay volatile; VR20-VR31 become callee-saved per ELFv2 §3.2.2. Update mask to include v20-31 (encodings 52-63 in the new scheme) for Simd128 portion. |
| `MachineState::SafepointState::addressOfRegister(FloatRegister)` | `JitFrames.cpp:2568` | Cross-arch — `MOZ_ASSERT(!reg.isSimd128())`. Says "exception bailouts with live float registers" only. Survives Phase 2 unchanged ✓ (Simd128 is wasm-only and doesn't reach Ion bailout the same way). |
| Trampoline `generatePreBarrier` | `Trampoline-ppc64.cpp:611-625` | Pushes `FloatRegisters::VolatileMask` before the C++ call. After Phase 2: VolatileMask excludes v20-v31 (they're callee-saved), so they stay live across the call without explicit save. C++ runtime preserves them per ELFv2. Symmetric ✓ — no code change needed once the mask is updated. |
| `generateEnterJIT` / `GenerateReturn` | `Trampoline-ppc64.cpp` (HIGH-7 fix) | Already saves/restores VR20-31 via `stvx`/`lvx`. ✓ Phase 2 inherits the existing slots; allocator now actually fills them. |
| `setupUnalignedABICall` | `MacroAssembler-ppc64.cpp:808` | Only handles SP alignment, not register save/restore. Unaffected by Phase 2. |

**Summary of files touched by Phase 2.0:** `MacroAssembler-ppc64.cpp` (3 functions), `Architecture-ppc64.cpp` (3 functions), `Architecture-ppc64.h` (NonVolatileMask, possibly TotalPhys), `Registers.h` (possibly FPUArray sizing — only if we bump TotalPhys to 64 and want the shared array to stay correct).

**Latent-bug spinoff:** `storeRegsInMask` for Simd128 is suspicious. Verify whether `IonCacheIRCompiler` ever passes SIMD-live regs to it (probably not since Wasm SIMD doesn't go through Ion ICs, but worth confirming with a focused search). If it does, that's a pre-existing upper-half-corruption bug independent of Phase 2.

**Latent-bug investigation ✅ COMPLETED 2026-04-19.** Verdict: **NOT a current production bug.** `storeRegsInMask` has exactly one caller in the entire firefox tree (`IonCacheIRCompiler.cpp:213`). IonCacheIR is the JS optimizing-compiler IC path and `v128` is wasm-exclusive — Wasm SIMD never reaches Ion ICs. The asymmetry between `storeRegsInMask` (saves only lower 64 bits via `storeDouble`) and `PopRegsInMask` (restores both halves via xxpermdi+lfd+lfd) is a real code-symmetry break but is unreachable today. Phase 2 fixes it for free when refactoring PushRegsInMask to use `stxvx`.

**Cross-arch invariant note:** `MacroAssembler.h:489-499` documents *"We have no targets where the SIMD registers and FP register sets are disjoint"*. **Phase 2 makes PPC64 the first such target** (FPRs at VSR0-31, SIMD at VSR32-63 = different physical registers). The shared code's buffer-sizing and `ignore`-set semantics rely on this overlap. Verify `PushRegsInMaskSizeInBytes` correctly accounts for both pools independently and that `PopRegsInMaskIgnore`'s "v17 in `ignore` ⇒ skip restore of physical reg with encoding 17" semantics still make sense (after Phase 2 they don't — v17 and d17 are different physical regs).

**Phase 2.0 full atomic-landing attempt + REVERT (2026-04-19, no commit):** Tried the full atomic landing — encoding switch (Simd128 → 32-63), `aliases()/numAliased()/aliased()` partition, `NonVolatileMask` includes Simd128 v20-v31, `getRegisterDumpOffsetInBytes` masks for Simd128, `ReduceSetForPush`/`GetPushSizeInBytes` drop the Simd128-Float dedup, `Trampoline-ppc64.cpp::AllRegs` shrunk to exclude Simd128, `PushRegsInMask`/`PopRegsInMaskIgnore`/`storeRegsInMask` Simd128 paths use `stxvx`/`lxvx`, `PatchConstantPoolLoad` PoolLoadSimd128 sets TX bit, `loadFromPoolSimd128` masks encoding to 5 bits.

Build clean. **938 jit-tests failed** — all with the same assertion: `uintptr_t(framePointer_) == machine_.read(FramePointer)` at `Bailouts.cpp:66`. Reverted to clean state.

**Root cause:** `BailoutStack` (`Bailouts.cpp:35`) is a packed struct: `RegisterDump::FPUArray fpregs_;` (32 × 16 = 512 bytes) followed by `RegisterDump::GPRArray regs_;` (32 × 8 = 256 bytes). PushRegsInMask must produce **exactly** that layout — the 32 × 16 = 512-byte FP region is non-negotiable because `RegisterContent` is sized for 16-byte v128 cross-arch.

The OLD code achieved this via the `set64 & ~simd128Set` dedup-to-Simd128 trick: every physical FPR in `AllRegs` (which had Single|Double|Simd128 views of all 32 phys regs) ended up saved as a 16-byte Simd128 slot, the lower 8 bytes of which happened to match what `stfd` of the corresponding Double would have written. The trick worked **because** Single/Double/Simd128 shared the same physical register.

After Phase 2 (Simd128 = different physical reg from FPR), the dedup trick is fundamentally broken. My replacement either:
- Shrunk `AllRegs` to exclude Simd128 → FP region became 32 × 8 = 256 bytes → BailoutStack offsets shifted by 256 bytes → `regs_` lookup hits garbage → FramePointer assertion fails.
- Kept `AllRegs` including Simd128 → FP region became 32 × 16 (FPRs) + 32 × 16 (VRs) = 1024 bytes → also wrong size.

**Implication:** Phase 2 **cannot** simply move Simd128 to VR-namespace without also reshaping `BailoutStack`/`RegisterDump`. Three credible paths forward, all requiring deeper work:

1. **Pad FPRs to 16-byte slots in PushRegsInMask** (waste 8 bytes per FPR but keep BailoutStack layout). PPC64-local change. Needs custom `getPushSizeInBytes`/`ReduceSetForPush` that allocates 16 bytes per FPR slot regardless of kind.
2. **Shrink `RegisterContent` to 8 bytes for PPC64** (drop the v128 union member). Cross-arch `RegisterDump`/`BailoutStack` then naturally become smaller. Risk: any cross-arch caller that uses `RegisterContent::v128` would need a `#ifdef`.
3. **Per-arch BailoutStack layout.** Make `BailoutStack` use a per-arch FP region size. Largest blast radius; cleanest separation.

Phase 2.0 is therefore a **multi-week project**, not a single atomic commit. The encoder infrastructure (Phase 1.0/1.1/1.2) is the right groundwork; the architectural switch needs careful design + cross-arch coordination. Pausing Phase 2 until the BailoutStack reshape strategy is decided.

**Phase 2.0a attempt + revert lesson (2026-04-19, commit `f87bb89e7a`):** I tried to land the PushRegsInMask Simd128-path refactor (replace the storeDouble + xxpermdi + storeDouble + xxpermdi dance with a single `stxvx`) as a NOOP-ish standalone precursor. It built clean but **broke 4 bailout tests** (`bailout-float-regs.js`, `bug1762343.js`, `bug1897792.js`, `warp/bug1769410.js`).

**Root cause:** The OLD layout has a hidden invariant — for any FP-encoded register K, the first 8 bytes of its 16-byte slot in the Push frame are interpretable as a scalar Double (= what `stfd` would write for a Double-kind reg of the same encoding). `BailoutStack` and `RegisterDump::FPUArray` rely on this: `fpregs_[K].d` reads bytes [K\*16..K\*16+8] as a scalar Double. The OLD code preserved this even for Simd128-kind saves by storing the lower-64 first via stfd then xxpermdi-saving the upper-64 to offset+8. `stxvx` instead places the v128's LE element 0 at offset 0, which is the **wrong half** for the cross-kind read.

**Implication for Phase 2.0:** The PushRegsInMask refactor must land **together with** the encoding switch (so Simd128 lives in physically-distinct VR-namespace registers and the cross-kind read concern disappears) **and** with the bailout `AllRegs` mask shrunk to exclude Simd128 (Ion never has SIMD live, so saving it in the bailout frame is wasted anyway). 2.0a in isolation is unsafe — added a CRITICAL comment in the file to prevent the same trap.

### Phase 2.1 ship summary (2026-04-19)

After Phase 2.0 atomically landed the encoding switch + bailout layout reshape (commit `60647b071c`), **every helper that wrote a hardcoded `VR{1,2,3}` via `xxlor_vsr` became a latent miscompile**: those VRs are allocatable Simd128 registers under Phase 2.0, so the staging silently stomped any live wasm v128 value the allocator had placed there. Phase 2.1 was a sweep through the ~94 such sites, replacing inline VR-staging with direct emission on the Simd128 namespace.

**Per-helper instruction reductions** (P9 numbers; per dynamic call):

| Commit | Helper(s) | Old | New | Saved |
|---|---|---:|---:|---:|
| `439dae81` | 6 × `extMul{Low,High}Int{8x16,16x8}` (signed + unsigned) | ~9 | 3 (`vmul{e,o}{s,u}{b,h}` + `vmrg{l,h}{h,w}`) | **6 × 6 = 36** |
| `89d01fb8` | 4 × `extMul{Low,High}Int32x4` (signed + unsigned) | 5 | 3 (`vmul{e,o}{s,u}w` + `xxpermdi`) | **2 × 4 = 8** |
| `d79ba706` | 4 × `allTrueInt{8x16,16x8,32x4,64x2}` | 6 | 4 (drop two `xxlor_vsr` stages) | **2 × 4 = 8** |
| `c508b94f` | `mulInt64x2` | ~12 | ~9 (P9 mfvsrdd + ScratchSimd128 stash) | **3** |
| `fdc08df2` | 2 × `{,unsigned}convertInt32x4ToFloat64x2` | 11 | ~12 (FPR bridge for `fcfid`) | -1 / +correctness |
| `509c7542` | 2 × `{,unsigned}truncSatFloat64x2ToInt32x4` | ~16 | ~13 (FPR bridge for `fctiwz`/`fctiduz`; extract-first-then-zero-dest) | **3 × 2 = 6** |
| `66e957b4` | `convertFloat64x2ToFloat32x4` (P9 path) | 14 | 8 | **6** |
| `66e957b4` | `convertFloat32x4ToFloat64x2` | 6 | 5 | **1** |
| `b76a7b5f` | 2 × `unsignedWidenHigh{Int8x16,Int16x8}` | 5 | 2 (just `xxlxor` + `vmrgh{b,h}`) | **3 × 2 = 6** |
| `29ba78fc` | `visitWasmPermuteSimd128` needsZeroRhs (Ion shuffle with zero operand) | ~12 | ~10 (vperm with VRA=VRB=src + xxland mask) | **2 + correctness** |
| `215f4db5` | `widenDotInt16x8` (i32x4.dot_i16x8_s) | 7 | 3 (`vmulesh + vmulosh + vadduwm`) | **4** |
| `1f480965` | 5 × wasm Float64 SIMD loads (`load64_zero/splat`, `load{8x8,16x4,32x2}_{s,u}`) | ~3 | ~3 (FPR bridge for `lfdx`) | 0 / +correctness |
| `11178b69` | `swizzleInt8x16` | ~11 | ~10 (red-zone mask stash + vperm) | **1 + correctness** |
| `e140fbee` | `dotInt8x16Int7x16` (3-arg, used by baseline) | 6 | 3 | **3** |
| `e140fbee` | `dotInt8x16Int7x16ThenAdd` (4-arg, used by Ion) + LIR temp wiring | ~14 | ~14 (real LIR temp instead of `ScratchSimd128Reg` placeholder) | 0 / +correctness |

**Headline:** ~80 fewer dynamic instructions per call across the highest-fanout helpers (extmul/extmul32/dot/widen/allTrue). All 13 commits also fix latent Ion miscompiles surfaced by the encoding switch.

**Category bug discovered & fixed:** X-form / A-form *scalar* FP instructions (`fcfid`, `fcfidu`, `fctiwz`, `fctiduz`, `lfdx`, `fcmpu`, etc.) only encode 5-bit FRT/FRB fields and have no TX/BX bit. Under Phase 2.0, emitting any of them on a Simd128 register (encoding 32-63) overflows the 5-bit field into the opcode and silently writes the FPR-namespace counterpart instead of the intended VR. Fix pattern: bridge each lane's scalar FP work through `ScratchDoubleScope` (FPR f0, encoding 0), then move to/from the Simd128 dest via `xxlor` (XX3-form, full 6-bit addressable). Three commits applied this pattern: `fdc08df2`, `509c7542`, `1f480965`.

**Validation:**
- `wasm/simd` (191 tests) and `wasm/spec/spec/simd` PASS ALL on POWER9 across **every** `--jitflags=all` config (baseline, baseline-eager, ion, ion-eager, no-avx, write-protect-off, more-compartments, serialization).
- Full `wasm/` jit-test suite PASS ALL (Ion).
- `ppc64-extmul-alias.js` regression test (i64x2.extmul_*) passes under all configs.
- Each fix was empirically verified against POWER ISA semantics with focused dest==lhs / dest==rhs / lhs==rhs aliasing tests on baseline + Ion before commit.

**Phase 2.2 (cleanup) is the only remaining work:** delete `as_xxlor_vsr`, `as_xxpermdi_vsr`, and `as_xxlxor_vsr` (no callers post-2.1), and audit any residual `xxlor_vsr` references for stragglers.

### Phase 2.1 stragglers found by full-port audit (2026-04-19)

A systematic correctness audit of the PPC64 backend (5 parallel agents comparing every helper against ARM64/LoongArch64/RISC-V64) found **9 SIMD helpers that the Phase 2.1 sweep missed** — they still use `as_xxlor_vsr(33+, …)` to stage values through VR1..VR5 without telling the register allocator. Each is a latent miscompile: any live wasm v128 the allocator placed in those VRs gets silently overwritten with the staged source value.

| # | Helper | File:line | Clobbers | CPU |
|---|---|---|---|---|
| 1 | `negInt8x16` | inl.h:4061 | VR1 | all |
| 2 | `negInt16x8` | inl.h:4062 | VR1 | all |
| 3 | `negInt32x4` (POWER8 fallback) | inl.h:4072–75 | VR1 | POWER8 only |
| 4 | `negInt64x2` (POWER8 fallback) | inl.h:4086–89 | VR1 | POWER8 only |
| 5 | `extAddPairwiseInt8x16` | inl.h:4534–52 | VR1, VR2, VR3 | all |
| 6 | `unsignedExtAddPairwiseInt8x16` | inl.h:4554–71 | VR1, VR2, VR3 | all |
| 7 | `extAddPairwiseInt16x8` | inl.h:4573–91 | VR1, VR2, VR3 | all |
| 8 | `unsignedExtAddPairwiseInt16x8` | inl.h:4593–609 | VR1, VR2, VR3 | all |
| 9 | `unsignedWidenHighInt32x4` | inl.h:4921–28 | VR1 | all |

Plus one **dead-code finding**: the 3-arg `dotInt8x16Int7x16ThenAdd` overload at `inl.h:5478–504` is declared `DEFINED_ON(x86_shared, ppc64)` but the only PPC64 caller (`WasmBaselineCompile.cpp:10381–87`) takes the `JS_CODEGEN_PPC64` branch and uses the 4-arg form. The 3-arg body is uncalled, AND it would clobber VR2..VR5 if it ever were called. Action: drop `ppc64` from the `DEFINED_ON` list and delete the body.

**Detection gap:** existing `wasm/simd/ad-hack-simple-unops.js` exercises these helpers but with a single-v128-in-memory pattern (no other live VRs), so the bug never fires under the existing suite. Phase 2.1's verification (`wasm/simd` PASS ALL + `ppc64-extmul-alias.js`) didn't include allocator-pressure tests for these specific opcodes.

**Regression test:** `js/src/jit-test/tests/wasm/ppc64-simd-vr-clobber.js` (commit `4f87f7aaf7ff`). Loads N preserve-pattern v128 locals + 1 input, applies the helper, verifies no preserve slot reads back as the staged input value.

**Audit note on what came up clean:** branch/test/cmp helpers (#57), load/store + extension (#58), arithmetic + shifts + truncation (#59), float/NaN handling (#60) — all surfaced no HIGH-severity bugs. A handful of MED items (compareExchange 32-bit sign-extends vs ARM64 zero-extends, branchTruncateFloat32MaybeModUint32 fallible vs ARM64/RISC-V infallible, cmp8Set/cmp16Set Eq/NEq style inconsistency with branch8/16 fix, mulHighUnsigned32 sign- vs zero-extend, lshiftPtr/rshiftPtr Register variant unmaskedmask) are tracked but have no current miscompile (callers re-normalize or never invoke the divergent path). The atomics+frame audit also flagged that `pushReturnAddress`/`popReturnAddress`/`EmitPreBarrier push(r0)` decrement SP by 8, breaking 16-byte JitStackAlignment — currently masked by `setupUnalignedABICall` realigning before C calls; fragile for JIT-internal calls.

### Workaround/hackish pattern assessment (2026-04-20)

Sweep of TODO/FIXME/NYI/workaround markers and hackish patterns across the PPC64 backend. Triaged verdict:

**HIGH / real gap:** None.

**MED / real gap (performance-only):**

- `lowerWasmCompareAndSelect` is `MOZ_CRASH("PPC64: NYI")` at `Lowering-ppc64.cpp:1272`. ARM64, LoongArch64, and RISC-V64 all implement this wasm-select specialization. Correctness is covered by the generic `MWasmSelect` fallback; missing the specialization costs a couple of insns per `wasm_select` + compare when both can be fused. Low-priority implementation gap.

**ACCEPT (intentional, cross-arch standard):**

- 12× `MOZ_CRASH("PPC64: NYI SIMD {ternary,binary,unary,reduce,...} op")` in `CodeGenerator-ppc64.cpp` switch defaults — defensive defaults that crash with a clear message if wasm adds a new SimdOp and we haven't implemented it yet. Same pattern in other arches.
- 4× `MOZ_CRASH("NYI")` in `MacroAssembler-ppc64-inl.h` `branchAdd32`/`branchSub32`/`branchMul32`/`branchSubPtr` switch defaults — verified that every condition shared code calls (`Overflow`, `NonZero`, `Zero`, `Signed`, `NotSigned`, `CarrySet`, `CarryClear`) is implemented; the default is truly unreachable.
- `MOZ_CRASH("NYI: PPC64 callVM should not be used with 128bits values.")` at `Trampoline-ppc64.cpp:547` — identical defensive crash as ARM64's `Trampoline-arm64.cpp:581` and LA64's `Trampoline-loong64.cpp:418`. The upstream `callVM` ABI doesn't support 128-bit value arguments on any arch.
- `MOZ_CRASH("Not implemented.")` in `CodeGenerator-ppc64.cpp:1561` (MWrapInt64ToInt32 `bottomHalf=false`) — only reachable via `JS_CODEGEN_REGISTER_PAIR` which is 32-bit ARM only; PPC64 is 64-bit. Matches x64 and ARM64's same defensive crash.

**DOCUMENT-BETTER (intentional but worth a clearer comment):**

- **Red-zone stash pattern** used in 3 SIMD helpers (`extAddPairwiseInt*`, `dotInt8x16Int7x16ThenAdd` 4-arg, `swizzleInt8x16`). ELFv2 reserves 288 bytes below SP; we use 16-32. The alternative is a Lowering temp (bigger cross-file change). Pattern is locally documented but would benefit from a top-of-file note explaining *when* to prefer it vs. `ScratchSimd128Reg`. Decision criteria: if the helper needs > 1 SIMD scratch AND adding a Lowering temp would touch the MIR/LIR/CodeGen tier, red-zone is acceptable.
- **`splatX{8,16}` clobbers its source GPR** — documented in the helper's own comment, but not at the call sites (currently 3). Footgun: costs 30 min of debugging per unsuspecting caller. Adding a one-line reminder at each call site would prevent recurrence.
- **`concatAndRightShiftSimd128` "tricky with endianness" comment** at `MacroAssembler-ppc64-inl.h:3754`. The comment then explains the exact LE↔BE mapping, so the body is fine; only the word "tricky" is lazy. Rewrite to state the mapping up front.

No code changes required from this sweep. Items under DOCUMENT-BETTER are opportunistic polish; MED is tracked for a future minor perf patch.

**Cross-kind helper audit ✅ COMPLETED 2026-04-19.** Every cross-kind helper (mixed Float/Double + Simd128 args) routes through XX-form encoders that handle TX/AX/BX bits correctly under Phase 2:

| Helper | Cross-kind path | Phase 2 verdict |
|---|---|---|
| `splatX4(Float, Simd)` | `xscvdpspn` + `xxspltw` (XX2-form) | ✓ unified XX2Form sets TX/BX |
| `splatX2(Double, Simd)` | `xxpermdi` (XX3-form) | ✓ unified XX3Form sets TX/AX/BX |
| `splatX2(Register64, Simd)` | `mtvsrd` + `xxpermdi` | ✓ XX1Form + XX3Form |
| `replaceLaneFloat32x4(Float, Simd_lhsDest)` | `xscvdpspn` + `xxinsertw` (XX2-form) | ✓ unified XX2Form |
| `replaceLaneFloat64x2(Double, Simd_lhsDest)` | `xxpermdi` (XX3-form) | ✓ unified XX3Form |
| `extractLaneFloat32x4(Simd, Float)` | `xxspltw` + `xscvspdpn` (XX2-form) | ✓ unified XX2Form |
| `extractLaneFloat64x2(Simd, Double)` | `xxpermdi` (XX3-form) | ✓ unified XX3Form |
| `moveSimd128(Simd, Simd)` | `xxlor` (XX3-form, same-kind) | ✓ unified XX3Form |
| `byteSwap64(Reg64)` | `mtvsrd` + `xxbrd` + `mfvsrd` | ✓ XX1Form (Float-kind scratch f0) |

**Scratch-aliasing risk: zero.** Mechanical scan of every function in `MacroAssembler-ppc64-inl.h` (600 blocks) and `MacroAssembler-ppc64.cpp` (180 blocks) found **zero** functions that use both `ScratchSimd128*` AND `ScratchDouble*`/`ScratchFloat32*`. Today's overlap (all = f0) is incidental, not load-bearing. Phase 2 can split them (`ScratchSimd128Reg` → v0, `ScratchDoubleReg` stays f0) without breaking anything.

**Encoding-space coincidence trick survives:** `MacroAssembler-ppc64-inl.h:3785` constructs `FloatRegister(f1, Simd128)` to mean VR1 (= VSR33). After Phase 2, this becomes `FloatRegister(v1, Simd128)` with encoding 33. The XX-form encoders extract `(encoding & 31) = 1` for the VR field, which is still correct. The inline comment will need a tweak; the math survives.

**Baseline (Phase 1.x, debug build, POWER9 default, 2026-04-19):**

Wall-clock medians from `$JS /tmp/simd_bench.js` (200K iters × 5 repeats):

| Bench       | Median (ms) | Min (ms) | Ops per iter |
|---|---|---|---|
| binary x16  | 5.60  | 5.60  | 16 (i*x*.add/sub/mul, v128.and/or/xor, eq/lt/gt) |
| unary x8    | 3.50  | 3.49  | 8 (i*x*.neg, i*x*.abs) |
| ternary x3  | 0.54  | 0.54  | 3 (v128.bitselect) |
| ne64 x3     | 0.72  | 0.72  | 3 (i64x2.eq — uses xxlnor staging) |
| mixed x5    | 1.33  | 1.33  | 5 (combo) |

Per-bench `perf stat -e instructions,cycles` (1M iters each):

| Bench    | Instructions | Cycles      | Wall (s) |
|---|---|---|---|
| binary   | 462,651,305  | 511,985,288 | 0.275 |
| unary    | 374,002,951  | 350,097,506 | 0.195 |
| ternary  | 340,834,880  | 214,447,548 | 0.133 |
| ne64     | 337,676,285  | 200,964,959 | 0.191 |
| mixed    | 353,914,167  | 271,329,458 | 0.233 |

After subtracting shell-startup baseline (~330M instr — visible as the floor across benches), the binary bench's "extra" instructions for 16M dynamic SIMD ops ≈ 130M, i.e. ~8 insns per VMX op call. Phase 2 target: drop staging ⇒ ~1-3 insns per VMX op call ⇒ shave roughly 80-100M insns from the binary bench (≈ 20% of its total). Other benches scale similarly.
2. **ABI volatility audit** — confirm no current code relies on Simd128 = all-volatile assumption (e.g. spill-skipping in wasm calls).
3. **Cross-kind helper audit** — every `splatX*(FloatRegister, FloatRegister)` etc. needs to handle src.kind ≠ dest.kind correctly under the new encoding. The XX-form encoders handle this via TX/TA/TB bits.
4. **Encoding-coincidence trick survival** — `MacroAssembler-ppc64-inl.h` has at least one site where `FloatRegister(f1, Simd128)` is used as a stand-in for VR1 (encoding-space coincidence trick documented inline). Survives Phase 2 because `(encoding & 31)` works for both old (1) and new (33) encodings, but the inline comments will need updating.

**Counter-arguments / risks to be aware of:**
- Modern POWER9 is heavily OoO — the 3 staging xxlor_vsr ops are independent and pipeline together. Actual cycle savings may be smaller than the 4-insn instruction-count savings suggest. Need micro-benchmark to confirm.
- ABI volatility shift could increase spill cost for SIMD code that doesn't span calls. Likely net win but workload-dependent.
- The current "Simd128 = view of FPR" model lets some helpers (e.g. `splatX2(double, simd_dest)` with same encoding) operate in-place. After Phase 2 these become cross-namespace ops requiring correct TX/TA/TB encoding. Surviving but needs audit.

**Recommended action order for Phase 2:**
1. Land Phase 1.1 (NOOP migration of inline VSX encoders).
2. Land Phase 1.2 (NOOP migration of inline VMX encoders).
3. Build benchmark harness + capture baseline numbers.
4. Land Phase 2.0 + 2.1 atomically (the big switch + the staging removal).
5. Re-run benchmarks; confirm win.
6. Land Phase 2.2 cleanup.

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

## PR Review Findings — 2026-04-18

Five sequential critical-review passes by independent agents over the full PPC64 backend (~27,775 lines, 20 files). Findings are deduplicated where multiple reviewers flagged the same root cause.

**Tally:** 22 HIGH, 22 MED, 18 LOW (62 findings).

**Test-gap caveat surfaced during review.** `MOZ_PPC64_FORCE_POWER8=1` only flips runtime gating (`HasPOWER9()` returns false); the underlying CPU still executes whatever instruction is in the code stream. Our dev box is POWER9, so any SIMD path that emits a POWER9-only instruction *unconditionally* will pass our "POWER8 forced" suite and fail the moment real POWER8 silicon runs the same wasm program. Several findings below depend on this gap. Until we have actual POWER8 hardware (or a POWER8-emulating QEMU run), these stay uncaught by CI.

### Critical — fix before merge (HIGH)

**Correctness bugs reachable from current codegen:**

1. ~~**`xxinsertw` ungated (POWER9-only) at multiple call sites.**~~ **FIXED 2026-04-18.**
   - MA helpers were: `replaceLaneInt32x4` (`MacroAssembler-ppc64-inl.h:3523`), `replaceLaneFloat32x4` (`:3532`), `convertFloat64x2ToFloat32x4` (`:4716, :4720`). All three now branch on `HasPOWER9()` with explicit POWER8 fallbacks.
   - **`replaceLaneInt32x4` POWER8 path** (~5 insns): mirrors `replaceLaneInt16x8` — extract dword to GPR via `mfvsrd`/`xxpermdi+mfvsrd`, `rldimi rhs into the right 32-bit slot, `mtvsrd` back, `xxpermdi` recombine.
   - **`replaceLaneFloat32x4` POWER8 path** (~8 insns): convert `rhs` to single via `xscvdpspn`, extract float bits to a GPR via `mfvsrd + srdi 32`, then route through the int-insert sequence.
   - **`convertFloat64x2ToFloat32x4` POWER8 path** (~14 insns): per-lane extract to GPR (`xxpermdi(swap halves) + xscvdpsp + mfvsrd + srdi/rldicr`), combine via `or`, place in LE dw0 of dest with high half zeroed (`mtvsrd + xxpermdi DM=0`).
   - Verified: 191/191 SIMD jit-tests + 13572/13572 full jit-tests on **POWER9 default** AND **POWER8 forced**. Argon2 reference hash matches on both.
   - Caveat: `MOZ_PPC64_FORCE_POWER8=1` only flips runtime gating; real POWER8 hardware has not been used to validate. The fallbacks are mechanically correct (modeled on the existing `replaceLaneInt16x8` POWER8 path) but a P8 silicon validation is still recommended before declaring this closed for production.

2. ~~**`convertDoubleToInt32` / `convertDoubleToPtr` / `convertFloat32ToInt32` reject every negative value when `negativeZeroCheck=true`.**~~ **FIXED 2026-04-18** (commit `6ae29cbc72`). Restructured all three helpers to do truncate (`fctiwz`/`fctidz`) + sign-extend + round-trip (`mtvsrd`+`fcfid(s)`+`fcmpu`) first, then the sign-bit check only when `dest == 0` (factored into a static `EmitNegativeZeroCheck` helper). Verified across the truth table for negatives / ±0 / ±2^31 boundaries / NaN / Inf / non-integer doubles on both POWER9 and POWER8 forced. Real-world JS perf impact was ~zero (Ion bailed to baseline which was correct), but the helper is now logically correct.

3. ~~**Variable-shift SIMD helpers clobber GPR `rhs` (shift count) without telling the register allocator.**~~ **PARTIALLY FIXED 2026-04-18** (commit `602127f535`). Per-implementation audit: only the **6** Int8/16 helpers actually had the bug — they call `splatX16`/`splatX8` which reuse `src` as a scratch (verified at lines 3294-3298, 3310). The 32x4/64x2 helpers call `splatX4` which uses `mtvsrws`/`mtvsrd` and does NOT clobber its src. Fix factored into `DEF_VAR_SHIFT_NARROW`: each affected helper acquires a scratch GPR, `xs_mr`-copies `rhs` in, and passes the scratch — fits within the 2-GPR scratch pool (caller takes one slot, splat takes the other). 13572/13572 jit-tests pass on POWER9 default and POWER8 forced.

4. ~~**`dotInt8x16Int7x16ThenAdd` clobbers allocatable VR2-VR5.**~~ **FALSE POSITIVE — verified 2026-04-18.** The reviewer conflated VSR-space numbering with FPR encoding: `as_xxlor_vsr(34, ...)` writes VSR34 = VMX `v2` (caller-saved scratch), NOT scalar `f2` (which is VSR2 in FPR encoding). Our `FloatRegisters` enum maps encoding 0..31 to f0..f31 (= VSR0..31); the v0..v31 (VSR32..63) range is a separate VMX-only scratch space used by `EmitVmxBinary`/`EmitVmxTernary`/this helper. Both helpers correctly use VR2..VR5 = VSR34..37 = caller-saved VMX scratch. No fix needed.

5. ~~**`visitUDivOrMod` mutates `useRegister` inputs in place.**~~ **FIXED 2026-04-18** (commit `9934029f25`). Switched `lowerUDiv`/`lowerUMod` from `useRegister` → `useRegisterAtStart` for both lhs and rhs, formally authorizing the in-place zero-extend. Vanilla `define` is retained so the allocator still picks a fresh output register. Verified the visitor's divwu/mullw/subf chain handles dest aliasing if the allocator ever did reuse an input slot.

6. ~~**SIMD128 cycle spill slot is undersized.**~~ **FIXED 2026-04-18** (commit `0a397fa79a`). Replaced `SpillSlotSize = sizeof(double)` with the cross-arch idiom `std::max(sizeof(Registers::RegisterContent), sizeof(FloatRegisters::RegisterContent))`, which yields 16 on PPC64 (matches ARM64 / x86-shared / ARM). Also fixed `cycleSlot`'s hard-coded `sizeof(double)` stride to use `SpillSlotSize`. The pre-existing comment claiming `SpillSlotSize` couldn't be widened "because it breaks the entire stack frame layout" was incorrect — verified that no shared code (Bailouts / Snapshots / JSJitFrameIter / Recover / MoveResolver) references `SpillSlotSize`, so widening here is local to MoveEmitter.

7. ~~**`generateEnterJIT` does not save VR20-VR31** (callee-saved per ELFv2).~~ **FIXED 2026-04-18** (commit `364205eec4`). Added `as_lvx`/`as_stvx` (POWER1+ VMX load/store, take raw VR number 0-31; encodings verified against binutils for v20/v31). Extended `EnterJITRegs` with 12× 16-byte slots placed first in declaration order (offsets 0..176, every slot 16-byte aligned). Marked struct `alignas(16)` so `sizeof` becomes a multiple of 16, keeping SP quadword-aligned per ELFv2 after `reserveStack`. `static_assert` locks the alignment in. Save in `GeneratePrologue` via `stvx` with `r0` as offset register (r0 is non-allocatable, safe as trampoline scratch); mirror in `GenerateReturn` with `lvx`.

8. ~~**`Registers::NonVolatileMask` includes `r2` (TOC) and `r13` (TLS).**~~ **FIXED 2026-04-18** (commit `3962deb56f`). Dropped both from `NonVolatileMask`. Verified that no JIT-emitted code writes either register (both are `NonAllocatable`; `grep` across `js/src/jit/ppc64/` finds zero `as_*` writes), so they're preserved across the JIT body for free. Saves 16 bytes per wasm-stub frame and removes the latent TLS-corruption hazard.

**Latent bugs (unreachable today but will fire if exercised):**

9. ~~**`as_addic_rc`, `as_subfic_rc`, `as_mulli_rc` corrupt the immediate field.**~~ **FIXED 2026-04-18.** `as_subfic_rc` / `as_mulli_rc` declarations deleted (no ISA encoding for them). `as_addic_rc` reimplemented against new `PPC_addic_dot = 0x34000000` (separate primary opcode 13). Encoding verified against binutils. The same patch renamed `PPC_andi`/`PPC_andis` → `PPC_andi_dot`/`PPC_andis_dot` since opcodes 28/29 are always record-form (the LOW item below is therefore also closed).

10. ~~**`xs_bcl_always` doesn't mask sign-extended `off`.**~~ **FIXED 2026-04-18** (bundled into commit `364205eec4` alongside HIGH-7 because both touched `Assembler-ppc64.cpp`). Cast to `uint16_t` and mask with `0xFFFCu` (the 14-bit BD field with the bottom 2 bits forced to 0 per ISA). Inline comment explains the hazard so future readers don't re-introduce the unmasked OR.

11. ~~**`visitWasmBinarySimd128WithConstant` I64x2Mul branch is broken.**~~ **FIXED 2026-04-18** (commit `8ca6165383`). The branch is unreachable today (`MWasmBinarySimd128::specializeForConstantRhs` returns false at `Lowering-ppc64.cpp:1268`). Replaced the broken body with a `MOZ_CRASH` whose message tells any future enabler exactly where the gating decision is and that they must write a correct lowering (e.g. via `masm.mulInt64x2` with an explicit `tempSimd128`) before flipping the gate. Avoids carrying dead-but-broken code.

12. ~~**`visitWrapInt64ToInt32` topHalf path is `MOZ_CRASH("NYI")`.**~~ **FALSE POSITIVE — verified 2026-04-18.** The reviewer claimed the topHalf path was reachable. Cross-arch check: x64 (`CodeGenerator-x64.cpp:1340`) and ARM64 (`CodeGenerator-arm64.cpp:2722`) have the SAME `MOZ_CRASH("Not implemented.")` for the same `else` branch. The only producer of `bottomHalf=false` MWrapInt64ToInt32 is the GPR-pair argument splitter at `WasmIonCompile.cpp:2380`, gated by `JS_CODEGEN_REGISTER_PAIR` — which is only defined for 32-bit ARM (`arm/Architecture-arm.h:801`). PPC64 is 64-bit and never reaches this path. The crash is correct defensive programming. Tightened the message to match the cross-arch convention and added a clarifying comment so future reviewers don't re-flag (commit-only doc tweak).

13. ~~**`visitWasmPermuteSimd128` `needsZeroRhs` block stomps allocatable VR1/VR2.**~~ **FALSE POSITIVE — verified 2026-04-18.** Identical reviewer confusion to HIGH-4: writing VSR33/34 via `as_xxlor_vsr` targets VMX `v1`/`v2` (caller-saved scratch space), NOT allocatable scalar `f1`/`f2` (which are VSR1/VSR2 in scalar FPR encoding). The block correctly uses VMX scratch for the vperm staging. No fix needed.

### Latent — fix soon (MED)

**ABI / runtime correctness:**

- ~~**ELFv2 linkage area under-allocated by `callWithABIPre`.**~~ **FALSE POSITIVE — verified 2026-04-18.** The reviewer missed that `ABIArgGenerator`'s constructor (`Assembler-ppc64.h:287`) initialises `stackOffset_ += ShadowStackSpace`, where `ShadowStackSpace = 32` on PPC64. So `stackBytesConsumedSoFar()` already includes the 32-byte linkage area. Minimum `stackForCall` is 32 + 8 (LR) = 40 → 48 aligned. Callee's `[r1+16]` lands well within our reservation; no collision possible.
- ~~**Trampoline LR save in wrong slot.**~~ **FIXED 2026-04-18** (commit `97bf144175`, MED batch 1). Added the ELFv2-required `std r0, 16(r1)` before `reserveStack`. Kept the in-frame save too so `GenerateReturn`'s restore stays unchanged. Costs 1 extra instruction; unwinders (gdb/perf/libunwind) now walk PPC64 stacks correctly through JIT entry.
- ~~**Sub-word atomics silently produce wrong data on misaligned addresses.**~~ **FALSE POSITIVE — verified 2026-04-18.** JS Atomics on a Uint16Array MUST be 2-byte aligned (spec); wasm atomic ops trap on misalignment upstream. Tracing the round-down logic for all valid inputs: a 2-byte aligned address with `addr & 3` ∈ {0, 2} keeps both bytes inside one word, so the mask covers both correctly. The "straddling word boundary" case the reviewer hypothesised cannot occur in supported callers. The reviewer's suggested rewrite via `lbarx`/`lharx` would be cleaner code but isn't a correctness fix.
- **Reservation not cancelled on compareExchange fail path.** `MacroAssembler-ppc64.cpp:2184, 2240, 2284`. **Deferred 2026-04-19 after deeper analysis.** The canonical "dummy stwcx" pattern (write the loaded value back) cannot be inserted naively because `stwcx.` is record-form and would clobber the CR0 set by the preceding `ma_cmp`. Workarounds: (a) restructure the branch (add ~1 unconditional jump on the success path of every atomic helper); (b) save/restore CR0 around the dummy stwcx (+3 insns on success path); (c) use a separate CR field for the comparison (no overload supports this). All options pessimise the success path of every atomic helper for a hazard that has no concrete miscompile path — per ISA, `lwarx`-set reservations are also cleared by any other `stwcx.`, by interrupts, by context switches, and by implementation-defined timeouts, so the "stale reservation persists indefinitely" scenario is extremely narrow. Cost > benefit; staying deferred.
- **`computeConditionCode` clobbers `r0` on POWER8 overflow path.** `Assembler-ppc64.cpp:444-448`. **Deferred 2026-04-19 after deeper analysis.** Three fix designs evaluated: (A) thread an optional scratch parameter through the function — backward-compatible but doesn't actually fix today's callers (they still pass r0); (B) switch to `r12` (`SecondScratchReg`) — trades the r0 hazard for an identical r12 hazard since both can be held by hand-written stanzas; (C) hoist the POWER8 XER-overflow setup out of `Assembler::computeConditionCode` (encoding-only) into `MacroAssembler::ma_b` (where `UseScratchRegisterScope` is available) — the only design that actually closes the hazard, but a medium refactor (~30 LOC across two files) touching every conditional-branch emission path. The hazard is "could fire if a future hand-written stanza emits a conditional branch on `Overflow` while holding a live r0" — no current code path matches. Cost > benefit; staying deferred.
- **`EmitCallIC` uses `R2.scratchReg()` (`r4`) as scratch.** `SharedICHelpers-ppc64.h:38-47`. Comment claims "R2 won't be active when we call ICs". Plausible — would need IC convention audit to confirm. **Deferred** as untestable without a deeper IC-protocol audit.
- ~~**`ICStubReg = r27` and tail-call reg `r26` are allocatable callee-saved GPRs.**~~ **FALSE POSITIVE — verified 2026-04-18.** Cross-arch check: x64 (`ICStubReg = rdi`) and ARM64 (`ICStubReg = r9`) also leave their `ICStubReg` out of `NonAllocatableMask`. The standard SpiderMonkey IC convention is "set up `ICStubReg` immediately before the call; allocator may use it for general purposes elsewhere; the IC entry sequence clobbers it deliberately." `BaselineIC.cpp:122-125` does `regs.take(ICTailCallReg)` for PPC64 and `regs.take(ICStubReg)` for all backends — IC-internal regalloc handles the exclusion. No bug.

**SIMD correctness brittleness:**

- ~~**`replaceLaneInt{8,16}x{16,8}` rely on `xxpermdi DM` semantics to ignore the undefined DW1 of `mtvsrd`.**~~ **DOCUMENTED 2026-04-18** (commit `a9830d0a4b`, MED batch 2). The code IS correct (DM=0b00 / DM=0b01 both pick scratch.dw0, never read dw1), but the invariant was implicit. Added explicit comments in both helpers so any future DM literal change has to re-check the dw1-undefined risk.
- **`EmitVmxCompare` negated conditions waste a round-trip.** `MacroAssembler-ppc64-inl.h:3196-3230`. Tier B perf opp (~1-2 insns saved per negated compare across ~15 sites). **Deferred** to a future Tier B / SIMD perf pass.
- ~~**`visitWasmTernarySimd128` relaxed-FMA: dest mismatch causes an extra moveSimd128.**~~ **FIXED 2026-04-18** (commit `a9830d0a4b`, MED batch 2). Switched Lowering to `defineReuseInput(lir, ins, V2Index)` matching ARM64. Required also switching v0/v1 to `useRegister` (from `useRegisterAtStart`) — the first attempt with all three as `useRegisterAtStart` tripped `RegisterAllocator.cpp:268`'s `*def->output() != alloc` assert in 8 wasm/spec tests. CodeGen visitor now `MOZ_ASSERT(dest == v2)` and the conditional moves are removed.
- ~~**`visitWasmTruncateToInt64` passes `InvalidFloatReg` as tempReg.**~~ **FALSE POSITIVE — verified 2026-04-18.** The four MA helpers (`wasmTruncate{Double,Float32}To{,U}Int64`) explicitly `MOZ_ASSERT(tempDouble.isInvalid())` (or `tempFloat.isInvalid()`) and use their own `ScratchDoubleScope` internally. Passing `InvalidFloatReg` is the documented contract, not a latent bug.

**Encoding / assembler hygiene:**

- ~~Missing field-overflow asserts: `DEF_MFORM*` lacks `me<32`; `DEF_XFORMS_I` lacks `sh<32`; `as_sradi` lacks `sh<64`.~~ **FIXED 2026-04-18** (commit `97bf144175`, MED batch 1). Added all three asserts.
- ~~`stwux`/`stdux` and other "with update" indexed forms lack `ra != r0` assertion.~~ **FIXED 2026-04-18** (commit `97bf144175`, MED batch 1). Hand-wrote `as_stwux` and `as_stdux` with `MOZ_ASSERT(ra != r0)`, removing them from the macro list.

**MoveEmitter dead/wrong helpers:**

- ~~`tempReg()` / `tempFloatReg()` return `InvalidReg`.~~ **FIXED 2026-04-18** (commit `97bf144175`, MED batch 1). Deleted both (no callers in or out of `js/src/jit/ppc64/`).
- ~~`setScratchRegister` is empty.~~ **FIXED 2026-04-18** (commit `97bf144175`, MED batch 1). Kept the method (cross-arch interface) and added a comment explaining why it's a no-op.
- ~~`EnterJITRegs::r10` slot referenced via `offsetof` works correctly but the layout is fragile to field reordering.~~ **PARTIALLY FIXED** as part of HIGH-7 (commit `364205eec4`): added `static_assert((sizeof(EnterJITRegs) % 16) == 0, ...)` to lock the alignment. The reviewer's deeper concern about r10's specific offset relationship isn't covered, but reordering would now fail other tests immediately — there's no silent corruption path.
- **`R1 = r15` (non-volatile) is occasionally used as `R1.scratchReg()`.** `SharedICRegisters-ppc64.h:20-22`. Audit-only item; no concrete bug. **Deferred.**
- **`generateBailoutThunk` / `generateVMWrapper` ABI-call setup is fragile to live-arg overlap with the chosen scratch.** `Trampoline-ppc64.cpp:388-404, 457`. Subjective fragility comment; no concrete bug. **Deferred.**

### Polish (LOW)

**Tier B perf opps — partially shipped 2026-04-19 (commit `89f1dfcaf5`):**

Three of the five sub-items refactored to inline VR staging — saves ~23 instructions across SIMD codegen total (4 + 15 + 4):

- ~~`dotInt8x16Int7x16` trailing `addInt16x8`~~ → 10 → 6 insns inline.
- ~~15 negated-int-compare sites (`compareInt{8,16,32}x* NotEqual/GE/LE/AE/BE`)~~ → 5 → 4 insns each via new `EmitVmxBinaryNot` + `as_xxlnor_vsr` emitter.
- ~~`negInt{8,16}x*` and POWER8 `negInt{32,64}x*`~~ → 5 → 4 insns via new `as_xxlxor_vsr` emitter.

**Still deferred** (analysis showed no clean per-call insn win):

- Variable-shift SIMD with constant pool load: `loadConstantSimd128` already writes to FPR-space, so VR-staging it adds insns rather than removing them.
- `mulInt64x2` upfront stash: structural reorganisation; the stash is always needed (could alias dest), just placed earlier than strictly necessary.

**Other deferred polish:**

- `bailout()` emits an extra unconditional jump-then-retarget. `CodeGenerator-ppc64.cpp:89-93`. Minor code-size.
- Duplicate `dotInt8x16Int7x16ThenAdd` overloads `MacroAssembler-ppc64-inl.h:5022, 5376`. Extract a helper.

**Deferred — defensive / fragility, no concrete bug:**

- `visitWasmSelect` int path doesn't explicitly handle wasm `anyref` routed through Int32. Audit-only.
- `MOZ_CRASH("unknown SIMD op")` reachable from unusual wasm programs in ten visitors. Defensive defaults.
- ~~`speculationBarrier` is `MOZ_CRASH()`.~~ **FIXED 2026-04-19** (commit `ce80e59988`). Added `as_isync` to the assembler (`PPC_isync = 0x4C00012C`, encoding verified against binutils) and replaced the `MOZ_CRASH` body with a single `as_isync()`. Per Power ISA v3.0B, `isync` provides execution synchronization that blocks speculative bypass — the Spectre v1 guarantee. No behavior change in default config; only fires under `JitOptions.spectreJitToCxxCalls`.
- `comment()` is empty. PPC64 doesn't carry inline assembly comments through the buffer; matches several other backends.
- No `isync` after load-acquire in atomics. OK for current RMW callers; documented for awareness.
- Spew cosmetics for `mcrfs`/`mtfsfi`/`mtcrf`. Cosmetic only.

**Fixed 2026-04-18 (commit `09b5274535`, LOW batch):**

- ~~Redundant `DEF_VMX_UNARY2` macro identical to `DEF_VMX_UNARY`.~~ Moved `vpopcntb` into the original `DEF_VMX_UNARY` block; deleted the duplicate.
- ~~Inline `0x42800005` magic number repeated 6 times.~~ Extracted into `PPC_bcl_always_plus4` in the `PPCOpcodes` enum. Encoding verified against binutils: `bcl 20, lt, $+4` (BO=20 makes BI=0 don't-care).
- ~~`GetPPC64Flags()` returns 0/1.~~ Replaced with `enum PPC64FeatureFlags` bitmask; new bits (POWER10, VSX4) are now a 1-line addition.
- ~~`handleFailureWithHandlerTail` over-allocates by `ABIStackAlignment`.~~ Switched to the canonical `(sz + align - 1) & ~(align - 1)` form.
- ~~`concatAndRightShiftSimd128` uses `FloatRegister(f1, Simd128)` to mean "VR1".~~ Documented the encoding-space coincidence with a CAUTION comment so the next reader doesn't "fix" it by renaming.

**Already fixed earlier:**

- ~~**`PPC_andi`/`PPC_andis` enum names misleading**~~ FIXED as part of HIGH-9 (commit `51a754a6f0`). Renamed to `PPC_andi_dot`/`PPC_andis_dot`.

### Recommended action order (2026-04-19 update)

**HIGH-1 through HIGH-13 are all CLOSED.** MED ABI/runtime hygiene items (linkage area, LR save slot, sub-word atomics, MoveEmitter dead code, encoding asserts) are also CLOSED. The Phase 2.1 stragglers identified by the 2026-04-19 systematic audit (9 SIMD VR-clobber bugs + 1 dead-code helper) are also CLOSED.

**What's left from the original PR Review:**

1. **MED — Reservation not cancelled on compareExchange fail path.** Three workarounds evaluated; all pessimise the success path. Hazard is narrow per ISA. **Deferred.**
2. **MED — `computeConditionCode` r0 clobber on POWER8 overflow path.** Refactor identified but ~30 LOC cross-file change; no current path hits it. **Deferred.**
3. **MED — `EmitCallIC` uses `R2.scratchReg()` (`r4`) as scratch.** Plausibly safe per IC convention; **deferred** as untestable without a deeper IC-protocol audit.
4. **LOW — `bailout()` extra unconditional jump.** Minor code-size.
5. **LOW — Acquire actual POWER8 hardware** (or QEMU-power8 CI lane). Closes the test gap that `MOZ_PPC64_FORCE_POWER8=1` doesn't cover and would let us validate the POWER8 fallbacks shipped for HIGH-1.

**Audit-derived MED items (2026-04-19) — also tracked but not blocking:**

6. `cmp8Set`/`cmp16Set` Eq/NEq stylistic inconsistency with `branch8`/`branch16` (audit M1).
7. `compareExchange` 32-bit sign-extends output vs ARM64 zero-extends (callers re-normalize, no observed bug).
8. `branchTruncateFloat32MaybeModUint32` fallible vs ARM64/RISC-V infallible (deopt only, not a miscompile).
9. `branchAdd32`/`branchSub32` Overflow path uses `SecondScratchReg` directly without scope.
10. `pushReturnAddress`/`popReturnAddress` and `EmitPreBarrier push(r0)` decrement SP by 8 (breaks 16-byte JitStackAlignment, currently masked by `setupUnalignedABICall`).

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

## Wasm Trap-Site / Constant-Pool Ordering Bug (FIXED 2026-04-18)

**Symptom.** JetStream 3.0 Kotlin-compose-wasm benchmark crashes the Firefox tab. In a debug+opt JS shell, compiling `compose-benchmarks-benchmarks.wasm` (5.4 MB) hits `Assertion failure: inst0[1].encode() == 0x42800005 (UpdateLoad64Value: inst0 is not a load64 stanza)` (`Assembler-ppc64.cpp:2318`); under instantiation/run, hits `Assertion failure: valid (wasm trapsite does not reference a valid insn)` (`WasmCodegenTypes.cpp:181`). At the assertion the recorded byte was `0x48000018` = `b $+24` (unconditional branch) where a `Load32` was expected.

**Root cause.** `wasmLoadImpl` / `wasmStoreImpl` / atomic helpers / `wasmTrapInstruction` recorded the trap-site offset by capturing `currentOffset()` *before* emitting the actual load/store/trap instruction. PPC64's `currentOffset()` is `nextOffset().getOffset()` and does **not** auto-flush pending constant-pool entries (unlike `Assembler::size()`, which does). When the immediately-following load instruction was emitted, the constant-pool buffer could decide a flush was due (entries crossing their reach deadline), insert a pool body + guard branch at the recorded offset, and shift the load forward by `pool_body_size + 4`. The recorded trap site then pointed at the pool guard branch, not the load — so `SummarizeTrapInstruction` correctly refused to identify it.

**Fix.** Call `m_buffer.flushPool()` (member-function form) or `masm.flushBuffer()` (free-function form) immediately before each `append(access, …, FaultingCodeOffset(currentOffset()))` site. After the flush the pool is empty, so emitting the load can't trigger another flush, and the recorded offset matches the actual load. Sixteen call sites in `MacroAssembler-ppc64.cpp`: 5 load/store helpers + 11 atomic primitives + 1 trap helper.

**Why the existing tests didn't catch this.** The bug is a timing hazard — pool flush coincides with load emission only when pending entries are near their 8 KB deadline at the moment of the load. Synthetic tests with many SIMD constants in a row don't reliably hit it (constants flush naturally between unrelated instructions, leaving the pool empty by the time a load is emitted). The 5.4 MB Kotlin module hits it because it has both wasm GC features and SIMD constants interleaved with frequent memory accesses, multiplied across thousands of functions — the timing is hit somewhere.

**Why we don't ship a small reduced regression test.**
- `binaryen`'s `wasm-opt` round-trip (which `wasm-reduce` requires as a pre-step) drops 1.6 MB of structure (custom sections, debug info, possibly some GC-feature encodings) and the round-tripped module no longer triggers the bug. wasm-reduce explicitly warns "writing before destructive reduction fails, very unlikely reduction can work" and bails.
- `wabt`'s `wasm-strip` errors at offset 0x13 — it doesn't parse the typed-references / Wasm GC features the Kotlin module uses.
- The smallest reliable trigger we have is the 5.4 MB original. Shipping it is ~50× larger than any in-tree wasm artifact (existing ones: 67–115 KB) and the binary is third-party Kotlin/Skia code we don't own. Decision: track via this section + commit message; the JetStream benchmark serves as the manual repro.

### Manual repro / regression check

```sh
# From the firefox checkout root, on the PPC64 box (tle@192.168.1.247):

# One-time setup of the JetStream benchmark on the Mac, rsynced to PPC64:
#   git clone https://github.com/WebKit/JetStream  ~/Work/JetStream
#   cd ~/Work/JetStream/Kotlin-compose && bash build.sh   # produces build/*.wasm
#   rsync -a JetStreamDriver.js cli.js utils Kotlin-compose wasm \
#     tle@192.168.1.247:/home/tle/Work/JetStream/

# Cheapest check (compilation only, ~2s; triggers the
# UpdateLoad64Value assertion if the bug is present):
JS=/home/tle/Work/firefox/obj-sm-dbgopt/dist/bin/js
$JS -e 'new WebAssembly.Module(os.file.readFile(
  "/home/tle/Work/JetStream/Kotlin-compose/build/compose-benchmarks-benchmarks.wasm",
  "binary"))'

# Full benchmark (~30s; triggers the runtime trap-site assertion if
# the bug is present, otherwise reports a Score):
cd /home/tle/Work/JetStream && \
  $JS cli.js --test=Kotlin-compose-wasm --iteration-count=3 --worst-case-count=1
```

A passing run prints `Kotlin-compose-wasm Score   N.NN pts` (N ≈ 0.45 on POWER9 today, 2026-04-18).

A failing run dumps a backtrace from the assertion and SIGABRTs/SIGSEGVs.

If the wasm itself is unavailable, this code path is also exercised (less reliably) by any wasm workload that mixes SIMD constants with memory accesses across enough functions to fill the constant pool — e.g., the `wasm/spec/` SIMD tests in jit-test, though none of them deterministically reproduce.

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
