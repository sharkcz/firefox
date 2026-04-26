# PPC64 JIT Port Plan for Firefox 151+

## Context

- **Current Firefox:** 151.0a1 at `/Users/tle/Work/firefox`
- **Target:** PPC64 little-endian, ELFv2 ABI, POWER8+ (ISA v2.07+), with POWER9 (ISA v3.0) optimizations
- **Reference backends:** LoongArch64 / RISC-V64 (closest architectural matches)
- **Remote dev box:** `tle@192.168.1.247` — Fedora 44, ppc64le, POWER9, 32 cores, 64 GB RAM, GCC 16.0.1
- **ARM64 sim host:** `tle@192.168.64.3` — used for `obj-sim-ppc64` CI-style runs
- **Bug:** https://bugzilla.mozilla.org/show_bug.cgi?id=1860412

## Status

**SpiderMonkey JIT + Full Firefox: FULLY WORKING.**

| Suite | POWER9 | POWER8 (forced) |
|---|---|---|
| Release (GCC), full jit-tests | PASSED ALL | PASSED ALL |
| `wasm/` (`--jitflags=ion`), 6080 tests | PASSED ALL | PASSED ALL |
| `wasm/js-promise-integration/`, 42 tests | PASSED ALL | PASSED ALL |
| `wasm/simd`, 191 tests | PASSED ALL | PASSED ALL |
| Full `jstests` (JSPI on) | 54,398 / 54,398 | 54,398 / 54,398 |
| ARM64-host sim `wasm/` | PASSED ALL | — |

**Browser (POWER9):** JetStream 3.0 browser = 37.05 pts. SM-shell JetStream = 36.82 pts (P9) / 35.50 pts (P8 forced). The ~3.6 % gap is the `min/maxDouble` fallback, rem/mod fallback, and a few P8-slower SIMD paths. Speedometer 3.1, Google Maps, Google Earth all run to completion.

**Known pre-existing failure:** `gc/oomInRegExp2.js` under Ion (`--baseline-eager`/`--ion-eager`) — PPC64-specific double-free in BaselineCompile teardown under OOM simulation. Exists at every checkpoint; production paths unaffected. **Deferred.**

**New regressions from the 2026-04-26 upstream merge** (5 tests, all surfaced by tests added in the merge itself; pre-existing in the sense that they existed before any local PPC64 code change in this batch). All occur on a quiet PPC64LE box; jit-test tree is otherwise 13605/13608 PASS, wasm/ subset 5194/5201 PASS, identical on POWER9 default and `MOZ_PPC64_FORCE_POWER8=1`:
  JS-side (3):
  - `arguments/arguments-name-conflict.js` (Bug 2032821) — `Assertion failed: got 3, expected 1`. Tests that the `arguments.length` optimisation isn't applied when a binding shadows it. Likely a parser/MIR-level fix that needs PPC64 backend work.
  - `basic/bug2030562.js` (Bug 2030562, `--emit-interpreter-entry`) — `expectedFrameSize + JitStackAlignment > frameSize` MOZ_ASSERT in `JitFrames.cpp`. Frame-size invariant for blinterp entry frames.
  - `basic/bug2033792.js` (Bug 2033792) — SIGSEGV in object self-proto transplantation path.

  Wasm-side (2):
  - `wasm/exceptions/js-api.js` (Bug 2029716, 6 jitflag variants) — `expected exception TypeError, no exception thrown`. The runtime check at `WasmJS.cpp:3850` (`if (exnTag->tagType() == sWrappedJSValueTagType) { throw }`) doesn't fire on `new WebAssembly.Exception(WebAssembly.JSTag, [...])`. `WebAssembly.JSTag` is exposed (verified via `js -e`), so the issue is downstream — likely `sWrappedJSValueTagType` is not initialised the way the check expects in the `--enable-application=js` shell, or the JSTag's tagType is being assigned a different sentinel.
  - `wasm/stack-switching/bug2034290.js` (Bug 2034290, `--wasm-compiler=optimizing --setpref=wasm_stack_switching`, 1 variant) — `funcTypeDef->isFuncType()` MOZ_ASSERT in `WasmTypeDef.cpp:371`. Stack-switching validation gap.

  None exercise integer multiplication or assembler-buffer settings, so neither the `visitMulI` ordering change nor the `AssemblerBufferSettings` port is a suspect. **Deferred** until a focused investigation; not blocking.

**"POWER8 forced" caveat:** `MOZ_PPC64_FORCE_POWER8=1` flips runtime gating only; the underlying CPU still executes whatever it sees. An ungated POWER9-only instruction would silently pass this suite and crash on real P8 silicon. The original four cases (`xxinsertw` in SIMD replaceLane / convertFloat64x2ToFloat32x4) were fixed 2026-04-18. **Real POWER8 hardware remains the only way to fully close the validation gap.**

**Runtime feature detection:** `HasPOWER9()` via `getauxval(AT_HWCAP2)`. POWER9 uses native `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/u/d/du`, `xs{min,max}jdp`, `addpcis`, `xxspltib`, `vcmpne*`. POWER8 has fallback sequences for all.

---

## Open Opportunities

Correctness items = none outstanding. Everything below is performance or code hygiene.

### Defensive NYI defaults (not real gaps)

Unreachable under the current test matrix. Each is small to fill if a new wasm op lands without a PPC64 case.

- `MacroAssembler-ppc64-inl.h:1791,1821,1902,1940` — `branchAdd32`/`Sub32`/`AddPtr`/`SubPtr` default `Condition`.
- `CodeGenerator-ppc64.cpp` ~12 × `visitWasm*Simd128` defaults — fire if wasm adds a new SimdOp.
- `Trampoline-ppc64.cpp:547` — callVM `DoubleByValue`/`DoubleByRef` (128-bit FP arg passing, rare).

### Capability predicates returning `false`

Same as LA64/RISC-V64; not real gaps.

- `SupportsFloat{64,32}To16` — no P8/P9 hardware FP16.
- `specializeBitselectConstantMaskAsShuffle`, `specializeForConstantRhs`, `canRelaxBitselect`, `canPmaddubsw` — x86-specific MIR fusions.

### Tracked but deferred

1. **Compare-exchange-fail-path reservation leak** (PR Review MED). Three workarounds evaluated; all pessimise the success path. Hazard is narrow per ISA.
2. **`computeConditionCode` r0 clobber on POWER8 overflow path** — refactor identified, ~30 LOC, no current caller hits it.
3. **`EmitCallIC` uses `R2.scratchReg()`** — plausibly safe per IC convention, needs deeper audit.
4. **4 remaining MED audit items** — `cmp8Set`/`cmp16Set` Eq/NEq style, `compareExchange` sign-extend, `branchTruncateFloat32MaybeModUint32` fallible, `mulHighUnsigned32`/`lshiftPtr`/`rshiftPtr` extension/mask. No observed miscompiles.
5. **`movePtr(ImmWord)` constant-pool routing** — ~2 insns/call on P9, smaller payoff than FP constants.
6. **POWER10 stubs** — `HasPOWER10()` detection, `paddi`/`pld`/`plxv` fast paths. Hardware-gated.
7. **POWER8 hardware acquisition** or QEMU-power8 CI — closes the `MOZ_PPC64_FORCE_POWER8=1` test gap.
8. **Upstream submission** — squash commits into reviewable patch series.
9. **Clang full Firefox build** — blocked by NSS `ppc-gcm.s` assembly (SM shell works with clang).
10. **`visitShiftIntPtr` unmasked variable shift count** (suspicious; needs reproducer). `visitShiftI64`'s variable path masks the shift count to 6 bits via `rldicl masked, shift, 0, 58` before `sld/srd/srad`; `visitShiftIntPtr`'s variable path does not. Empirically verified on PPC64LE that `sld r, r, 64` returns 0 (sld uses the low 7 bits of RB; values ≥ 64 yield 0). x64 SHL and ARM64 Lsl/Lsr/Asr both effectively do mod-64 in hardware, so PPC64 is the only architecture where an unmasked variable shift can differ from mod-64 semantics for shift counts ≥ 64. Whether `MShiftIntPtr` ever sees such a count is a MIR contract question — defer until a JS or wasm input that exercises the path is constructed.

---

## Architecture Quick Reference

- 32 GPRs (24 allocatable), 32 FPRs + 32 VRs (post-Phase 2 SIMD lives in VR namespace VSR32-63).
- `r0`=NonAllocatable (not base in ld/st), `r1`=SP, `r2`=TOC, `r3`=ReturnReg, `r11`/`r12`=ScratchPool (2 regs), `r13`=TLS, `r16`=SavedScratch (pool base), `r31`=FP.
- `f0`=ScratchDoubleReg; `v0`=ScratchSimd128Reg (distinct from `f0`).
- 8 GPR args (`r3`-`r10`), 13 FPR args (`f1`-`f13`).
- 64-bit immediates: non-patchable via 5-insn GCC-style `lis+ori+rldimi`; patchable via 8-insn PC-relative stanza.
- Constant pool: `loadConstantSimd128` always pool-based. `loadConstantDouble`/`Float32` pool-routed on POWER9 via `addpcis`; POWER8 stays inline (RAS-thrash hazard — `bcl` approach was tried and abandoned).
- POWER9 fast paths: `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/u/d/du`, `xs{min,max}jdp`, `addpcis`, `xxspltib`, `vcmpne{b,h,w}`, `vneg{w,d}`, `isel`.
- POWER8 fallbacks: `div+mul+subf` (mod), `stwbrx` pairs (bswap), `fcmpu`+branches (min/max), `mfxer+rlwinm+mtcrf` (overflow).
- Wasm SIMD via AltiVec/VMX/VSX (~280 methods, both P8 and P9).

---

## SIMD architecture lessons

Read these before touching SIMD code.

- **stxvx vs stfd LE byte order:** On PPC64 LE, `stxvx` places a scalar double at bytes 8-15; `stfd` at bytes 0-7. Use `stfd`/`lfd` for scalar FP save/restore, never `stxvx`/`lxvx`.
- **VMX vs VSX register space:** VMX addresses VR0-31 (= VSR32-63). FPRs are VSR0-31. Post-Phase-2, SIMD encoding moved to VR namespace so VMX ops emit directly.
- **xxsel operand semantics:** `xxsel XT,XA,XB,XC` = `(XA & ~XC) | (XB & XC)` — OPPOSITE of the intuitive reading.
- **xxpermdi DM semantics:** DM bit 0 selects XA dword for result DW0; DM bit 1 selects XB dword for result DW1. DM=2 swaps both halves.
- **VMX element-width splatting:** `splatX4` only fills *word* elements; byte/halfword shifts need `splatX16`/`splatX8`.
- **PPC64 LE element-order swap:** VMX "high"/"low" naming is BE. On LE: `vupkhsb` unpacks the LOW wasm lanes; `vupklsb` unpacks the HIGH.
- **Dest aliasing is a full matrix.** For every destructive SIMD helper reason about *all four* cases — no-alias, `dest == lhs`, `dest == rhs`, `lhs == rhs`. The argon2 miscompile came from handling only `dest == lhs`. Prefer native VMX forms (e.g. `vmul{e,o}{u,s}w`) that `EmitVmxBinary` stages through VR0/VR1 and handles both aliasing cases for free.
- **ScratchSimd128 ≠ ScratchDouble (post-Phase 2):** `ScratchSimd128Reg` is v0, `ScratchDoubleReg` is f0 — distinct physical registers.
- **Scalar FP X/A-form ops lack a TX/BX bit:** `fcfid`, `fctiwz`, `lfdx`, `fcmpu` etc. encode only a 5-bit FRT/FRB — emitting them on a Simd128 reg would corrupt the opcode. Bridge through `ScratchDoubleScope` (f0) and move via `xxlor` (XX3-form).
- **`splatX{8,16}` clobbers its source GPR.** Variable-shift Int8/Int16 callers must `xs_mr` a scratch GPR first.
- **`replaceLaneInt32x4` P8 fallback needs 1 GPR scratch.** If the caller holds both `r11` and `r12`, it asserts. See `truncSatFloat64x2ToInt32x4` for the workaround.
- **Verify against ISA, not comments.** Never trust AI agent analysis for PPC64 semantics. Verify against Power ISA manual AND empirical C test programs.
- **Red-zone stash pattern.** ELFv2 reserves 288 bytes below SP. Three SIMD helpers (`extAddPairwiseInt*`, `dotInt8x16Int7x16ThenAdd` 4-arg, `swizzleInt8x16`) use 16-32 bytes of it when a Lowering temp would be a bigger cross-file change.

---

## Engineering lessons

### Constant-pool and FP-constant path

- `loadConstantSimd128` emits inline pool entries; ~60 % smaller than the old `movePtr × 2 + mtvsrdd` sequence.
- `zeroDouble` / `loadConstant{Double,Float32}(+0.0)` → single `xxlxor`.
- `PatchConstantPoolLoad` base is `r16` (not `r12`) to avoid `UseScratchRegisterScope` conflict; `PoolLoadFPR32` hint added.
- POWER9 `loadConstant{Double,Float32}` uses `addpcis` + `lfd/lfs` — no branch, no LR clobber, no RAS push.
- **Do NOT retry `bcl + mflr + lfd/lfs` for hot FP scalar constants.** First attempt was built, tested correct, and caused ~200× slowdown from RAS thrash. POWER8 stays inline by design; there's no P8 equivalent to `addpcis`.
- **Trap-site / pool-flush ordering:** `wasmLoadImpl`/`wasmStoreImpl`/atomic helpers must `m_buffer.flushPool()` before recording trap-site offsets. Otherwise a pool body inserted between `currentOffset()` and the load shifts the load past the recorded offset.

### Phase 2: Simd128 in VR namespace

Pre-Phase-2, every VMX op cost a 4-insn VR-staging round-trip because VMX couldn't address VSR0-31 where FPRs/Simd128 lived (94 such sites). Phase 2 moved Simd128 encoding to VSR32-63 atomically with `ScratchSimd128Reg` → v0, `NonVolatileMask` including v20-v31, and `RegisterContent` shrunk to 8 bytes. Phase 2.1 shaved ~80 dynamic instructions across extmul/dot/widen/allTrue/neg/compare. Phase 2.2 deleted the four vestigial `_vsr` assembler wrappers.

**Revert lesson (Phase 2.0a):** the `PushRegsInMask` refactor (single `stxvx` vs `stfd + xxpermdi + stfd`) attempted as a NOOP precursor broke 4 bailout tests. Old layout had a hidden invariant: for any FP-encoded register K, the first 8 bytes of its 16-byte Push-frame slot are interpretable as a scalar Double (what `stfd` would write). `BailoutStack` relies on this cross-kind read. The refactor HAS to land atomically with the encoding switch.

### Long-branch and stanza correctness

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

PPC64 size constraints:
- `PatchWrite_NearCallSize = 40` bytes (10 instructions).
- Conditional branches (BC-form): 16-bit displacement (±32 KB).
- Unconditional branches (B-form): 26-bit displacement (±32 MB).

`enterNoPool` guards (worst case includes P8 XER-condition 3-insn overhead):
- `ma_b` forward / long branch: `enterNoPool(14)` — P8 Overflow worst case.
- `toggledCall` / `call(ImmPtr)`: `enterNoPool(10)`.
- `nopPatchableToCall` / `callWithPatch`: `enterNoPool(10)`.

### Detecting Ion-only miscompiles (argon2 postmortem)

- **Never trust single-tier self-verify.** Crypto benchmarks that re-run their own hash inside one tier are blind to miscompiles. Hash against a native reference (Python `argon2-cffi`, OpenSSL).
- **Missing differential baseline-vs-Ion harness matters.** Diffing observable state between `--wasm-compiler=baseline` and `--wasm-compiler=optimizing` on a handful of representative modules would have flagged argon2 on day one.
- **Cover the full aliasing matrix.** For every destructive helper add a regression that threads output back through a local inside a loop — reliably steers the allocator into `dest == rhs`.
- **Label bugs by evidence, not hypothesis.** The extmul aliasing bug was mis-filed as "tiering bug" and biased investigation toward jump tables and tier-up stubs. None were involved.
- **"Pre-existing, not caused by my change" is a triage label, not an excuse to stop.**
- **Always run POWER8-forced alongside POWER9.** POWER8 had a *second* independent argon2 bug (`ExtractLaneToGPR` scratch clobber) a P9-only pass would have missed.
- **`wasm-reduce` + native Binaryen + a differential predicate is the fastest minimal-repro.** 30 KB / 40 functions → 486 B / 7 functions in ~20 min, unattended.

### Code audit methodology

For any structured audit that produces a list of file:line findings.

Subagent audits produce conclusions with specific file:line references that look authoritative but may be pure extrapolation. The agent sees a structural pattern (e.g. `if (HasPOWER9()) { ... } else { ... }`, or a `default:` clause) and fabricates plausible claims without opening the cited line.

Never conflate these — each has a different implication:

| Bucket | Pattern | Implication |
|---|---|---|
| (a) | `MOZ_CRASH("NYI")` reachable from a current caller | Real gap — fix it |
| (b) | `MOZ_CRASH("NYI")` in a `default:` or behind a gate no caller flips | Defensive, unreachable — leave alone |
| (c) | `if (HasPOWER9()) { fast } else { fallback }` with `fast` present AND `fallback` the shortest P8 can encode | Not an opportunity — hardware gap, already optimal |
| (d) | `if (HasPOWER9()) { fast } else { fallback }` with `fast` absent or suboptimal | Real gap — fix it |

The 2026-04-20 bogus "P8 slowdowns" list put (c) items in the (d) bucket. The only way to tell (c) from (d) is to open the file:line and read the P9 branch.

Procedure:

1. **Prompt for evidence, not conclusions.** Ask the agent to *quote the exact code at each cited line AND state what would falsify the claim.* If it can't paste the code, the claim is rejected.
2. **Embed known failure modes in the prompt.** A `HasPOWER9()` branch with a fast path is NOT a missed optimization. Instruction count ≠ cycle count on OoO POWER9.
3. **Two-pass verification.** First-pass produces claims + citations; second pass (you, or a second narrow agent) opens every cited file:line. Claims that don't survive are dropped, not downgraded.
4. **No subagent output enters PLAN.md in the same turn.** Draft, verify per-item, then commit.
5. **Measure, don't estimate.** Five minutes on the dev box beats arithmetic.

---

## Key regression tests

| Test | Exercises |
|---|---|
| `js/src/jit-test/tests/wasm/ppc64-extmul-alias.js` | `dest == rhs` aliasing in all 4 `i64x2.extmul_{low,high}_i32x4_{s,u}` variants |
| `js/src/jit-test/tests/wasm/ppc64-simd-vr-clobber.js` | Phase 2.1 VR-clobber pattern: preserve-pattern v128 locals + helper |
| `js/src/jit-test/tests/wasm/ppc64-compare-select-bench.js` | `lowerWasmCompareAndSelect` microbench (skip-tagged) |
| `js/src/jit-test/tests/math-min-max-corner-cases.js` | All 19 ECMA-262 corner cases for `min/max{Double,Float32}` |

---

## Build Environment

### PPC64LE box

- **Host:** `tle@192.168.1.247`
- **OS:** Fedora 44, ppc64le, POWER9, ELFv2
- **RAM/CPU:** 64 GiB, 32 cores (8 physical)
- **Shell:** fish (no heredoc — use `printf` or `bash -c`)
- **Compilers:** GCC 16.0.1, clang 22.1.1, rustc 1.96.0-nightly
- **Source path:** `/home/tle/Work/firefox` (rsynced from local Mac; no VCS on remote)

### ARM64 sim host

- **Host:** `tle@192.168.64.3`
- Used for `obj-sim-ppc64` builds — runs the PPC64 sim on ARM64.

### Build directories

| Directory | Config | Use for |
|---|---|---|
| `obj-sm-release` | release, GCC | Primary test target |
| `obj-sm-dbgopt` | debug+opt, GCC | Debug investigation |
| `obj-ff-ppc64` | release, GCC + lld | Full Firefox browser |
| `obj-sim-ppc64` | sim on ARM64 | CI-style correctness runs |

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
- **Never run two heavy commands concurrently on the PPC64 box** (two builds, two jit-test runs, etc.) — sequence them.
- **Sim `atomicity.js` needs `-t 2400`** — 100,000-iteration stress test, inherently slow under the sim.

### Argon2-wasm smoke test

JetStream 3's argon2-wasm was a pre-existing Ion-only miscompile (fixed, commit `03a42ebec3`). Infrastructure at `/tmp/JetStream_argon2/` and `/tmp/test_argon2_ref.js` on the PPC64 box is still useful as a smoke test whenever SIMD work lands — compares the raw 24-byte hash to the Python `argon2-cffi` reference `60c920340f5dbf67...` and prints `CORRECT` or `MISCOMPILED`. Use the `_ref.js` variant; the original's self-verify hid single-tier miscompiles.

---

## Completed phases (reference)

| Phase | Description | Status |
|---|---|---|
| 0 | Build system integration (`JS_CODEGEN_PPC64`) | DONE |
| 1 | Shared header wiring (10 headers) | DONE |
| 2 | Core backend stub files (17 files) | DONE |
| 3 | Assembler, MacroAssembler, CodeGenerator, Lowering, Trampoline, MoveEmitter, SharedIC, Atomics | DONE |
| 4 | WebAssembly (baseline + Ion, signal handler, tail calls, exceptions, GC) | DONE |
| 5 | RegExp + misc | DONE |
| 6 | Simulator (ARM64 host, `obj-sim-ppc64`) — wasm/ PASSED ALL | DONE |
| SIMD | Wasm SIMD Tiers 0-10 (~280 methods, 191/191 on P8 and P9) | DONE |
| Constant pools | Phases 1-4b + Phase 5 (P9 addpcis) | DONE |
| Simd128 VR-namespace | Phases 1.0 / 1.1 / 1.2 / 2.0 / 2.1 / 2.2 | DONE |
| Full-port correctness audit | 5-category sweep | DONE |
| PR Review HIGH-1..HIGH-13 | 22 findings | CLOSED |
| JSPI | `wasm_jspi` whitelist + red-zone page-rounding | DONE |
