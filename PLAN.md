# PPC64 JIT Port Plan for Firefox 151+

## Context

- **Current Firefox:** 151.0a1 at `/Users/tle/Work/firefox`
- **Old PPC64 fork:** Firefox 86.0a1 (Nov 2021, by @classilla / @chmeeedalf) at `/Users/tle/Work/gecko-dev`, commit `269883e420`
- **Old fork:** 21 files, ~20,849 lines in `js/src/jit/ppc64/` -- NO build system integration, NO WASM, NO simulator
- **Target:** PPC64 little-endian, ELFv2 ABI, POWER9+ (ISA v3.0B)
- **Reference backend:** LoongArch64 (LA64) -- 20 files, ~24,796 lines. Added post-FF86, 64-bit RISC with link register, closest architectural match.
- **Remote test machine:** `tle@192.168.1.247` (ppc64le)

## Current Goals (2026-04-09)

**Goal 1: Bug-free SpiderMonkey with GCC (primary)**
- Compiler: GCC 16.0.1 (system default on Fedora 44)
- Build: `obj-sm-release` (release, `-O2`, GCC, clang for Rust)
- Target: 0 jit-test failures, 0 jstest regressions
- **Current: 14 deterministic failures** (down from 132), plus 1 intermittent
- Remaining bugs (2 root causes):
  1. **JIT code crash under heavy code churn / concurrency** (14 deterministic + 1 intermittent):
     - conversion.js (7), conversions.wast.js (5), waitAsync*.js (2), testFloat32-correctness (1, intermittent ~1-in-5)
     - **Root cause: non-atomic 5-instruction load64 patching.** PPC64 encodes 64-bit addresses via `lis+ori+rldicr+oris+ori` (5 instructions). `PatchDataWithValueCheck`/`UpdateLoad64Value` modifies 4 instruction words non-atomically. If another thread/core executes the sequence mid-patch, it sees mixed old+new values → garbage address → SIGSEGV.
     - **ARM64 doesn't have this** — uses literal pools (single atomic 64-bit data write). All other RISC backends (LA64, MIPS64, RV64) have the same latent non-atomic patching pattern.
     - GDB confirms: r11 at crash doesn't match the encoded instructions (partially-applied patch).
     - Patching happens in RX code after `linker.newCode()`: `CodeGenerator.cpp:17744`, `IonCacheIRCompiler.cpp`.
     - waitAsync.js: Ion compiles `timeout()` loop while async timer fires. Passes `--no-ion`.
     - conversion.js: code region reuse after ~200+ compilations. Passes with `gc()`.
     - **Additional finding:** GDB shows r11 at crash always has bit 47 set (e.g., `0xFFFFF734xxxx` vs expected `0x7FFFF734xxxx`). The corruption is systematic, not random — suggests a codegen bug where the `lis r11, 0` that starts the load64 sequence is skipped via a branch, leaving r11 with a stale JSValue tag from a prior `srdi r11, r5, 47`.
     - **Fix options:** (a) switch to literal pool approach like ARM64, (b) ensure stop-the-world during patching, (c) investigate the specific codegen path that skips the lis instruction, (d) use a different scratch register for the load64 that doesn't conflict with tag extraction.
     - Filed upstream for expert input on the right architectural fix.
  2. **Bug 2** — debug-only bailout loop (lower priority, separate issue)

**Goal 2: Clang support (secondary)**
- Compiler: clang 22.1.1
- Blocked by: NSS `ppc-gcm.s` assembly uses GAS-style semicolons rejected by clang's integrated assembler
- Approach: fix after GCC path is clean

**Goal 3: Full Firefox build (tertiary)**
- Status: builds successfully with GCC + lld linker
- Binary at `obj-ff-ppc64/dist/bin/firefox`
- Additional build fixes needed: glslopt C11 threads patch ([Bug 2030493](https://bugzilla.mozilla.org/show_bug.cgi?id=2030493))

**Test machine:** `tle@192.168.1.247` — Fedora 44, ppc64le, 32 cores, 64GB RAM, GCC 16.0.1, clang 22.1.1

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
- r0=Scratch, r1=SP, r2=TOC, r3=ReturnReg, r11=ThirdScratch, r12=SecondScratch, r13=TLS, r20=BaselineFrameReg, r24=HeapReg(Wasm), r31=FP(Wasm)
- f0=ScratchDoubleReg, f1=ReturnDoubleReg
- 8 GPR args (r3-r10), 13 FPR args (f1-f13)
- 64-bit immediates via 5-instruction sequence (lis+ori+rldicr+oris+ori)
- Branches via trap word placeholders, resolved to short or long (load-to-CTR + bctr)
- POWER9 instructions: cnttzd, cnttzw, xxbrd, mtvsrd/mfvsrd
- No SIMD (AltiVec/VSX stubs crash with MOZ_CRASH in old fork)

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
- **SIMD (DEFINED_ON x86_shared, arm64 only)**: Can be skipped entirely unless PPC64 VSX is desired

## Phase 3: Flesh Out Implementations

Now that all stub files exist and shared headers are wired, the next step is to flesh out
the MOZ_CRASH stubs with real implementations. Priority order:

| File | Est. Lines | Approach | Status |
|------|------:|---------|--------|
| `Assembler-ppc64.h/cpp` | 3,525 | PPC opcode encoding from old fork + new instruction encodings | **Done** (1,693 + 1,832 lines, 8 commits) |
| `MacroAssembler-ppc64.h` | ~1,100 | Helper methods from old fork, updated signatures | **Stubs done** (695 lines, all MOZ_CRASH) |
| `MacroAssembler-ppc64-inl.h` | ~2,666 | Inline methods: old fork + ~50-100 new PER_ARCH methods | **Done** (all non-wasm, 649f841) |
| `MacroAssembler-ppc64.cpp` | ~1,723 | Largest file. Old fork + new PER_SHARED_ARCH methods | **Done** (all non-wasm, 649f841) |
| `CodeGenerator-ppc64.cpp` | ~1,873 | Warp-era visit methods, modeled on LA64 | **Done** (~70 non-wasm visitors, 649f841) |
| `Lowering-ppc64.cpp` | ~450 | New LIR opcodes for Warp, GC, etc. | **Done** (all helpers + visitors, 649f841) |
| `Trampoline-ppc64.cpp` | ~500 | Shared Trampoline.cpp extracted common logic | **Stubs done** (56 lines, all MOZ_CRASH) |
| `MoveEmitter-ppc64.cpp` | ~200 | Highly reusable from old fork | Pending |
| `SharedICHelpers-ppc64.h/-inl.h` | ~170 | Reusable from old fork | Pending |
| `AtomicOperations-ppc64.h` | ~200 | GCC builtins (new file needed) | Pending |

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

#### Test Results (non-wasm jit-tests)

**Full suite run with --timeout 300 (600 for known-slow tests).**

**PASS ALL directories:** atomics, auto-regress, cacheir, warp, baseline, wasm, sharedbuf, profiler, inlining, generators, asm.js, arguments, closures, class, collections, environments, parser, errors, dataview, bigint, arrays, fields, for-of, arrow-functions, async, decorators, saved-stacks, self-hosting, xdr, watchtower, fuses, heap-analysis, jaeger, latin1, pic, resist-fingerprinting, self-test, v8-v5, constant-compare, coverage, truthiness, explicit-resource-management, optional-chain, strings, structured-clone, symbol, function, proxy, realms, promise, modules, Date, JSON, Set, ctypes, js_microtask, ion (all 1055), basic (1458 pass, 1 intermittent), gc (all pass at 600s except 2 OOM crashes), debug (all pass at 600s except pre-existing timeout), and all 152 top-level .js files.

**jit-test results — GCC release build (`obj-sm-release`, 2026-04-09):**

| Category | Variants | Tests | Notes |
|----------|----------|-------|-------|
| Bug 4 (OOB trap) | 66 | passive-segs-*(21), memory_fill/copy/copy64(15), table_copy/copy64(10), memory-discard(4), conversion(7), conversions.wast(5), bug1762899(1) | **PRIMARY BLOCKER.** First OOB trap corrupts state; subsequent traps don't fire. All optimized builds. |
| testFloat32 | 1 | ion/testFloat32-correctness.js | Wrong result |
| atomics/waitAsync | 2 | waitAsync.js, waitAsync-delete-sab.js | SIGSEGV (exit code -11) |
| **Total** | **132** | **15 unique tests** | |

**jit-test results — GCC debug+opt build (`obj-sm-dbgopt`, 2026-04-09):**

| Category | Variants | Tests | Notes |
|----------|----------|-------|-------|
| Bug 4 (OOB trap) | 58 | Same as release | Same root cause |
| Bug 2 (bailout loop) | 1 | compare-select-i32-i64.js | Debug-only, intermittent |
| check-string-fasta | 2 | sunspider/check-string-fasta.js | Debug-only, intermittent |
| modules/bug1670236 | 1 | modules/bug1670236.js | Debug-only |
| testFloat32 | 1 | ion/testFloat32-correctness.js | Same as release |
| atomics/waitAsync | 1 | waitAsync.js | Same as release |
| **Total** | **64** | **17 unique tests** | |

**jstest results (debug+opt):** PASS except pre-existing non-PPC64 regressions (JSPI feature flag, Intl locale data, RegExp unicode data).

**Previously fixed:**

| Bug | Fix |
|-----|-----|
| Bug 1 (wrong-this) | **FIXED** (`fe328a59bd2c` CallTempReg4 r5→r8) |
| Bug 3 (atomics sub-word) | **FIXED** (ICStubReg/ICTailCallReg callee-saved) |
| Bug 9 (heap corruption) | **FIXED** (secondary to Bug 1) |

---

### Known Bugs (Open)

#### Bug 2: Ion bailout loop with off-thread compilation [PARTIALLY FIXED]

**Status:** visitAddI/SubI `extsw` fix applied (`4f34e6f4f78a`), FlushExecutionContext `isync` fix applied (`bcc1afea5889`). Fixes sunspider/check-access-binary-trees.js. Remaining failures in wasm tests (compare-select-i32-i64.js, conversion.js, conversions.wast.js, bug1762899.js) are all the same bailout loop pattern.

**Symptom:** Ion compiles with `MBail` nodes (empty IC data from fallback stubs with entered-count=0), bails out ~10 times, recompiles with higher warmup, eventually crashes at a garbage PC (jump to corrupted function pointer via `mtctr r12; bctrl`).

**Key findings:**
- All pass with `--ion-offthread-compile=off` (on-thread compilation works)
- All pass with `--no-ion`, `--ion-eager`, `--baseline-eager`
- Only crashes with default warmup + off-thread compilation
- IONFLAGS=bailouts shows: `MIR: Bail [23], LIR: bail [17]` at `JumpTarget` bytecode, 10× repeated
- IONFLAGS=scripts shows: script recompiled 3× with increasing warmup (2062→3350→5177)
- Crash is SIGSEGV at garbage PC after the 10th bailout, during re-execution of baseline code
- The visitAddI/SubI `extsw` fix was correct (upper 32 bits were dirty) but didn't fix this specific crash
- FlushExecutionContext `isync` fix was correct (PPC64 was incorrectly no-op) but also didn't fix this

**Further investigation (2026-04-08):**
- Added `FlushExecutionContext` with `isync` and `membarrier(MEMBARRIER_CMD_PRIVATE_EXPEDITED_SYNC_CORE)` → didn't fix
- Added `sync+isync` in FlushExecutionContext → didn't fix
- Verified `__ATOMIC_SEQ_CST` GCC builtins generate correct `sync`/`isync` on PPC64 → atomics are correct
- PPC64 uses "feeling-lucky" GCC builtins for AtomicOperations (no JIT-generated stubs) → correct
- Generated `AtomicOperationsGenerated.h` is EMPTY for PPC64 → falls through to builtins correctly
- Standalone runs ALWAYS pass (even with --wasm-compiler=optimizing etc.)
- Only fails under harness parallel execution (5-8 of ~10 variants, varies between runs)
- `--no-threads` fixes compare-select but conversion.js with `-P wasm_lazy_tiering` still intermittent

**CORRECTION (2026-04-09 evening):** The earlier claim "ALL remaining wasm failures are DEBUG-BUILD-ONLY" was WRONG.
- The `obj-sm` build (debug, `-O0`) had **wasm disabled at runtime** (WebAssembly = undefined). Tests were silently skipped, not passing.
- The ~60 wasm bulk memory failures (Bug 4) reproduce in ALL optimized builds: release, debug+opt, and `-O1`. They are PPC64-specific.
- The 4 bailout-loop tests (compare-select, conversion, conversions.wast, bug1762899) remain debug-only intermittent failures.

**Still valid findings:**
- ICache flush verified correct: `FlushICache` does `dcbst+sync+icbi+isync`; `FlushExecutionContext` does `isync` (local) or `membarrier` (all threads).
- The bailout crash IS debug-only for the original 4 tests (they pass in release).

**Tests affected (debug only, bailout loop):** compare-select-i32-i64.js, conversion.js, conversions.wast.js, bug1762899.js

#### Bug 4: Wasm bulk memory OOB trap corrupts state on PPC64 [FOUND 2026-04-09] — [Bug 2030490](https://bugzilla.mozilla.org/show_bug.cgi?id=2030490)

**Status:** FIXED (`6bc67a94b9b9`). 116 of 132 failures resolved. Remaining 16 are separate bugs.

**ROOT CAUSE (confirmed 2026-04-09):** Wasm i32 values passed to C++ builtins via 64-bit registers have **garbage in the upper 32 bits** on PPC64. Unlike x86-64/ARM64/LA64 where 32-bit ops automatically zero-extend to 64 bits, PPC64 does NOT zero-extend. When the C++ code does `uint64_t(dstOffset)` on a `uint32_t` parameter, it's a no-op because the value is already in a 64-bit register — the garbage upper bits are preserved.

Example: `table.copy` with `dst=0xFFFFFFFE` (wasm i32). The register holds `0xFFFFFFFFFFFFFFFE` (sign-extended). C++ bounds check: `uint64_t(0xFFFFFFFFFFFFFFFE) + 2 = 0` (overflow). `0 > 30` = false → bounds check passes → SIGSEGV or silent OOB write.

**Applies to ALL wasm builtin calls** that pass i32 args: `table.copy`, `memory.fill`, `memory.copy`, `table.init`, `memory.init`, `memory.discard`, etc.

**Fix location:** Either:
1. Wasm builtin thunk (`GenerateBuiltinThunk` in `WasmStubs.cpp`) — zero-extend all `MIRType::Int32` register args on PPC64 before calling C++
2. Wasm baseline/ion arg setup — zero-extend i32 values when placing them in arg registers

**IMPORTANT CORRECTION (2026-04-09 evening):** The earlier analysis attributing this to `MOZ_ASSERT`/pending exception leak was WRONG. The bug reproduces in release builds (no `MOZ_ASSERT`), and was previously missed because the `obj-sm` (debug, `-O0`) build had **wasm disabled at runtime** — tests were silently skipped, not passing.

**Reproduction (pure JS, no harness, release build):**
```js
// First OOB trap — works correctly
let mod1 = new WebAssembly.Instance(new WebAssembly.Module(wasmTextToBinary(`
  (module (memory 1 1)
    (func (export "test") (memory.fill (i32.const 65280) (i32.const 85) (i32.const 257))))
`)));
try { mod1.exports.test(); } catch(e) { print("trap1: " + e); }
// OK: "trap1: RuntimeError: index out of bounds"

// Second OOB trap — FAILS, no exception thrown
let mod2 = new WebAssembly.Instance(new WebAssembly.Module(wasmTextToBinary(`
  (module (memory 1 1)
    (func (export "test") (memory.fill (i32.const 4294967040) (i32.const 85) (i32.const 257))))
`)));
try { mod2.exports.test(); print("BUG"); } catch(e) { print("trap2: " + e); }
// PRINTS "BUG" — no trap fires
```

**Key findings:**
1. The first `memory.fill` OOB trap fires correctly and is caught as `RuntimeError`.
2. Any subsequent `memory.fill` OOB call (even in a completely new module instance) silently succeeds — no trap, no exception.
3. This reproduces at `-O1`, `-O2`, debug+opt, and release. Only `-O0` (no wasm) was untested.
4. Both `--wasm-compiler=baseline` and `--wasm-compiler=optimizing` are affected.
5. Standalone single-trap tests ALWAYS pass — the bug requires a prior OOB trap in the same process.

**Code path analysis:**
- `memory.fill` calls `Instance::memFill_m32` → `WasmMemoryFill` (C++)
- `MemoryBoundsCheck` detects OOB, `ReportTrapError` is called, function returns -1
- JIT-generated wasm code checks r3 via `branchTest32(NotSigned, ReturnReg, ReturnReg, &noTrap)` — if negative (bit 31 set), falls through to trap exit
- C++ disassembly of `memFill_m32` at -O2 is correct: bounds check before memset, returns -1 on failure, 0 on success
- The bug is in how the first OOB trap + exception propagation leaves stale state that causes the second `FailOnNegI32` check or `ReportTrapError` to malfunction

**Likely root cause:** The first `ReportTrapError` sets a pending exception on the JSContext. After JS catches it (`try/catch`), the exception is cleared. But something in the PPC64 wasm trap exit path (`WasmHandleTrap` or the signal handler) leaves stale state that causes subsequent `ReportTrapError` calls to either not set the exception properly or return a different value to the JIT code.

**Debug-only secondary issue:** In debug builds, `AutoUnsafeCallWithABI` additionally asserts `!JS_IsExceptionPending(cx_)`, which compounds the problem with a different failure mode (assertion crash vs silent success).

**Harness note:** `partialOobWriteMayWritePartialData()` in the spec test harness lists arm/arm64/riscv64 but NOT ppc64. PPC64 may need to be added if bulk memory ops do partial writes before trapping.

**Failing test categories (~132 variant failures across 15 unique tests):**
- `spec/memory_copy.wast.js`, `spec/memory_copy64.wast.js` (~10 variants)
- `spec/memory_fill.wast.js` (~5 variants)
- `spec/table_copy.wast.js`, `spec/table_copy64.wast.js` (~10 variants)
- `spec/conversions.wast.js`, `wasm/conversion.js` (~12 variants)
- `passive-segs-boundary.js`, `passive-segs-nonboundary.js`, `passive-segs-partial-mem.js` (~21 variants)
- `memory-control/memory-discard.js` (~4 variants)
- `wasm/regress/bug1762899.js` (1 — wrong math result, sign flip)
- `ion/testFloat32-correctness.js` (1 — new)
- `atomics/waitAsync*.js` (2 — SIGSEGV)

#### Bug 5: --ion-regalloc=simple crash (check-string-fasta.js) [LOW PRIORITY]

**Status:** Open, 2 test variants. Only with `--ion-regalloc=simple` (non-default test mode). Not a Goal 1 blocker.

**Tests:** sunspider/check-string-fasta.js (default + --ion-regalloc=simple)

#### Bug 3: Atomics — sub-word Ion JIT failure [FIXED]

**Status:** FIXED. Commits: `0d6a00a5e5ba` (atomics impl), `147b074d1572` (ICStubReg/ICTailCallReg callee-saved). All 28 atomics tests pass.

#### Bug 15: WarpOracle / check-string-fasta.js [INTERMITTENT, LOW PRIORITY]

**Status:** `check-access-binary-trees.js` **FIXED** (extsw fix). `check-string-fasta.js` intermittent — passes standalone, crashes under harness parallelism. Debug-only.

### Phase 3f: WASM Bug Fixes [IN PROGRESS — Bug 4 is primary blocker]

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

**Wasm test status (debug+opt, previous count): 15 FAIL, 12 TIMEOUT** (down from 1236 initial; 105 before this session). NOTE: these counts excluded Bug 4 failures — see Current Failure Breakdown above for accurate totals.

#### Test Results Progression

| Run | FAIL | TIMEOUT | Key changes |
|-----|------|---------|-------------|
| Pre-wasm baseline | 1236 | - | Before signal handler fix |
| + signal handler fix | 591 | 6 | |
| + callWithPatch offset fix | 443 | 6 | |
| + r8 allocatable fix | 315 | 8 | |
| + ABIArgGenerator + MoveResolver | 285 | 7 | |
| + loadConstantFloat32 sNaN fix | 254 | 7 | |
| + patchFarJump + tail-call LR | 206 | 8 | |
| + division overflow guards | 204 | 8 | |
| + f32 push/pop fix | 145 | 7 | |
| + shift/trunc/NaN fixes | 119 | 8 | |
| + i64.sub fix | ~116 | ~8 | |
| + NaN promote + extsw + threshold | 105 | 7 | |
| + WasmTailCallRAScratchReg fix | 15 | 12 | |
| + ICStubReg/ICTailCallReg callee-saved | 15 | 12 | |
| + CallTempReg4 r5→r8 (Bug 1) | 15 | 12 | |
| + visitAddI/SubI extsw (Bug 2) | 15 | 12 | |
| + FlushExecutionContext isync | **15** | **12** | wasm debug+opt only (Bug 4 missed — obj-sm had wasm disabled) |
| GCC release build (2026-04-09) | **132** | **0** | First proper wasm-enabled release run. Bug 4 = 66 wasm variants |
| + Bug 4 fix: i32 zero-extend in builtin thunks (`6bc67a94b9b9`) | **16** | **0** | -116 failures. All bulk memory/table OOB tests pass. |
| + ICache flush after code sweep (`420a41939a95`) | 15 | 0 | PPC64 incoherent ICache (partial fix, testFloat32 intermittent) |
| + fcpsgn for copySignDouble/Float32 (`6f641d003177`) | 15 | 0 | -1 (bug1762899.js). Old branch-based copysign broke with Ion constant folding. |
| + QEMU-style FlushICache: dcbst→sync→icbi→sync→isync (`bed5f07badaa`) | **14** | **0** | Runtime cache line size via AT_ICACHEBSIZE. Fixes testFloat32 (was intermittent). |

#### Current Failure Breakdown — GCC release build (14 deterministic + 1 intermittent)

| Test | Variants | Notes |
|------|----------|-------|
| conversion.js | 7 | SIGTRAP/SIGSEGV after ~200+ wasm module compilations. Passes with `gc()`. Not ICache (proper flush doesn't fix). |
| conversions.wast.js | 5 | Same root cause as conversion.js |
| waitAsync.js | 1 | SIGSEGV: Ion compiles timeout spin loop during concurrent `Atomics.waitAsync` timer. Passes `--no-ion`. |
| waitAsync-delete-sab.js | 1 | Same root cause as waitAsync.js |
| testFloat32-correctness.js | ~0-1 | Intermittent (~1-in-5 runs). Reduced by proper FlushICache. |

All 14+1 pass on ARM64 (confirmed). Not ICache — proper QEMU-style flush doesn't fix. Filed upstream.

**How to reproduce (on `tle@192.168.1.247`):**
```bash
# Full jit-test run — save output for comparison
cd ~/Work/firefox
python3 js/src/jit-test/jit_test.py obj-sm-release/dist/bin/js --timeout 300 2>&1 > /tmp/jittest-release.log
grep '^FAIL ' /tmp/jittest-release.log | sort | uniq -c | sort -rn

# Bug 4 minimal repro (100% deterministic, no harness needed)
obj-sm-release/dist/bin/js /tmp/test_trap7.js

# Full jstests
python3 ./mach jstests --timeout 300  # needs mozconfig pointing at target build
```

**NOTE:** The `obj-sm` (debug, `-O0`) build has wasm DISABLED at runtime (`typeof WebAssembly === "undefined"`). Do NOT use it for wasm testing — tests will silently skip rather than fail.

## Phase 4: WASM Integration

The old fork had ZERO WASM support. This is all fresh implementation modeled on LA64.

| File | Est. Lines | Difficulty | Approach |
|------|------:|------|---------|
| `WasmBCDefs.h` | ~5 | Trivial | Copy LA64 block (just RABALDR_PIN_INSTANCE) |
| `WasmBCRegDefs.h` | ~10 | Trivial | Copy LA64 block (scratch reg aliases + empty SpecificRegs) |
| `WasmBCClass.h` | 0 | None | No changes needed (64-bit arch) |
| `WasmStubs.cpp` | ~50-100 | Moderate | PPC64 uses link register like LA64; follow its pattern |
| `WasmFrameIter.cpp` | ~80-120 | Moderate | Prologue/epilogue matches LA64 (push LR, push FP, set FP) |
| `WasmCompile.cpp` | ~5-10 | Trivial | Add enum + flags call; falls to DesktopUnknown64 |
| `WasmSignalHandlers.cpp` | ~20-30 | Low | PPC64 register macros partially already exist; add LR_sig |
| Other WASM files (~20) | Variable | Moderate | WasmBaselineCompile.cpp (101 refs), WasmBCMemory.cpp (74), WasmIonCompile.cpp (14), etc. |

## Phase 5: RegExp + Misc

| File | Change | Est. Lines |
|------|--------|------:|
| `irregexp/RegExpNativeMacroAssembler.cpp` | Probably no PPC64-specific code needed (default paths work for CanReadUnaligned=true, register arg passing) | 0 |
| `jit/GenerateABIFunctionType.py` | Only needed if adding a simulator | 0 initially |

## Phase 6 (Optional): Simulator

Not needed for initial bring-up on real PPC64 hardware. Required for cross-development on x86.

| File | Est. Lines |
|------|------:|
| `Simulator-ppc64.h` | ~650 |
| `Simulator-ppc64.cpp` | ~4,700 |
| `GenerateABIFunctionType.py` additions | ~100 |
| Build automation variant file | ~9 |

---

## Execution Status

1. **Phase 0** — Build system [DONE]
2. **Phase 2** — Stub files in `js/src/jit/ppc64/` [DONE]
3. **Phase 1** — Shared header wiring [DONE]
4. **Phase 3a** — Assembler-ppc64.h/cpp [DONE]
5. **Phase 3b** — MacroAssembler/CodeGen/Lowering stubs + style compliance [DONE]
6. **Phase 3c** — Trampoline + critical path implementations [DONE]
7. **Phase 3d** — CodeGenerator, Lowering, MacroAssembler stubs [DONE]
8. **Phase 3e** — Runtime Bug Fixes [DONE]
9. **Phase 4** — WASM implementation [DONE — 1236→132 failures]
10. **Phase 3f** — WASM bug fixes [IN PROGRESS — Bug 4 is primary blocker]
11. **Phase 5** — RegExp + Misc [DONE — works out of the box]
12. **Full Firefox build** — [DONE — GCC + lld]
13. **Goal 1: 0 jit-test failures on GCC release** — [IN PROGRESS]

## Remote Build/Test Environment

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

**Build directories:**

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
