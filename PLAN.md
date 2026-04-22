# PPC64 JIT Port Plan for Firefox 151+

## Context

- **Current Firefox:** 151.0a1 at `/Users/tle/Work/firefox`
- **Target:** PPC64 little-endian, ELFv2 ABI, POWER8+ (ISA v2.07+), with POWER9 (ISA v3.0) optimizations
- **Reference backends:** LoongArch64 / RISC-V64 (closest architectural matches)
- **Remote test machine:** `tle@192.168.1.247` — Fedora 44, ppc64le, POWER9, 32 cores, 64 GB RAM, GCC 16.0.1
- **Bug:** https://bugzilla.mozilla.org/show_bug.cgi?id=1860412

## Status (2026-04-21)

**SpiderMonkey JIT + Full Firefox: FULLY WORKING.**

| Suite | POWER9 default | POWER8 forced |
|---|---|---|
| Release (GCC), full jit-tests | PASSED ALL | PASSED ALL |
| `wasm/` (`--jitflags=ion`), 6080 tests | PASSED ALL | PASSED ALL |
| `wasm/js-promise-integration/`, 42 tests | PASSED ALL | PASSED ALL |
| `wasm/simd` (`--jitflags=all`), 191 tests | PASSED ALL | PASSED ALL |
| `wasm/ppc64-simd-vr-clobber` regression | PASSED ALL | PASSED ALL |
| Full jstests with `wasm_js_promise_integration=true` | 54,398 / 54,398 | 54,398 / 54,398 |

**Browser benchmarks (POWER9):** JetStream 3.0 browser = 37.05 pts (2026-04-19). SM-shell JetStream = 36.82 pts (P9) / 35.50 pts (P8 forced). The ~3.6% P9→P8 gap is the `min/maxDouble` fallback, rem/mod fallback, and a few P8-slower SIMD paths. Speedometer 3.1, Google Maps, Google Earth all run to completion.

**Known pre-existing failure:** `gc/oomInRegExp2.js` under Ion (`--baseline-eager`/`--ion-eager` configs) — PPC64-specific double-free in BaselineCompile teardown under OOM simulation. Exists at every checkpoint we can build. Production paths unaffected. **Deferred.**

**Important caveat about "POWER8 forced":** `MOZ_PPC64_FORCE_POWER8=1` only flips runtime gating (`HasPOWER9()` returns false); the underlying CPU still executes whatever instructions are in the code stream. Any path that emits a POWER9-only instruction *unconditionally* would silently pass our P8-forced suite and crash on real POWER8 silicon. The original four such cases (ungated `xxinsertw` in SIMD `replaceLane*` / `convertFloat64x2ToFloat32x4`) were fixed 2026-04-18. **Acquiring real POWER8 hardware remains the only way to close the validation gap.**

**Runtime feature detection:** `HasPOWER9()` via `getauxval(AT_HWCAP2)`. POWER9 uses native `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/moduw/modsd/modud`, `xs{min,max}jdp`, `addpcis`, `xxspltib`, `vcmpne*`. POWER8 has fallback sequences for all.

---

## Open Opportunities

Grouped by impact. Correctness items = none outstanding; everything below is performance or code-hygiene.

### Defensive NYI defaults (crash if new op ever lands)

All unreachable under today's test matrix (13,572/13,572 pass). Each is ~small to fill in if a new wasm op lands without a PPC64 case.

- `MacroAssembler-ppc64-inl.h:1791,1821,1902,1940` — `branchAdd32`/`Sub32`/`AddPtr`/`SubPtr` default `Condition` — every common variant (Overflow/Zero/Signed/Carry*) is covered.
- `CodeGenerator-ppc64.cpp` ~12 × `visitWasm*Simd128` defaults — fires if wasm adds a new SimdOp.
- `Trampoline-ppc64.cpp:547` — callVM `DoubleByValue`/`DoubleByRef` (128-bit FP arg passing, rare; matches ARM64/LA64 defensive pattern).

### Capability predicates returning `false` (same as LA64/RISC-V64)

- `SupportsFloat{64,32}To16` — no hardware FP16 on P8/P9.
- `specializeBitselectConstantMaskAsShuffle`, `specializeForConstantRhs`, `canRelaxBitselect`, `canPmaddubsw` — x86-specific MIR fusions; LA64 and RISC-V64 also return false.

Not real gaps.

### Tracked but deferred (no blocking customer)

1. **Compare-exchange-fail-path reservation leak** (PR Review MED). Three workarounds evaluated; all pessimise the success path. Hazard is narrow per ISA (interrupts/context switches/other `stwcx.` clear reservations).
2. **`computeConditionCode` r0 clobber on POWER8 overflow path** (PR Review MED). Refactor identified but ~30 LOC cross-file change; no current path hits it.
3. **`EmitCallIC` uses `R2.scratchReg()`** (PR Review MED). Plausibly safe per IC convention; would need deeper IC-protocol audit to confirm.
4. **Remaining MED items from the 2026-04-19 audit** (no observed miscompile, callers re-normalize). The original audit had 6 sub-items; #4 and #5 resolved 2026-04-21 (see Recent work). The 4 that remain:
   - `cmp8Set`/`cmp16Set` Eq/NEq stylistic inconsistency with `branch8`/`branch16`.
   - `compareExchange` 32-bit sign-extends vs ARM64 zero-extends.
   - `branchTruncateFloat32MaybeModUint32` fallible vs ARM64/RISC-V infallible (deopt only).
   - `mulHighUnsigned32` sign- vs zero-extend; `lshiftPtr`/`rshiftPtr` Register variant doesn't mask — both LOW latent hazards, no current callers.
5. **`movePtr(ImmWord)` constant-pool routing** — would save ~2 insns/call on P9; payoff smaller than FP constants.
6. **POWER10 stubs** — `HasPOWER10()` detection, `paddi`/`pld`/`plxv` fast paths. Hardware-gated.
7. **POWER8 hardware acquisition** (or QEMU-power8 CI lane) — closes the test gap `MOZ_PPC64_FORCE_POWER8=1` doesn't cover.
8. **Upstream submission** — squash commits into reviewable patch series.
9. **Clang full Firefox build** — blocked by NSS `ppc-gcm.s` assembly (SM shell works with clang).

---

## Architecture Quick Reference

- 32 GPRs (24 allocatable), 32 FPRs + 32 VRs (post-Phase 2 SIMD lives in VR namespace VSR32-63)
- r0=NonAllocatable (not base in ld/st), r1=SP, r2=TOC, r3=ReturnReg, r11/r12=ScratchPool (2 regs), r13=TLS, r16=SavedScratch (pool base), r31=FP
- f0=ScratchDoubleReg; v0=ScratchSimd128Reg (now distinct from f0)
- 8 GPR args (r3-r10), 13 FPR args (f1-f13)
- 64-bit immediates: non-patchable via 5-insn GCC-style `lis+ori+rldimi`; patchable via 8-insn PC-relative stanza
- Constant pool: infrastructure live. `loadConstantSimd128` always pool-based. `loadConstantDouble`/`Float32` pool-routed on POWER9 via `addpcis`; POWER8 stays inline by design (RAS-thrash hazard — `bcl` approach was tried and abandoned). `movePtr(ImmWord)` still inline.
- POWER9 fast paths: `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/moduw/modsd/modud`, `xs{min,max}jdp`, `addpcis`, `xxspltib`, `vcmpne{b,h,w}`, `vneg{w,d}`, `isel`
- POWER8 fallbacks: documented per-op; mostly via `div+mul+subf` (mod), `stwbrx` pairs (bswap), `fcmpu`+branches (min/max), `mfxer+rlwinm+mtcrf` (overflow)
- Wasm SIMD via AltiVec/VMX/VSX (~280 methods, POWER8+POWER9 paths, all passing)

---

## Simulator audit (2026-04-21)

Empirical jit-test baseline on the ARM64-host simulator build
(`obj-sim-ppc64`) dropped from the remembered 91 % pass rate to effectively
**0 %** after recent upstream/Phase-2 merges: the JIT's `generateEnterJIT`
prologue unconditionally emits `stvx v20..v31` per ELFv2 callee-save, but
the simulator modeled only 32 FPRs (no VR namespace) and had no decoder
for the VMX/VSX vector memory ops. Every single JIT entry crashed on the
very first prologue instruction.

**Current state after Phase B: 98.31 % (13,363 / 13,593).** Surpassed the
remembered peak by ~1,000 tests through 8 incremental commits, each
ISA-cross-checked against Power ISA v3.0B and the assembler's encoder
helpers.

**Current state after Phase C (2026-04-21 evening): 99.6 % on the
expanded `--jitflags=ion` matrix (22,542 / 22,627 = 22,542 passes,
85 failures).** Closed an additional 229 failures with five more
empirically-driven fixes:
- frim/frip XO label swap (every wasm f32.floor/f64.floor was actually
  computing ceil and vice versa).
- ELFv2 single-precision register layout: getFpuRegisterFloat /
  setFpuRegisterFloat used raw 4-byte reinterpret instead of the
  ABI-required double-promoted form, so every libm callout taking or
  returning a float saw garbage.
- mtfsb0/mtfsb1 case labels swapped (38 ↔ 70) AND the FPSCR layout
  was inconsistent between mtfsb0 (high half) and mcrfs/mtfsfi/mffs
  (low half). Standardised on the low-half layout that mffs/mcrfs
  expect.
- VXCVI exception bit was never set by fctid* / fctiw* on out-of-range
  or NaN inputs, so the wasm out-of-range trap sequence
  `mtfsb0 23; fctidz; mfvsrd; mcrfs cr0,5; bt SO,trap` never fired.
- NaN-payload preservation across f32↔f64 conversions
  (lfs/stfs/lfsx/stfsx/xscvspdp/xscvdpsp + the call-redirect helpers).
  Plain `(double)f` casts on the ARM64 host quieted sNaN, breaking
  every wasm test that loads a constant sNaN bit pattern. Explicit
  bit-pattern transformation preserves payloads; `xscvdpsp` and `frsp`
  additionally force the f32 quiet bit per Power ISA v3.0B and the
  wasm spec for f32.demote_f64.
- ELFv2 FP-arg shadow GPR slot was missing from the call-redirect
  dispatch generator, so e.g. `NumberBigIntCompare(double, BigInt*)`
  read its BigInt* arg from r3 (which holds the double's bit pattern
  shadow) instead of r4 — segfaulting in the C callee. Verified
  empirically by disassembling the C function on real PPC64.

The remaining 85 failures break down:
- 18 `wasm/ppc64-extmul-alias` + `wasm/ppc64-argon2-tiering` — these
  use wasm SIMD types but the simulator build has `ENABLE_WASM_SIMD=0`.
  Fix requires enabling SIMD in the simulator (separate effort).
- 8 `wasm/atomicity.js` — the test setup itself requires functional
  wasm threads, which the simulator can't provide.
- 9 `wasm/profiling.js` + 9 `wasm/ion-error-throw.js` + 9
  `wasm/ion-error-ool.js` + 9 `wasm/ion-lazy-tables.js` + 7
  `wasm/regress/ion-callerfp-tag.js` + 6
  `wasm/ref-types/externref-global-postbarrier.js` — all SIGSEGV
  without an unimplemented-instruction message (state corruption from
  a semantic bug in an existing handler). Need per-instruction tracing
  to localise.
- ~10 misc smaller categories.

### Phase A — unblock JIT entry (restored to 90.0 %)

| Step | Commit | What |
|---|---|---|
| 1 | `3b7f3ad70e` | Add `VRregisters_[32][16]` storage + `setVRBytes/getVRBytes` accessors. |
| 2 | `0055f00932` | Decode `lvx/stvx/lvxl/stvxl` (VMX vector memory, X-form XO=103/231/359/487). Unblocks the prologue. |
| 3 | `055ad1084d` | `xxpermdi` in decodeVSX (XX3-form, 4 DM × AX bit). Add unified `getVSR128/setVSR128` helpers aliasing VSR 0-31 to FPRs and 32-63 to VRs. |
| 4 | `bdd806195a` | `lxvx/stxvx/lxvd2x/stxvd2x` (VSX vector memory, X-form XO=268/396/844/972). Unblocks wasm Simd128 load/store. |

### Phase B — unblock broadly-used ops (to 98.31 %)

| Step | Commit | What |
|---|---|---|
| 1 | `a14d08e4b3` | **Fix long-standing bug** in mtvsrd/mfvsrd/mtvsrwz/mtvsrws — all four used `rsValue()` (= VSR field bits 25:21) as the GPR index, but the GPR is at `raValue()` (ISA bits 11:15). Every mtvsrd/mfvsrd since the simulator was written was wrong. Plus TX/SX extension bit handling. Plus added POWER9 mtvsrdd/mfvsrld. |
| 2 | `bfe3826a31` | VSX logical family: xxlor/xxlxor/xxland/xxlnor/xxlandc/xxlorc/xxlnand/xxleqv. Byte-wise logical. XO=130/138/146/154/162/170/178/186. |
| 3 | `bcb9890dfd` | **Fix sradi XO constants** — case labels said 413/415 but `xoValue()` extracts 10 bits (`bits(10,1)`), yielding 826/827 for the XS-form. Dead code since day one; every 64-bit signed shift-right-immediate hit the unimplemented default. |
| 4 | `d4822e5573` | Sub-word atomics: lbarx/lharx/stbcx./sthcx. (ISA v2.06, POWER7+). XO=52/116/694/726. Paired with new loadLinkedB/H and storeConditionalB/H helpers. |

### Measured progression

| Stage | Passed / Failed (total 13,593) | Delta |
|---|---|---|
| Baseline before Phase A | 21 / 13,572 | — |
| After Phase A step 2 (stvx/lvx) | 8,717 / 4,876 | +8,696 |
| After Phase A step 4 (all VSX memory) | 12,229 / 1,364 | +3,512 |
| After Phase B step 1 (mtvsrd field fix) | 13,069 / 524 | +840 |
| After Phase B step 2 (VSX logical) | 13,278 / 315 | +209 |
| After Phase B step 3 (sradi XO fix) | 13,329 / 264 | +51 |
| After Phase B step 4 (sub-word atomics) | **13,363 / 230** | +34 |

**~1,000 tests better than the remembered 91 % baseline.** Three of the
fixes (mtvsrd GPR-field, sradi XO constants, sub-word atomics) were
simulator bugs that predated Phase 2, not new-op additions.

### Phase C — bigger-payoff per fix (to 22,542 / 22,627)

| Step | Commit | What |
|---|---|---|
| 1 | `23f83f21c3` | frim/frip swap + getFpuRegisterFloat ELFv2 layout. +125 tests. |
| 2 | `bf3abf554f` | mtfsb0/mtfsb1 swap + FPSCR low-half layout + VXCVI on fctid*/fctiw*. +16 tests. |
| 3 | `2eb0c61746` | Refine VXCVI rule for unsigned trunc (negative-but-rounds-to-zero is valid). |
| 4 | `d0f0555ed0` | NaN-preserving f32↔f64 throughout (lfs/stfs/xscvspdp/xscvdpsp/frsp + call-redirect helpers). xscvdpsp/frsp additionally force the quiet bit per Power ISA. Tighter trunc range checks (round/trunc the value first, then range-check; closes a precision gap at the INT32 boundary). |
| 5 | `9366ea425b` | ELFv2 FP-arg shadow GPR slot in the call-redirect dispatch. Verified by disassembling NumberBigIntCompare on real PPC64. +7 tests. |

### Methodology

Each step:
1. Take a failing test from the previous run.
2. Run it under coredumpctl; extract the `decodeXForm: unimplemented XO=N (instruction 0xHHHH)` message.
3. Disassemble on the PPC64 dev box with `as -mppc64 -mlittle` + `objdump -Mpower9` to confirm the mnemonic.
4. Cross-check encoding against `Assembler-ppc64.cpp`'s XX1Form/XX3Form/XFormEA/etc. helper to derive correct field extraction.
5. Verify semantics against Power ISA v3.0B (section cited in commit + code comment).
6. Add handler, build, run the now-unblocking test for a fast sanity check.
7. Full-suite rerun to measure aggregate impact + identify the next missing op.

No batching, no speculation. Every commit cites the ISA section and the
assembler-helper algebra it's inverting.

---

## Recent work (2026-04-22)

- **Simulator Phase D — wasm/simd jit-tests on the ARM64 host** (commits `4a7128b6c1`, `0926551047`, `e15034d1e2`).
  Baseline once SIMD was enabled in the sim: **136 / 191 wasm/simd configs passing** (55 fail). Closed 35 of the 55, ending at **171 / 191 (20 fail)**.
  Each fix encoding-verified against Power ISA v3.0B AND empirically against real PPC64LE hardware via `as -mppc64 -mlittle` + `objdump -Mpower9` and inline-asm test programs on `tle@192.168.1.247`.
  Bugs found in the existing decodeVMX/decodeVSX (mostly pre-existing simulator gaps, exposed once `ENABLE_WASM_SIMD=1` made these handlers reachable):
    1. `xvcmpgt*` and `xvcmpge*` outer case labels AND `isGt`/`isGe` inner booleans were swapped (the JIT emits XO8=75 for `xvcmpgtsp` and XO8=83 for `xvcmpgesp`; sim had it reversed). Every SIMD gt/ge comparison was computing the wrong relation.
    2. `xvsqrt{sp,dp}` outer cases used XO9 153/217 (which are actually `xvrspiz`/`xvrdpiz`); real `xvsqrtsp/dp` XO9 = 139/203. Sqrt was unreachable; the trunc-toward-zero slot ran sqrt semantics.
    3. `xv{min,max}{sp,dp}` returned the NaN operand when either input was NaN; Power ISA says return the non-NaN operand. Closes `bug1946618.js`.
    4. `xxsel` (XX4-form) had no handler at all. Peeled off before the 9-bit XO switch since XC varies freely; verified `bits(5,4)==3` has no collision with any XX2/XX3 op the JIT emits.
    5. XX2-form ops missing entirely: `xvneg{sp,dp}`, `xvrspi{p,z,m,c}`, `xvrdpi{p,z,m,c}`, `xvcvspsxws/uxws`, `xvcvsxwsp/uxwsp`. Added.
    6. XX3-form FMA ops missing entirely: `xvmadda{sp,dp}`, `xvnmsuba{sp,dp}`. Use `std::fma` for IEEE-correct single rounding.
    7. `vcmp*.` (record form) didn't write CR6 (LT iff all lanes true, EQ iff none). The `i{N}xM.all_true` lowering reads CR6.EQ via `mfocrf cr6 + rlwinm`, so all_true was always 0 — broke `select.js` and `cmp-bitselect.js`.
    8. `vmule*` and `vmulo*` outer case labels were all swapped — every wasm extmul produced lane-pair-swapped halfwords.
    9. `vmrgh*`/`vmrgl*` had operand order REVERSED and high/low half SWAPPED relative to PPC64LE hardware. (Old loops used LE-naive interleaving; real HW puts VB at even result positions and selects the upper-half of LE storage for vmrgh.)
   10. `vperm` only matched VRC=0 (the 11-bit XO mask conflated VA-form's VRC field), and the byte indexing was a plain `cat[idx]` whereas hardware does a BE-byte select that maps to LE-byte (15-idx) of A or (31-idx) of B. Peeled VA-form ops (`vmladduhm`, `vsel`, `vperm`) into a pre-dispatch above the main switch.
   11. `lxvd2x`/`stxvd2x` did a plain 16-byte memcpy. Real PPC64LE hardware loads memory bytes 0-7 into BE-DW0 (= LE bytes 8-15) and bytes 8-15 into BE-DW1 (= LE bytes 0-7). Round-trips through `xxpermdi DM=2` happened to cancel, but constant-pool Simd128 loads (e.g. shuffle masks) came out with halves transposed because the post-load xxpermdi unswapped bytes that were never swapped. Fixed by performing the BE-DW swap inside lxvd2x/stxvd2x to match real-hardware semantics.
  The next session (`5767dfe299` → `1f8b7c74aa`) closed the remaining 15 with seven more ISA-correctness fixes:
   12. Wired `handleWasmSegFault` into the SIMD memory ops (`lvx/stvx/lvxl/stvxl + lxvx/stxvx/lxvd2x/stxvd2x`). Every scalar load/store had it already, but the 8 SIMD variants bypassed it, so wasm OOB stores crashed the host instead of trapping (`simd-partial-oob-store.js`, a chunk of `ad-hack.js`).
   13. `getVSR128`/`setVSR128` FPR view moved the scalar double from LE bytes 0-7 to LE bytes 8-15 (BE DW0), matching real hardware (verified with `lfd + xxlor + stxvx` on PPC64LE: the double 1.5's MSB lives at byte 15).
   14. `mtvsrd`/`mfvsrd`/`mtvsrwz`/`mtvsrws`/`mtvsrdd`/`mfvsrld` all moved from "DW0 = LE 0-7" to the ISA-correct "DW0 = LE 8-15". Empirical probe: `mtvsrd` of `0x1122334455667788` writes `00 00 00 00 00 00 00 00 88 77 66 55 44 33 22 11` to memory. Before fix, the sim put it at the low half.
   15. `xxspltw UIM` now maps to LE word `(3 - UIM)` instead of LE word `UIM`. BE word UIM = LE word (3-UIM); verified with `{0x11.., 0x22.., 0x33.., 0x44..}`: UIM=0 splats 0x44.., UIM=3 splats 0x11... Every `i{8,16,32}.splat`/`f{32,64}.splat` on POWER8 was silently producing zeros before (mtvsrd deposited the GPR at the wrong half, xxspltw picked up zeros).
   16. `xxpermdi DM` now writes `XT.DW0 = XA.DW(DM[0])` and `XT.DW1 = XB.DW(DM[1])` in hardware-matching LE layout (previously both halves were operand-order-swapped). Probed all 4 DM values on real HW.
   17. `xscvdpsp`/`xscvdpspn`/`xscvspdp`/`xscvspdpn`/`xxbrd` routed through `getVSR128`/`setVSR128` with TX/BX extension bits, so Simd128 targets in VR-space reach the right register (previously wrote to FPR 0..31 silently when the JIT's splatX4 targeted a Simd128).
   18. `vpkshss`/`vpkshus`/`vpkswss`/`vpkswus` outer case labels were rotated: 0x1000018E (vpkshss) was handled as vpkswus, 0x1000010E (vpkshus) as vpkshss, etc. Re-labelled all four per `as` + `objdump`. Also confirmed empirically that on LE the B lanes land in result bytes 0-7 and A lanes in bytes 8-15 (inverse of the BE ISA wording). `vpkuhum`/`vpkuwum` follow the same LE layout.
   19. `vmhraddshs` (VA-form, XO=33) added — the JIT emits it for wasm `i16x8.q15mulr_sat_s`. Semantics verified on real HW: `sat_s16((VA*VB + 0x4000) >> 15 + VC)`.
  Final state: **191 / 191 wasm/simd configs pass (100 %)**. Full `wasm/` directory is 5169 pass / 76 fail (Phase C's remaining profiling/ion-error/etc. categories — orthogonal, unchanged by this work).

- **wasm/spec/spec/simd_* and PPC64-epilogue PoppedFP off-by-one** (commits `b572dda45c69`, `a532e3b05a6b`, `974f99109137`).
  The full-`wasm/` run uncovered three more SIMD bugs and one
  wasm-frame-iter off-by-one. All four are isolated, ISA-verified, and
  empirically tested on PPC64LE.
  20. `xv{min,max}{sp,dp}` treated +0 / -0 as equal because
      `std::min(0.0f, -0.0f)` is implementation-defined in C++. Real
      hardware (verified with inline-asm) always picks the more
      negative for min and the more positive for max — i.e.
      xvminsp(+0,-0) = -0 in either operand order. Closes
      simd_f32x4.wast.js / simd_f64x2.wast.js.
  21. `xscvspdp` (signaling form) on an sNaN input must return a qNaN
      with the high-order fraction bit set per Power ISA §7.6.1.10.
      `promoteFloatPreservingNaN` preserved the payload but didn't
      quiet, so f64x2.promote_low_f32x4 of an sNaN returned an sNaN
      instead of an arithmetic_nan. Verified on real HW:
      xscvspdp(0x7FA00000) = 0x7FFC000000000000. Closes
      simd_conversions.wast.js.
  22. `WasmFrameIter::StartUnwinding` PPC64 epilogue window used
      `offsetInCode <= codeRange->ret()` and so included the PC where
      the frame-pop addi has already executed. SP no longer points at
      the saved Frame at that PC; reading sp[Frame::returnAddressOffset]
      yielded unrelated memory. Surfaced as null callerPC_ in
      ProfilingFrameIterator::operator++. Split the window: `[poppedFP,
      ret)` keeps the sp-based read; `PC == ret` uses `registers.lr`
      since the saved RA is still in r0 / LR untouched. PPC64-only;
      other arches' epilogues differ.
  23. Added an opt-in `PPC64_TRACE_SIM=1` env var to the sim's
      single-step execute loop that prints PC/instr/LR/FP/SP per step.
      Off by default (single null-pointer compare per step). Useful
      for the next round of state-corruption hunting.

  Cumulative wasm/simd + spec progress on the sim host:
    initial:                          136 / 191 wasm/simd, n/a spec
    after first session (LE/BE):      191 / 191 wasm/simd, 0 / 18 spec
    after this session (min/max,sNaN): 191 / 191 wasm/simd, 18 / 18 spec
  Full jit-test (`--jitflags=none`): **13,527 pass / 77 fail (99.43 %)**.
  Remaining 77 are dominated by 8 single-step-profiling test files (40
  configs) that crash in JIT-iter unwind after the wasm iter completes;
  root cause appears to be the JS jit entry stub on PPC64 leaving r31
  with a non-stack value before calling the wasm function (DEBUG-only
  assertions catch it on real hardware; release sim doesn't).

- **Single-step profiling — tail-call tempFP + callable-epilogue LR reordering** (commits `acbd14b7a880`, `2c02c4a1fb25`, `6a7502330012`).
  Closed the remaining single-step-profiling family in one session by
  fixing two distinct PPC64 bugs plus one expectation mismatch. All
  three are ISA/encoding-verified and exercised end-to-end through
  wasm/profiling.js and wasm/tail-calls/return-call-profiling.js.
   24. `shell/js.cpp::SingleStepCallback` was reading
       `sim->getRegister(r15)` for `state.tempFP`, but PPC64's
       `WasmTailCallFPScratchReg = ABINonArgReg3 = r22`
       (`Assembler-ppc64.h:210,245`). r15 holds whatever the caller had.
       During a wasm `return_call` the `CollapseWasmFrame*` sequence
       emits `RestoreFpRa` unwind info telling the unwinder to use
       `registers.tempFP`; reading r15 produced a bogus pointer and
       `wasm::ProfilingFrameIterator::operator++` SIGSEGV'd dereferencing
       `Frame::fromUntaggedWasmExitFP(callerFP_)->returnAddress()` on
       every run of `return-call-profiling.js` (4 configs × SIGSEGV).
   25. `GenerateCallableEpilogue` and `GenerateJitEntryEpilogue` emitted
       `ld r0; ld FP; <poppedFP>; addi sp; <ret>; mtlr r0; blr`.
       Single-step profiling fires per-instruction; at the `mtlr` PC
       `sp` has already moved (saved RA at `sp[8]` is gone) AND LR still
       holds the address right after the function's last `bl` — a PC
       *inside the same function*, not the caller's RA. Reading
       `registers.lr` there walked the iter back into the same function,
       producing spurious "0,0" and extra-"0" samples in `profiling.js`
       whenever function 0 called another wasm function. (Leaf
       functions happened to work because LR was never overwritten in
       the body.) Fix: reorder to
       `ld r0; ld FP; <poppedFP>; mtlr r0; addi sp; <ret>; blr`. After
       `mtlr` LR is the caller's RA, and before `addi` the Frame is
       still on the stack so `sp[8]` is valid — the whole post-poppedFP
       window is coherent. `PoppedFP` / `PoppedFPJitEntry` bump 4 → 8
       to reflect the two-instruction window; the matching case in
       `StartUnwinding` reverts to `offsetInCode == codeRange->ret()`
       (= blr) with registers.lr, since the `[poppedFP, ret)` handler
       now covers both `mtlr` and `addi`.
   26. `wasm/profiling.js` math-builtin sub-tests: skip
       `ceil`/`floor`/`trunc` on PPC64 (`getBuildConfiguration("ppc64")
       && func !== 'nearest'`). PPC64's JIT inlines those wasm ops as
       native `frip`/`frim`/`friz` instructions — `Assembler::HasRoundInstruction`
       returns true for Up/Down/TowardsZero, and
       `FunctionCompiler::tryInlineUnaryBuiltin` takes that fast path.
       So no builtin thunk is ever called; the expected
       `"<,0,>", "<builtin>,0,>", "<,0,>"` frames simply don't exist.
       Confirmed by tracing the sim's native-call callback (never
       fires for these ops). `nearest` stays enabled because PPC64's
       `frin` is not IEEE round-to-even and the JIT falls back to the
       thunk. Same skip pattern as ARM64, which uses native `frint*`.

  Final state of wasm/ jit-test on the sim host (single-step profiling
  build): **0 fail, 0 timeout at `-t 2400`.** The 8 `wasm/atomicity.js`
  configs that time out at the default `-t 600` are a 100,000-iteration
  × 3-worker atomic-RMW stress test that is inherently slow under the
  sim; all 8 PASS with the longer timeout. No correctness failures
  remain in the wasm subset.

## Recent work (2026-04-21)

- **JSPI enabled** (commit `456f8cf17b`). Two-file change: `js/moz.configure` adds `ppc64` to the `wasm_jspi` whitelists; `WasmStacks.cpp::ContStack::allocate` rounds `ContRedZoneSize` (32 KiB) up to a page-size multiple so the bottom guard page lands on a page boundary under PPC64LE's 64 KiB pages. Without the round-up, `gc::ProtectPages` trips `MOZ_RELEASE_ASSERT(length % pageSize == 0)` at `Memory.cpp:548`. On 4 KiB-page arches this is a no-op. No arch-specific stack-switch code needed — the two `JS_CODEGEN_ARM64` blocks in `EmitSwitchStack` / `EmitCallContUnwind` are PSP/real-SP sync quirks with no PPC64 analog, and `ClobberWasmRegsForLongJmp` is arch-neutral. Results: `wasm/js-promise-integration` 42/42 both configs; full `wasm/` 6080/6080 both configs; full jstests with the pref on **54,398/54,398** both configs (21 previously-failing `wasm/jsapi/jspi/*` now pass).
- **Phase 2.2 SIMD helper cleanup** (commit `15ce509fc6`). Deleted `as_xxlor_vsr` / `as_xxlxor_vsr` / `as_xxlnor_vsr` / `as_xxpermdi_vsr` and `XX3FormVSR`. Introduced 2026-04-14 for pre-Phase-2 VSR staging; obsolete once Phase 2 moved Simd128 into VR namespace. Last callers: `rotateRightSimd128` (3-insn staging → single `as_vsldoi`), `EmitVmxBinaryNot` (`as_xxlnor_vsr` → `as_xxlnor`). Closes deferred item #8.
- **MED audit item #4 fixed** (commit `4d047f8582`). `branchAdd32`/`Sub32`/`Mul32` Overflow paths now acquire scratches via `UseScratchRegisterScope` instead of using `SecondScratchReg` (r12) directly.
- **MED audit item #5 evaluated — NOT a real hazard, left unchanged**. Tried a 16-byte-aligned rewrite of `pushReturnAddress`/`EmitPreBarrier`; broke `wasm::Frame` FP-chain unwinding (assertion at `WasmFrameIter.cpp:758`). `wasm::Frame` is exactly 16 bytes and `GenerateCallablePrologue` requires `pushReturnAddress` to decrement SP by exactly 8 so the subsequent `push(FramePointer)` completes the 16-byte frame. Matches ARM64 / LoongArch pattern. Reverted; added explanatory comment.

## Recent work (2026-04-20)

- **`lowerWasmCompareAndSelect` enabled for {U,}Int32 + {U,}Int64** (commits `f25ac654e3` and `ea0afcb006`). Dispatches to `cmp32Move32` or `cmpPtrMovePtr`, both emit a 2-insn `cmp* + isel` sequence. Microbench: 2.0× speedup vs generic path for both Int32 and Int64. FP not specialized — the generic FP select path is already faster than the specialized integer one and PPC64 lacks a true `fcsel` equivalent. Benchmark harness at `js/src/jit-test/tests/wasm/ppc64-compare-select-bench.js` (skip-tagged).
- **`{,unsigned}TruncSatFloat64x2ToInt32x4` P8 GPR-scratch exhaustion fixed** (commit `a3908eb912`). Both helpers held r11+r12 while calling `replaceLaneInt32x4` whose P8 fallback needed a third scratch → `!available_->empty()` assert. Replaced the two `replaceLane` calls with a single `rldimi + mtvsrd + xxpermdi` pack that uses zero additional scratches. Closed 4 pre-existing P8 SIMD test failures (`ad-hack-extra`, `relaxed-fma`, `i32x4_relaxed_trunc`, `simd_i32x4_trunc_sat_f64x2`).
- **Code hygiene sweep** (commits `691b15bb4c`, `fe832ac6a3`, `b9bc8582c3`): removed "Phase X" labels from code comments (kept in PLAN.md / commits only), triaged all TODO/FIXME/NYI/workaround markers (no HIGH gaps found, 3 items documented better), added SIMD scratch-register conventions preamble + `splatX{8,16}` footgun note.
- **Full-port correctness audit** (commit `b555008139`): 5 parallel agents compared every PPC64 helper against ARM64/LA64/RISC-V64. Zero HIGH-severity bugs remaining. The 9 Phase 2.1 stragglers (SIMD VR-clobber) it found were fixed in commits `af04d3f67c`, `6bb62d7e07`, `8f90d81858`, `99858efb56` with regression test `wasm/ppc64-simd-vr-clobber.js`.

---

## SIMD architecture lessons (keep reading these before touching SIMD code)

- **stxvx vs stfd LE byte order:** On PPC64 LE, `stxvx` places a scalar double at bytes 8-15; `stfd` at bytes 0-7. Always use `stfd`/`lfd` for scalar FP save/restore, never `stxvx`/`lxvx`.
- **VMX vs VSX register space:** VMX instructions address VR0-31 (= VSR32-63). FPRs are VSR0-31. Post-Phase-2, SIMD encoding moved to VR namespace so VMX ops emit directly; no more staging round-trip.
- **xxsel operand semantics:** `xxsel XT,XA,XB,XC` = `(XA & ~XC) | (XB & XC)` — OPPOSITE of the intuitive `(XA & XC) | (XB & ~XC)`.
- **xxpermdi DM semantics:** DM bit 0 selects XA dword for result DW0; DM bit 1 selects XB dword for result DW1. DM=2 swaps both halves, not "replaces the low half".
- **VMX element-width splatting:** `splatX4` only fills *word* elements — byte/halfword shifts need `splatX16`/`splatX8`.
- **PPC64 LE VMX element-order swap:** VMX "high"/"low" naming is BE. On LE: `vupkhsb` unpacks the LOW wasm lanes; `vupklsb` unpacks the HIGH.
- **Dest aliasing is a full matrix:** For every destructive SIMD helper reason about *all four* cases — no-alias, `dest == lhs`, `dest == rhs`, `lhs == rhs`. The argon2 miscompile came from handling only `dest == lhs`. Prefer native VMX forms (e.g. `vmul{e,o}{u,s}w`) that `EmitVmxBinary` stages through VR0/VR1 and handles both aliasing cases for free.
- **ScratchSimd128 ≠ ScratchDouble (post-Phase 2):** `ScratchSimd128Reg` is v0, `ScratchDoubleReg` is f0, distinct physical registers. Before Phase 2 they aliased; don't assume old behaviour.
- **Scalar FP X/A-form ops don't have a TX/BX bit:** `fcfid`, `fctiwz`, `fctiduz`, `lfdx`, `fcmpu` etc. encode only a 5-bit FRT/FRB — emitting them on a Simd128 reg (encoding 32+) would corrupt the opcode. Bridge through `ScratchDoubleScope` (f0) and move to/from Simd128 via `xxlor` (XX3-form, full 6-bit).
- **`splatX{8,16}` clobbers its source GPR:** documented at the helper; variable-shift Int8/Int16 callers must `xs_mr` a scratch GPR first.
- **`replaceLaneInt32x4` P8 fallback needs 1 GPR scratch:** if the caller already holds both `r11` and `r12`, it asserts. See the `truncSatFloat64x2ToInt32x4` P8 fix for the workaround pattern (pack both lanes via `rldimi + mtvsrd + xxpermdi`).
- **Verify against ISA, not comments:** Never trust AI agent analysis for PPC64 semantics. Verify against Power ISA manual AND empirical C test programs. 16+ opcodes were initially wrong in review.
- **Red-zone stash pattern:** ELFv2 reserves 288 bytes below SP. Three SIMD helpers (`extAddPairwiseInt*`, `dotInt8x16Int7x16ThenAdd` 4-arg, `swizzleInt8x16`) use 16-32 bytes of it for SIMD scratch stash when a Lowering temp would be a bigger cross-file change. Decision criteria: if the helper needs >1 SIMD scratch AND adding a Lowering temp would touch the MIR/LIR/CodeGen tier, red-zone is acceptable.

---

## Constant-pool and FP-constant path (postmortem summary)

Full detail in git log; short version for future pool work:

- **Phase 4b shipped** — `loadConstantSimd128` emits inline pool entries via `loadFromPoolSimd128`; ~60% code-size reduction vs the old `movePtr × 2 + mtvsrdd` sequence.
- **xxlxor optimisation shipped** — `zeroDouble`/`loadConstantDouble(+0.0)`/`loadConstantFloat32(+0.0f)` all emit one `xxlxor` instead of 2-5 insns.
- **Phase 5 step 1+2 shipped** — `PatchConstantPoolLoad` base switched from r12 → r16 (eliminates `UseScratchRegisterScope` conflict); `PoolLoadFPR32` hint added.
- **Phase 5 step 3 retry shipped (commit `3adfa647d8`)** — POWER9 `addpcis` + `lfd/lfs` stanza for `loadConstantDouble`/`Float32`. Not a branch, no LR clobber, no RAS push.
- **First `bcl`-based attempt was abandoned** — built and tested correct but caused ~200× slowdown (RAS thrash). POWER8 stays inline by design; there's no P8 equivalent to `addpcis`. Do not retry `bcl + mflr + lfd/lfs` for FP scalar constants in hot paths.
- **Trap-site / pool-flush ordering bug fixed (commit `369119f68c`)** — `wasmLoadImpl`/`wasmStoreImpl`/atomic helpers now call `m_buffer.flushPool()` before recording trap-site offsets. Previously the pool could insert a body between `currentOffset()` read and the actual load emission, shifting the load and invalidating the recorded offset.

---

## Phase 2: Simd128 in VR namespace (SHIPPED — postmortem)

**Motivation:** pre-Phase-2, every VMX op cost a 4-insn VR-staging round-trip (`xxlor VR0 ← src1; xxlor VR1 ← src2; vmxOp; xxlor dest ← VR0`) because VMX can't address VSR0-31 where FPRs/Simd128 lived. 94 such sites.

**What landed atomically in commit `60647b071c`:** Simd128 encoding → 32-63, allocation pool moves to VR-namespace, `ScratchSimd128Reg` → v0 (separate from f0), `NonVolatileMask` includes v20-v31, `getRegisterDumpOffsetInBytes` adjusted, bailout `AllRegs` excludes Simd128 (Ion never has SIMD live), `RegisterContent` shrunk to 8 bytes, `SpillSlotSize` hardcoded to 16, `PushRegsInMask`/`Pop`/`storeRegsInMask` use natural per-kind sizes.

**Phase 2.1 sweep (13 commits):** ~80 dynamic instructions shaved across the highest-fanout helpers (extmul/extmul32/dot/widen/allTrue). Also uncovered and fixed the "X/A-form scalar FP on Simd128 reg corrupts opcode" bug class.

**Phase 2.2 (2026-04-21, commit `15ce509fc6`):** deleted the four vestigial `_vsr` assembler wrappers + `XX3FormVSR` shim. Three stragglers collapsed (`rotateRightSimd128` to single `as_vsldoi`; `EmitVmxBinaryNot` to plain `as_xxlnor`).

**Phase 2.0a revert lesson (commit `f87bb89e7a`):** attempted to land the `PushRegsInMask` refactor (single `stxvx` vs `stfd + xxpermdi + stfd`) as a NOOP precursor. Broke 4 bailout tests. Root cause: old layout has a hidden invariant — for any FP-encoded register K, the first 8 bytes of its 16-byte Push-frame slot are interpretable as a scalar Double (= what `stfd` would write). `BailoutStack` relies on this cross-kind read. `stxvx` puts LE element 0 at offset 0, which is the wrong half for the cross-kind read. The refactor HAS to land atomically with the encoding switch so Simd128 lives in physically-distinct registers. 2.0a in isolation is unsafe.

---

## Long-branch and stanza correctness

Every `label->bound()` path must have both short AND long forms:

```
if (label->bound()) {
    if (inRange(offset)) { /* short branch */ return; }
    // MUST have long-range path:
    //  1. Emit load64 stanza with INVALID_OFFSET placeholder
    //  2. Call addLongJump(stanza, target) for relocation
    //  3. Emit mtctr + bctr (or bctrl for calls)
}
// Unbound: emit trap stanza for later resolution by bind()
```

PPC64-specific size constraints:
- `PatchWrite_NearCallSize = 40` bytes (10 instructions)
- Conditional branches (BC-form): 16-bit displacement (±32 KB)
- Unconditional branches (B-form): 26-bit displacement (±32 MB)

`enterNoPool` guard sizes (worst case includes P8 XER-condition 3-insn overhead):
- `ma_b` forward ref / long branch: `enterNoPool(14)` — P8 Overflow worst case
- `toggledCall` / `call(ImmPtr)`: `enterNoPool(10)`
- `nopPatchableToCall` / `callWithPatch`: `enterNoPool(10)`

---

## Detecting Ion-only miscompiles (argon2 postmortem)

Keep this section in mind for every Wasm SIMD / Ion change.

- **Never trust single-tier self-verify.** Crypto benchmarks that re-run their own hash inside one tier are blind to miscompiles. Hash against a native reference (Python `argon2-cffi`, `openssl`).
- **Differential baseline-vs-Ion testing is missing and matters.** A smoke-test harness diffing observable state between `--wasm-compiler=baseline` and `--wasm-compiler=optimizing` on a handful of representative modules would have flagged argon2 on day one.
- **Cover the full aliasing matrix, not one case.** For every destructive helper add a regression test that threads the output back through a local inside a loop — that reliably steers the allocator into `dest == rhs`.
- **Label a bug by its evidence, not its hypothesis.** The extmul aliasing bug was mis-filed as "tiering bug" and biased investigation toward jump tables and tier-up stubs. None of that was involved.
- **"Pre-existing, not caused by my change" is a triage label, not an excuse to stop.** A previous session blamed the pool migration for the argon2 failure and wrote a commit titled "Revert constant pool load migration…" that only edited PLAN.md, leaving Phase 4b code in tree. A false-revert is worse than no revert.
- **Always run the POWER8-forced path alongside POWER9.** POWER8 had a *second* independent bug (`ExtractLaneToGPR` scratch clobber) that a P9-only verification would have missed. `MOZ_PPC64_FORCE_POWER8=1` on every SIMD-touching patch is cheap insurance.
- **`wasm-reduce` on native Binaryen + a differential predicate is the fastest minimal-repro path.** 30 KB / 40 functions → 486 B / 7 functions in ~20 min, unattended. Keep `/tmp/test_argon2_ref.js` + `/tmp/diff_predicate.sh` on the dev box as templates.

---

## Code audit methodology

Use this when doing a sweep for unimplemented / unoptimized / NYI paths, or any other structured audit that produces a list of file:line findings. Skip this at your peril — the 2026-04-20 "P8 slowdowns" incident burned an afternoon on a four-item list where every item was already P9-optimized.

### The failure mode

Subagent audits produce conclusions ("X is unimplemented", "P8 is N× slower") with specific file:line references that look authoritative but may be pure extrapolation. The subagent sees a structural pattern (e.g. `if (HasPOWER9()) { ... } else { ... }`, or a `default:` clause in a switch) and fills in plausible claims without opening the cited line. Availability bias then makes the author spot-check the top of the list, catch a few, and trust the rest.

### The four-bucket rule

Never conflate these — each has a different implication:

| Bucket | Pattern | Implication |
|---|---|---|
| (a) | `MOZ_CRASH("NYI")` reachable from a current caller | Real gap — fix it |
| (b) | `MOZ_CRASH("NYI")` in a `default:` or behind a gate no caller flips | Defensive, unreachable — leave alone |
| (c) | `if (HasPOWER9()) { fast } else { fallback }` with `fast` present AND `fallback` the shortest P8 can encode | Not an opportunity — hardware gap, already optimal |
| (d) | `if (HasPOWER9()) { fast } else { fallback }` with `fast` absent or suboptimal | Real gap — fix it |

The bogus 2026-04-20 list put (c) items in the (d) bucket. The only way to tell (c) from (d) is to open the file:line and read the P9 branch.

### The procedure

1. **Prompt for evidence, not conclusions.** Never ask a subagent to "list items." Ask: *"For each claim, quote the exact code at the cited line AND state what would falsify the claim."* If the agent can't paste the code, the claim is rejected.

2. **Embed known failure modes in the subagent prompt.** Tell it explicitly:
   - A `HasPOWER9()` branch with an implemented fast path is NOT a missed optimization.
   - A `default:` clause for an enum variant that has no caller today is NOT a reachable NYI.
   - A POWER8 sequence that's the shortest POWER8 can encode is NOT a slowdown — it's a hardware gap.
   - Instruction count ≠ cycle count on OoO POWER9; don't claim "N× slower" from an insn count alone.

3. **Two-pass verification.** First-pass agent produces claims + citations. Second pass (me, or a second agent with a narrow "verify this list" prompt) opens every cited file:line and confirms. Claims that don't survive are **dropped**, not downgraded.

4. **No subagent output enters PLAN.md in the same turn.** Draft in the conversation, verify per-item, then commit. The verification step must be visible (quoted file contents, not just "I checked").

5. **Measure, don't estimate.** For any "N× slower" claim, five minutes on the dev box beats arithmetic. The PPC64 box at `tle@192.168.1.247` is always reachable.

6. **Before committing an audit to a durable doc, the checklist:**
   - [ ] Every file:line cited has been opened and the claim matches the code.
   - [ ] Every "could be optimized" claim has been checked against `git log` — is it already shipped?
   - [ ] Every "NYI" claim has been traced to a reachable caller, or re-labeled as defensive/bucket (b).
   - [ ] Every "N× slower" claim has a measured number, not an estimated one.

### Worked example of the failure mode (2026-04-20)

Prompt asked Explore agent to find "unimplemented or unoptimized paths." Output included a table claiming `rem/mod 32/64`, wasm SIMD load/store, `negInt32x4/negInt64x2`, and `min/maxFloat{32,64}` were POWER9-only opportunities with specific file:line refs. **Every single item was already P9-optimized:**

- `rem/mod`: `MacroAssembler-ppc64.cpp:846` already has `if (HasPOWER9()) { moduw/modsw }` — bucket (c), not (d).
- SIMD load/store: `:3252, :3313` already uses `lxvx/stxvx` on P9 — bucket (c).
- `negInt32x4/neg64x2`: `MacroAssembler-ppc64-inl.h:4104, 4117` already uses `vnegw/vnegd` on P9 — bucket (c).
- `min/maxFloat*`: `:935, 972, 1005` already uses `xs{min,max}jdp` (shipped 2026-04-19, commit `a3f0bbd372`) — bucket (c).

The agent had seen the `HasPOWER9()` gate and fabricated plausible-sounding details about the P9 path being absent. I spot-checked three SIMD-NYI items at the top of the list (correctly catching those as bucket (b) defensive defaults), then trusted the P8-slowdown table, then committed it into PLAN.md as "2026-04-20 audit findings." The user caught the error on re-read.

Corrections in the follow-up verification pass would have been trivial — each file:line was 50ms to open. The cost of skipping verification was an entire round of bogus PLAN.md content.

---

## Key regression tests

| Test | Exercises |
|---|---|
| `js/src/jit-test/tests/wasm/ppc64-extmul-alias.js` | `dest == rhs` aliasing in all 4 `i64x2.extmul_{low,high}_i32x4_{s,u}` variants |
| `js/src/jit-test/tests/wasm/ppc64-simd-vr-clobber.js` | Phase 2.1 VR-clobber pattern: preserve-pattern v128 locals + helper, checks for staged-value leak |
| `js/src/jit-test/tests/wasm/ppc64-compare-select-bench.js` | `lowerWasmCompareAndSelect` microbench (skip-tagged, not run in CI) |
| `js/src/jit-test/tests/math-min-max-corner-cases.js` | All 19 ECMA-262 corner cases for `min/max{Double,Float32}` J-form vs fcmpu fallback |

---

## Build Environment

### PPC64LE build box

- **Host:** `tle@192.168.1.247`
- **OS:** Fedora 44, ppc64le, POWER9, ELFv2 ABI
- **RAM:** 64 GiB, **CPU:** 32 cores (8 physical)
- **Shell:** fish (no heredoc — use `printf` or `bash -c`)
- **Compilers:** GCC 16.0.1, clang 22.1.1, rustc 1.96.0-nightly
- **Source path:** `/home/tle/Work/firefox` (rsynced from local Mac; no VCS on remote)

### Build directories

| Directory | Config | Use for |
|---|---|---|
| `obj-sm-release` | release, GCC | Primary test target |
| `obj-sm-dbgopt` | debug+opt, GCC | Debug investigation |
| `obj-ff-ppc64` | release, GCC + lld | Full Firefox browser |

### Mozconfig (debug+opt SM)

```
ac_add_options --enable-application=js
ac_add_options --enable-debug
ac_add_options --enable-optimize
ac_add_options --disable-tests
ac_add_options --disable-jemalloc
mk_add_options AUTOCONF=/usr/bin/autoconf
mk_add_options MOZ_OBJDIR=@TOPSRCDIR@/obj-sm-dbgopt
```

### Mozconfig (full Firefox)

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

### Building and testing

```sh
cd ~/Work/firefox
MOZCONFIG=obj-sm-dbgopt/.mozconfig ./mach build binaries   # C++/Rust only

JS=obj-sm-dbgopt/dist/bin/js
python3 js/src/jit-test/jit_test.py $JS --jitflags=none --format=automation -t 300 > /tmp/results.txt 2>&1
MOZ_PPC64_FORCE_POWER8=1 python3 js/src/jit-test/jit_test.py $JS --jitflags=none --format=automation -t 300 > /tmp/p8_results.txt 2>&1
```

- Use `python3 js/src/jit-test/jit_test.py` directly (not `./mach jit-test`) — we build with `--disable-tests`.
- Always save test output to a file; don't re-run slow tests to extract different information.
- **Do NOT use `obj-sm` for wasm testing** — wasm is disabled at runtime in `-O0` builds.
- **Never run two heavy commands concurrently on the PPC64 box** (two builds, two jit-test runs, etc.) — sequence them. See `feedback_build_once.md`.

### Argon2-wasm tiering bug reproduction

The JetStream 3 argon2-wasm benchmark was a pre-existing Ion-only miscompile (now FIXED, commit `03a42ebec3`). The infrastructure at `/tmp/JetStream_argon2/` and `/tmp/test_argon2_ref.js` on the PPC64 box is still useful as a smoke test whenever SIMD work lands — it compares the raw 24-byte hash to the Python `argon2-cffi` reference `60c920340f5dbf67...` and prints `CORRECT` or `MISCOMPILED`. Use the `_ref.js` version (not `/tmp/test_argon2.js`) since the original's self-verify hid single-tier miscompiles.

---

## Completed phases (reference only)

| Phase | Description | Status |
|---|---|---|
| 0 | Build system integration (`JS_CODEGEN_PPC64`) | DONE |
| 1 | Shared header wiring (10 headers) | DONE |
| 2 | Core backend stub files (17 files) | DONE |
| 3a-3f | Assembler, MacroAssembler, CodeGenerator, Lowering, Trampoline, MoveEmitter, SharedIC, Atomics | DONE |
| 4 | WASM integration (baseline + Ion tiers, signal handler, tail calls, exceptions, GC) | DONE |
| 5 | RegExp + misc (no PPC64-specific code needed) | DONE |
| 6 | Simulator (Phase A: 90.0% pass rate on ARM64 Linux host, 2026-04-21) | DONE (Phase A) |
| SIMD | Wasm SIMD Tiers 0-10, ~280 methods, 191/191 jit-tests on P8 and P9 | DONE |
| AssemblerBufferWithConstantPools | Phases 1-4b + Phase 5 (P9 addpcis) | DONE |
| Simd128 VR-namespace | Phases 1.0 / 1.1 / 1.2 / 2.0 / 2.1 / 2.2 | DONE |
| Full-port correctness audit | 5-category sweep (branch/cmp, load/store, arith/shifts, float/NaN, atomics+SIMD+frame) | DONE 2026-04-19 |
| PR Review HIGH-1..HIGH-13 | 22 findings | ALL CLOSED 2026-04-18/19 |
| Phase 2.1 stragglers | 9 SIMD VR-clobber helpers + 1 dead-code overload | CLOSED 2026-04-19 |
| `lowerWasmCompareAndSelect` {U,}Int32 / {U,}Int64 | 2.0× speedup on microbench | CLOSED 2026-04-20 |
| P8 `truncSatFloat64x2ToInt32x4` scratch exhaustion | 4 tests / 26 configs unblocked | CLOSED 2026-04-20 |
| MED audit item #4 (branchAdd32/Sub32/Mul32 scratch hygiene) | Rewrote to use `UseScratchRegisterScope` | CLOSED 2026-04-21 |
| WebAssembly JS Promise Integration (JSPI) | `wasm_jspi` whitelist + red-zone page-rounding | CLOSED 2026-04-21 |
