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
| `wasm/` (`--jitflags=ion`), 6090 tests | PASSED ALL | PASSED ALL |
| `wasm/js-promise-integration/`, 42 tests | PASSED ALL | PASSED ALL |
| `wasm/simd`, 191 tests | PASSED ALL | PASSED ALL |
| Full `jstests` (JSPI on) | 54,398 / 54,398 | 54,398 / 54,398 |
| ARM64-host sim `wasm/` | PASSED ALL | PASSED ALL¹ |

¹ Under sim+P8 forced, `wasm/atomicity.js` (8 configs) and `wasm/ppc64-compare-select-bench.js` (5 configs) timeout at the default 300 s — both are known-slow under the sim (atomicity is a 100k-iteration stress test; the bench prints microbench timings and isn't a correctness test). Excluding those, all other tests pass.

**Browser (POWER9):** JetStream 3.0 browser = 37.05 pts. SM-shell JetStream = 36.82 pts (P9) / 35.50 pts (P8 forced). The ~3.6 % gap is the `min/maxDouble` fallback, rem/mod fallback, and a few P8-slower SIMD paths. Speedometer 3.1, Google Maps, Google Earth all run to completion.

**Known pre-existing PPC64-P9-dbgopt failures (under `--jitflags=all`):**

All five originally-failing tests are now fixed. Documented here for the audit trail. Each was 10/10 deterministic on `obj-sm-dbgopt` POWER9 default, 10/10 pass on `MOZ_PPC64_FORCE_POWER8=1` AND on native ARM64 dbgopt. Production paths unaffected (these all needed debug builds + aggressive jitflags + simulated OOM/range stress). Three distinct root causes:

| Test (variant) | Symptom | Root cause | Status |
|---|---|---|---|
| `asm.js/testBullet.js --asmjs` | `PoppedFP == *ret - poppedFP` assert at WasmFrameIter.cpp | Pool flush in callable epilogue between `poppedFP` and `*ret` capture | **FIXED** (commit `f46c237eaf60`, `enterNoPool` fence) |
| `gc/oomInRegExp2.js` (Ion) + `promise/unhandled-rejections-oom.js` (3 variants) | `double free or corruption` / `malloc(): invalid size` at `~AssemblerBuffer` → `~Vector` → `_int_free_merge_chunk` | `emitLoad64Stanza` always wrote 32 bytes via `WriteLoad64Instructions` (in-place patch), but under simulated OOM the 8 placeholder `writeInst` calls could have reserved fewer bytes. Tail of the patch spilled past the Vector's mCapacity, corrupting the next heap chunk's metadata; libc detected the corruption when ~Vector freed the chunk on the bail-out path. | **FIXED** — bail out before `WriteLoad64Instructions` if `m_buffer.oom()` is set |
| `large-arraybuffers/jit-bounds-checks.js --ion-eager --ion-check-range-analysis ...` | SIGSEGV at `lwa` from address shaped `0x100000000 \| 0xXXXXAC50` | `MacroAssembler::jump(Label*)` bound short path captured `currentOffset()` *before* `as_b()`'s pool flush, then emitted the b at the post-flush position with the pre-flush displacement. Branch landed (poolSize) bytes past the intended target — exactly at the rldimi of the next 5-insn imm-construction stanza. Subsequent loop iterations entered mid-stanza with stale low half in the destination register. | **FIXED** (commit `d6248beadc3a`, jump() opens `enterNoPool` window before computing displacement) |

The OOM-cluster bug was deterministic heap corruption when an Assembler was destroyed after a simulated OOM aborted `BaselineCompile`. Four concurrent jitflag variants (oomInRegExp2 + 3 unhandled-rejections-oom variants) all hit the same root cause in `emitLoad64Stanza`: the in-place `WriteLoad64Instructions` patch wrote 32 bytes regardless of how many of the preceding 8 `writeInst` calls had succeeded under OOM. Tail of the patch spilled past the buffer's reserved capacity, corrupting the next heap chunk's metadata; libc surfaced the corruption when `~Vector` later freed the buffer.

**Post-merge clean rebuild status:** jit-test 13626/13626 PASS, wasm/ subset 5201/5201 PASS, identical on POWER9 default and `MOZ_PPC64_FORCE_POWER8=1`. (See `feedback_clean_rebuild_after_merge.md` for the 2026-04-26 stale-binary lesson and `feedback_obj_dir_pieces.md` for the obj-dir mozconfig caveat.)

**"POWER8 forced" caveat:** `MOZ_PPC64_FORCE_POWER8=1` flips runtime gating only; the underlying CPU still executes whatever it sees. An ungated POWER9-only instruction would silently pass this suite and crash on real P8 silicon. The original four cases (`xxinsertw` in SIMD replaceLane / convertFloat64x2ToFloat32x4) were fixed 2026-04-18. **Real POWER8 hardware remains the only way to fully close the validation gap.**

**Runtime feature detection:** `HasPOWER9()` via `getauxval(AT_HWCAP2)`. POWER9 uses native `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/u/d/du`, `xs{min,max}jdp`, `addpcis`, `xxspltib`, `vcmpne*`. POWER8 has fallback sequences for all.

---

## Open Opportunities

Correctness items: none outstanding. All five originally-failing PPC64-P9-dbgopt tests are now fixed. Items below are performance, code hygiene, validation infrastructure, or external blockers.

### Defensive NYI defaults (not real gaps)

Unreachable under the current test matrix. Each is small to fill if a new wasm op lands without a PPC64 case.

- `MacroAssembler-ppc64-inl.h` `branchAdd32`/`Sub32`/`AddPtr`/`SubPtr` default `Condition` cases.
- `CodeGenerator-ppc64.cpp` ~12 × `visitWasm*Simd128` defaults — fire if wasm adds a new SimdOp.
- `Trampoline-ppc64.cpp` callVM `DoubleByValue`/`DoubleByRef` (128-bit FP arg passing, rare).

### Capability predicates returning `false`

- `SupportsFloat{64,32}To16` — runtime-gated on `HasPOWER9()` since the P9 native FP16 paths landed (xscvdphp / xscvhpdp + lhz/sth + mtvsrwz/mfvsrd). POWER8 keeps the false predicate (no hardware). Vector path (`xvcvsphp`/`xvcvhpsp`) not yet emitted — no current consumer.
- `specializeBitselectConstantMaskAsShuffle`, `specializeForConstantRhs`, `canRelaxBitselect`, `canPmaddubsw` — x86-specific MIR fusions; not real gaps. Same as LA64/RISC-V64.

### Tracked but deferred

1. **Compare-exchange-fail-path reservation leak** (PR Review MED) — **AUDITED 2026-04-28, no action.** PPC64's larx/stcx CAS branches out on the `cmp NotEqual` path without clearing the reservation. ARM64's ldxr/stxr CAS in `js/src/jit/arm64/MacroAssembler-arm64.cpp` line 2755 follows the **same pattern** (`b.ne done` on FAIL without `Clrex` or a fake `stxr`), and ARM64 is the mature reference backend. Per LL/SC ISA semantics, an unmatched `lr`/`larx` is benign — the next `lr`/`larx` on the same hardware thread, a context switch, or any reservation-granule invalidation clears it. The three previously-evaluated workarounds (extra `stcx.`, fake-failing `stcx.`, explicit barrier) all pessimise the much-more-common SUCCESS path to address a non-issue. Closing as "no real bug, behaviour matches ARM64".
2. **`EmitCallIC` uses `R2.scratchReg()`** — **AUDITED 2026-04-28, no action.** PPC64's `EmitCallIC` in `js/src/jit/ppc64/SharedICHelpers-ppc64.h:38` is identical in shape to the LOONG64, RISCV64, and MIPS-shared versions — same comment text ("R2 won't be active when we call ICs, so we can use it as scratch"), same `R2.scratchReg()` use, same call shape. This is the documented IC ABI: at the moment EmitCallIC fires, the JS Value `R2` is dead. Idiomatic and shared across all the LL/SC-style backends. Not a bug.
3. **Audit items with no observed miscompile — AUDITED 2026-04-28, no action.**
   - `cmp8Set`/`cmp16Set` Eq/NEq style: signed sign-extension on both sides of the compare preserves equality semantics; for the unsigned-condition branch the code already takes a zero-extend path. Correct.
   - `branchTruncateFloat32/DoubleMaybeModUint32` fallible behaviour: `fctidz` saturation triggers the `fail` label on overflow, where the caller falls back to a slow `JS::ToInt32` ABI call that handles all values correctly. Same shape as LOONG64. Correct.
   - `mulHighUnsigned32`: PPC64 ends with `extsw` (sign-extend) where ARM64/RISCV64/x64 use a logical shift right (zero-extend). This matches the documented PPC64 convention "32-bit ops produce canonical sign-extended int32 in a 64-bit register" (see `feedback_compareExchange_sign_extend.md`). All current callers (`udiv32ByConstant`, `umod32ByConstant` in `MacroAssembler.cpp`) immediately do `rshift32` and use only the low 32 bits, so the divergence has no observable effect. Same per-arch convention as compareExchange. Not a bug.
   - `lshiftPtr`/`rshiftPtr`: 64-bit shifts via `sld`/`srd`. Power ISA defines these to read shift count from low 6 bits and produce 0 when bit 57 of the shift register is set, so out-of-range shifts are already correctly handled in hardware. No explicit mask or extension needed.

4. **`MacroAssembler::jump(Label*)` displacement vs constant-pool flush — FIXED 2026-04-28** (commit `d6248beadc3a`). Bound short path computed `int32_t offset = label->offset() - currentOffset()` *before* `as_b()`. `as_b → writeInst` could trigger a pending pool flush that emitted a guard branch + 12 bytes of pool data, advancing the buffer by 16 bytes. The actual `b` then landed 16 bytes past the intended source with the pre-flush displacement, so it overshot its target by 16 bytes — directly into the rldimi of the next 5-insn imm-construction stanza. Subsequent loop iterations entered the stanza mid-way, leaving the destination register's low half stale (e.g. `INT32_MIN+1` from a recent `MAssertRange` constant-compare against `0x80000001`), and the `lwa` faulted on `0x100000000 | <staleLow>`. Fix: enter the no-pool window first, recompute displacement against the (now stable) `currentOffset`, then emit. Verified 10/10 deterministic pass on `large-arraybuffers/jit-bounds-checks.js --ion-eager --ion-check-range-analysis`, plus full `wasm/` jit-tests clean on POWER9 default.

   **Cross-cutting lesson — displacement capture must be inside the same flush-quiet window as the emit.** Whenever a per-arch backend has a buffer that auto-flushes constant pools on `writeInst`, any code that (a) reads `currentOffset()` to compute a relative displacement and (b) calls a write helper that may trigger a flush before the actual instruction lands, has the same off-by-poolSize hazard. Audit checklist for similar patterns: every callsite of `as_b(int32_t)`, `as_bc(int16_t, ...)`, and any `as_*` that takes a pre-computed PC-relative offset, in any backend whose buffer is `IonAssemblerBufferWithConstantPools`. Note that opening the `enterNoPool` window *itself* may flush the pool — you must read `currentOffset()` *after* `enterNoPool`, never before. Same shape of bug surfaced once before (`f46c237eaf60`, wasm callable epilogue PoppedFP window).

5. **PPC64 BaselineCompile teardown heap corruption under simulated OOM — FIXED 2026-04-28**. `emitLoad64Stanza` emitted 8 NOP placeholders inside `enterNoPool/leaveNoPool`, then patched all 32 bytes in place via `WriteLoad64Instructions`. Under `oomTest({keepFailing: true})`, partway through the 8 writeInst calls the buffer's `reserve()` would fail and m_oom got set, but the in-place patch still wrote 32 bytes — including bytes past the buffer's actual mCapacity, into the next heap chunk's header. Symptom surfaced later as `double free or corruption (!prev)` at `~AssemblerBuffer → ~Vector<uint8_t> → _int_free_merge_chunk` on the bail-out path. Fix: skip `WriteLoad64Instructions` when `m_buffer.oom()` is set.
6. **POWER10 hardware validation** — `HasPOWER10()` + emitters (`paddi`/`pld`/`plxv`/`plfd`/`plfs`) + JIT call sites are shipped and exercised end-to-end under `obj-sim-ppc64` with `MOZ_PPC64_FORCE_POWER10=1`. Real-silicon validation still blocked on hardware access. See "POWER10 prefix-instruction work" below.
7. **POWER8 hardware acquisition** or QEMU-power8 CI — closes the `MOZ_PPC64_FORCE_POWER8=1` test gap.
8. **Sim coverage gap for POWER9 codegen** — `obj-sim-ppc64` validates P8 fallbacks only; flipping `sPOWER9Detected=true` under sim trips ~40 wasm/simd tests on undecoded P9 instructions. Surfaced 2026-04-27 by the initial `MOZ_PPC64_FORCE_POWER10` cascade. Workaround: env var only sets P10, not P9. Closing this would let us validate the P9 codegen path under sim.
9. **Upstream submission** — squash commits into reviewable patch series.
10. **Clang full Firefox build** — blocked by NSS `ppc-gcm.s` assembly (SM shell works with clang).
11. **POWER9 vector FP16 paths** — scalar `xscvdphp`/`xscvhpdp` shipped (commit `771f4502ccdd`); vector `xvcvsphp`/`xvcvhpsp` still unused. Wasm SIMD has no FP16 ops today; revisit if/when the spec adds them.
12. **POWER10 single-insn bitmask collapse** — DONE for all four lane widths, with uniform shape on both paths: `HasPOWER10()` → `vextract{b,h,w,d}m` (1 insn); else `loadConstantSimd128 + vbpermq + mfvsrd` (4 insns). Commits `716afb91fe80` (i8x16, also lands emitters + sim decoder), `974f3869c98c` (i16x8), `0e30e4638855` (i32x4), `3565bc8d34cb` (i64x2 P10 gate), `bd1088a41f99` (i64x2 fallback migration to vbpermq). All four validated under `obj-sim-ppc64 MOZ_PPC64_FORCE_POWER10=1` and on real POWER9 silicon (fallback path). Sim vbpermq regression fix: commit `69466410cce4`.
13. **Patchable load64 stanza LR-clobber removal** — DONE on POWER9+ via
    `addpcis` instead of POWER10 `pld`. Cross-checking against the ISA found
    that `addpcis + ld + b` (3 dynamic insns, 2 dynamic loads) on P9+ wins
    over both the original P8 `mflr/bcl/mflr/mtlr/ld/b` (6 insns + LR
    clobber + RAS thrash) AND the originally-planned P10 `pld + .quad`
    shrink. Reasons P9 addpcis is preferred over P10 pld:
    - **Broader applicability:** P9+ vs P10+. Every PPC64 box we ship to
      gets the win; P10 silicon validation is still gated on hardware.
    - **No 64-byte boundary rule:** `pld`'s prefix-suffix-must-stay-in-the-
      same-64-byte-block rule (ISA 3.1 §1.6.4) interacts badly with the
      JitCode allocator's 16-byte alignment — emit-time stanzas can't
      predict runtime alignment, so P10 pld would need either a ~6 %
      runtime-aware fallback path or a CodeAlignment bump to 64. addpcis
      is a regular 4-byte instruction with no boundary rule.
    - **Same in-memory size:** keeping the 8-slot footprint avoids the
      `kNoPoolPatchableBranchInsns = kNoPoolLoad64StanzaInsns + 2` interlock
      problem that was the original deferral reason.
    - **Same LR-clobber elimination:** addpcis is a pure ALU op — no LR
      mutation, no RAS push. The "loadConstantDouble RAS lesson" (PLAN.md
      "Constant-pool and FP-constant path") is the same lesson that drives
      this win.

    Stanza shapes (both shapes share `.quad` at slots [6..7] so
    `ExtractLoad64Value` / `UpdateLoad64Value` are byte-identical):
    - **POWER9+ (preferred):** `addpcis rD,0; ld rD,20(rD); b .+24; nop;
      nop; nop; .quad`
    - **POWER8 (fallback):** existing `mflr r0; bcl; mflr rD; mtlr r0; ld
      rD,16(rD); b; .quad`

    Distinguished at patch time by `inst[0]`'s major opcode (31 = mfspr/P8
    vs 19 = addpcis/P9+); the four shape-aware patcher consumers
    (`WriteLoad64Instructions`, `UpdateLoad64Value`, `ToggleCall`,
    `Assembler::bind`'s pre-existing-stanza check, `MacroAssembler::patchFarJump`)
    handle both shapes. Verified on POWER9 silicon (192.168.1.247): wasm
    jit-test 6177/6177 PASS on default, 6177/6177 PASS on
    `MOZ_PPC64_FORCE_POWER8=1`.

### External (non-JIT) issues affecting PPC64

- **`./mach package` segfaults inside `libglean_ffi.so` on PPC64 LE.** Mach's
  telemetry layer crashes during `report_invocation_metrics` when calling
  `metrics.mach.command.set("package")`. Backtrace ends in
  `__memcpy_power7 ← core::ptr::copy_nonoverlapping<u8> ← String::clone ←
  truncate_string_at_boundary_with_error<&String>` running on the glean
  dispatcher worker thread; `r4=NULL, r5=7` so a malformed `String { data =
  NULL, len = 7 }` is reaching the worker. Reproduces under both Python
  3.11 and 3.14 against `glean-sdk 67.2.0`. Standalone repros that mimic
  `Glean.initialize` + `metrics.mach.command.set("package")` do **not**
  trigger it — the bug needs mach's full telemetry init/multiprocessing
  context. Not a JIT issue; the freshly-built Firefox isn't even invoked
  yet. Workarounds: (a) `MACH_MAIN_PID=<other pid> ./mach package` makes
  mach treat itself as a child and skip telemetry — packaging then
  proceeds and hits a separate `gmake [package] Error 2` (different
  problem); or (b) `mv ~/.mozbuild/srcdirs/firefox-*/_virtualenvs/mach/lib/python*/site-packages/glean{,.disabled}`
  so `importlib.util.find_spec("glean") is None` and `init_telemetry`
  falls back to `NoopTelemetry`. Right fix is upstream
  (`mozilla/glean`) — file with the backtrace + the observation that the
  String corruption only manifests in mach's full flow.

### Investigated and closed

- **`Overflow` condition POWER9 vs POWER8 OV/OV32.** Originally flagged as a divergence (`mcrxrx` places OV32 at GT vs POWER8 fallback placing OV at GT). Empirical sweep on POWER9 silicon shows `mulldo` always sets OV32 = OV (`mulldo` has no separate "32-bit subset" semantics on the implementations tested), so `branchMulPtr` — the only `ma_b(Overflow,...)` caller in the JIT — gets the right answer on both micro-arches. The OV-vs-OV32 divergence does manifest for `addo`/`subfo`, but those never reach the XER OV path: `branchAddPtr`/`branchSubPtr` Overflow case uses manual sign-overflow XOR detection. No exposure today, no fix needed. Test cases in the empirical sweep: `mulldo (1<<32)*(1<<32)` LT=GT=1, `mulldo 2*INT64_MAX` LT=GT=1; `addo (1<<62)+(1<<62)` LT=1 GT=0 confirms divergence exists for addo, just not used.

---

## Architecture Quick Reference

- 32 GPRs (24 allocatable), 32 FPRs + 32 VRs (post-VR-migration SIMD lives in VR namespace VSR32-63).
- `r0`=NonAllocatable (not base in ld/st), `r1`=SP, `r2`=TOC, `r3`=ReturnReg, `r11`/`r12`=ScratchPool (2 regs), `r13`=TLS, `r16`=SavedScratch (pool base), `r31`=FP.
- `f0`=ScratchDoubleReg; `v0`=ScratchSimd128Reg (distinct from `f0`).
- 8 GPR args (`r3`-`r10`), 13 FPR args (`f1`-`f13`).
- 64-bit immediates: non-patchable via 5-insn GCC-style `lis+ori+rldimi` on P8/P9, single `paddi` on POWER10 when imm fits 34-bit signed; patchable via 8-insn PC-relative stanza (unchanged across micro-arches).
- Constant pool: `loadConstantSimd128` always pool-based. `loadConstantDouble`/`Float32` pool-routed on POWER9 via `addpcis`; POWER8 stays inline (RAS-thrash hazard — `bcl` approach was tried and abandoned). POWER10 collapses both pool paths to a single PC-relative prefixed load (`plxv` / `plfd` / `plfs`).
- POWER9 fast paths: `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/u/d/du`, `xs{min,max}jdp`, `addpcis`, `xxspltib`, `vcmpne{b,h,w}`, `vneg{w,d}`, `isel`.
- POWER10 fast paths: `paddi` (movePtr 34-bit), `plxv` (loadConstantSimd128), `plfd`/`plfs` (loadConstantDouble/Float32). Hardware-gated, sim-validated.
- POWER8 fallbacks: `div+mul+subf` (mod), `stwbrx` pairs (bswap), `fcmpu`+branches (min/max), `mfxer+rlwinm+mtcrf` (overflow).
- Wasm SIMD via AltiVec/VMX/VSX (~280 methods, both P8 and P9).

---

## SIMD architecture lessons

Read these before touching SIMD code.

- **stxvx vs stfd LE byte order:** On PPC64 LE, `stxvx` places a scalar double at bytes 8-15; `stfd` at bytes 0-7. Use `stfd`/`lfd` for scalar FP save/restore, never `stxvx`/`lxvx`.
- **VMX vs VSX register space:** VMX addresses VR0-31 (= VSR32-63). FPRs are VSR0-31. After the VR-namespace migration, SIMD encoding moved to VR namespace so VMX ops emit directly.
- **xxsel operand semantics:** `xxsel XT,XA,XB,XC` = `(XA & ~XC) | (XB & XC)` — OPPOSITE of the intuitive reading.
- **xxpermdi DM semantics:** DM bit 0 selects XA dword for result DW0; DM bit 1 selects XB dword for result DW1. DM=2 swaps both halves.
- **VMX element-width splatting:** `splatX4` only fills *word* elements; byte/halfword shifts need `splatX16`/`splatX8`.
- **PPC64 LE element-order swap:** VMX "high"/"low" naming is BE. On LE: `vupkhsb` unpacks the LOW wasm lanes; `vupklsb` unpacks the HIGH.
- **Dest aliasing is a full matrix.** For every destructive SIMD helper reason about *all four* cases — no-alias, `dest == lhs`, `dest == rhs`, `lhs == rhs`. The argon2 miscompile came from handling only `dest == lhs`. Prefer native VMX forms (e.g. `vmul{e,o}{u,s}w`) that `EmitVmxBinary` stages through VR0/VR1 and handles both aliasing cases for free.
- **ScratchSimd128 ≠ ScratchDouble (post-VR-migration):** `ScratchSimd128Reg` is v0, `ScratchDoubleReg` is f0 — distinct physical registers.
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

### POWER10 prefix-instruction work

Power ISA v3.1 prefixed instructions are 8 bytes (4-byte prefix word + 4-byte suffix word) and must not straddle a 64-byte aligned block (§1.6.4). The sim decodes them and the JIT emits them on `HasPOWER10()`. Five emitters added: `as_paddi`, `as_pld`, `as_plxv`, `as_plfd`, `as_plfs`. Wins shipped: `loadConstantSimd128` (3 insns + `xxpermdi` → 1 `plxv`), `loadConstantDouble`/`Float32` (2 insns → 1 `plfd`/`plfs`), `movePtr(ImmWord)` 33-34-bit signed range (5 insns → 1 `paddi`).

- **Verify encoding empirically before trusting an ISA mental model.** The first sim-decode commit had three independent encoding bugs (Type field MLS/8LS swapped, R bit at the wrong LE position, `plxv` opcode field 5 bits not 6) — all caught only after running `as -mpower10` + `objdump` on a probe assembly file. The Power ISA manual is correct; my reading of it was not. `artifacts/probe_p10.s` (gitignored) keeps the verified probe.
- **MLS extends D-form, 8LS extends DS/DQ-form.** `paddi`/`plfd`/`plfs` are MLS (Type 2). `pld`/`plxv` are 8LS (Type 0). Mnemonics that look like "load X" can land in *either* family — derive from the underlying non-prefixed form, not the spelling.
- **`plxv` repurposes suffix bit 26 as TX.** Its opcode field is 5 bits at LE 31..27 (= 25), not the standard 6-bit field. The bit is the high bit of the 6-bit XT VSR number; consumers must extract `(rt | (TX << 5))`.
- **`pld` is not a win for FP constants.** `pld + mtvsrd` is 2 insns vs P9's `addpcis + lfd` 2 insns — same. The FP win requires `plfd`/`plfs` (direct FPR target). Easy trap when the deferred-item list says "pld/plxv".
- **64-byte boundary guard at emit time vs patch time.** For freely-emitted prefixed insns the assembler inserts a leading nop when `currentOffset() % 64 == 60`. For pool-load patches (where the slot offset is fixed by `loadFromPool*` ahead of time), the guard is at patch time: choose between slot 0 and slot 1 for the prefix based on `loadAddr % 64`. Both encode the same rule; the placement differs.
- **`MOZ_PPC64_FORCE_POWER10` deliberately does NOT also force P9.** Real silicon sets both via `hwcap2`; under the sim the existing P9 codegen path has its own coverage gap (~40 wasm/simd tests fail on undecoded P9 instructions). Decoupling the env vars lets us validate the new P10 path cleanly. Closing the P9 sim gap is item #6 in the deferred list.

### Simd128 VR-namespace migration

(Sub-project sub-phases 2.0/2.1/2.2 — distinct from the port's main Phase 2 in the table below.)

Pre-migration, every VMX op cost a 4-insn VR-staging round-trip because VMX couldn't address VSR0-31 where FPRs/Simd128 lived (94 such sites). Sub-phase 2.0 moved Simd128 encoding to VSR32-63 atomically with `ScratchSimd128Reg` → v0, `NonVolatileMask` including v20-v31, and `RegisterContent` shrunk to 8 bytes. Sub-phase 2.1 shaved ~80 dynamic instructions across extmul/dot/widen/allTrue/neg/compare. Sub-phase 2.2 deleted the four vestigial `_vsr` assembler wrappers.

**Revert lesson — `PushRegsInMask` precursor:** a single-`stxvx` refactor (vs `stfd + xxpermdi + stfd`) attempted as a NOOP precursor broke 4 bailout tests. Old layout had a hidden invariant: for any FP-encoded register K, the first 8 bytes of its 16-byte Push-frame slot are interpretable as a scalar Double (what `stfd` would write). `BailoutStack` relies on this cross-kind read. The refactor HAS to land atomically with the encoding switch.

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
| JSPI | `wasm_jspi` whitelist + red-zone page-rounding | DONE |
