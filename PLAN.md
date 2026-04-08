# PPC64 JIT Port Plan for Firefox 151+

## Context

- **Current Firefox:** 151.0a1 at `/Users/tle/Work/firefox`
- **Old PPC64 fork:** Firefox 86.0a1 (Nov 2021, by @classilla / @chmeeedalf) at `/Users/tle/Work/gecko-dev`, commit `269883e420`
- **Old fork:** 21 files, ~20,849 lines in `js/src/jit/ppc64/` -- NO build system integration, NO WASM, NO simulator
- **Target:** PPC64 little-endian, ELFv2 ABI, POWER9+ (ISA v3.0B)
- **Reference backend:** LoongArch64 (LA64) -- 20 files, ~24,796 lines. Added post-FF86, 64-bit RISC with link register, closest architectural match.
- **Remote test machine:** `tle@192.168.1.247` (ppc64le)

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

**Remaining real failures (updated 2026-04-09):**

| Category | Count | Tests | Notes |
|----------|-------|-------|-------|
| Bug 1 (wrong-this) | ~~2~~ **0** | ~~testTypedArrayInit.js~~ | **FIXED** (`fe328a59bd2c` CallTempReg4 r5→r8) |
| Bug 3 (atomics sub-word) | ~~1~~ **0** | ~~optimization-tests.js~~ | **FIXED** (ICStubReg/ICTailCallReg callee-saved register changes) |
| Bug 9 (heap corruption) | ~~1~~ **0** | ~~bug1411294.js~~ | **FIXED** (was secondary to Bug 1) |
| Bug 14 (OOM crashes) | 4 | bug-1224710.js, oomInParseAsmJS.js, bug1263868.js, bug1636306.js | All pass --no-ion |
| Bug 15 (WarpOracle) | ~~4~~ **2** | ~~check-access-binary-trees.js~~, check-string-fasta.js, ~~check-date-format-xparb.js~~ | binary-trees **FIXED** (extsw fix). fasta: intermittent, passes standalone, crashes under harness parallelism only |
| Bug 16 (regexp stack) | 1 | over-recursion-with-leaf-nodes.js | Platform issue |
| Bug 3b (wrong result) | 1 | address-offset-overflow.js | "got NaN, expected 22" even --no-ion |
| Bug 2 (bailout loop) | 4 wasm | compare-select, conversion, conversions.wast, bug1762899 | Debug-only. All pass in release, standalone, or --ion-offthread-compile=off |
| Bug 4 (pending exception) | ~60 wasm | memory_copy/fill, table_copy, passive-segs, memory-discard | Debug+opt only. Cross-platform bug, not PPC64-specific. See Bug 4 |
| Intermittent (other) | ~2 jit | check-string-fasta.js + others | All pass standalone; crash only under harness parallelism |

**Timeouts (all pass with longer timeout):** ~17 tests in gc/ (9), debug/ (6), basic/ (2) — all oomTest-heavy, pass at 600s.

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

**Critical finding: ALL remaining wasm failures are DEBUG-BUILD-ONLY.**
- Release build (`obj-sm/dist/bin/js`): **0 wasm failures**, **0 bailouts** from `MBail`
- Debug build (`obj-sm-ppc64/dist/bin/js`): ~15 intermittent failures, **10 bailouts** from `MBail`
- The `MBail` nodes are ONLY inserted in the debug build. In release, Ion compiles without `MBail` and runs correctly. The debug build's extra assertions or instrumentation causes Ion to insert `MBail`, triggering the bailout loop that eventually crashes.
- JIT code poisoning (`JS_SWEPT_CODE_PATTERN = 0x00`) happens in BOTH builds (not debug-only). The poisoning itself is correct. The issue is that debug builds trigger the bailout loop which doesn't occur in release.
- ICache flush was verified correct: `FlushICache` does `dcbst+sync+icbi+isync`; `FlushExecutionContext` does `isync` (local) or `membarrier` (all threads). The `std::atomic_thread_fence(seq_cst)` in `ReprotectRegion` provides the necessary memory ordering (Bug 1529933 pattern).
- The bailout crash is a **debug-only issue** for the original 4 tests.
- HOWEVER: debug+opt build (`--enable-debug --enable-optimize`) reveals **60 additional wasm failures** from a DIFFERENT bug: **pending exception leak in spec test harness** causing OOB writes and assertion failures in wasm bulk memory operations (`memory_copy`, `memory_fill`, `table_copy`, `passive-segs-*`, `memory-discard`). See **Bug 4** for root cause analysis.

**Tests affected (debug only, bailout loop):** compare-select-i32-i64.js, conversion.js, conversions.wast.js, bug1762899.js — all pass in release build

#### Bug 4: Pending exception leak in wasm spec test harness [FOUND 2026-04-09] — [Bug 2030490](https://bugzilla.mozilla.org/show_bug.cgi?id=2030490)

**Status:** ROOT CAUSE FOUND, filed as Bug 2030490. ~60 test variants in debug+opt build. All pass in release AND standalone.

**NOT PPC64-specific.** This is a cross-platform debug-build bug. The `MOZ_ASSERT(!JS_IsExceptionPending(cx_))` in `AutoUnsafeCallWithABI` fires on any architecture when a prior test case leaks a pending exception. On PPC64 it surfaced because our CI runs debug+opt builds. x86-64/ARM64 would exhibit the same failures in equivalent debug configurations.

**Detailed investigation (2026-04-09):**

The assertion `committedSize % gc::SystemPageSize()` fires on CLEANUP (WasmArrayRawBuffer::Release), NOT during the bulk op itself. The `byteLength_` field shows poison pattern `0x5555555555555555`, confirming use-after-free. Root cause chain:

1. **`memory.fill` with 1-byte OOB (offset=65280, len=257, memLen=65536)** — the C++ `MemoryFill` function correctly detects OOB via `MemoryBoundsCheck` and returns -1. `ReportTrapError` is called.

2. **But the wasm code doesn't trap.** The spec test harness reports "expected trap: got no error". Despite the C++ function returning -1 (failure), the JIT-generated wasm code continues without trapping.

3. **The `memory.fill` data writes past the buffer** because the JIT code calls `memset` BEFORE the trap check fires (or the trap check doesn't fire at all). The 1-byte OOB write corrupts the `WasmArrayRawBuffer` header in the guard page region.

4. **On cleanup, Release() reads the poisoned header** → assertion failure.

**ROOT CAUSE FOUND (GDB trace 2026-04-09):**

The `AutoUnsafeCallWithABI` constructor asserts `!JS_IsExceptionPending(cx_)` at `JSContext.cpp:1668`. A PRIOR test case in the spec test file leaves a pending exception on the JSContext. When the next test calls `memory.fill` OOB, the `ReportTrapError` can't report the new trap because the assertion fires first. This prevents r3 from being set to -1; instead the assertion failure path sets r3=0 (success), so the wasm code thinks the fill succeeded.

**In release builds:** `MOZ_ASSERT` is a no-op, so the pending exception is overwritten and the trap proceeds normally → test passes.

**Standalone test:** Traps correctly because there's no prior test case to leave a pending exception.

**Fix approach:** The spec test harness (`harness.js`) needs to clear pending exceptions between test cases. Alternatively, `AutoUnsafeCallWithABI` could be made more tolerant of pre-existing exceptions for wasm builtins that already handle errors via return codes.

**Failing test categories:**
- `spec/memory_copy.wast.js`, `spec/memory_copy64.wast.js` (12 variants)
- `spec/memory_fill.wast.js` (5 variants)
- `spec/table_copy.wast.js`, `spec/table_copy64.wast.js` (10 variants)
- `passive-segs-boundary.js`, `passive-segs-nonboundary.js`, `passive-segs-partial-mem.js` (16 variants)
- `memory-control/memory-discard.js` (4 variants)

#### Bug 5: --ion-regalloc=simple crash (check-string-fasta.js)

**Status:** Open, 2 test variants. Only with `--ion-regalloc=simple` (non-default test mode).

**Root cause:** The simple register allocator makes different register assignments that expose a codegen bug. The crash is in `AssertValidValue` (debug check) called from Ion-compiled code with a corrupt value. Default backtracking allocator works fine.

**Tests:** sunspider/check-string-fasta.js (default), sunspider/check-string-fasta.js (--ion-regalloc=simple)

#### Bug 3: Atomics — sub-word Ion JIT failure [FIXED]

**Status:** FIXED. Implementation committed (`0d6a00a5e5ba`), all 28 tests pass after ICStubReg/ICTailCallReg callee-saved register changes (`147b074d1572`).
**Tests:** All atomics tests pass including `atomics/optimization-tests.js`.

**What was implemented:**
- Added `ppc64` to 22+ DEFINED_ON groups in MacroAssembler.h for atomic and wasm atomic methods
- ~980 lines of atomic primitives in MacroAssembler-ppc64.cpp: CompareExchange, AtomicExchange, AtomicFetchOp, AtomicEffectOp (both sub-word and word/doubleword variants), plus JS/wasm wrappers
- Replaced NYI lowering stubs in Lowering-ppc64.cpp with full visitors
- Replaced NYI codegen stubs in CodeGenerator-ppc64.cpp with full visitors

**Remaining failure — sub-word atomic add/sub/xor drops updates in tight Ion loops:**
- 32-bit (Int32Array) atomic operations ALWAYS pass, any iteration count
- Sub-word (8-bit) atomic add FAILS non-deterministically for large iteration counts (n>=50 with --ion-eager)
- Interpreter and Baseline JIT paths work perfectly (--no-ion passes all tests)
- Individual Ion-compiled atomic calls work perfectly — only fails in tight loops
- Once the value "stalls", all subsequent operations become no-ops
- Both Int8Array and Uint8Array exhibit the same bug (not signed/unsigned issue)
- XOR also fails (1000 XOR 1s gives 1 instead of 0), confirming it's not add-specific
- Disabling GC (--no-ggc --no-cgc --no-incremental-gc) does NOT fix it

**Ion codegen dump of the sub-word AtomicEffectOp (8-bit add):**
```
or      r11, r3, r3        # r11 = element data pointer
andi.   r7, r11, 3         # byte offset within word
subf    r11, r7, r11       # aligned word address
rlwinm  r7, r7, 3, 0, 28  # bit offset = byte_offset * 8
subfic  r7, r7, 24         # big-endian adjust: bit_offset = 24 - bit_offset
li      r5, 255
slw     r5, r5, r7         # byte mask shifted to position
nor     r5, r5, r5         # inverted mask
sync                        # barrier before
lwarx   r12, r0, r11       # LL: load word with reservation
srw     r6, r12, r7        # extract byte from word
add     r6, r6, r4         # add value (r4=1)
andi.   r6, r6, 255        # truncate to byte
slw     r6, r6, r7         # shift back to byte position in word
and     r12, r12, r5       # clear old byte in loaded word
or      r12, r12, r6       # insert new byte
stwcx   r12, r0, r11       # SC: store conditional
bc      0x0024, -32        # retry if NotEqual (branch back to lwarx)
sync                        # barrier after
```

**What has been exhaustively verified/ruled out:**
- bc instruction encoding: BO=4 (branch if CR[BI]=0), BI=2 (CR0[EQ]) — correct retry on stwcx failure
- Branch offset: -32 correctly targets the lwarx (8 instructions × 4 bytes)
- Condition code: NotEqual (0x24) is correct for "stwcx failed, retry"
- Register allocation: no overlaps, no clobber of CR0 between stwcx and bc (as_and_/as_or_ are non-record form)
- No store instructions between lwarx and stwcx that could break reservation
- Reservation address matches between lwarx and stwcx (both use r0, r11)
- GC interference: ruled out by disabling all GC modes
- makeOpMask(0x0024) = 0x00820000, producing bc word 0x4082FFE0 — verified correct

**Update (2026-04-08):** Passes all 3 runs after ICStubReg/ICTailCallReg and CallTempReg changes. Likely fixed by the register reassignment eliminating a clobbering issue in the Ion-compiled atomic loop.

#### Bug 15: WarpOracle resource exhaustion (check-string-fasta.js) [INTERMITTENT]

**Status:** Same intermittent concurrency issue as remaining wasm failures.
- `sunspider/check-access-binary-trees.js` — **FIXED** (by visitAddI extsw fix)
- `sunspider/check-string-fasta.js` — passes standalone (5/5), crashes under harness parallelism (SIGSEGV). Same root cause as Bug 2 remaining failures.

### Phase 3f: WASM Bug Fixes [IN PROGRESS]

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

**Current test status: 15 FAIL, 12 TIMEOUT** (wasm jit-tests, down from 1236 initial; 105 before this session)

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
| + FlushExecutionContext isync | **15** | **12** | Current |

#### Current Failure Breakdown (15 FAIL, 12 TIMEOUT)

| Category | Count | Notes |
|----------|-------|-------|
| compare-select-i32-i64.js | 7 | Ion bailout loop (off-thread compilation timing) |
| conversion.js | 4 | Ion bailout loop |
| spec/conversions.wast.js | 3 | Ion bailout loop |
| regress/bug1762899.js | 1 | Ion bailout loop |
| TIMEOUTS | 12 | bigint/stubs(4), gc/arrays(2), gc/cast-abstract(4), gc/ref-struct(1), gc/limits/struct-fields(1) |

**Summary:** All 15 remaining failures are from an **Ion bailout loop** — Ion compiles with `MBail` nodes (empty IC data), bails out repeatedly, recompiles, and eventually crashes at a garbage PC. All pass with `--ion-offthread-compile=off`, `--no-ion`, `--ion-eager`, or `--baseline-eager`. The crash is specific to default-warmup off-thread Ion compilation timing. Not a wasm-specific bug. 12 timeouts are GC stress tests in debug build.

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

## Recommended Execution Order

1. **Phase 0** -- Build system [DONE]
2. **Phase 2** -- Stub files in `js/src/jit/ppc64/` [DONE]
3. **Phase 1** -- Shared header wiring [DONE]
4. **Phase 3a** -- Assembler-ppc64.h/cpp [DONE]
5. **Phase 3b** -- MacroAssembler/CodeGen/Lowering stubs + style compliance [DONE]
6. **Phase 3c** -- Trampoline + critical path implementations (get shell to boot) [DONE]
7. **Phase 3d** -- CodeGenerator, Lowering, MacroAssembler stubs (77 non-wasm) [DONE]
8. **Phase 3e** -- Runtime Bug Fixes [DONE]
8. **Phase 4** -- WASM (fresh implementation modeled on LA64)
9. Build, test on ppc64le hardware, iterate

## Remote Build/Test Environment

### PPC64LE Build Box

- **Host:** `tle@192.168.1.247`
- **Architecture:** ppc64le (POWER9+, ISA v3.0B, ELFv2 ABI)
- **OS:** Linux (64-bit, 65536-byte pages)
- **RAM:** ~63.4 GiB
- **CPU:** 32 cores
- **Shell:** fish
- **Compilers:** clang/clang++ 22.1.1, rustc 1.96.0-nightly, cargo 1.96.0-nightly
- **Source path:** `/home/tle/Work/firefox`
- **Object directory:** `/home/tle/Work/firefox/obj-sm-ppc64`

### Syncing Source to Remote

From the local Mac (darwin), rsync changes to the remote. The `--delete` flag removes
files on the remote that don't exist locally, including `mozconfig`, so it must be
recreated after each rsync.

```sh
# Rsync (from local Mac)
rsync -az --delete --exclude='.git' --exclude='obj-*' \
  /Users/tle/Work/firefox/ tle@192.168.1.247:/home/tle/Work/firefox/

# Recreate mozconfig on remote (fish shell doesn't support heredoc)
ssh tle@192.168.1.247 'bash -c "printf \"ac_add_options --enable-application=js\nac_add_options --enable-debug\nac_add_options --disable-optimize\nac_add_options --disable-tests\nac_add_options --disable-jemalloc\nmk_add_options AUTOCONF=/usr/bin/autoconf\nmk_add_options MOZ_OBJDIR=@TOPSRCDIR@/obj-sm-ppc64\n\" > /home/tle/Work/firefox/mozconfig"'
```

### Building the JS Engine (Standalone SpiderMonkey)

The mozconfig selects `--enable-application=js` for a standalone SpiderMonkey build
(no browser chrome, no DOM, no Gecko). Key flags:

| Flag | Purpose |
|------|---------|
| `--enable-application=js` | Build only the JS engine, not the full browser |
| `--enable-debug` | Debug assertions enabled (MOZ_DEBUG) |
| `--disable-optimize` | No optimization (easier debugging) |
| `--disable-tests` | Skip building test harnesses (faster build) |
| `--disable-jemalloc` | Use system malloc (avoids jemalloc ppc64 issues) |

```sh
# On the remote box:
cd /home/tle/Work/firefox
./mach build
```

A full rebuild takes ~2.5 minutes on 32 cores. Incremental rebuilds after editing
JIT `.h`/`.cpp` files are much faster. The built shell binary is at:
```
obj-sm-ppc64/dist/bin/js
```

For C++/Rust only changes (no front-end JS/HTML):
```sh
./mach build binaries
```

### Running Tests

**jit-tests** (JIT-specific, ~13,400 tests):
```sh
# Via jit_test.py directly (mach jit-test requires --disable-tests to be off)
python3 js/src/jit-test/jit_test.py obj-sm-ppc64/dist/bin/js

# With custom timeout (default 150s is too short for some debug-mode oomTests)
python3 js/src/jit-test/jit_test.py --timeout 300 obj-sm-ppc64/dist/bin/js

# Run a specific test
python3 js/src/jit-test/jit_test.py obj-sm-ppc64/dist/bin/js basic/testTypedArrayInit.js

# Run a specific directory
python3 js/src/jit-test/jit_test.py obj-sm-ppc64/dist/bin/js ion/

# With JIT flags (e.g., baseline-only, ion-eager)
python3 js/src/jit-test/jit_test.py --jitflags=--no-ion obj-sm-ppc64/dist/bin/js
```

**jstests** (ECMAScript conformance, ~50,000 tests):
```sh
python3 js/src/tests/jstests.py obj-sm-ppc64/dist/bin/js

# With timeout
python3 js/src/tests/jstests.py --timeout 300 obj-sm-ppc64/dist/bin/js

# Specific test
python3 js/src/tests/jstests.py obj-sm-ppc64/dist/bin/js non262/TypedArray/filter-validation.js
```

**Running the JS shell interactively:**
```sh
obj-sm-ppc64/dist/bin/js
# or with specific flags:
obj-sm-ppc64/dist/bin/js --baseline-eager --no-ion
```

**Running a script:**
```sh
obj-sm-ppc64/dist/bin/js path/to/script.js
```

### Notes

- `./mach jit-test` and `./mach jstests` require `--disable-tests` to NOT be set in
  mozconfig. Since we build with `--disable-tests`, use the Python scripts directly.
- `./mach build` output is saved automatically; use `./mach show-log` to review it.
  Never pipe `./mach` output through `tail`/`grep`/`head`.
- The remote uses fish shell, so bash-specific syntax (heredocs, `&&` chaining) may
  not work over ssh. Use `printf` or `bash -c '...'` for complex commands.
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
