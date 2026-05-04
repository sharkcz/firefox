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

**Real PPC64 silicon — POWER10** (`power10` SSH alias, `obj-sm-dbgopt`, last sweep 2026-05-04):

| Suite | POWER10 default | `MOZ_PPC64_FORCE_POWER9=1` |
|---|---|---|
| Full jit-tests | PASSED ALL (with `--timeout 600`; `wasm/atomicity.js` is slow on this silicon) | PASSED ALL |
| Full `jstests` (JSPI on) | PASS | PASS |

**ARM64-host simulator** (`tle@192.168.64.3`, `obj-sim-ppc64`, last sweep 2026-05-04):

| Suite | `FORCE_POWER8=1` | `FORCE_POWER9=1` | `FORCE_POWER10=1` |
|---|---|---|---|
| Full jit-tests | PASSED ALL | PASSED ALL | PASSED ALL |
| Full `jstests` (JSPI on) | PASSED ALL † | PASSED ALL † | PASSED ALL † |

† `shell/os.js` ("killed process should not have exitStatus") is a known sim-host flake under full-batch parallel load — passes 3/3 standalone. Not a PPC64 codegen issue. The P10 column matches real-P10 silicon detection (real `hwcap2` sets both ARCH_3_00 and ARCH_3_1). Sim-only known-slow tests (`wasm/atomicity.js`, `wasm/ppc64-compare-select-bench.js`) are now properly skipped — the former joined the existing simulator-skip list (parallel to arm/arm64/mips64/riscv64/loong64); the latter had a malformed `skip:` directive (the runner only recognises `skip-if`) so it was actually being executed and timing out.

**Browser (POWER9):** Speedometer 4 (4.0.0-alpha, `main`) headless: P9 = 24.9 ± 0.64 pts, P9 with `MOZ_PPC64_FORCE_POWER8=1` = 24.7 ± 0.47 pts (~0.8 % gap, within noise — DOM/layout/GC/paint dominate, so P9-only JIT opcodes have very little surface area on browser workloads), P10 = 26.5 ± 0.66 pts (~6 % faster than P9, mostly because `-mcpu=native` flowed into the C++ side too). Google Maps, Google Earth all run to completion.

All five originally-failing PPC64-P9-dbgopt tests under `--jitflags=all` are fixed (three distinct root causes — pool-flush displacement hazard, OOM-clustered in-place patch overflow, and a wasm-frame-iter pool-flush window). See `feedback_dbgopt_preexisting_flakes.md` for symptom fingerprints + the cross-cutting audit checklist; commits `d6248beadc3a`, `a3ecac304fcb`, `366dffd353ec`, `f46c237eaf60` carry the fixes.

**"POWER8 forced" caveat:** `MOZ_PPC64_FORCE_POWER8=1` flips runtime gating only; the underlying CPU still executes whatever it sees. An ungated POWER9-only instruction would silently pass this suite and crash on real P8 silicon. The original four cases (`xxinsertw` in SIMD replaceLane / convertFloat64x2ToFloat32x4) were fixed 2026-04-18. **Real POWER8 hardware remains the only way to fully close the validation gap.**

**Runtime feature detection:** `HasPOWER9()` via `getauxval(AT_HWCAP2)`. POWER9 uses native `cnttzd/w`, `xxbrd`, `mtvsrws`, `mcrxrx`, `modsw/u/d/du`, `xs{min,max}jdp`, `addpcis`, `xxspltib`, `vcmpne*`. POWER8 has fallback sequences for all.

---

## Open Opportunities

Correctness items: **one outstanding** (wasm Ion crash on grantkot.com/poly — see Truly open #6). All five originally-failing PPC64-P9-dbgopt tests are still fixed; the new item is a real-world page that exercises a wasm Ion codegen path our test matrix doesn't cover. Other items below are performance, code hygiene, validation infrastructure, or external blockers.

### Defensive NYI defaults (not real gaps)

Unreachable under the current test matrix. Each is small to fill if a new wasm op lands without a PPC64 case.

- `MacroAssembler-ppc64-inl.h` `branchAdd32`/`Sub32`/`AddPtr`/`SubPtr` default `Condition` cases.
- `CodeGenerator-ppc64.cpp` ~12 × `visitWasm*Simd128` defaults — fire if wasm adds a new SimdOp.
- `Trampoline-ppc64.cpp` callVM `DoubleByValue`/`DoubleByRef` (128-bit FP arg passing, rare).

### Capability predicates returning `false`

- `SupportsFloat{64,32}To16` — runtime-gated on `HasPOWER9()` since the P9 native FP16 paths landed (xscvdphp / xscvhpdp + lhz/sth + mtvsrwz/mfvsrd). POWER8 keeps the false predicate (no hardware). Vector path (`xvcvsphp`/`xvcvhpsp`) not yet emitted — no current consumer.
- `specializeBitselectConstantMaskAsShuffle`, `specializeForConstantRhs`, `canRelaxBitselect`, `canPmaddubsw` — x86-specific MIR fusions; not real gaps. Same as LA64/RISC-V64.

### Truly open

1. **POWER10 hardware validation** — `HasPOWER10()` + emitters + JIT call sites are shipped and exercised end-to-end under `obj-sim-ppc64` with `MOZ_PPC64_FORCE_POWER10=1` (which now implies `FORCE_POWER9=1`, matching real-P10 silicon detection — full jit-test + jstests PASSED ALL 2026-04-29). Real-silicon validation still blocked on hardware access. See "POWER10 prefix-instruction work" below.
2. **POWER8 hardware acquisition** or QEMU-power8 CI — closes the `MOZ_PPC64_FORCE_POWER8=1` test gap.
3. **Upstream submission** — squash commits into reviewable patch series.
4. **Clang full Firefox build** — blocked by NSS `ppc-gcm.s` assembly (SM shell works with clang).
5. **POWER9 vector FP16 paths** — scalar `xscvdphp`/`xscvhpdp` shipped (commit `771f4502ccdd`); vector `xvcvsphp`/`xvcvhpsp` still unused. Wasm SIMD has no FP16 ops today; revisit if/when the spec adds them.

6. **~~Wasm Ion compile-time assertion on grantkot.com/poly~~ — RESOLVED 2026-05-03.** Re-ran the SM-shell repro on the current P9 dbgopt build: `WebAssembly.Module(poly-DWuexndN.wasm)` under `--wasm-compiler=optimizing` now compiles cleanly with no assertion. Likely fixed incidentally by one of the pool-flush displacement-hazard / LIRGenerator alignment fixes earlier in the session (commits `d6248beadc3a`, `a3ecac304fcb`, `366dffd353ec`, `f46c237eaf60` per the Status section above). Original report kept below for the trail since it was useful framing. **Wasm Ion compile-time assertion on grantkot.com/poly (real-world repro reduced to SM-shell, 2026-05-02).** Loading `https://grantkot.com/poly/` (Emscripten-built ~17 KB wasm physics demo — module exports include `add_blob`, `update_blobs`, `collide_poly_apothem`, `set_room_size`) reliably kills the content process. Diagnosis path: full mirror + bisect → wasm-only repro under SM shell.

   **Reduced to SM-shell on P9** (`/tmp/poly-mirror/` is a self-contained checkout of the page + 17 KB `poly-DWuexndN.wasm`):

   ```sh
   ~/Work/firefox/obj-sm-dbgopt/dist/bin/js --wasm-compiler=optimizing -e '
     const buf = os.file.readFile("/tmp/poly-mirror/assets/poly-DWuexndN.wasm", "binary");
     new WebAssembly.Module(buf);
   '
   # → Assertion failure: !isTrivial(), at js/src/jit/LIR.h:1210
   ```

   Also repros under `--wasm-compiler=optimizing` only; **does not** repro with `--wasm-compiler=baseline`. `MOZ_PPC64_FORCE_POWER8=1` also crashes, so it is not a P9-only-opcode issue — the failing path is P8-compatible Ion-wasm codegen.

   **The bug:** `LBlock::label()` at `js/src/jit/LIR.h:1210` asserts `!isTrivial()` (a "trivial" block is a `Goto`-only block that is not a loop header — these should be collapsed by branch folding before codegen tries to take their label). Something in the wasm Ion lowering pipeline is asking for the label of such a block, meaning either (a) a lowering pass synthesises a trivial block and forgets to fold it, or (b) the ppc64 backend's `LIRGeneratorPPC64` / `MoveEmitter-ppc64` emits a branch to a block that becomes trivial after lowering. The wasm IR layer is shared with all backends, but if the assertion is ppc64-specific it points at (b); if other backends (LA64/ARM64/x86) hit the same assertion it points at (a).

   **Workaround for users:** `javascript.options.wasm_optimizingjit=false` in `about:config` (forces wasm baseline) — confirmed to make grantkot.com/poly load.

   **Cross-arch results** (ARM64 host `tle@192.168.64.3`, 2026-05-02): native ARM64 dbgopt (`obj-sm-dbgopt`, `--enable-debug --enable-optimize`) and ARM64 debug-only (`obj-aarch64-unknown-linux-gnu`, `--enable-debug --disable-optimize`) both compile the same wasm cleanly — `MOZ_ASSERT(!isTrivial())` does NOT fire in either. So the **bug is not in the generic Ion-wasm IR layer** — it's in the **ppc64 backend's Lowering / LIRGenerator path**. The ppc64 simulator on ARM64 (`obj-sim-ppc64`) also compiles OK, but that mozconfig has neither `--enable-debug` nor the assertion machinery, so it's an inconclusive negative — release builds happily emit code for trivial blocks.

   **Next steps:** (a) rebuild `obj-sim-ppc64` with `--enable-debug` to put the assertion in scope and confirm the bug reproduces under sim+ppc64-backend (the LIR layer is upstream of the assembler, so this should mirror real silicon — if it diverges, that is itself a sim-vs-silicon bug worth filing). (b) `wasm-reduce` from binaryen with predicate `--wasm-compiler=baseline succeeds; --wasm-compiler=optimizing asserts at LIR.h:1210` to shrink the 17 KB module — run the predicate on the P9 box with `obj-sm-dbgopt` for the assertion to be live. (c) Once minimal, drop into gdb at LIR.h:1210 on the P9 box to inspect the LBlock's predecessors, the surrounding MIR (`mir()->id()`, `mir()->begin()/end()`), and which LIRGenerator visitor produced this block. Treat the same way as the argon2 postmortem (PLAN.md "Detecting Ion-only miscompiles") — start with the differential predicate, label by evidence, audit the full aliasing matrix once a candidate visitor is found.

   **Local repro mirror** (P9): `/tmp/poly-mirror/` (index.html + assets/ + 17 KB poly-DWuexndN.wasm) — fully self-contained, served via `python3 -m http.server`. The wasm-only SM-shell repro above uses the same 17 KB blob and skips the DOM/JS-shim layer entirely.

7. **Wasm `RuntimeError: index out of bounds` on grantkot.com/assets/pvfs2d_v2_6.** A second wasm module on the same site faults at runtime (distinct from item #6's compile-time assertion). URL: `https://grantkot.com/assets/pvfs2d_v2_6-CLj2b72K.wasm`, line 26548 — `RuntimeError: index out of bounds`. Different module (PVFS2D positional-Verlet fluid sim, not the `poly` physics demo) and a different failure mode (memory-access trap, not LIR `!isTrivial()`); not yet reduced or root-caused.

   **Investigation notes (P9, 2026-05-03):**

   *Wasm shape and reachability (cheap probe):* Mirror'd the wasm to `/tmp/pvfs2d-mirror/assets/pvfs2d_v2_6.wasm` (36261 bytes; 4 imports `a.{a,b,c,d}`, 30 exports, all minified). Module compiles cleanly under both `--wasm-compiler=baseline` and `--wasm-compiler=optimizing` (so not a compile-time assertion like #6 was). Instantiated with stub imports + called every export with no args under both compilers — all 30 functions returned without faulting. Trap is data/state-dependent.

   *Page found:* `https://grantkot.com/ll/` ("Liquid Loop" / fluid sim) loads `pvfs2d_v2_7.js` + `pvfs2d_v2_7.wasm` (live; 34284 bytes). User's reported error referenced `/assets/pvfs2d_v2_6-CLj2b72K.wasm` — older Vite-hashed deploy; current site is on v2_7. Mirror at `/tmp/pvfs2d-mirror/` (P9). Trap fires when user drags particles, so the trigger is interactive and probably state-dependent on particle positions near memory-bounds-derived indices.

   *Trapping instruction located:* Byte 26548 (= 0x67B4) of the v2_6 wasm sits inside `func[74] <n>` and is an `i32.load align=4 offset=0`. The address is built via:
   ```
     i32x4.extract_lane 0    ; lane 0 of an i32x4 register
     local.tee 16
     i32.const 2
     i32.shl                  ; * 4
     i32.add                  ; + base pointer (local 19)
     local.tee 17
     i32.load 2 0             ; <-- TRAP
   ```
   The i32x4 source is the result of an `i32x4.max_s zero / i32x4.min_s upper / i32x4.add` chain following `f32x4.mul` and `f32x4.trunc_sat_f32x4_s`. So a SIMD-derived float→int particle index is being used to index a per-particle-cell array, and one lane's value isn't fully bounded — likely the particle drifted past a grid boundary.

   *v2_7 has the same pattern* at byte 0x6180 (same `i32x4.extract_lane 0 → << 2 → + base → i32.load` shape), so the bug structure is in the source, not specific to v2_6.

   **Most likely diagnosis:** wasm-source-side marginal bounds error in the per-particle grid-cell lookup; the SIMD extract path skips a check that the scalar fast-path would have. Other JS engines (V8, JSC) and other Spider Monkey JIT backends might catch the same trap at the same instruction — needs cross-engine + cross-arch test to confirm.

   **Next steps when re-investigating:** (a) Reproduce on x86/ARM64 Firefox using `https://grantkot.com/ll/` with mouse-drag — if it also faults at the same byte offset, this is a wasm-source bug (file upstream with grantkot). If only PPC64 faults, it's likely a missed bounds-check elision in the PPC64 Ion-wasm lowering. (b) Under gdb on P9, set a watchpoint on the wasm linear-memory base + a known-bad index, drive the simulation, and capture the access pattern at trap time. (c) `wasm-reduce` against the predicate "loading the wasm + a sequence of import-side mouse-event calls eventually traps" — needs a test driver script that mimics the JS glue's mouse-event handlers from `pvfs2d_v2_7.js`.

6. **POWER10 opcode adoption to shrink hot sequences.** Currently wired: `paddi`, `pld`, `plxv`, `plfd`, `plfs`, `setbc`, `setbcr`, `vextract{b,h,w,d}m`. Identified candidates (each saves ≥ 1 insn per call, gated under `HasPOWER10()`):

   | # | Opcode(s) | Replaces | Savings |
   |---|---|---|---|
   | 1 | `brd` ✅ DONE (commit `5f4c9cfc5331`) | `byteSwap64` 3-insn `mtvsrd`+`xxbrd`+`mfvsrd` | 2 insns + GPR↔FPR round-trip |
   | 2 | `vinsd` / `vinsw` ✅ DONE (commit `f4cd8f6e8f85`) | `replaceLaneInt{32x4,64x2}` from GPR (P9 path: 2 insns) | 1 insn + a scratch VSR |
   | 3 | `brh` / `brw` ✅ DONE (commit `f9ca2d53a002`) | `byteSwap16{Sign,Zero}Extend` (3-4 insns) and `byteSwap32` (4 insns) | 1-2 insns each |
   | 4 | `vinsbrx` / `vinshrx` ✅ DONE (commit `e7891ce7a96f`) | `replaceLaneInt{8x16,16x8}` extract-modify-reinsert (5 insns each) | 3 insns each + drop VSR scratch (P10 has no immediate-index byte/hword form, so we use the right-indexed register-form: li + vins{b,h}rx = 2 insns) |
   | 5 | `xxsplti32dx` ✗ EVALUATED, NOT WORTH IT (see below) | `loadConstantFloat32` / Int32x4-uniform constants | break-even on insns; loses pool coalescing |
   | 6 | `mtvsrbmi` ✅ DONE (commit `74aff397dcfb`; POWER10) | `blendInt8x16` / `blendInt16x8` byte-mask constants — was `loadConstantSimd128` (1 prefixed `plxv` + 16-byte pool entry) | **1 insn, drops the 16-byte pool entry**. Bit→byte mapping confirmed direct (IMM bit i → LE byte i) on real POWER10 silicon. Encoding empirically derived against `gcc -mcpu=power10 -c` + objdump. Real-P9 + real-P10 + sim FORCE_POWER10 verified. |
   | 7 ✗ REJECTED (see below) | `xxblendv{b,h,w,d}` | element-aligned `xxsel` sites (24 today) | same static insn count; **measured 41 % SLOWER** than `xxsel` on real P10 in dep-chain microbench |
   | 8 | `setbc` for `allTrueInt{8x16,16x8,32x4,64x2}` ✅ DONE (commit `4829851f1236`; POWER10) | CR6.EQ extraction was `mfocrf cr6 + rlwinm dest,dest,27,31,31` (2 insns) | **1 insn per call** via `setbc dest, EQ, cr6`. Single change in `EmitAllTrueInt` covers all four allTrue helpers. Real-P9 + real-P10 + sim FORCE_POWER10 verified. |

   Niche / no current consumer (don't add yet): `vrlq`/`vsrq`/`vslq`/`vsraq`, `cfuged`/`pdepd`/`pextd`, `cntlzdm`/`cnttzdm`, `lxvkq`, `xxgenpcvbm`. Each item also needs a matching sim decoder so `obj-sim-ppc64` with `FORCE_POWER10=1` keeps PASSING ALL.

   **Notes on item #6 (`mtvsrbmi`, deferred):** Two clear use-sites identified — `blendInt8x16` (line 5263) and `blendInt16x8` (line 3801) of `MacroAssembler-ppc64-inl.h`. Both currently build a 16-byte mask array where each byte is 0xFF or 0x00 based on per-lane selectors, then `loadConstantSimd128` (= 1 prefixed `plxv` + 16-byte pool entry on P10). `mtvsrbmi VRT, IMM16` would do the same in 1 insn with no pool data. Encoding empirically verified via binutils. Blocker is the bit→byte mapping: if IMM bit i maps to LE byte i, the lane-to-imm computation is a direct sum-of-shifts; if it's BE-byte-i, the mapping has to be reversed. The Power ISA 3.1 spec settles this, but unlike `brd`/`vinsw` (where a misread produces immediately wrong byte patterns visible in any test), a misread here produces the *correct* output under the simulator (because sim matches my assumed mapping) and only diverges on real silicon. Defer until real-P10 hardware access is available so the bit→byte assumption can be probed before shipping.

   **Notes on item #8 (`setbc` for allTrue, deferred for ROI):** wasm `i*x*.all_true` lowers via `vcmpequ*. + ZeroSimd128 + mfocrf cr6 + rlwinm dest,dest,27,31,31` to extract CR6 EQ bit (= "no lane equal to zero" = all-true). POWER10 `setbc dest, BI` materializes a CR-bit directly into a GPR, collapsing the `mfocrf + rlwinm` pair to one insn. Already wired in the assembler and used elsewhere (`ma_cmp_set` POWER10 path), so no new emitter or sim work. Skipped because allTrue is rarely hot — wasm spec test suite uses it for predicates but production wasm code avoids it in inner loops; the 1-insn savings × low call frequency doesn't justify the gating + verification matrix. Revisit if an allTrue-heavy benchmark appears.

   **Notes on item #7 (`xxblendv{b,h,w,d}`, evaluated and rejected on real-P10 microbench, 2026-05-03):** the JIT today has 24 `as_xxsel` callsites; 16-18 of them have element-uniform masks (from `xvcmp{gt,eq}{sp,dp}` results or `mtvsrbmi`) and are syntactically convertible to `xxblendv{w,d,b,h}`. Static instruction count is identical. Pre-implementation microbench on real POWER10 silicon (`/tmp/xxsel-bench.c` + `/tmp/xxsel-bench-tput.c` on the `power10` host, `gcc -mcpu=power10 -O2`):

   - **Dep-chain mode (8-deep cmp+select chain, where each select feeds the next compare — exactly the JIT's typical pattern):** `xvcmpgtsp + xxsel` runs at **914 Mpairs/s**, `xvcmpgtsp + xxblendvw` runs at **648 Mpairs/s — 41 % SLOWER**. Reproducible across 5 runs with <0.3 % variance.
   - **Throughput mode (8 independent cmp+select pairs per loop iter, no inter-pair dep):** xxsel = 4920 Mpairs/s, xxblendvw = 4853 Mpairs/s — equivalent within 1.4 % noise. So both have the same issue/exec-rate ceiling.

   Diagnosis: xxblendvw has the same throughput as xxsel but ~2-3 cycles more critical-path latency on this P10 silicon. Plausible cause: xxsel is a single-cycle bitwise mux; xxblendvw needs to extract the high bit of each element, broadcast it, then mux. Since the JIT's cmp+select pattern is dep-chain by construction (compare result feeds the select directly, often on a critical path), switching xxsel→xxblendv* is a STRICT REGRESSION on POWER10. **Do not implement.** Bench code retained at `/tmp/xxsel-bench{,-tput}.c` on the `power10` host for reproducibility; if a future P11 (or different P10 stepping) changes the latency characteristics, re-run before reconsidering.

   **Notes on item #5 (`xxsplti32dx`, evaluated and reverted):** the instruction writes a 32-bit immediate splatted into both 32-bit halves of one VSR doubleword. Empirical encoding verified, sim decoder works, but the use-site analysis came out negative:
   - For `loadConstantFloat32`, PPC64 FPRs hold doubles in FP64-equivalent form. `xxsplti32dx` lays down the raw FP32 bit pattern; turning that into the FP64-equivalent the JIT expects requires a follow-up `xscvspdpn`. Total 2 insns — same as P9's `addpcis + lfs`. Pool slot saved BUT FP32 constant coalescing in the pool is lost; for hot Math constants (0.5, 1.0, 2.0) coalescing is a real win.
   - For uniform Int32x4 SIMD constants, 2 prefixed `xxsplti32dx` (16 bytes code) replaces 1 `plxv` + 16-byte pool entry (24 bytes). Saves bytes only when the constant isn't shareable across other simd-const sites.
   - Conclusion: not a clear net win in current SpiderMonkey usage. Revisit if a future pattern emerges where `xxsplti32dx` clearly dominates (e.g., compiler emits an Int32x4 splat hot enough to dwarf coalescing).

   **Record-form `cmpdi`-fold sweep (2026-05-03):** systematic grep for `as_<op>(reg, ...) ; ... as_cmp[wd]i(reg, 0)` patterns where the op had an unused record form. Found 11 candidates; 8 confirmed real wins after per-site verification, all committed:
   - `b715fb873138` — ctz32/ctz64 P8 fallback: replaced cmpdi src,0 + and_ with and__rc (saves 1 insn each)
   - `b69c9bc8697a` — floor/trunc{Double,Float32}ToInt32: replaced x_srdi + cmpdi with rldicl_rc (saves 1 insn × 4 = 4 insns; not HasPOWER9-gated, applies everywhere)
   - `f2610be1dcd4` — branchTest32 / branchTestPtr / test32{Load,Move}Ptr / branchAddPtr(Overflow): used and__rc / extsw_rc / or__rc to drop trailing cmpdi (saves 1-2 insns per call across 7 sites; HOT — every JS object property check). Binary shrunk ~7.7 KB cumulative.

   Remaining ~3 candidates (all in `ma_mod_mask`) have mixed 32/64-bit logic that uses cmpwi deliberately; record-form swap would change semantics. Not done. **Trap caught during this work:** `as_and_/or_/xor_` (single trailing underscore) is the C++ keyword-escape, NOT the record form. Record form is `as_and__rc/or__rc/xor__rc` (double underscore + `_rc`). First attempt at the ctz fold removed cmpdi assuming `as_and_` set CR0; wasm spec tests caught the bug. See `feedback_ppc64_assembler_record_form_naming.md`.

7. **VSX/VMX opcode adoption to shrink hot sequences.** ISA opcodes that were either never wired, removed pre-VR-namespace migration, or used in suboptimal sequences. Re-evaluated post-migration (Simd128 in VSR32-63):

   | # | Opcode(s) | Replaces | Savings |
   |---|---|---|---|
   | 1 | `vinsertb` / `vinserth` ✅ DONE (commit `c4dd2b655053`) | `replaceLaneInt{8x16,16x8}` 5-insn extract-modify-reinsert | **3 insns + GPR scratch + 1 cross-domain transfer per call** (P9 path now 2 insns: `mtvsrd + vinsert{b,h}`) |
   | 2 | `vspltb` / `vsplth` ✅ DONE (commit `3f9917b69328`; POWER8+, no gating) | `splatX16(Register)` / `splatX8(Register)` 6-7-insn replicate-then-`splatX4` | **4-5 insns** + drops the "splatX16/splatX8 clobber `src`" footgun (path: `mtvsrd dest, rhs; vsplt{b,h} dest, dest, UIM`) |
   | 3 | `vextractub` / `vextractuh` ✅ DONE (commit `b5d8e883fb90`) | `(unsigned)?ExtractLaneInt{8x16,16x8}` 3-4-insn `mfvsrd[ld]/srdi/extsb-h-or-rldicl` | **1-2 insns** (P9 path: `vextract{ub,uh} v0, src, BE_idx; mfvsrd dest, v0; [extsb/h]`) |
   | 4 | `vextractuw` / `vextractd` ✗ EVALUATED, NOT WORTH IT (see below) | `(unsigned)?ExtractLane{Int32x4,Int64x2}` `mfvsrd[ld] [+ srdi 32]` | break-even or net regression depending on lane |
   | 5 | `xvcvdpsp` + `xxextractuw` ✅ DONE (commit `f16b2c24b735`; POWER7+) | `convertFloat64x2ToFloat32x4` 7-insn P9 / 12-insn P8 (per-lane scalar `xscvdpsp` + GPR or-shift combine) | **2 insns P9 / 7 insns P8**, single ScratchSimd128 scope (path: `xvcvdpsp scratch, src; xxlxor dest; xxinsertw dest, scratch, 8; xxextractuw scratch, scratch, 8; xxinsertw dest, scratch, 12`) |
   | 6 | `vmrglw` + `xvcvspdp` ✅ DONE (commit `a516f10507de`; POWER7+) | `convertFloat32x4ToFloat64x2` 5-insn `xxspltw + xscvspdp` × 2 + `xxpermdi` | **3 insns** — 2-insn unified path (`vmrglw scratch, src, src; xvcvspdp dest, scratch`) |
   | 7 | `vmrglw` + `xvcv{s,u}xwdp` ✅ DONE (commit `3832c823aa95`; POWER7+) | `(unsigned)?convertInt32x4ToFloat64x2` 10-insn per-lane fcfid through ScratchDouble + xxpermdi combine | **8 insns each** — 2-insn unified path |
   | 8 | `xvcvdp{s,u}xws` ✅ DONE (commit `e7860f62989b`; POWER7+) | `(unsigned)?truncSatFloat64x2ToInt32x4` 14/16-insn per-lane scalar fctiwz/fctiduz + NaN-branch + GPR or-shift combine | **7 insns signed (with explicit NaN mask) / 5 insns unsigned (xvcvdpuxws's NaN→0 matches wasm)** |
   | 9 | `vmsumshm` ✅ DONE (commit `18e66b20806f`; POWER7+) | `widenDotInt16x8` 3-insn vmulesh+vmulosh+vadduwm | **2 insns** (xxlxor + vmsumshm). Same fused-multiply-sum used in #10 + #11 below. |
   | 10 | `vmsumshm` + `vspltish` ✅ DONE (commit `0700ee0ffcb7`; POWER7+) | `dotInt8x16Int7x16ThenAdd` 8-insn red-zone-stash dance | **5 insns flat** (no red-zone), keeping signed×signed byte-multiply semantics that match ARM64 sdot / x86 vpdpbssd |
   | 11 | `vspltis{b,h}` ✅ DONE (commit `05d23d5979d2`; POWER7+) | `extAddPairwiseInt{8x16,16x8}{,_u}` splat-of-1 construction (was `movePtr + mtvsrd + vsplt`, 3 insns × 2 calls) | **3 insns saved per call** across all 4 helpers |
   | 12 | `vspltis{b,h,w}` ✅ DONE (commit `c1f15514bc6c`; POWER7+) | `SplatImm{8,16,32}` for shift-by-Imm helpers (was `loadConstantSimd128`, 3 insns + 16-byte pool entry on P9) | **2 insns + pool saved** when the immediate fits in [-16, 15] (covers all wasm i8/i16 shifts and ~half of i32/i64) |
   | 13 | `vmulld` ✅ DONE (commit `c1f15514bc6c`; POWER10) | `mulInt64x2` 9-insn (P9) / 11-insn (P8) extract-mul-reassemble | **1 insn on POWER10** — drops 2 GPR scratches and the GPR↔FPR round-trip entirely |
   | 14 | `paddi` (extended) ✅ DONE (commit `4aed8c8f4e8b`; POWER10) | `addPtr/subPtr/add64/sub64` with Imm32/ImmWord/Imm64 in 17-34-bit signed range — was `movePtr scratch + add/subf` (3 insns + GPR scratch on P9) | **1 prefixed insn on POWER10**, no scratch. Already used for `movePtr` (item #-/P10 table), now extended to scalar immediate add/sub helpers used by every JS int32/int64 closure-offset / IC-slot computation |
   | 15 | `fcfidu` / `fcfidus` ✅ DONE (commit `ddee1e276088`; POWER7+) | `convertUInt64To{Double,Float32}` ~9-insn manual sign-split (branch + halve via shift+OR + scalar convert + doubling fadd) | **2 insns flat** (`mtvsrd + fcfidu[s]`), no branch, no GPR scratch. The emitters were already wired but unused. |
   | 16 | `rlwinm` (contig-mask) + `ori`/`oris`/`xori`/`xoris` pairs ✅ DONE (commits `5d68cf47ad8c`, `98356835229c`; POWER7+) | `and32`/`andPtr`/`or32`/`xor32`/`orPtr`/`xorPtr` with `Imm32` — was `move32 scratch + and/or/xor` (3 insns + GPR scratch) | **1-2 insns, no scratch** for the common cases: 16-bit-fit → `andi.`/`ori`/`xori`; contig-mask → `rlwinm`; mixed-bit unsigned-32 → `ori+oris` / `xori+xoris` |
   | 17 | `rldicl`/`rldicr`/`rlwinm` + `ori`/`oris`/`xori`/`xoris` pairs ✅ DONE (commit `9d591766eace`; POWER7+) | `and64`/`or64`/`xor64` with `Imm64` — was `movePtr scratch + and/or/xor_` (5-6 insns + GPR scratch) | **1-2 insns, no scratch** when imm fits 16-bit (`andi.`), is a contig-mask 64-bit (`rldicl`/`rldicr`/`rlwinm`), or fits unsigned 32-bit (`ori+oris` / `xori+xoris`). Hot in tree: `and64(Imm64((1<<MantissaBits)-1))` for double-payload mask → 1 `rldicl` |
   | 18 | `mulli` ✅ DONE (commit `ae8173c891fa`; POWER7+) | `mulBy3` (was 2 `add` + GPR scratch) and `mulPtr(ImmWord)` 16-bit-fit fast path (was `movePtr scratch + mulld`, 5+ insns) | **1 insn, no scratch** for `mulBy3` (handles `src==dest` cleanly via mulli's RA-read-before-RT-write) and `mulPtr(ImmWord)` when imm fits int16 |
   | 19 | `plxv` / `pstxv` ✅ DONE (commits `d67b3db3e76e` load-side, `5309082409c0` store-side; POWER10) | `loadUnalignedSimd128(Address)` / `storeUnalignedSimd128(Address)` non-zero-offset path — was `movePtr scratch + lxvx(dest, base, scratch)` (P9: 2 insns + GPR scratch; P8: same plus `xxpermdi` byteswap) | **1 prefixed insn, no scratch** when offset fits 34-bit signed. `as_pstxv` emitter + sim decoder added; encoding verified against `gcc -mcpu=power10 -c` + objdump on the power10 box. Real-P9 + real-P10 + sim FORCE_POWER10 verified. |
   | 20 | `subfic`-into-dest ✅ DONE (commit `e44f6c0ff1b5`; POWER7+) | `rotateRight(Register count, Register input, Register dest)` and `rotateRight64(Register, …)` — was `subfic(scratch, count, 32) + rlwnm(dest, input, scratch, 0, 31)` (1 GPR scratch) | **same insn count, drops 1 GPR scratch** when `dest != input` (the common case). dest==input falls back to the original scratch path. Alias-screened against `LIRGeneratorPPC64::lowerForALU` (`useRegisterAtStart(lhs)+useRegisterOrConstantAtStart(rhs)+define()`). Real-P9 dbgopt jit-test + ion + basic + wasm/large-memory + wasm/memory + wasm/spec/spec/address PASSED ALL. |
   | 21 | `vspltisb` + dual-path ✅ DONE (commit `5733c96fecb8`; POWER7+) | `swizzleInt8x16` was 12 insns + GPR scratch + 1 red-zone slot on POWER9: `movePtr(0x10101010) + splatX4` for `splat(16)`, `vcmpgtub`, RedZoneStash mask, `movePtr(0x0F0F0F0F) + splatX4` for `splat(15)`, `vsububs`, `vperm`, RedZoneRestore, `xxland` | Reformulated `rhs<16` as `!(rhs>15)`; both splats now `vspltisb 15` (1 insn each, no GPR scratch). Two paths: **dest != rhs (7 insns, no red-zone, no GPR scratch — wasm baseline's `swizzleInt8x16(rsd, rs, rsd)` hits this)**; **dest == rhs (9 insns, 1 red-zone slot, no GPR scratch)**. Re-`vspltisb` rather than stashing splat(15) — cheaper than redzone round-trip. Verified on real P9: default + `MOZ_PPC64_FORCE_POWER8=1` both 13715 PASS / 0 FAIL. |
   | 22 | `vcmpequd.` + `mfocrf` + CR6.LT extract ✅ DONE (commit `b60d47986c03`; POWER8+) — further collapsed to `setbcr` on POWER10 (commit `c255c94186cf`) | `anyTrueSimd128` was `mfvsrd + mfvsrld + or_ + subfic + subfe + neg` (6 insns + GPR scratch + 2 long-latency FPR↔GPR transfers; POWER8 needed an extra xxpermdi through ScratchSimd128 because mfvsrld is POWER9-only) | **POWER8/9: 5 insns flat** (`ZeroSimd128 + vcmpequd. + mfocrf + rlwinm SH=25 + xori`); **POWER10: 3 insns** (`ZeroSimd128 + vcmpequd. + setbcr dest, LT, cr6` — setbcr materialises `!CR6.LT` directly, replacing the mfocrf/rlwinm/xori extract-and-flip). Real-P9 + real-P10 + sim full matrix verified. |
   | 23 | `xsmaxjdp` + isel branchless clamp ✅ DONE (commit `2d4ff1cf8c68`; POWER9 fast path) | `clampDoubleToUint8` had two mispredictable FP-compare branches (`≤0/NaN → 0` and `≥255 → 255`) on the hot Uint8ClampedArray store path | **POWER9 path: 7 insns, no branches.** `zeroDouble fpscratch; xsmaxjdp fpscratch, input, fpscratch (max(input,0); NaN→0 via P9 Java-NaN-as-less semantic ISA v3.0B §7.6.1.7); fctid fpscratch, fpscratch; mfvsrd output, fpscratch; li max255, 255; cmpdi output, 255; isel output, max255, output, GT`. fctid saturates out-of-int64 to INT64_MAX which the upper clamp catches. POWER8 fallback unchanged (xsmaxjdp unavailable; fctid maps NaN to INT64_MAX → would clamp to 255 not 0, so keep NaN-filtering branches). Real-P9 + sim full matrix verified (jit-test default + FORCE_POWER8 + sim FORCE_POWER{9,10,8}, jstests default + FORCE_POWER8). |
   | 24-27 | drop dead `mr`/`movePtr` before `stXcx.` ✅ DONE (commit `aad9b6e8e3f7`; POWER7+) | `CompareExchange` 4-byte path, `CompareExchange64`, `AtomicExchange` 4-byte path, `AtomicExchange64` — each had `xs_mr/movePtr scratch, value; stXcx scratch, ...` | Per Power ISA v3.0B §3.3.16 `stXcx.` reads RS without modifying it, so the move-to-scratch was dead. Replaced with `stXcx value, ...` directly. **1 insn saved per atomic-loop iteration in each helper, plus drops the `scratch2` GPR acquire entirely** (only used at the move site). Real-P9 + sim full matrix verified. |
   | 28 | orphaned helper removal ✅ DONE (commit `aad9b6e8e3f7`) | `MacroAssemblerPPC64Compat::convertUInt64ToDouble(Register, FloatRegister)` — single-Register Compat-class form with the old branched signed-split path; orphaned by commit `ddee1e276088` (which collapsed the public 3-arg API to `mtvsrd + fcfidu`) | Deleted entirely. Zero callers anywhere in tree. Direct demonstration of the "Refactoring hygiene — remove orphaned helpers in the same commit" rule (this would have been caught at the time of `ddee1e276088`). |
   | 29 | `plfd` / `plfs` for general memory FP loads ✅ DONE (commit `d67b3db3e76e`; POWER10) | `loadDouble(Address)` / `loadFloat32(Address)` when `offset` doesn't fit 16-bit signed — was `movePtr scratch + lfdx/lfsx` (2 insns + GPR scratch) | **1 prefixed insn, no scratch** when offset fits 34-bit signed. Real-P9 + real-P10 + sim FORCE_POWER10 verified. |
   | 30 | `pld` for general 64-bit memory load ✅ DONE (commit `d67b3db3e76e`; POWER10) | `loadPtr(Address)` when offset doesn't fit DS-form (16-bit signed, 4-byte aligned) — was `movePtr scratch + ldx` (2 insns + GPR scratch). Same shape for `load64(Address)`. | **1 prefixed insn, no scratch** when offset fits 34-bit signed. Real-P9 + real-P10 + sim FORCE_POWER10 verified. |
   | 31 | P10 prefixed-store emitters + plumbing ✅ DONE (commit `5309082409c0`; POWER10) | `storeDouble(Address)` / `storeFloat32(Address)` / `storePtr(Address)` / `storeUnalignedSimd128(Address)` when offset doesn't fit DS-form — was `movePtr scratch + stXx` | **1 prefixed insn each, no scratch** via new `as_pstd`/`as_pstxv`/`as_pstfd`/`as_pstfs` emitters (8LS Type=0 / MLS Type=2 prefix; suffix opcodes 61/27/54/52 — empirically verified against `gcc -mcpu=power10 -c` + objdump on the power10 box). Sim decoders added in `decodePrefixed`. Real-P9 + real-P10 + sim FORCE_POWER10 verified. |
   | 32 | drop orphaned `xs_mr` after #24/#26 atomic refactor ✅ VERIFIED — NO ACTION | After #24-#27 shipped, `git grep '\bxs_mr\b' js/src/jit/ppc64/` returned 13 callers across 5 files. `xs_mr` remains the standard "move register" macro and is still used by `mov(Register,Register)`, `addPtr`/`subPtr`/`or32`/`xor32` dest-aliases-src patterns, and the assembler itself. No cleanup needed. |

   **Notes on item #1 (`vinsertb`/`vinserth`, shipped):** re-introduces what `66fa9e6625` removed earlier. That removal was correct AT THE TIME — it predated the VR-namespace migration when Simd128 lived in VSR0-31; the V-form VRT field would have addressed the wrong physical register. Post-migration the encoding mismatch is gone. First sim-decoder pass had the byte-pair order flipped for `vinserth`; caught by running the same wasm test on real P9 silicon (rather than only the sim) and observing the byte-level mismatch. Verified across 10 sweeps (real P9 jit-test/jstests with default + `FORCE_POWER8=1`; sim jit-test/jstests with `FORCE_POWER9/10/8=1`).

   **Notes on item #2 (`vspltb`/`vsplth`, shipped):** new path is `as_mtvsrd(dest, src); as_vsplt{b,h}(dest, dest, UIM)` with `dest` aliasing as both source and destination — `vspltb`/`vsplth` tolerate `VRT == VRB`. No extra scratch register, so callers that already hold a `ScratchSimd128Scope` (`extAddPairwise*`, var-shift narrow) no longer see a nested-acquire collision. Side effect: source GPR is no longer touched; the `DEF_VAR_SHIFT_NARROW` and `DEF_EXT_ADD_PAIRWISE` callers' pre-call copies (`xs_mr(rhsCopy, rhs)`, double `movePtr(ImmWord(0x01), tmp)`) became dead and are removed in commit `1ec3732ab1b6` — saves 1 insn per dynamic execution of any of the 6 `i8/i16` var-shift helpers and the 4 i8/i16 extAddPairwise helpers. **Sim trap surfaced**: existing `vspltb/vsplth/vspltw` decoders read `uimm` as an LE byte index, but the ISA defines UIM in BE numbering (BE byte i = LE byte 15-i). Latent because no JIT consumer existed before this commit; refactor exposed it. Fix: invert to `15-uimm`/`7-uimm`/`3-uimm` (commit `68b88c991eb1`), all three for symmetry even though `vspltw` still has no consumer.

   **Notes on item #3 (`vextractub`/`vextractuh`, shipped):** new path is `as_vextract{ub,uh}(v0, src, BE_idx); as_mfvsrd(dest, v0)` (+ `extsb`/`extsh` for the signed forms). `vextract{ub,uh}` lands the extracted byte/halfword at BE byte 7 of VRT and zeroes the rest, so `mfvsrd` reads it directly as the low byte/halfword of the GPR with implicit zero-extension — the previous `srdi` and `rldicl` masks both go away. `ScratchSimd128Reg` is non-allocatable, so callers can use it directly (matches the existing P8 pattern in `ExtractLaneToGPR` for the dword-swap case). BE_idx mapping: i8 lane L → UIM=15-L; i16 lane L → UIM=14-2L. Both verified empirically with inline-asm probes on real P9 silicon (`/tmp/probe_vextract*.c`) before the sim decoder went in. Verified across 10 sweeps (same matrix as item #1).

   **Notes on item #4 (`vextractuw` / `vextractd`, evaluated and rejected):** the sibling word/doubleword extracts could in principle replace `extractLane{Int32x4,Int64x2}`, but the win that vextract{ub,uh} got — collapsing `mfvsrd + srdi + mask` to `vextract + mfvsrd` — doesn't apply at 32 bits or 64 bits:
   - i32x4 lane=2 (the boundary case) is already 1 insn (`mfvsrd dest, src` reads BE bytes 0..7 = high doubleword = wasm lanes 2..3 with lane 2 in low 32). vextractuw + mfvsrd would always be 2 insns; net regression on the best lane.
   - i32x4 lane=0 (P9) is 1 insn (`mfvsrld`); same regression argument.
   - i32x4 lane=1/3 (the only worst case) is 2 insns (`mfvsr[ld] + srdi 32`); same count as vextractuw + mfvsrd, no win.
   - i64x2 is always 1 insn (`mfvsrd` for lane 1, `mfvsrld` for lane 0 on P9, `xxpermdi + mfvsrd` 2 insns on P8). vextractd would always be 2 insns. Net regression on P9, same on P8.

   Don't add. If a future ISA-level sibling appears that does fuse the extract+move (something like a hypothetical `mfvsrd-from-immediate-word`), revisit.

   **Notes on item #5 (`xvcvdpsp + xxextractuw`, shipped):** the wasm `f32x4.demote_f64x2_zero` lowering used 7 insns on P9 (per-lane `xscvdpsp` + xxlor save + zero + 2× xxinsertw, plus an input-swap `xxpermdi`) and ~12 on P8 (the same shape but combining via GPR or-shift). New unified path uses `xvcvdpsp` (vector form, POWER7+) which converts both doubles in one shot and replicates each result into its dword (BE words `[s(dw0), s(dw0), s(dw1), s(dw1)]` per ISA v3.0B §7.6.1). Then `xxinsertw` picks up `s(input.dw_BE[0])` from the source's word 1 (where the replication put it) and writes it to `dest` BE word 2. `xxextractuw` rotates the same data so word 1 now holds `s(input.dw_BE[1])`, and a second `xxinsertw` lands it at `dest` BE word 3. Single `ScratchSimd128Scope`, no GPR scratch, no `ScratchDoubleScope`. dest==src aliasing safe (xvcvdpsp consumes src before dest is zeroed). **Two latent sim decoders surfaced**: `xvcvdpsp` (XO=393) had no decoder at all and would `MOZ_CRASH` with SIGSEGV; `xxextractuw` (XO=165) was incorrectly merged with `xxspltw` (XO=164) under a "case 164: case 165:" block that misread the TX bit position. Both fixed in commit `dd9ba7770e6b`. Verified across 10 sweeps (same matrix as item #1).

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

### Investigated and closed

- **`Overflow` condition POWER9 vs POWER8 OV/OV32.** Originally flagged as a divergence (`mcrxrx` places OV32 at GT vs POWER8 fallback placing OV at GT). Empirical sweep on POWER9 silicon shows `mulldo` always sets OV32 = OV (`mulldo` has no separate "32-bit subset" semantics on the implementations tested), so `branchMulPtr` — the only `ma_b(Overflow,...)` caller in the JIT — gets the right answer on both micro-arches. The OV-vs-OV32 divergence does manifest for `addo`/`subfo`, but those never reach the XER OV path: `branchAddPtr`/`branchSubPtr` Overflow case uses manual sign-overflow XOR detection. No exposure on real hardware, no fix needed there. **Sim follow-up (2026-04-29, commit `f9405dadae93`):** the simulator's `setXEROV()` only wrote OV, leaving OV32 cleared. Real HW sets both for `mulldo`; the sim diverged. Surfaced as `wasm/regress/bug1836708.js` SIGABRT — BigInt fast-path mul (`branchMulPtr` Overflow) silently wrapped on the sim because `mcrxrx` read OV32=0 and the failure path never branched. Fix: mirror OV→OV32 in `setXEROV()`. The original audit's claim about real silicon is unchanged; the sim now matches.

- **`MacroAssembler::jump(Label*)` displacement vs constant-pool flush — FIXED 2026-04-28** (commits `d6248beadc3a` for `jump`, `366dffd353ec` for `call` + `ma_b` audit follow-up). Bound-short branch helpers computed `int32_t offset = label->offset() - currentOffset()` *before* `as_b()` / `as_bc()`. The first writeInst could trigger a pending pool flush that emitted a guard branch + 12 bytes of pool data, advancing the buffer by 16 bytes. The actual `b`/`bc` then landed 16 bytes past the intended source with the pre-flush displacement, so it overshot its target by 16 bytes — directly into the rldimi of the next 5-insn imm-construction stanza. Subsequent loop iterations entered the stanza mid-way, leaving the destination register's low half stale (e.g. `INT32_MIN+1` from a recent `MAssertRange` constant-compare against `0x80000001`), and the `lwa` faulted on `0x100000000 | <staleLow>`. Fix: enter the no-pool window first, recompute displacement against the (now stable) `currentOffset`, then emit. Audit pass found two sibling sites (`call` and `ma_b`) and they got the same fix.

- **Cross-cutting lesson — displacement capture must be inside the same flush-quiet window as the emit.** Whenever a per-arch backend has a buffer that auto-flushes constant pools on `writeInst`, any code that (a) reads `currentOffset()` to compute a relative displacement and (b) calls a write helper that may trigger a flush before the actual instruction lands, has the same off-by-poolSize hazard. Audit checklist for similar patterns: every callsite of `as_b(int32_t)`, `as_bc(int16_t, ...)`, and any `as_*` that takes a pre-computed PC-relative offset, in any backend whose buffer is `IonAssemblerBufferWithConstantPools`. Note that opening the `enterNoPool` window *itself* may flush the pool — you must read `currentOffset()` *after* `enterNoPool`, never before. Same shape of bug surfaced once before (`f46c237eaf60`, wasm callable epilogue PoppedFP window).

- **`emitLoad64Stanza` 32-byte in-place patch overflow under simulated OOM — FIXED 2026-04-28** (commit `a3ecac304fcb`). The helper emitted 8 NOP placeholders inside `enterNoPool/leaveNoPool`, then patched all 32 bytes in place via `WriteLoad64Instructions`. Under `oomTest({keepFailing: true})`, partway through the 8 writeInst calls the buffer's `reserve()` would fail and `m_oom` got set, but the in-place patch still wrote 32 bytes — including bytes past the buffer's actual `mCapacity`, into the next heap chunk's header. Symptom surfaced later as `double free or corruption (!prev)` at `~AssemblerBuffer → ~Vector<uint8_t> → _int_free_merge_chunk` on the bail-out path. Fix: skip `WriteLoad64Instructions` when `m_buffer.oom()` is set. **Cross-cutting lesson:** any helper that lays down placeholders and then patches them in place must check `m_buffer.oom()` after the placeholder loop — if any placeholder failed to reserve, the in-place patch will overflow.

- **Compare-exchange-fail-path reservation leak (was PR-Review MED) — AUDITED 2026-04-28, no action.** PPC64's larx/stcx CAS branches out on the `cmp NotEqual` path without clearing the reservation. ARM64's ldxr/stxr CAS in `js/src/jit/arm64/MacroAssembler-arm64.cpp` line 2755 follows the **same pattern** (`b.ne done` on FAIL without `Clrex` or a fake `stxr`), and ARM64 is the mature reference backend. Per LL/SC ISA semantics, an unmatched `lr`/`larx` is benign — the next `lr`/`larx` on the same hardware thread, a context switch, or any reservation-granule invalidation clears it. The three previously-evaluated workarounds (extra `stcx.`, fake-failing `stcx.`, explicit barrier) all pessimise the much-more-common SUCCESS path to address a non-issue.

- **`EmitCallIC` uses `R2.scratchReg()`** — **AUDITED 2026-04-28, no action.** PPC64's `EmitCallIC` in `js/src/jit/ppc64/SharedICHelpers-ppc64.h:38` is identical in shape to the LOONG64, RISCV64, and MIPS-shared versions — same comment ("R2 won't be active when we call ICs, so we can use it as scratch"), same `R2.scratchReg()` use, same call shape. Documented IC ABI: at the moment EmitCallIC fires, the JS Value `R2` is dead. Idiomatic and shared across the LL/SC-style backends.

- **Misc cmp/branch/shift audit list (was PR-Review LOW) — AUDITED 2026-04-28, no action.**
  - `cmp8Set`/`cmp16Set` Eq/NEq style: signed sign-extension on both sides preserves equality semantics; the unsigned-condition branch already takes the zero-extend path.
  - `branchTruncateFloat32/DoubleMaybeModUint32` fallible behaviour: `fctidz` saturation triggers the `fail` label on overflow, where the caller falls back to a slow `JS::ToInt32` ABI call that handles all values correctly. Same shape as LOONG64.
  - `mulHighUnsigned32`: PPC64 ends with `extsw` (sign-extend) where ARM64/RISCV64/x64 use a logical shift right (zero-extend). Matches the documented PPC64 convention "32-bit ops produce canonical sign-extended int32 in a 64-bit register" (see `feedback_compareExchange_sign_extend.md`). All current callers (`udiv32ByConstant`, `umod32ByConstant`) immediately do `rshift32` and use only the low 32 bits, so the divergence has no observable effect.
  - `lshiftPtr`/`rshiftPtr`: 64-bit shifts via `sld`/`srd`. Power ISA defines these to read shift count from low 6 bits and produce 0 when bit 57 of the shift register is set, so out-of-range shifts are correctly handled in hardware. No explicit mask or extension needed.

- **POWER10 single-insn bitmask collapse — DONE.** All four lane widths share a uniform shape: `HasPOWER10()` → `vextract{b,h,w,d}m` (1 insn); else `loadConstantSimd128 + vbpermq + mfvsrd` (4 insns). Commits `716afb91fe80` (i8x16, also lands emitters + sim decoder), `974f3869c98c` (i16x8), `0e30e4638855` (i32x4), `3565bc8d34cb` (i64x2 P10 gate), `bd1088a41f99` (i64x2 fallback migration to vbpermq). Validated under `obj-sim-ppc64 MOZ_PPC64_FORCE_POWER10=1` and on real POWER9 silicon (fallback path). Sim vbpermq regression fix: commit `69466410cce4`.

- **Patchable load64 stanza LR-clobber removal — DONE on POWER9+** via `addpcis` instead of POWER10 `pld`. `addpcis + ld + b` (3 dynamic insns, 2 dynamic loads) on P9+ wins over both the original P8 `mflr/bcl/mflr/mtlr/ld/b` (6 insns + LR clobber + RAS thrash) AND the originally-planned P10 `pld + .quad` shrink. P9 addpcis is preferred over P10 pld because:
  - **Broader applicability:** P9+ vs P10+. Every PPC64 box gets the win.
  - **No 64-byte boundary rule:** `pld`'s prefix-suffix-must-stay-in-the-same-64-byte-block rule (ISA 3.1 §1.6.4) interacts badly with the JitCode allocator's 16-byte alignment.
  - **Same in-memory size:** keeping the 8-slot footprint avoids the `kNoPoolPatchableBranchInsns = kNoPoolLoad64StanzaInsns + 2` interlock problem.
  - **Same LR-clobber elimination:** addpcis is a pure ALU op — no LR mutation, no RAS push.

  Stanza shapes (both share `.quad` at slots [6..7] so `ExtractLoad64Value` / `UpdateLoad64Value` are byte-identical):
  - **POWER9+:** `addpcis rD,0; ld rD,20(rD); b .+24; nop; nop; nop; .quad`
  - **POWER8 fallback:** `mflr r0; bcl; mflr rD; mtlr r0; ld rD,16(rD); b; .quad`

  Distinguished at patch time by `inst[0]`'s major opcode (31 = mfspr/P8 vs 19 = addpcis/P9+). Verified on POWER9 silicon: wasm jit-test 6177/6177 PASS on default and on `MOZ_PPC64_FORCE_POWER8=1`.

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
- **`--enable-linker=lld`** — gold is unsupported on ppc64le (historically buggy); BFD works but is materially slower. lld is the practical default.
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
