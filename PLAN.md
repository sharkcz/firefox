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

### Phase 3e: Runtime Bug Fixes [IN PROGRESS]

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

#### Test Results (jit-tests comprehensive run)

**Full suite run with --timeout 300 (600 for known-slow tests).**

**PASS ALL directories:** atomics, auto-regress, cacheir, warp, baseline, wasm, sharedbuf, profiler, inlining, generators, asm.js, arguments, closures, class, collections, environments, parser, errors, dataview, bigint, arrays, fields, for-of, arrow-functions, async, decorators, saved-stacks, self-hosting, xdr, watchtower, fuses, heap-analysis, jaeger, latin1, pic, resist-fingerprinting, self-test, v8-v5, constant-compare, coverage, truthiness, explicit-resource-management, optional-chain, strings, structured-clone, symbol, function, proxy, realms, promise, modules, Date, JSON, Set, ctypes, js_microtask, ion (all 1055), basic (1458 pass, 1 intermittent), gc (all pass at 600s except 2 OOM crashes), debug (all pass at 600s except pre-existing timeout), and all 152 top-level .js files.

**Remaining real failures (~13 total, Bug 17 pool exhaustion now fixed):**

| Category | Count | Tests | Notes |
|----------|-------|-------|-------|
| Bug 1 (wrong-this) | 2 | testTypedArrayInit.js, arraybuffer-transfer.js | Hard, deprioritized |
| Bug 9 (heap corruption) | 1 | bug1411294.js | Intermittent, passes standalone |
| Bug 14 (OOM crashes) | 4 | bug-1224710.js, oomInParseAsmJS.js, bug1263868.js, bug1636306.js | All pass --no-ion |
| Bug 15 (WarpOracle) | 4 | check-access-binary-trees.js, check-string-fasta.js, check-date-format-xparb.js (x2 variants) | Pass --no-ion |
| Bug 16 (regexp stack) | 1 | over-recursion-with-leaf-nodes.js | Platform issue |
| Bug 3 (wrong result) | 1 | address-offset-overflow.js | "got NaN, expected 22" even --no-ion |

**Timeouts (all pass with longer timeout):** ~17 tests in gc/ (9), debug/ (6), basic/ (2) — all oomTest-heavy, pass at 600s.

---

### Known Bugs (Open)

#### Bug 1: Wrong `this` in CacheIR native getter IC stubs (CRITICAL)

**Status:** Under investigation — exhaustive static/dynamic analysis completed, root cause still unknown. Need upstream help.
**Tests affected (44 jstests + 2 jit-tests):**
- `jit-test/tests/basic/testTypedArrayInit.js` — SEGV
- 44 `non262/TypedArray/` jstests — SEGV (MOZ_CRASH invalid UTF-8)
  - constructor-iterable-packed-array.js, constructor-iterable-nonpacked-array.js
  - filter-validation.js, from-iterable-validation.js, of-validation.js, sort_basics.js
  - and ~38 more

**Symptom:** Native getters like `TypedArray_lengthGetter` / `TypedArray_byteOffsetGetter` receive a `this` (vp[1]) that is a correctly-tagged OBJECT value (tag 0x1FFFC), but the **payload pointer** points to the wrong object. The corrupt object's first word (`this[0]`) equals the callee function pointer, and subsequent fields have a 0x38-byte stride, suggesting `this` is pointing at IC stub data or a prototype's slot storage rather than the actual TypedArray instance.

**Isolation testing:**
- `--no-ion --no-baseline` (interpreter only): PASS
- `--no-ion` (baseline only): PASS
- `--no-baseline` (ion only): PASS
- Both JITs enabled (default): CRASH
- `--cache-ir-stubs=off`: PASS
- **Conclusion: CacheIR stubs are the problem, but only when both JITs are active**

**Confirmed: Baseline IC path, not Ion IC path:**
- Compile-time fprintf in `IonCacheIRCompiler::emitCallNativeGetterResult` never fires
- Compile-time fprintf in `BaselineCacheIRCompiler::emitCallNativeGetterResult` fires:
  `receiver=r4, ICStubReg=r7, getterOffset=72`

**ARM64 reference comparison:**
- 561 calls to `TypedArray_lengthGetter`, ALL correct on ARM64
- 372 calls on PPC64, first 371 correct, **last call has corrupt `this`**

**Investigation attempts (all inconclusive):**

1. **Exhaustive static analysis of all code paths in IC stub for native getter:**
   All verified correct — `unboxNonDouble`, `tagValue`, `ImmShiftedTag`, `WriteLoad64Instructions`,
   CacheIR register allocator (`useValueRegister`, `useRegister`, `allocateRegister`),
   `AutoSaveLiveRegisters`, `PushRegsInMask`/`PopRegsInMask`, `pushValue`, `callWithABIPre/Post`,
   `setupUnalignedABICall`.

2. **`branchTest*` audit:** All PPC64 `branchTest*` functions verified clean — none have r0 clobber issues.

3. **Runtime JIT tag checks in `emitCallNativeGetterResult`:**
   Two runtime checks added (push r11, extract tag, compare to 0x1FFFC, breakpoint if wrong, pop r11):
   - Check #1: Right after `useValueRegister` returns receiver in r4 — **PASSED** (tag correct)
   - Check #2: After `stubFrame.enter` and `loadPtr(getterAddr, scratch)` — **PASSED** (tag still correct)
   - **Conclusion: The receiver value is correct when the JIT code pushes it onto the stack.**

4. **VM wrapper (`generateVMWrapper` in Trampoline-ppc64.cpp) analysis:**
   Traced full stack layout: `argDisp = ExitFrameLayout::Size() = 24`. arg0 (callee) at [FP+24],
   arg1 (receiver) at [FP+32], both passed as `WordByRef` (Handle). Verified correct.

5. **`CallNativeGetter` (VMFunctions.cpp:1628-1645):** Creates local `vp[2]`, copies callee and
   receiver from Handles, calls `natfun(cx, 0, vp.begin())`. The corruption is in `vp[1]`.

6. **CacheIR operand flow analysis:** Traced how operand 0 transitions from ValueReg(r5) through
   `guardToObject` → `guardShape` (unbox to PayloadReg) → `useValueRegister` (re-box via
   `tagValue` into r4). The `receiverId` and `objId` share the same operand `.id()`.

7. **ICStubReg (r7) conflict check:** r7 is NOT in `NonAllocatableMask` (normal — same on ARM64,
   LoongArch64, RISC-V64). Explicitly excluded by `BaselineICAvailableGeneralRegs` at BaselineIC.cpp:127.

8. **`EmitBaselineEnterStubFrame` check:** Verified it does NOT touch r4 (the receiver register).

**Key contradictions:**
- The receiver value is correct in the JIT-emitted code at Push time (runtime checks pass)
- But `CallNativeGetter` receives a corrupt receiver via Handle
- The Handle should point to the stack slot where we pushed the correct value
- **Something between the Push and the actual native getter call corrupts the stack-stored value, OR the Handle itself points to the wrong stack location**

**Theories remaining:**
1. **Stack misalignment/corruption in the VM call trampoline** — the Handle address calculation
   could be off by a stack slot, pointing to IC stub data instead of the pushed receiver
2. **`callVM`/`EmitBaselineCallVM` interaction with stub frame** — the stub frame might push
   extra data that shifts the expected stack offsets
3. **Re-entrant IC attachment** — the IC stub is being re-compiled/moved while executing,
   and a stale ICStubReg pointer causes subsequent stub calls to load wrong data
4. **JIT → Baseline transition issue** — when Ion bails out to Baseline, the Baseline frame
   might have incorrect IC state

**What has NOT been investigated:**
- Disassembly of the actual generated IC stub code (JIT-emitted machine code)
- GDB session stepping through the IC stub execution at the instruction level
- Whether the Baseline frame setup correctly positions R0 for the IC stub entry
- Whether `discardStack(masm)` (which adjusts for CacheIR stack tracking) emits correct
  stack adjustments
- Whether the `AutoStubFrame::enter` stack setup is correct for PPC64 (shadow stack space,
  alignment requirements)

**Reproducer:**
```
obj-sm-ppc64/dist/bin/js -f js/src/tests/shell.js -f js/src/tests/non262/shell.js \
  -f js/src/tests/non262/TypedArray/shell.js \
  -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js
```

#### Bug 2: WarpOracle IC hash bailout loop (toSpliced-dense.js)

**Status:** Under investigation, Ion-only
**Test:** `test262/staging/sm/Array/toSpliced-dense.js`

**Symptom:** Assertion failure `cx_->hadResourceExhaustion()` at WarpOracle.cpp:215. Ion recompiles the global script with the same IC hash, indicating a bailout loop — the JIT keeps bailing out and recompiling without IC stubs changing.

**Bailout spew (IONFLAGS=bailouts):**
- `MIR: Bail` (unconditional bailout, 2 nodes [867] and [871])
- `MIR: GuardElementsArePacked` (2 nodes [941] and [1046])
- `MIR: GuardShape` (2 nodes [890] and [896])
- `MIR: Add [893], LIR: addi [1158]` — integer add overflow, 10+ repeated bailouts

**Analysis:**
- Confirmed Ion-only: `--no-ion --baseline-eager` passes
- The Bail and GuardElementsArePacked bailouts are likely legitimate (polymorphic arrays with holes)
- The repeated `Add` bailouts suggest spurious overflow detection
- Compared `visitAddI` with all other backends: PPC64's register+register overflow-checking path (CodeGenerator-ppc64.cpp:333-341) does `as_add` + `extsw(scratch)` + `cmpd` + branch, but is MISSING `extsw(dest, dest)` after the check (unlike the non-overflow path at line 343-344 and unlike `branchAdd32` which does normalize)
- All other backends (MIPS64, LoongArch64, RISC-V64) use a separate helper (`ma_add32TestOverflow`) that computes both 64-bit add and 32-bit add to separate registers, then compares
- `visitSubI` has the same missing `extsw` pattern (line 400-405 vs 407-408)
- Still under investigation whether the missing `extsw` is the root cause or if the issue is elsewhere

**Reproducer:**
```
obj-sm-ppc64/dist/bin/js --baseline-eager -f js/src/tests/shell.js -f js/src/tests/test262/shell.js -f js/src/tests/test262/staging/shell.js -f js/src/tests/test262/staging/sm/shell.js -f js/src/tests/test262/staging/sm/Array/shell.js -f js/src/tests/test262/staging/sm/Array/toSpliced-dense.js
```

#### Bug 3: Atomics — sub-word Ion JIT failure [PARTIALLY FIXED]

**Status:** Implementation committed (`0d6a00a5e5ba`), 27/28 tests pass, 1 remaining failure
**Tests:** `atomics/optimization-tests.js` fails; all other atomics tests pass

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

**Theories remaining to investigate:**
1. Something in the Ion frame/calling convention corrupts a register used in the LL/SC loop on repeated function calls
2. The `andi.` (record form) setting CR0 before stwcx — unlikely since stwcx overwrites CR0, but possible pipeline/timing issue on POWER hardware
3. Mask computation or big-endian byte offset (`subfic r7, r7, 24`) producing wrong offset for specific byte positions
4. Cache/reservation granule interaction — the lwarx reservation may be lost by something outside the visible LL/SC window (e.g., a store to a nearby address in the GC unsafe region debug code)

**Debug build observation:** DebugLeaveGCUnsafeRegion decrements a counter at offset 504 from the element data pointer (r3) instead of from the typed array object (r4). This writes into the SharedArrayBuffer data at byte 504 — different cache line from byte 0, but could theoretically affect the reservation if the reservation granule is very large. This is a bug in the debug GC region code but shouldn't affect release builds.

**Key files:**
- MacroAssembler-ppc64.cpp AtomicEffectOp sub-word path: lines ~2343-2403
- MacroAssembler-ppc64.cpp AtomicFetchOp sub-word path: lines ~2146-2210
- CodeGenerator-ppc64.cpp visitAtomicTypedArrayElementBinopForEffect: line ~1696
- Test: `js/src/jit-test/tests/atomics/optimization-tests.js`
- Custom debug test: `js/src/jit-test/tests/atomics/test_ppc64.js`

#### Bug 4: GC parameter mismatch (gc/gcparam.js) [FIXED]

**Status:** Fixed (commit `8d6456a22de2`)
**Test:** `gc/gcparam.js`
**Root cause:** Test hardcoded x86 page size (4096). PPC64 uses 65536-byte pages. Fixed test to use system page size.

#### Bug 5: Ion integer comparison wrong results (ion/bug736135.js, ion/bug816786.js) [FIXED]

**Status:** Fixed (commit `ce09a1a065c2`)
**Tests:**
- `ion/bug736135.js` — `Assertion failed: got false, expected true` at line 32
- `ion/bug816786.js` — `Assertion failed: got false, expected true` at line 32
**Root cause:** `ma_cmp(Register lhs, Register rhs, Condition, bool)` in MacroAssembler-ppc64.h ignores the `ConditionZero` flag. When `Signed` (= `LessThan | ConditionZero`) is used as `bailoutCmp32(Signed, reg, reg, snapshot)`, it does `cmpw(reg, reg)` which always yields EQ, never LT. The bailout for negative zero from integer multiply never fires.
**Fix:** Added early-return path in `ma_cmp(Register, Register, ...)` — when `ConditionZero` flag is set, emit `cmpwi(lhs, 0)` / `cmpdi(lhs, 0)` instead of comparing two registers. All 1055 ion/ tests pass.

#### Bug 6: LIR allocation `a.isGeneralReg()` assertion (ion/dce-with-rinstructions.js) [FIXED]

**Status:** Fixed (commit `46127953e3b7`)
**Test:** `ion/dce-with-rinstructions.js`
**Root cause:** `visitShiftI64` used wrong operand indices to access LIR operands.

#### Bug 7: MIR type assertion `type() == MIRType::Int64` (auto-regress/bug1987481.js) [FIXED]

**Status:** Fixed (commit `9750b6efddc0`)
**Test:** `auto-regress/bug1987481.js`
**Root cause:** `visitAddIntPtr`/`visitSubIntPtr`/`visitMulIntPtr` used `ToInt64` instead of `ToIntPtr`.

#### Bug 8: SEGV in basic/bug1264954.js [FIXED]

**Status:** Fixed (resolved by earlier commits, no dedicated fix needed)
**Test:** `basic/bug1264954.js`
**Symptom:** Exit code -11 (SEGV), no assertion printed
**Notes:** Passes now after accumulated fixes. Likely fixed by Bug 6 or Bug 7 commits.

#### Bug 9: jemalloc heap corruption (basic/bug1411294.js)

**Status:** Known intermittent, likely secondary
**Test:** `basic/bug1411294.js`
**Symptom:** `run->mMagic == 0x384adf93` jemalloc assertion in `free()` path
**Notes:** Passes when run standalone (5/5 times). Likely heap corruption caused by an earlier test (possibly testTypedArrayInit wrong-this bug). jemalloc magic corruption indicates a use-after-free or buffer overflow somewhere.

#### Bug 10: Instruction patching assertion — `PPC_oris || PPC_b` (debug/bug1756592-2.js) [FIXED]

**Status:** Fixed (commit `173bb5794b4d`)
**Test:** `debug/bug1756592-2.js`
**Root cause:** `ToggleCall()` expected `PPC_oris` or `PPC_b` at the first instruction of a `toggledCall()` stanza, but `toggledCall()` emits: 5 load64 instructions (addis+ori+rldicr+oris+ori) + mtctr/nop + bctrl/nop. The first instruction is `PPC_addis`, not `PPC_oris`. The comment described a guard-instruction design that was never implemented.
**Fix:** Rewrote `ToggleCall()` to match the actual `toggledCall()` layout — toggles the last two instructions (mtctr/bctrl vs nop/nop) rather than the first. When enabling: extracts destination register from load64's last instruction RA field, reconstructs mtctr+bctrl. When disabling: replaces both with nop.

#### Bug 11: Debug test timeouts (6 tests) [RESOLVED — NOT BUGS]

**Status:** Resolved — all pass with longer timeout (600s)
**Tests:**
- `debug/bug-1248162.js` — passes at 600s
- `debug/bug-1260725.js` — passes at 600s
- `debug/bug1251919.js` — passes at 600s (~300s needed, fullcompartmentchecks)
- `debug/bug1254578.js` — passes at 600s (~500s needed)
- `debug/bug1254123.js` — passes at 600s
- `debug/bug1370905.js` — passes at 600s (~300s needed)
**Notes:** All are oomTest/debugger-related. The default jit_test.py timeout of 150s is too short for PPC64 debug builds running oomTest iterations with GC. Not real bugs, just slow on PPC64.

#### Bug 12 (Historical): CacheIR.cpp:8073 `arg(0).isObject()` (regress-167658.js) [RESOLVED]

**Status:** Resolved — fixed by earlier commits. cacheir/ suite passes all tests.

#### Bug 13 (Historical): IonAssemblerBuffer.h:175 Assertion [RESOLVED]

**Status:** Resolved — fixed by earlier commits. auto-regress/ suite passes all tests.

#### Bug 14: OOM crashes under Ion compilation (4 tests) [FIXED]

**Status:** Fixed — all 4 tests pass consistently (5/5 runs each). Likely fixed by earlier commits.
**Tests:**
- `gc/bug-1224710.js` — previously SEGV in oomTest+asm.js
- `gc/oomInParseAsmJS.js` — previously SEGV in oomTest+asm.js
- `basic/bug1263868.js` — previously SEGV in oomTest+entryPoints
- `bug1636306.js` — previously intermittent (already has --no-ion directive)

#### Bug 15: WarpOracle resource exhaustion assertion (2 tests)

**Status:** Open, low priority
**Tests:**
- `sunspider/check-access-binary-trees.js` — `cx_->hadResourceExhaustion()` at WarpOracle.cpp:215 (passes with --no-ion)
- `sunspider/check-string-fasta.js` — same assertion (passes with --no-ion)
**Notes:** Ion compilation exhausts resources during Warp oracle phase. May be related to Bug 2 (repeated bailout/recompile loop) or PPC64 code size being larger than other architectures, consuming more memory during compilation.

#### Bug 16: RegExp stack overflow (1 test) [FIXED]

**Status:** Fixed — no longer reproducible (passes 5/5 in all JIT modes). Likely fixed by earlier commits (scratch register refactoring or stack-related fixes).
**Test:** `regexp/over-recursion-with-leaf-nodes.js` — previously `[unhandlable oom] RegExpCompiler`

#### Bug 17: Register pool exhaustion [FIXED]

**Status:** Fixed — scratch register pool refactoring
**Test:** `large-arraybuffers/address-offset-overflow.js` — previously hit `!available_->empty()` at Assembler-ppc64.cpp:1860
**Root cause:** Multiple nested MacroAssembler calls each acquired scratch registers from the pool (r11, r12), exhausting it. Three fixes applied:
1. `ma_cmp(Register, ImmTag, Condition)` now uses `ScratchRegister` (r0) directly instead of acquiring from pool — tag values are 17-bit and always need a temp register, so every tag comparison was consuming a pool register
2. `extractTag(BaseIndex, scratch)` conditionally acquires from pool only when `scratch == ScratchRegister` (r0) — avoids double-acquire when caller already holds a pool register
3. Deferred scratch allocation in `AtomicExchange`/`AtomicFetchOp` — acquire second scratch after `computeEffectiveAddress()` instead of before (matches upstream Bug 2008301 fix for loong64/riscv64)
**Notes:** The test now fails with "got NaN, expected 22" (recategorized under Bug 3, wrong result) instead of a pool exhaustion crash. `check-date-format-xparb.js` also no longer pool-exhausts (recategorized under Bug 15, WarpOracle).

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
| `c47fe3a29a1c` | loadConstantFloat32 sNaN bit-preserving load | C++ double(f) cast quiets sNaN to qNaN | **254→285** |
| Removed WasmBuiltins linkage area adjustment | Was WRONG, caused 62 exception/exnref failures | - | - |
| IsPlausibleStackMapKey return true | Debug-only assertion, match MIPS64/LA64 | - | - |
| PopcntTemp → Invalid() | PPC64 has native popcntd/popcntw | - | - |
| RabaldrScratchI32 = r25 | r10 conflicted with IntArgReg7 | - | - |

**Current test status:** 254 FAIL, 7 TIMEOUT (wasm jit-tests)

**Failure categories (254 FAIL):**
- ~71 SIGSEGV (Exit code -11)
- ~24 tail-calls wrong values (litmus/return_call tests)
- ~23 expected-exception not thrown (RuntimeError/Exception/TypeError)
- ~12 BigInt JSON (test infrastructure issue)
- ~10 f32 wrong value (e.g., basic.js: got 13.37, expected -1.08e-19)
- ~5 conversions integer overflow (RuntimeError from conversions.wast.js)
- ~5 bug1947697 (got 0n, expected 4294967360n)
- ~4 builtin.js (got 0, expected NaN)
- ~4 wasm errors.js / excessive-inlining.js (got false, expected true)
- 2 SIGTRAP (Exit code -5)
- 7 TIMEOUT: bigint/stubs.js (4), gc/arrays.js, gc/cast-abstract.js, gc/limits/struct-fields.js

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
- **Object directory:** `/home/tle/Work/firefox/obj-powerpc64le-unknown-linux-gnu`

### Syncing Source to Remote

From the local Mac (darwin), rsync changes to the remote. The `--delete` flag removes
files on the remote that don't exist locally, including `mozconfig`, so it must be
recreated after each rsync.

```sh
# Rsync (from local Mac)
rsync -az --delete --exclude='.git' --exclude='obj-*' \
  /Users/tle/Work/firefox/ tle@192.168.1.247:/home/tle/Work/firefox/

# Recreate mozconfig on remote (fish shell doesn't support heredoc)
ssh tle@192.168.1.247 'printf "ac_add_options --enable-application=js\nac_add_options --enable-debug\nac_add_options --disable-optimize\nac_add_options --disable-tests\nac_add_options --disable-jemalloc\nmk_add_options AUTOCONF=/usr/bin/autoconf\n" > /home/tle/Work/firefox/mozconfig'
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
obj-powerpc64le-unknown-linux-gnu/dist/bin/js
```

For C++/Rust only changes (no front-end JS/HTML):
```sh
./mach build binaries
```

### Running Tests

**jit-tests** (JIT-specific, ~13,400 tests):
```sh
# Via jit_test.py directly (mach jit-test requires --disable-tests to be off)
python3 js/src/jit-test/jit_test.py obj-powerpc64le-unknown-linux-gnu/dist/bin/js

# With custom timeout (default 150s is too short for some debug-mode oomTests)
python3 js/src/jit-test/jit_test.py --timeout 300 obj-powerpc64le-unknown-linux-gnu/dist/bin/js

# Run a specific test
python3 js/src/jit-test/jit_test.py obj-powerpc64le-unknown-linux-gnu/dist/bin/js basic/testTypedArrayInit.js

# Run a specific directory
python3 js/src/jit-test/jit_test.py obj-powerpc64le-unknown-linux-gnu/dist/bin/js ion/

# With JIT flags (e.g., baseline-only, ion-eager)
python3 js/src/jit-test/jit_test.py --jitflags=--no-ion obj-powerpc64le-unknown-linux-gnu/dist/bin/js
```

**jstests** (ECMAScript conformance, ~50,000 tests):
```sh
python3 js/src/tests/jstests.py obj-powerpc64le-unknown-linux-gnu/dist/bin/js

# With timeout
python3 js/src/tests/jstests.py --timeout 300 obj-powerpc64le-unknown-linux-gnu/dist/bin/js

# Specific test
python3 js/src/tests/jstests.py obj-powerpc64le-unknown-linux-gnu/dist/bin/js non262/TypedArray/filter-validation.js
```

**Running the JS shell interactively:**
```sh
obj-powerpc64le-unknown-linux-gnu/dist/bin/js
# or with specific flags:
obj-powerpc64le-unknown-linux-gnu/dist/bin/js --baseline-eager --no-ion
```

**Running a script:**
```sh
obj-powerpc64le-unknown-linux-gnu/dist/bin/js path/to/script.js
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
