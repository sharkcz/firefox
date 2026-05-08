# PPC64 JIT Port Plan for Firefox 151+

## Context

- **Current Firefox:** 151.0a1 at `/Users/tle/Work/firefox`
- **Target:** PPC64 little-endian, ELFv2 ABI, POWER8+ (ISA v2.07+), with POWER9 (ISA v3.0) and POWER10 (ISA 3.1) optimizations
- **Reference backends:** LoongArch64 / RISC-V64 (closest architectural matches)
- **Remote dev box:** `tle@192.168.1.247` — Fedora 44, ppc64le, POWER9, 32 cores, 64 GB RAM, GCC 16.0.1
- **ARM64 sim host:** `tle@192.168.64.3` — used for `obj-sim-ppc64` CI-style runs
- **Bug:** https://bugzilla.mozilla.org/show_bug.cgi?id=1860412

## Status

**SpiderMonkey JIT + Full Firefox: FULLY WORKING.**

**Real PPC64 silicon — POWER9** (`tle@192.168.1.247`, `obj-sm-release` GCC):

| Suite | POWER9 default | `MOZ_PPC64_FORCE_POWER8=1` |
|---|---|---|
| Full jit-tests | PASSED ALL | PASSED ALL |
| `wasm/` (`--jitflags=ion`), 6090 tests | PASSED ALL | PASSED ALL |
| `wasm/js-promise-integration/`, 42 tests | PASSED ALL | PASSED ALL |
| `wasm/simd`, 191 tests | PASSED ALL | PASSED ALL |
| Full `jstests` (JSPI on) | 54,398 / 54,398 | 54,398 / 54,398 |

**Real PPC64 silicon — POWER10** (`power10` SSH alias, `obj-sm-dbgopt`, last sweep 2026-05-08):

| Suite | POWER10 default | `MOZ_PPC64_FORCE_POWER9=1` |
|---|---|---|
| Full jit-tests | PASSED ALL (with `--timeout 600`; `wasm/atomicity.js` is slow on this silicon) | PASSED ALL |
| Full `jstests` (JSPI on) | PASS | not run last sweep |

**Architected-POWER8 KVM guest** (OpenStack POWER LPAR, Fedora 44 ppc64le, access via local SSH alias; sweep 2026-05-08, `obj-sm-dbgopt-ppc64`):

This is **KVM on a real POWER host**, not qemu-TCG — `/proc/device-tree/hypervisor/compatible` reports `linux,kvm`, the 200M-iter microbench runs in 75 ms (near-native), and the `(emulated by qemu)` string in `/proc/cpuinfo` model line is just the qemu-pseries machine-type identifier (qemu provides platform/firmware/PCI; KVM passes CPU instructions to real silicon). Guest is presented an architected-P8E view: PVR `0x004b 0201`, `AT_HWCAP2 = 0xbe000000` (ARCH_2_07 + HTM + DSCR + EBB + ISEL + TAR; **no ARCH_3_00 bit**, so `HasPOWER9()` correctly returns false). HTM probe SIGILLs because the host has HTM disabled in firmware (common on POWER VMs).

This is the closest thing we have to "real P8 silicon" so far: actual instructions execute on real POWER hardware, and KVM enforces ISA 2.07 by trapping ISA-3.0 opcodes — i.e., it surfaces exactly the validation gap PLAN.md's `MOZ_PPC64_FORCE_POWER8=1` caveat warned about.

Box identity (record for future cross-referencing):
- `cpu : POWER8 (architected), altivec supported`, `clock : 3425 MHz`, `revision : 2.1 (pvr 004b 0201)`
- `system-id`: `1e650abf-0054-49b4-958c-c0c14f75a0f4`, `ibm,partition-name: instance-0012ed1f`
- 8 vCPU, 15 GiB RAM, 8 GiB swap
- Toolchain: GCC 16.1.1, rustc 1.95, lld 22.1.4

| Suite | Result |
|---|---|
| Full `jstests` (-j 8, dbgopt) | PASS (~10 min wall) |
| Full jit-tests (-j 8, dbgopt, after Cluster A+B fixes) | **PASSED ALL** |
| Full jit-tests (-j 8, dbgopt, before fixes) | 11 unique tests failed (65 jitflag-variants) — see clusters below |

**Pre-fix failure clusters:**

- **Exit-code -4 (SIGILL, 22 occurrences) — illegal instruction (ISA-3.0 leak):** `wasm/simd/{ad-hack-extra,relaxed-fma}.js`, `wasm/spec/spec/{simd_conversions,simd_i32x4_trunc_sat_f64x2}.wast.js`. Cluster A: ungated POWER9 (ISA-3.0) opcode reaching real-P8-architected execution. The runtime gate (`HasPOWER9()`) is correctly false on this box, so this pointed at SIMD codegen paths emitting P9-only opcodes without consulting `HasPOWER9()` — `xxinsertw` / `xxextractuw` in `truncSatFloat64x2ToInt32x4`, `unsignedTruncSatFloat64x2ToInt32x4`, `convertFloat64x2ToFloat32x4`. Fixed by gating those paths and adding a 7-insn POWER8 fallback (`PackTwoWordsToLowHalf` helper in `MacroAssembler-ppc64-inl.h`).

- **Exit-code 3 (JS assertion, 43 occurrences) — partial OOB store / memory-trap atomicity:** `wasm/memory-partial-oob-store.js`, `wasm/simd/simd-partial-oob-store.js`, `wasm/spec/spec/{align,align64,memory_trap,memory_trap1,memory_trap64}.wast.js`. Cluster B: POWER ISA permits unaligned accesses crossing a page boundary to commit one half before the other half takes a DSI. Wasm spec demands atomicity. P9/P10 silicon happens to be atomic at the µarch level (verified empirically: `probe_partial_oob_p9.c` shows `Test 2: ATOMIC` on real P9, `Test 2: PARTIAL COMMIT` on architected-P8). Fixed by emitting a 1-byte probing load (`lbzx`) at `addr + size - 1` immediately before each multi-byte wasm load/store; the probe takes the SIGSEGV first under POWER's precise-interrupt semantics, the actual access never executes, and no byte commits. Probe is gated on `!HasPOWER9()` so it's zero-cost on P9/P10. Atomic CAS path is exempt (lwarx alignment is ISA-enforced and traps before any commit).

These tests pass on POWER9 silicon + `MOZ_PPC64_FORCE_POWER8=1`, POWER10 silicon, and the ARM64-host simulator under all FORCE_POWERn modes. The architected-P8 KVM surface differs because (a) KVM enforces ISA 2.07 by SIGILL on ISA-3.0 opcodes (P9-on-bare-metal would happily run those even with FORCE_POWER8 set), and (b) µarch-level partial-store recovery semantics differ between P8 and P9/P10. Note on PVR if other real-P8 hardware shows up later: dies in the wild expose PVR `0x004b` (P8E / Murano), `0x004d` (P8 / Turismo), `0x004c` (P8NVL / Naples) — all ISA 2.07. Reports against any of these should be treated as same-µarch family.

**ARM64-host simulator** (`tle@192.168.64.3`, `obj-sim-ppc64`, last sweep 2026-05-08):

| Suite | `FORCE_POWER8=1` | `FORCE_POWER9=1` | `FORCE_POWER10=1` |
|---|---|---|---|
| Full jit-tests | PASSED ALL | PASSED ALL | PASSED ALL |
| Full `jstests` (JSPI on) | PASS | PASS | PASS |

`shell/os.js` ("killed process should not have exitStatus") was a known parallel-load flake — fixed 2026-05-08 (commit `3efa02564c8e`) by switching from default `SIGINT` to `SIGKILL` in the test, eliminating the signal-delivery race that surfaced under full-batch sim-host load. Sim-only known-slow tests (`wasm/atomicity.js`, `wasm/ppc64-compare-select-bench.js`) are properly skipped — the former joined the existing simulator-skip list (parallel to arm/arm64/mips64/riscv64/loong64); the latter had a malformed `skip:` directive (the runner only recognises `skip-if`) so it was actually being executed and timing out.

**Browser (POWER9):** Speedometer 4 (4.0.0-alpha, `main`) headless: P9 = 24.9 ± 0.64 pts, P9 with `MOZ_PPC64_FORCE_POWER8=1` = 24.7 ± 0.47 pts (~0.8 % gap, within noise — DOM/layout/GC/paint dominate, so P9-only JIT opcodes have very little surface area on browser workloads), P10 = 26.5 ± 0.66 pts (~6 % faster than P9, mostly because `-mcpu=native` flowed into the C++ side too). Google Maps, Google Earth all run to completion.

All five originally-failing PPC64-P9-dbgopt tests under `--jitflags=all` are fixed (three distinct root causes — pool-flush displacement hazard, OOM-clustered in-place patch overflow, and a wasm-frame-iter pool-flush window). See `feedback_dbgopt_preexisting_flakes.md` for symptom fingerprints + the cross-cutting audit checklist; commits `d6248beadc3a`, `a3ecac304fcb`, `366dffd353ec`, `f46c237eaf60` carry the fixes.

**"POWER8 forced" caveat:** `MOZ_PPC64_FORCE_POWER8=1` flips runtime gating only; the underlying CPU still executes whatever it sees. An ungated POWER9-only instruction would silently pass this suite and crash on real P8 silicon. The original four cases (`xxinsertw` in SIMD replaceLane / convertFloat64x2ToFloat32x4) were fixed 2026-04-18. **Real POWER8 hardware remains the only way to fully close the validation gap.**

**Runtime feature detection:** `HasPOWER9()` via `getauxval(AT_HWCAP2)`. POWER9 uses native `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/u/d/du`, `xs{min,max}jdp`, `addpcis`, `xxspltib`, `vcmpne*`. POWER8 has fallback sequences for all.

---

## Open Opportunities

Correctness items: **one outstanding** (wasm Ion miscompile in lc.wasm on grantkot.com/lc1 — P9-silicon-specific, does NOT reproduce on P10). All five originally-failing PPC64-P9-dbgopt tests are still fixed. The lc.wasm investigation tooling (instrumentation patches, repro scripts, captured artifacts, full cross-silicon test matrix) lives on a separate `fix-lc-ppower9` branch; the `ppc64` branch is kept free of debug instrumentation so the verification matrix runs clean. Other items below are performance, code hygiene, validation infrastructure, or external blockers.

### Defensive NYI defaults (not real gaps)

Unreachable under the current test matrix. Each is small to fill if a new wasm op lands without a PPC64 case.

- `MacroAssembler-ppc64-inl.h` `branchAdd32`/`Sub32`/`AddPtr`/`SubPtr` default `Condition` cases.
- `CodeGenerator-ppc64.cpp` ~12 × `visitWasm*Simd128` defaults — fire if wasm adds a new SimdOp.
- `Trampoline-ppc64.cpp` callVM `DoubleByValue`/`DoubleByRef` (128-bit FP arg passing, rare).

### Capability predicates returning `false`

- `SupportsFloat{64,32}To16` — runtime-gated on `HasPOWER9()` since the P9 native FP16 paths landed (xscvdphp / xscvhpdp + lhz/sth + mtvsrwz/mfvsrd). POWER8 keeps the false predicate (no hardware). Vector path (`xvcvsphp`/`xvcvhpsp`) not yet emitted — no current consumer.
- `specializeBitselectConstantMaskAsShuffle`, `specializeForConstantRhs`, `canRelaxBitselect`, `canPmaddubsw` — x86-specific MIR fusions; not real gaps. Same as LA64/RISC-V64.

### Truly open

1. **POWER8 architected-view fixes — landed 2026-05-08.** The OpenStack POWER8 KVM sweep surfaced 11 unique jit-test failures (65 jitflag-variants) clustered into two backend issues; both fixed and the post-fix sweep passes clean (PASSED ALL):
   - **Cluster A — fixed:** ungated ISA-3.0 `xxinsertw`/`xxextractuw` emission in `truncSatFloat64x2ToInt32x4`, `unsignedTruncSatFloat64x2ToInt32x4`, `convertFloat64x2ToFloat32x4`. Added `PackTwoWordsToLowHalf` shared helper with a 7-insn POWER8 fallback (mfvsrd + xxpermdi + rldimi + mtvsrd + xxpermdi) gated on `HasPOWER9()`. Eliminated all 22 SIGILL variants.
   - **Cluster B — fixed:** wasm partial-OOB store / memory_trap atomicity on page-spanning unaligned accesses. POWER ISA permits the architectural split that wasm spec disallows; P9/P10 µarch is atomic, P8 (and architected-P8) is not. Fixed by emitting a 1-byte `lbzx` probe at `addr + size - 1` before each multi-byte wasm load/store, so the SIGSEGV fires on the probe under POWER's precise-interrupt semantics and the actual access never executes. Gated on `!HasPOWER9()` (zero cost on P9/P10). Atomic path exempt (lwarx alignment is ISA-enforced). Cross-silicon empirical verification: `probe_partial_oob_p8.c` shows partial commit on architected-P8 without probe, atomic with probe; same test on real P9 shows atomic regardless. All 7 affected jit-tests now pass.

   Real bare-metal P8 silicon (non-virtualised PVR 004b/004c/004d) would still be valuable for confirming neither cluster is KVM-architected-mode-specific, but the architected-P8 KVM guest is sufficient to drive the fix-and-verify loop and is now green.
2. **Upstream submission** — squash commits into reviewable patch series.
3. **Clang full Firefox build** — blocked by NSS `ppc-gcm.s` assembly (SM shell works with clang).
4. **POWER9 vector FP16 paths** — scalar `xscvdphp`/`xscvhpdp` shipped (commit `771f4502ccdd`); vector `xvcvsphp`/`xvcvhpsp` still unused. Wasm SIMD has no FP16 ops today; revisit if/when the spec adds them.
5. **lc.wasm Ion miscompile (grantkot.com/lc1) — P9-µarch-specific.** Tracking on `fix-lc-ppower9` branch with full investigation history, instrumentation patches, repro scripts, captured artifacts, and cross-silicon test matrix.

   Cross-silicon × cap × build matrix (latest):

   | Run target | Reproduction |
   |---|---|
   | P9 silicon, default codegen, P9-built | 17 / 50 (34 %) |
   | P9 silicon, default, P10-built | 4 / 10 (40 %) |
   | P9 silicon, `MOZ_PPC64_FORCE_POWER8=1`, P9-built (2026-05-09) | **46 / 47 (97.9 %)** |
   | P9 silicon, `MOZ_PPC64_FORCE_POWER8=1`, P9-built, real X display | 29 / 30 (96.7 %) |
   | P9 silicon, `MOZ_PPC64_FORCE_POWER8=1`, **P8-built**, real X display (2026-05-09) | **30 / 30 (100 %)** |
   | P10 silicon, default, P9-built | 0 / 39 |
   | P10 silicon, default, P10-built | 0 / 50 |
   | Architected-P8 KVM guest, `MOZ_PPC64_FORCE_POWER8=1`, P9-built (2026-05-09) | 8 / 50 (16 %) |

   The bare-metal P9 + `FORCE_POWER8` row (2026-05-09) reproduces at **97.9 %** — far higher than even the 34 % default-codegen rate, and dramatically higher than the 16 % we see on architected-P8 KVM with the same FORCE_POWER8 codegen and the same binary. Three takeaways:
   - The trigger is reachable from FORCE_POWER8 codegen, not just default-P9 codegen — same conclusion as the architected-P8 row, but stronger: when the JIT takes its POWER8 fallback paths on bare-metal P9 silicon, the bug fires on essentially every page load.
   - The trigger is a P9 *µarch* interaction with the FORCE_POWER8 emit pattern. The 97.9 → 16 % cliff between bare-metal-P9 and architected-P8-KVM (same codegen) means the underlying physical CPU under the OpenStack POWER LPAR is **not** the same µarch as the bare-metal P9. KVM on P9 with `-cpu power8` would still execute on P9 µarch and we would expect a similar high rate; we instead see 16 %, which suggests the LPAR is on a different POWER generation (most plausibly POWER10 in `-cpu power8` compat mode, where ISA-3.0 opcodes SIGILL but the underlying P10 µarch is what runs the FORCE_POWER8 emit pattern). The non-zero 16 % indicates compat-mode is leaking enough P9-µarch-like-behaviour to occasionally trip the bug, but not the full µarch surface.
   - The default-codegen 34 % vs FORCE_POWER8 97.9 % gap on the same P9 silicon means the FORCE_POWER8 emit pattern is the more reliable trigger. The P8 fallback paths (e.g., `byteSwap64` via stwbrx-pair, `mtvsrd`+`xxpermdi` for `mtvsrws`, the `divw+mullw+subf` mod sequence, `addi`+stack-roundtrip for FP loads, etc.) take a different shape than the P9 fast paths, and that shape is closer to whatever the bug needs.
   - **Build host has zero effect.** The 2026-05-09 P8-built × P9-silicon × FORCE_POWER8 sweep (P8-built tar.xz from architected-P8 KVM, transferred to P9, run under FORCE_POWER8) hit 30/30 = 100 %, identical to the P9-built × P9-silicon × FORCE_POWER8 run (29/30, 96.7 %). Same source state on either build host produces the same JIT codegen, so what matters is purely (silicon × runtime-codegen-cap). Eliminates any compile-time variant of the toolchain hypothesis.

   Instrumented capture (2026-05-09, fix-lc-ppower9 trap-dump cherry-picks restored): At every kind=4 OOB trap on P9, captured `[lc1-trap]/[lc1-gpr]/[lc1-vr]/[lc1-fpr]/[lc1-bytes]/[lc1-snap]` lines. PC consistently lands on the Stream A `lbzx` probe of the size=16 SIMD load `lxvd2x vs..., r24, r11`, with `r11` = the OOB linear-memory offset. **Captured `vr5` at trap = vperm-control byte pattern `{0x10111213, 0x0C0D0E0F, 0x08090A0B, 0x04050607}`**, NOT the trunc_sat output that the static disasm predicts. Full 24 KB function-block snap shows exactly one `xvcvspsxws vs37, vs42` (the Z trunc_sat) at function entry, then **zero static writes to vs37 across the next ~530 instructions** before the trapping `vmuluwm v2, v5, v2`, yet runtime vs37 holds the vperm pattern. Identical fingerprint to the May-5 capture. Eliminates any hypothesis that explains the bug as a static-codegen issue.

   Not GCC/linker/mcpu/JIT-codegen-tier related; not a compile-time constant; six JIT-side barriers/rename-refresh interventions all ineffective. Refined working hypothesis: a P9 µarch interaction with the POWER8-fallback Ion-emit shape that fails to commit the trunc_sat write to vs37 — most plausibly a register-rename hazard. Next step: deeper µarch inspection (e.g., probing the rename behaviour with isolated micro-benchmarks of the exact trunc_sat → long-gap → vs37-read pattern, or reaching out to IBM Power architecture engineers for known POWER9 errata in this area).
6. ~~**`--asmjs` SIGTRAP regression after upstream merge.**~~ **FIXED in commit `7fe95fe113fc`** (2026-05-07). Root cause: the lc.wasm-strip commit `49c20d7ff2d7` did `git checkout origin/main -- js/src/wasm/WasmSignalHandlers.cpp` to drop the `[lc1-*]` hooks, which over-reset and dropped the legitimate PPC64 signal-handler infrastructure together with the lc1 instrumentation:
   - `R31_sig` / `R36_sig` ucontext register macros (4 platforms — Linux/OpenBSD/NetBSD/FreeBSD) that read FP (r31) and LR (r36).
   - `FP_sig := R31_sig` (PPC64 wasm uses r31 as frame pointer; r1 is SP).
   - `LR_sig := R36_sig`.
   - PPC64 arms in `ContextToLR` and `ToRegisterState`.
   - **`kWasmTrapSignal = SIGTRAP` for PPC64.** Without this the wasm trap-signal handler was registered for SIGILL on PPC64, so the SIGTRAPs that the JIT emits for OOB / stack-overflow / interrupt checks escaped the handler and killed the process.
   The trap site `0x...d48 (trap; trap; b function_entry)` was NOT haltingAlign filler (initial misread) — it's the intentional stack-overflow / interrupt trap target, branched to from the wasm function prologue's `bge`/`bne` checks. The fix restores the PPC64 register macros + signal binding so the trap handler catches them and dispatches to the runtime stack-grow / interrupt-pending handlers.
   Lesson recorded in commit message: **never `git checkout origin/main -- <file>` to drop a branch-only hunk without also re-adding the platform's necessary backend changes.**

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
  falls back to `NoopTelemetry`. **(b) is the recommended workaround —
  confirmed on P9 2026-05-02 to run end-to-end in ~26 s and produce a
  clean `firefox-152.0a1.en-US.linux-powerpc64le.tar.xz` in
  `obj-ff-ppc64/dist/`. Apply once per host across every Python venv
  variant the box has bootstrapped under
  `~/.mozbuild/srcdirs/firefox-*/_virtualenvs/mach/lib/python*/site-packages/`
  — multiple venvs (one per srcdir hash, one per Python minor) coexist
  and each needs the rename or telemetry will reactivate.** Right fix
  is upstream (`mozilla/glean`) — file with the backtrace + the
  observation that the String corruption only manifests in mach's
  full flow.

- **Skia ppc64le has no SIMD; Fedora's chromium has a 701-line patch that
  enables SSE→VSX shim paths.** Firefox's `gfx/skia/skia/` ships with no
  ppc64 SIMD: the `_ssse3.cpp` opt files all start with `#if defined(SK_CPU_X86)`
  guards and compile to empty TUs on ppc64. Compare to the LoongArch64
  block in `gfx/skia/moz.build` which adds `_lasx.cpp` siblings and
  `-mlasx`. Fedora's `skia-vsx-instructions.patch` (in `src.fedoraproject.org/rpms/chromium`,
  applied as `Patch396` in `chromium.spec` for ppc64le) takes a different
  tack: rather than writing native VSX `.cpp` files, it adds
  `defined(SK_CPU_PPC64)` to the `#if` guards so the existing
  `_ssse3.cpp` files compile on ppc64, and relies on GCC's and Clang's
  `<tmmintrin.h>` SSE→VSX wrapper headers to translate the Intel
  intrinsics to VSX. The patch lands cleanly on Firefox-151's Skia
  (Chromium-144's Skia and Firefox-151's Skia are close enough that
  `git apply -p0` succeeded with no conflicts on 15 source files).
  **Caveats encountered porting this to Firefox** (all gated narrowly
  to avoid touching x86 builds):
  - `src/opts/SkOpts_SetTarget.h` has `#pragma GCC target("sse2,ssse3")`
    which is rejected on ppc64; gated to x86 only via
    `defined(__i386__) || defined(__x86_64__)`.
  - The 275-line `SkRasterPipeline_opts.h` VSX-native block uses
    `__attribute__((ext_vector_type(N)))` (Clang-only). Gated to
    `__clang__`; GCC builds fall through to the SSSE3-via-wrapper path.
  - Same Clang-only pattern in `src/opts/SkSwizzler_opts.inc`'s VSX
    block — `static_cast<float>(vec_int)` broadcast — gated identically.
  - `gfx/skia/moz.build` got a `if CONFIG['TARGET_CPU'] == 'ppc64':`
    delta adding `-Dskvx=skvx_ssse3 -DNO_WARN_X86_INTRINSICS` to the
    three SSSE3 sources. `-mcpu=power9` is set globally via the host
    mozconfig (defines `__POWER8_VECTOR__`, which the patched `SkTypes.h`
    uses to enable `SK_CPU_SSE_LEVEL_SSSE3`).
  **Empirical impact (P9, Speedometer 4 / `main`):** the patch works —
  `SkARGB32_Opaque_Blitter::blitAntiH2` was the single hottest leaf in
  the content process at 2.71 % self-time pre-patch; post-patch it is
  **gone from the top 20** (must be < 0.30 %). However the **Speedometer
  *score* did not move** (24.9 ± 0.91 vs the pre-patch 24.9 ± 0.64).
  Reason: Skia rendering wasn't on Speedometer's critical path — DOM
  / Stylo / GC / allocator-mutex traffic is. The relative percentages
  of the *remaining* hot leaves (Stylo's `RuleNode::drop_without_free_list`
  rose from 1.33 % to 2.11 %) went up precisely because Skia time was
  removed from the denominator. Skia-heavy real-world workloads (canvas
  demos, rich scrolling, image-heavy pages) should benefit; Speedometer
  is the wrong probe for this win. **P10 status (root-caused 2026-05-03):**
  the `-mcpu=power10` libxul.so segfaults at startup with SIGTRAP. The
  earlier "top-of-stack indirect branch" reading was wrong; backtrace from
  a fresh coredump shows the crash is `bctr` from
  `__toc_save_Gecko_StartBulkWriteCString` (libxul+0xbee0fe0) into GCC
  alignment padding between `nestegg_destroy` and `ne_context_new`
  (libxul+0x3ccc9a0, all `trap` insns). The stub's `addis r12, r2, -2731 ;
  addi r12, r12, -10840` computes `0x3ccc9a0` — exactly **`0x10000`
  (64KB) below** the real `Gecko_StartBulkWriteCString` at `0x3cdc9a0`.
  Comparing against the adjacent stub `__toc_save_Gecko_SetLengthCString`
  (which targets correctly) proves the `@ha` of the buggy stub is off
  by 1: it should be `-2730`, not `-2731`. Sweep of 23 random `__toc_save_*`
  stubs on the same libxul: **13 of 23 (≈56 %) are off by exactly
  `-0x10000`**. The pattern that triggers the bug: `(target − r2) &
  0x8000 ≠ 0` (low halfword's high bit set, i.e. signed `@l` is in the
  negative half). The textbook PPC64 `R_PPC64_TOC16_HA` formula is
  `@ha = ((target − r2) + 0x8000) >> 16`; LLD 19.1.7 appears to be
  computing `@ha = (target − r2) >> 16` for these stubs, producing the
  off-by-1 whenever the rounding adjustment would carry. Toolchain on
  the P10 box: GCC 14.3.1, LLD 19.1.7 (`--enable-linker=lld` in mozconfig).
  Why this looks "P10-only": `-mcpu=power10` produces slightly different
  code sizes than `-mcpu=power9`, shifting symbols across 64KB boundaries
  differently — both builds carry the same LLD bug but a different ~half
  of stubs are wrong; on P9 the wrong stubs happen not to be reached
  during early startup. The `Gecko_StartBulkWriteCString` path is reached
  during `nsLocalFile::Append` from `nsProfileLock::Lock`, which is the
  earliest UTF-16→UTF-8 path during browser init — first wrong stub it
  hits trips the SIGTRAP. **Workaround test (next):** flip mozconfig to
  `--enable-linker=bfd` (GNU bfd ld 2.43.1-14 is available on the box) and
  rebuild. If BFD-linked libxul boots, the bug is in LLD; file upstream
  against `lld/ELF/Arch/PPC64.cpp`. If BFD-linked libxul still crashes
  with the same off-by-1 pattern, the bug is in GCC's emitted relocation
  type/addend and needs a GCC bug instead.

  **Workaround verified 2026-05-03:** `--enable-linker=bfd` (`mozconfig.bfd`
  on the P10 box, `obj-ff-ppc64-bfd/`) builds a libxul.so that boots
  cleanly under `firefox --headless --screenshot` — produces a valid PNG,
  exit 0, no SIGTRAP, no fresh coredump. So the bug is conclusively in
  LLD 19.1.7's PPC64 backend, not in GCC's emitted relocations. **Action
  items:** (a) flip the P10 box's `obj-ff-ppc64/.mozconfig` to
  `--enable-linker=bfd` as the production setting; (b) file an upstream
  LLD bug against `lld/ELF/Arch/PPC64.cpp` describing the missing
  `+0x8000` rounding step in `R_PPC64_TOC16_HA` resolution for
  `__toc_save_*` PLT-style stubs. Reproducer is "any libxul-sized PPC64
  link with `-mcpu=power10` and `--enable-linker=lld`" — the bug fires
  in ~half of stubs purely as a function of `(target − r2) & 0x8000`.

  **Upstream PR plan (Google Skia).** The vendor copy carries this patch
  until upstream lands an equivalent. Plan for lodging a change with
  Google:

  - **Repo / review system.** Skia uses Gerrit, not GitHub PRs. Submissions
    go through `https://skia-review.googlesource.com/` against
    `https://skia.googlesource.com/skia` (the Mozilla `gfx/skia/skia/`
    tree is a vendored snapshot of this). The mirror at
    `https://github.com/google/skia` is read-only.
  - **Required steps before pushing:**
    1. Sign the Google CLA (individual or corporate) at
       `https://cla.developers.google.com/`. Without it Gerrit auto-rejects.
    2. Install `depot_tools` (`fetch skia` workflow) and configure
       `git-cl` to talk to skia-review.
    3. Re-test the patch on a fresh checkout of Skia trunk — the
       `Patch396` source we backported here is against a Chromium-144-era
       Skia, and Skia HEAD has moved on (in particular the `SkOpts`
       framework keeps churning; new `_neon.cpp` siblings have been added
       on the ARM side that we'd want a `_vsx.cpp` parallel for).
  - **Patch shape upstream prefers** (based on existing `_lasx`/`_lsx`
    LoongArch landings that are the closest precedent — Loongson worked
    with Skia maintainers in 2021-2023):
    - Native `_vsx.cpp` siblings to each `_ssse3.cpp` / `_neon.cpp`
      using `<altivec.h>` `vec_*` intrinsics. Upstream prefers explicit
      VSX over the `<*intrin.h>` SSE→VSX wrapper approach because the
      wrapper emits suboptimal code in non-trivial cases (the wrapper
      is a translation layer, not a peephole optimiser).
    - The `SkRasterPipeline_opts.h` VSX block we have *is* native VSX
      via clang's `ext_vector_type` — a good starting point.
    - `SkOpts.cpp` runtime dispatch via `SkCpu::Supports(SkCpu::VSX)`
      mirroring the SSE3/SSSE3/SSE4.1 dispatch — a compile-time PPC64
      fallback to scalar is also acceptable.
  - **Likely bikeshed points** (worth front-loading in the CL description):
    - Native `_vsx.cpp` vs. wrapper-headers approach (Fedora went wrapper;
      LoongArch went native; upstream will likely push for native).
    - `__POWER8_VECTOR__` vs. `__VSX__` vs. `_ARCH_PWR8` as the gate
      macro (we use `__POWER8_VECTOR__`, which is the most portable
      across compilers).
    - The Clang-only `ext_vector_type` block in
      `SkRasterPipeline_opts.h` — upstream will probably ask for a GCC
      equivalent using `__attribute__((vector_size))` so the fast path
      isn't compiler-locked.
    - `SkBlitter_ARGB32.cpp` PPC64 hook — small enough that upstream
      may ask why it's needed at all if the SSSE3 tier covers blitAntiH2.
  - **Effort estimate.** ~1-2 weeks single-engineer to (a) re-port to
    Skia HEAD with native `_vsx.cpp` files, (b) write the runtime
    dispatch + tests in Skia's gtest framework (`bench/SkVxBench.cpp`
    et al.), (c) iterate review feedback. Multiplier of 2-3× if working
    through Google's CLA process for the first time.
  - **Reviewer ask.** `mtklein@google.com` is the historical SkOpts
    reviewer; `jvanverth@google.com` and the `skia-team@` mailing list
    field PPC64-shaped questions. The LoongArch landing (CL 622197 on
    skia-review) is the most useful precedent to cite — same tree
    structure, same dispatch shape, same reviewer set.
  - **Status.** Not started. **Owner:** TBD. Tracked here so that when
    bandwidth opens up, the next person picks this up rather than
    re-discovering the plan. Any volunteer should also coordinate with
    Raptor Engineering (original patch authors) — they may already have
    upstream conversations or signed CLAs in place.

- **`-Wl,--undefined-version` is a footgun, not a fix.** Lld 17+ defaults
  to erroring on undefined symbols in version scripts (was
  `--no-undefined-version` previously). When LTO is on and library code
  is dropped that the version script declares (saw this with libgkcodecs
  / `aom_codec_av1_cx`), the link fails. Adding `-Wl,--undefined-version`
  to LDFLAGS makes the link succeed — but it ALSO silently drops
  legitimate symbols that the version script declares but the LTO step
  removed. We hit this with `nspr_use_zone_allocator` (defined with
  `NS_VISIBILITY_DEFAULT` in `nsAppRunner.cpp`, but absent from the
  resulting `libxul.so`). The right response when you see "version
  script assignment failed: symbol not defined" is to figure out *why*
  the symbol vanished — usually LTO + `-fvisibility=hidden` is the
  cause. Drop LTO or fix visibility; do not blanket-allow with
  `--undefined-version`. The corollary: if a fix mysteriously stops
  working after enabling LTO, look for `--undefined-version` in
  LDFLAGS first.

- **Headless Firefox doesn't exit when content `window.close()` closes
  the last window.** Diagnostic dumps placed around the call confirm:
  `window.close()` returns normally and the document is unloaded
  (post-close `setTimeout` callbacks on the same document do not fire),
  but the Firefox process stays alive for >4 minutes after
  last-window-close. Reproduces on PPC64 with `dom.allow_scripts_to_close_windows=true`
  set in the profile's `user.js`. Likely cause is a background service
  keeping `nsAppStartup` alive past the "exit when last window closes"
  trigger — `BackupService` is a candidate (its `PathUtils does not
  support empty paths` error fires every run with a fresh temp profile,
  suggesting an idle worker that never quiesces). Cross-platform repro
  is the next step before filing — try the same instrumented hook +
  `--headless` on a Mac/Linux x86 build and confirm the same
  `still alive 10s` outcome. Until then, the Speedometer harness
  uses a host-side watchdog (marker → 3 s grace → SIGTERM) and explicitly
  does NOT call `window.close()` from the page.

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
- **`MOZ_PPC64_FORCE_POWER10` implies `MOZ_PPC64_FORCE_POWER9` (commit `4eceafe77158`).** Real silicon sets both via `hwcap2`, so the env-var convention follows. The decoupled form was a transitional measure during the historical P9 sim coverage gap (undecoded P9 instructions tripping ~40 wasm/simd tests). That gap was closed 2026-04-29/30 by adding decoders for `addpcis`, `mods*/modu*`, `mtvsrws`, `xxspltib`, `xxinsertw`, `xscvdpsp(n)` HW conformance, `xs{max,min}jdp`, `xscvdphp`/`xscvhpdp`, `vinsertb`/`vinserth`, `vextractub`/`vextractuh`, `xxextractuw` (split from `xxspltw`), `xvcvdpsp`, fixing `vsplt{b,h,w}` BE-vs-LE indexing, and mirroring OV→OV32 in the sim's XER. Full sim sweeps now PASS under `FORCE_POWER9=1` alone or `FORCE_POWER10=1` alone.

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

### Refactoring hygiene — remove orphaned helpers in the same commit

When a refactor replaces a multi-step helper sequence with a direct opcode (the dominant pattern in this branch's audit work), the old `static` helpers in `MacroAssembler-ppc64-inl.h` / `.cpp` often lose their callers. Drop them **in the same commit as the refactor**, not later.

Why this matters:
- `./mach build binaries` (JS-shell-only) does **not** run the unified-compilation `-Wunused-function` check that `./mach build` (full Firefox) runs. An orphan helper passes JS jit-test sweeps cleanly and only surfaces when someone (the user, CI, or a clobber-rebuild) does a full firefox build — sometimes weeks later.
- Concrete incident, 2026-04-30: `ExtractLow32x4Lanes` in `MacroAssembler-ppc64-inl.h` lost its only callers when commit `3832c823aa95` rewrote `convertInt32x4ToFloat64x2{,_u}` to use `vmrglw + xvcv{s,u}xwdp`. The unused helper sat for several commits before the user's full firefox build failed under `-Werror=unused-function`. Build-fix commit `1723d63b8eb3` dropped it.
- Same shape applies to: `RedZoneStashSimd128` slots that are no longer used after a redzone-elimination refactor; per-lane scalar fall-back helpers (`ExtractLaneToGPR` variants) that were the body of an unrolled loop now collapsed into a single VMX op; `loadConstantSimd128` mask arrays whose callers moved to a `vspltis*` / `xxspltib` direct path.

How to apply, every refactor:
1. After implementing the new direct-opcode path, run `git grep '<helper_name>'` over `js/src/jit/ppc64/`. If the only hit is the definition, delete it in the same diff.
2. Skim the file for nearby `static (inline|void) Foo(...)` declarations the refactor might have orphaned indirectly (e.g., a private utility used only by the helper you just removed).
3. If a helper is intentionally kept for a known near-term caller, add a one-line `// kept for <opcode>: <reason>` comment so the next audit doesn't delete it without reading.
4. JS-shell verification (`./mach build binaries -j20`) is necessary but **not sufficient**. Either run a full `./mach build -j20` periodically, or grep for `[[maybe_unused]]` / `__attribute__((unused))` / `static (inline)?` in the touched files as a cheap pre-commit check. The full-build catch is mechanical; the upstream MR will reject anything `-Werror=unused-function` flags.

Counterpart to `feedback_no_for_future_use_helpers.md` (don't add speculative helpers without a caller). Together: a helper exists iff it has at least one caller, in every commit.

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

### POWER10 box (real silicon)

- **Host:** `power10` (SSH alias defined in local `~/.ssh/config`; the upstream IP is intentionally not committed to source — the box is internet-reachable, so resolve via the alias).
- **OS:** Fedora, ppc64le, POWER10, ELFv2
- **Source path:** `~/Work/firefox` (rsynced from local Mac; same workflow as the P9 box — no VCS on remote, full-tree rsync with `--exclude='obj-*'` etc. per the rsync recipe in the testing notes below).
- **Use:** the P10-specific code paths (paddi/pld/plxv/plfd/plfs prefixed-load-store, vextract{b,h,w,d}m, setbc, vmulld, vmsumudm, etc.) used to be reachable only via the ARM64 simulator with `MOZ_PPC64_FORCE_POWER10=1`. Now they can be verified on real silicon — the simulator is still useful for cross-checking the encoder, but real-P10 traps catch instruction-availability bugs the sim happily executes.
- Treat any sim-only P10 PASS as provisional until cross-checked here. Gate-flip mismatches between `getauxval(AT_HWCAP2)` and the runtime cpuid the sim reports are a known divergence source.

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
# Auto-tune to the build host's silicon. See note in the full Firefox
# mozconfig below for portability override.
export CFLAGS="${CFLAGS} -mcpu=native -mtune=native"
export CXXFLAGS="${CXXFLAGS} -mcpu=native -mtune=native"
```

### Mozconfig (full Firefox)

The full-Firefox mozconfig is split across a common base and per-host deltas. Both boxes pin `-mcpu=$silicon` (not `-mtune=`) so the C++ side actually emits ISA-specific instructions; both enable LTO; both strip debug symbols. The deltas are dictated by the host's RAM/swap profile, not by the silicon ISA — the JIT-side runtime detection via `getauxval(AT_HWCAP2)` handles POWER8/9/10 dispatch independently of these C++ codegen flags.

**Common base** (the lines below are present on both P9 and P10 hosts):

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
ac_add_options --enable-lto
ac_add_options --disable-debug-symbols
```

Why each non-obvious option:
- **`-mcpu=$silicon` (not `-mtune=`)** — `-mtune=X` only schedules for X but emits baseline ppc64le code. `-mcpu=X` is what actually emits ISA-specific instructions (`paddi`/`pld`/`vextract*m` on P10; `cnttzd`/`xxbrd`/`xs{min,max}jdp`/`mcrxrx`/`addpcis` on P9). Speedometer 4 is dominated by C++/Rust paths in libxul/Skia/jemalloc/Stylo; none of these are JIT-emitted, so C++ codegen quality is the lever that moves the needle.

  **Post-Skia fresh perf record (P9, Speedometer 4 5-iter, score 24.8 ± 1.9, `cycles:u`, 2026-05-03):**

  | self-% | symbol | layer |
  |---|---|---|
  | **27.89** | `__pthread_mutex_unlock_usercnt` | libc / mozjemalloc lock |
  | **23.17** | `pthread_mutex_lock@@GLIBC_2.17` | libc / mozjemalloc lock |
  | 5.19 | `__cvdso_clock_gettime_data` | TimeStamp::Now |
  | 2.66 | `ArenaCollection::MayPurgeSteps` | mozjemalloc purge |
  | 0.95 + 0.83 + 0.80 + 0.68 | moz_xmalloc / arena_dalloc / choose_arena / MallocSmall | mozjemalloc |
  | 0.84 | `RuleNode::drop_without_free_list` | Stylo |
  | 0.68 / 0.36 | `__memset_power8` / `__memcpy_power7` | libc memset/memcpy (P9 has no `_power9` variants in glibc 2.43; P10 picks `_power10`) |
  | 0.43 | `StrongRuleNode::ensure_child` | Stylo |
  | 0.31 | `SelectorMap::get_matching_rules` | Stylo |
  | 0.53 | `SnowWhiteKiller::Visit` | Cycle Collector |

  **Headline:** ~51 % of all userspace cycles are in `pthread_mutex_lock` + `unlock`. Per-caller attribution: 99 % of those samples come from mozjemalloc — `arena_dalloc` (3412), `arena_t::MallocSmall` (2449), `arena_t::Purge` (1089), `ArenaCollection::MayPurgeSteps` (1073). The remaining 1 % is `mozilla::detail::MutexImpl` + NSPR `PR_*` locks (negligible).

  **Implication for PPC64 perf work:** **mozjemalloc per-arena mutex is the dominant target by ~30× over Stylo.** PPC64's expensive `lwsync` (~10–30 cycles) makes even uncontended mutex ops costly; the lock fast path is heavy on PPC64 in a way that x86's pause-loop spin path isn't. Stylo `RuleNode::drop_without_free_list` self-time is 0.84 % (the historical "1.33–2.11 %" was the with-children inclusive figure) — well-engineered already; not worth chasing micro-optimizations there.

  **Audit of mozjemalloc lock primitive (2026-05-03):** `MaybeMutex` (`memory/build/Mutex.h:183`) inherits `Mutex`, which on Linux is `pthread_mutex_t` initialized with `PTHREAD_ADAPTIVE_MUTEX_INITIALIZER_NP` (Mutex.h:54). This is glibc's most optimized mutex flavor for short critical sections. macOS gets a much cheaper `os_unfair_lock_lock_with_options(..., OS_UNFAIR_LOCK_ADAPTIVE_SPIN)` (Mutex.h:115) — Linux has no equivalent kernel-side primitive. **Microbench on P9 silicon** (`/tmp/lockbench.c`, gcc `-mcpu=power9 -O2`, 50 M lock+unlock pairs uncontended): glibc adaptive `pthread_mutex` runs at **30.4 Mops/s (~33 ns/pair)** vs a hand-rolled `atomic_uchar` exchange-loop spinlock at **26.1 Mops/s (~38 ns/pair)** — pthread_mutex is **16 % faster** than the custom spinlock. So the lock primitive itself is at the PPC64 floor; you cannot beat the necessary `lwsync`s with a different primitive. The 51 % time is just the cost of one lock cycle per malloc/free × millions of allocations, period.

  **Where the actual reductions live:**
  - **~~Enable LTO~~ (attempted 2026-05-03, BROKEN):** flipped P9 mozconfig from `--disable-lto` to `--enable-lto` (= full LTO with GCC; ThinLTO is clang-only per `build/moz.configure/lto-pgo.configure`). Build failed at link with ~20 errors of the shape `ld.lld: error: version script assignment of 'libgkcodecs.so' to symbol 'aom_codec_*' failed: symbol not defined`. Full LTO eliminated/internalized the AV1 codec symbols that libgkcodecs's version script tries to export. The PLAN.md "~6 % Speedometer gain on P10 vs no-LTO" historical note must predate a libaom integration change that introduced this version-script. To re-enable: either (a) try `--enable-lto=cross` (Mozilla's cross-language variant; unclear if more conservative), or (b) edit a libgkcodecs moz.build to opt out of LTO for that specific .so. Both are real Mozilla-build investigations, not quick wins. Not PPC64-specific. `obj-ff-ppc64-lto/` retained for next attempt.
  - **Add per-thread cache (tcache) to mozjemalloc** — bypasses the arena lock for ~95 % of small allocations. mozjemalloc deliberately removed this from upstream jemalloc; bringing it back is the structural fix and would cut the 51 % dramatically. Multi-week effort with cross-platform impact.
  - **Reduce `TimeStamp::Now` (5.19 %) call frequency** in Mozilla scheduler/profiler — secondary lever.
  - More arenas via `MOZ_ARENAS` only helps multi-threaded contention; Speedometer is mostly single-threaded so it's a small win there.
- **`--enable-lto`** — cross-TU inlining shrinks the call frequency into hot allocator/mutex paths and lets GCC dead-code-eliminate across libxul. ~6 % Speedometer gain on P10 vs the previous `-mtune=` + no-LTO configuration.
- **`--disable-debug-symbols`** — `--disable-debug` (above) only switches off debug *builds*; release Firefox still compiles with `-g` by default and drags ~5–8 GiB of debug data into the libxul link. Off here to keep the link memory tractable on smaller hosts.
- **`--enable-linker=lld`** — gold is unsupported on ppc64le (historically buggy). BFD does link libxul.so successfully (we use it on the P10 box as the workaround for the LLD `R_PPC64_TOC16_HA` bug — see `project_p10_lld_toc_ha_bug.md`), but it's materially slower than lld AND requires substantially more RAM during the libxul link — community reports indicate it can need 20+ GiB resident, putting it out of reach for hosts with <24 GiB. lld is the practical default for P9 (32 cores / 64 GiB) where speed wins; BFD is the working fallback when LLD has correctness issues and the host has the RAM headroom (P10 box has 16 GiB and only links via BFD with `-Wl,--threads=2` + `--disable-lto`).
- **`--without-wasm-sandboxed-libraries`** — wasm-sandboxed libraries (`expat` etc.) require RLBox/wasm2c plumbing; not yet wired for ppc64le and unrelated to the JIT.

**Per-host deltas:**

```
# P9 box (tle@192.168.1.247) — 32 cores, 64 GiB RAM
export CFLAGS="${CFLAGS} -mcpu=power9"
export CXXFLAGS="${CXXFLAGS} -mcpu=power9"
export LDFLAGS="${LDFLAGS} -Wl,--threads=20"
mk_add_options MOZ_PGO=                    # explicit no-PGO (left over from earlier PGO experiments)
```

```
# P10 box (power10 SSH alias, firefoxjit1.novalocal) — ~15 GiB RAM, btrfs root
export CFLAGS="${CFLAGS} -mcpu=power10"
export CXXFLAGS="${CXXFLAGS} -mcpu=power10"
export LDFLAGS="${LDFLAGS} -Wl,--threads=2"
export NODEJS=$HOME/.local/node/node-v22.13.1-linux-ppc64le/bin/node
```

Why the deltas differ:
- **`-mcpu=power9` vs `-mcpu=power10`** — match the silicon. The resulting binary is silicon-specific (P10 binary uses `paddi`/`plxv`/`vextract*m` etc., which trap on P9). That's intentional; this is the per-host build.
- **`-Wl,--threads=20` (P9) vs `-Wl,--threads=2` (P10)** — lld defaults to one thread per core, and at default parallelism the libxul link saturates the box. P9 (32 cores, 64 GiB) caps at 20 to keep the box SSH-reachable during the link (matches the `-j20` cap on `./mach build` for the same reason). P10 (~15 GiB RAM) needs a much harder cap because the LTO link OOM-kills at default parallelism — the kernel logged `total-vm:24 GiB / file-rss:11 GiB` before each kill, and only `--threads=2` keeps the per-thread working-set explosion within budget.
- **`NODEJS=…` on P10** — the system node is too old; the build needs a local install. P9's distro node is fine.
- **`MOZ_PGO=` on P9** — explicit no-PGO; legacy from earlier PGO experiments. Harmless to keep; not required.

**P10-only host setup — disk swap.** zram (the Fedora default) is RAM-backed compressed swap and does not actually relieve memory pressure under an LTO link. Add a real disk-backed swapfile before the first build:

```sh
# btrfs root needs nocow on the swapfile; the canonical recipe is:
sudo btrfs filesystem mkswapfile -s 24g /swapfile
# btrfs's mkswapfile picks 4K page size, but ppc64le is 64K — so reinit:
sudo mkswap /swapfile         # uses the system's getconf PAGE_SIZE
sudo swapon /swapfile
# Demote zram so the kernel prefers disk for the link spike:
sudo swapoff /dev/zram0 && sudo swapon -p 10 /dev/zram0
```

The two btrfs/page-size gotchas above ate ~10 minutes the first time — see `feedback_btrfs_swapfile.md`.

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
- **Always pass `-j20` to `./mach build` on the PPC64 box.** The default auto-parallelism picks `-j32` (32 cores × 64 GiB RAM heuristic) which saturates the box during lld linking and makes it SSH-unreachable. `./mach build -j20`, `./mach build binaries -j20`, etc. — every invocation.
- **Never run two heavy commands concurrently on the PPC64 box** (two builds, two jit-test runs, etc.) — sequence them. The sim host (`192.168.64.3`) is the same: a build that overwrites `dist/bin/js` while a test run is shelling it out gives a `PermissionError [Errno 13]` mid-suite (we hit this 2026-04-30).
- **Full-tree rsync before testing, not just `js/src/jit/ppc64/`.** Partial rsyncs leave the remote source out of sync with local in places that bite during build/test:
   - `Cargo.lock` + `third_party/rust/<crate>/` after upstream merges (saw `glslopt 0.1.13/0.1.14` and `neqo v0.26.0/v0.26.1` mismatches → cbindgen step fails or "lock file required" errors)
   - `netwerk/test/http3server/Cargo.toml` neqo tag updates
   - Self-hosted `.js` files (e.g. `js/src/builtin/Iterator.js`) — partial rsync left local mtimes that `./mach build binaries` honours, so `selfhosted.out.h` doesn't regenerate; test failures look like JIT bugs but are stale built-ins. Force regen with `make -C obj-XYZ js/src/builtin/export` after any builtin/*.js update, or run a full `./mach build` (style checks fail on misc but selfhosted regens before they run).
   - Stray files on the remote that aren't in the local tree get caught only with `--delete` (we had a stray `js/src/jit/Assembler-ppc64.cpp` in the wrong directory tripping `check_spidermonkey_style.py` for hours).
   - Use `rsync -aP --delete --exclude='obj-*' --exclude='.git' --exclude='node_modules' --exclude='.mozbuild' /Users/tle/Work/firefox/ tle@HOST:/home/tle/Work/firefox/`. The excludes preserve the obj dir's `.mozconfig` (per `feedback_obj_dir_pieces.md`) and `.mozbuild` virtualenvs.
- **`atomicity.js` is now sim-skipped.** The 100k-iter stress test is in the existing `arm/arm64/mips64/riscv64/loong64/ppc64-simulator` skip list; previously it needed an inflated timeout to complete under the sim.

### Argon2-wasm smoke test

argon2-wasm was a pre-existing Ion-only miscompile (fixed, commit `03a42ebec3`). Infrastructure at `/tmp/argon2/` and `/tmp/test_argon2_ref.js` on the PPC64 box is still useful as a smoke test whenever SIMD work lands — compares the raw 24-byte hash to the Python `argon2-cffi` reference `60c920340f5dbf67...` and prints `CORRECT` or `MISCOMPILED`. Use the `_ref.js` variant; the original's self-verify hid single-tier miscompiles.

### Headless Speedometer benchmarking

Speedometer 4 is a browser-only benchmark — it requires DOM, ES modules, fetch, custom elements, the SPA frameworks (React/Vue/Angular/Svelte/etc.). It cannot run in the SpiderMonkey JS shell. To get clean numbers on a headless box (no GUI) we run the actual built Firefox in `--headless` mode locally, with a tiny instrumentation hook that surfaces the score to the terminal.

**Why not X11 over SSH:** every paint and event round-trips over SSH, so you'd measure SSH/X latency rather than the JIT. `firefox --headless` runs the browser entirely in-process with no display server, which is what Mozilla's own perf CI uses.

**Setup (one-time per host):**

1. Full Firefox at `obj-ff-ppc64/dist/bin/firefox` (the SM-shell-only `obj-sm-dbgopt` is not enough; we need the full browser).
2. The Speedometer 4 source tree at `~/Work/speedometer` (rsync from the local Mac, or clone `WebKit/Speedometer`).
3. Append a post-run hook to `~/Work/speedometer/index.html` so the score reaches stdout/stderr when the run completes:

   ```html
   <script>
   window.addEventListener("SpeedometerDone", () => {
       const score = document.getElementById("result-number").textContent;
       const conf  = document.getElementById("confidence-number").textContent;
       dump(`\n###SPEEDOMETER_SCORE: ${score} ${conf}###\n`);
       console.log(`###SPEEDOMETER_SCORE: ${score} ${conf}###`);
   });
   </script>
   ```

   The runner emits `SpeedometerDone` when iteration loop finishes; `dump()` writes to stderr from the page context. The hook only surfaces the score — process termination is handled host-side by the watchdog below (see "Why the hook doesn't close Firefox").

**Run:** the watchdog tails the log for the marker, then SIGTERMs Firefox after a short grace.

```sh
cd ~/Work/speedometer
nohup python3 -m http.server 8765 > /tmp/sm-http.log 2>&1 &
HTTP_PID=$!
sleep 2
rm -rf /tmp/ff-sm-prof && mkdir /tmp/ff-sm-prof
START=$(date +%s)
~/Work/firefox/obj-ff-ppc64/dist/bin/firefox --headless --no-remote \
    --profile /tmp/ff-sm-prof \
    'http://localhost:8765/?startAutomatically=true&iterationCount=10' \
    > /tmp/ff-sm-out.log 2> /tmp/ff-sm-err.log &
FF_PID=$!
DEADLINE=$((START + 1800))   # 30 min hard cap for a 10-iter run
while [ $(date +%s) -lt $DEADLINE ]; do
    kill -0 $FF_PID 2>/dev/null || { echo "firefox exited on its own"; break; }
    if grep -q SPEEDOMETER_SCORE /tmp/ff-sm-out.log /tmp/ff-sm-err.log 2>/dev/null; then
        sleep 3
        kill -TERM $FF_PID 2>/dev/null
        for j in 1 2 3 4 5; do sleep 1; kill -0 $FF_PID 2>/dev/null || break; done
        kill -KILL $FF_PID 2>/dev/null
        break
    fi
    sleep 1
done
kill $HTTP_PID 2>/dev/null || true
grep SPEEDOMETER_SCORE /tmp/ff-sm-err.log /tmp/ff-sm-out.log
```

Use `iterationCount=1` for a quick smoke (~1-2 min), `iterationCount=10` for a real number (~10-15 min).

URL params worth knowing:
- `startAutomatically=true` — start without clicking the button
- `iterationCount=N` — number of iterations to average over
- `developerMode=true` — verbose logging, individual workload timings (slower, not for scoring)
- `suite=NAME` — restrict to a single suite (e.g. `TodoMVC-React-Complex`)

**Notes:**
- The graphics-warning lines (`RenderCompositorSWGL failed mapping default framebuffer`) on stderr are harmless under SW compositing in headless mode. The `SearchSERPTelemetry.sys.mjs` `TypeError`s are also unrelated noise from a non-search context.
- A fresh `--profile /tmp/...` per run avoids profile-corruption surprises if a prior run got OOM'd or killed.
- Baselines (this harness, `obj-ff-ppc64`, release build, Speedometer 4.0.0-alpha, `main` branch):
  - **P9** (`tle@192.168.1.247`, 10 iter, 2026-05-01): **24.9 ± 0.64 pts** (1-iter smoke: 23.61).
  - **P9 with `MOZ_PPC64_FORCE_POWER8=1`** (10 iter, 2026-05-01): **24.7 ± 0.47 pts** — ~0.8 % gap to P9-default, within noise. P9-only JIT opcodes barely move Speedometer because DOM/layout/GC/paint dominate.
  - **P10** (`power10`, 10 iter, 2026-05-01, with the P10 mozconfig deltas): **26.5 ± 0.66 pts** — ~6 % faster than P9, mostly C++-side wins from `-mcpu=native` flowing into libxul (not JIT opcodes). Wall-clock for the full 10-iter run with the watchdog harness was 104 s (1-iter smoke: 24.88; an earlier 10-iter run with the broken-hook harness landed at 27.9 ± 0.97, within run-to-run noise).
- Same recipe across both boxes — only the SSH alias changes (`ssh power10 ...` vs `ssh tle@192.168.1.247 ...`).
- Speedometer 4-alpha (`main` branch) is the canonical scoring target going forward. WebKit/Speedometer keeps older releases as long-lived branches (`release/2.1`, `release/3.0`, `release/3.1`); they are NOT score-comparable to v4. If you ever need to reproduce a v3.x number, `git checkout release/3.x` in `~/Work/speedometer` first — but for tracking PPC64 progress, stick to v4.

**Why the hook doesn't close Firefox.** Earlier versions of this harness ended the in-page hook with `setTimeout(() => window.close(), 500)`. That doesn't terminate the process under `--headless` even with `dom.allow_scripts_to_close_windows=true` set in the profile's `user.js`. Diagnostic dumps placed around the call confirm the failure mode: `window.close()` returns normally and the document is unloaded (post-close `setTimeout` callbacks scheduled on the same document never fire), but the Firefox **process** stays alive for >4 minutes after last-window-close — likely a background service (BackupService is a candidate; its `PathUtils does not support empty paths` error fires every run with a fresh temp profile) keeps the parent's nsAppStartup alive past the headless "exit when last window closes" trigger. Reproduces on real PPC64 silicon; needs cross-platform repro before it's worth filing upstream — see "Open Opportunities → External (non-JIT) issues affecting PPC64". Until then, the host-side watchdog above is the workaround: marker → 3 s grace → SIGTERM. Firefox honours SIGTERM cleanly, so the run cost is `marker_time + ~4 s`.

### Verification matrix for codegen changes

Any non-trivial PPC64 codegen change runs the full 10-sweep matrix below before commit. "PASSED ALL" / "PASS, 0 regressions" on every cell is the bar. Sweeps are sequential per host (no concurrent heavy commands on the PPC64 box; sim host serialised to avoid CPU contention).

**Real PPC64 silicon — POWER9** (`tle@192.168.1.247`, `obj-sm-dbgopt`):

| # | Suite | Env |
|---|---|---|
| 1 | jit-test | default (P9 native via `getauxval(AT_HWCAP2)`) |
| 2 | jit-test | `MOZ_PPC64_FORCE_POWER8=1` |
| 3 | jstests | default — invoked as `python3 js/src/tests/jstests.py …` to bypass the unrelated `libglean_ffi.so` segfault that fires when `./mach jstests` starts up |
| 4 | jstests | `MOZ_PPC64_FORCE_POWER8=1` |

**Real PPC64 silicon — POWER10** (`power10` SSH alias, `obj-sm-dbgopt`):

| # | Suite | Env |
|---|---|---|
| 5 | jit-test | default (P10 native — exercises paddi/pld/plxv/setbc/vextract{b,h,w,d}m/vmulld/vmsumudm; needs `--timeout 600` because `wasm/atomicity.js` is genuinely slow on real P10 — the lock-test harness times out at the default 300 s, but the test itself is correct) |
| 6 | jit-test | `MOZ_PPC64_FORCE_POWER9=1` (P9 path on P10 silicon — second sanity check on the P9 codegen) |
| 7 | jstests | default (same `python3 js/src/tests/jstests.py …` direct-invocation pattern as P9) |

**ARM64-host simulator** (`tle@192.168.64.3`, `obj-sim-ppc64`) — keep as the third source of truth for cross-checking encoder bytes, especially for SIMD/LE byte-order paths:

| # | Suite | Env |
|---|---|---|
| 8 | jit-test | `MOZ_PPC64_FORCE_POWER9=1` |
| 9 | jit-test | `MOZ_PPC64_FORCE_POWER10=1` (implies `FORCE_POWER9=1`) |
| 10 | jit-test | `MOZ_PPC64_FORCE_POWER8=1` |
| 11 | jstests | `MOZ_PPC64_FORCE_POWER9=1` |
| 12 | jstests | `MOZ_PPC64_FORCE_POWER10=1` |
| 13 | jstests | `MOZ_PPC64_FORCE_POWER8=1` |

Test commands (all background-able via `Bash run_in_background:true` per `feedback_no_blocking_poll.md`). Note the jstests rows invoke `python3 js/src/tests/jstests.py` directly — running through `./mach jstests` triggers a `libglean_ffi.so` segfault on PPC64 hosts at startup. Direct invocation skips that. `--wpt=disabled` is required when no path filter is passed: `jstests.py` defaults to also loading WPT tests, which `import mozversioncontrol` from mach's virtualenv — that path isn't on `sys.path` outside the mach wrapper, so the loader explodes before any tests run. **Flake to ignore on sim host:** `shell/os.js` ("killed process should not have exitStatus") fires under the full-batch parallel load on the ARM64 sim host but PASSES standalone — not a PPC64 codegen issue, treat as known flake.

```sh
# jit-test (real P9)
ssh tle@192.168.1.247 'cd /home/tle/Work/firefox && \
  python3 js/src/jit-test/jit_test.py --no-progress -f --timeout 300 obj-sm-dbgopt/dist/bin/js' > log

# jstests (real P9)
ssh tle@192.168.1.247 'cd /home/tle/Work/firefox && \
  python3 js/src/tests/jstests.py --no-progress --timeout 300 --wpt=disabled obj-sm-dbgopt/dist/bin/js' > log

# jit-test (real P10) — atomicity.js needs >300 s on this silicon
ssh power10 'cd ~/Work/firefox && \
  python3 js/src/jit-test/jit_test.py --no-progress -f --timeout 600 obj-sm-dbgopt/dist/bin/js' > log

# jstests (real P10)
ssh power10 'cd ~/Work/firefox && \
  python3 js/src/tests/jstests.py --no-progress --timeout 300 --wpt=disabled obj-sm-dbgopt/dist/bin/js' > log

# jit-test (sim, prepend MOZ_PPC64_FORCE_POWER{8,9,10}=1)
ssh tle@192.168.64.3 'cd /home/tle/Work/firefox && MOZ_PPC64_FORCE_POWER9=1 \
  python3 js/src/jit-test/jit_test.py --no-progress -f --timeout 240 obj-sim-ppc64/dist/bin/js' > log

# jstests (sim)
ssh tle@192.168.64.3 'cd /home/tle/Work/firefox && MOZ_PPC64_FORCE_POWER9=1 \
  python3 js/src/tests/jstests.py --no-progress --timeout 240 --wpt=disabled obj-sim-ppc64/dist/bin/js' > log
```

### Pre-commit empirical checks for new opcodes

Don't trust a sim implementation that you also wrote — symmetric blindspots are how bugs ship. Order matters:

1. **`as -mcpu=powerN` + `objdump -d` of an inline-asm probe** to nail down the encoding bytes. Cross-check the decoder fields by emitting variants that change one register / immediate at a time and reading the bit positions out of the resulting word.
2. **Inline-asm semantics probe on real P9** (or P10 if access exists) for any opcode whose bit→byte / lane mapping isn't textually obvious. If the same op exists on P9 (or earlier), use the P9 box even when targeting a P10 use site — the encoding is universal across silicon tiers, only the trapping behaviour differs. The vinserth byte-pair-order bug (2026-04-29) was caught this way; the sim-only matrix would have shipped it.
3. **JIT codegen smoke test on real silicon** before relying on the sim. Run a one-line wasm function that exercises the new path and read out the resulting bytes via `Uint8Array(buffer)`. If real silicon and sim disagree, the sim decoder is wrong (caught the same vinserth bug).
4. **Negative-control MOZ_CRASH injection in the sim case** to prove the path is genuinely taken when the JIT compiles the relevant op. Multiple times we discovered "the optimisation was added but the JIT never reached the new path" only after this check (e.g., `vinsbrx` fired only under `--wasm-compiler=optimizing`, never under default tiering, until we touched the wasm baseline files).
5. **Re-sync to remote build hosts after every local revert** (`git checkout --`, `git stash`). The rsync'd source on `192.168.1.247` and `192.168.64.3` doesn't follow your local working tree — md5sum local vs remote when "passed before, fails now" debugging starts.

### Pre-commit due diligence for opcode additions

Before adding an emitter declaration:

1. **`git log --grep=<opcode>`** for past additions/removals. If the opcode has a removal commit, read its message — the removal reason often documents an encoding constraint that may or may not still apply. (`vinsertb`/`vinserth` were removed in `66fa9e6625` because Simd128 lived in FPR-namespace at the time; post-VR-migration the constraint vanished.)
2. **`git grep '\bas_<opcode>\b' '\bPPC_<opcode>\b'`** to check whether the encoder is already there but unused, or partially wired.
3. **Don't add speculative emitters without a caller.** `feedback_no_for_future_use_helpers.md` — every dead emitter is a foot-gun for the next contributor reading the header.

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
