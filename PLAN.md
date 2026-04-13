# PPC64 JIT Port Plan for Firefox 151+

## Context

- **Current Firefox:** 151.0a1 at `/Users/tle/Work/firefox`
- **Old PPC64 fork:** Firefox 86.0a1 (Nov 2021, by @classilla / @chmeeedalf) at `/Users/tle/Work/gecko-dev`, commit `269883e420`
- **Old fork:** 21 files, ~20,849 lines in `js/src/jit/ppc64/` -- NO build system integration, NO WASM, NO simulator
- **Target:** PPC64 little-endian, ELFv2 ABI, POWER9+ (ISA v3.0B)
- **Reference backend:** LoongArch64 (LA64) -- 20 files, ~24,796 lines. Added post-FF86, 64-bit RISC with link register, closest architectural match.
- **Remote test machine:** `tle@192.168.1.247` (ppc64le)

## Status (2026-04-12)

**SpiderMonkey JIT: FULLY WORKING**

- **jit-tests:** 0 failures / ~13,400 tests (GCC release build, ppc64le POWER9)
- **jstests:** 0 PPC64-specific regressions (4 pre-existing non-PPC64 failures: JSPI feature flag, RegExp Unicode data)
- 1 timeout: bug1510684.js (pre-existing, not PPC64-specific)

**Full Firefox build:** Builds successfully with GCC + lld linker. Binary at `obj-ff-ppc64/dist/bin/firefox`.

**Debug+opt results (--enable-debug --enable-optimize):**

| Build | Failures | Notes |
|-------|----------|-------|
| Debug+opt (clang) | 8-9 | 2-3 intermittent Bug 2 + 6 common |

Common debug-only failures (4 tests / 6 variants):
- wasm/gc/cast-abstract.js (4 variants) — SIGSEGV in wasm GC downcast
- basic/bug1532265.js (1) — ReentrancyGuard assert in oomTest
- strings/bug1994989.js (1) — double free in oomTest

Intermittent: compare-select-i32-i64.js (2-3 variants) — Bug 2 bailout loop.

All debug-only failures pass in release builds on both compilers.

**Scratch pool refactoring (2026-04-11):** Eliminated 3 debug-only crashes by replacing `ma_cmp(ImmTag)` scratch acquisition with `branchTestTag()` helper using xoris+cmplwi. Applied to all 18 Address/BaseIndex overloads, 9 ValueOperand overloads, and testObjectSet/testUndefinedSet/testNullSet. Audit confirmed no remaining scratch pool exhaustion patterns that cause crashes.

**Remaining work:**
1. Upstream submission — squash 1026 commits into reviewable patch series
2. Clang support for full Firefox — blocked by NSS `ppc-gcm.s` assembly (GAS-style semicolons)
3. glslopt C11 threads patch for glibc 2.41+ ([Bug 2030493](https://bugzilla.mozilla.org/show_bug.cgi?id=2030493))
4. Wasm SIMD support (see details below)

### Wasm SIMD Implementation Plan

**Status:** 19 crash stubs in Lowering + CodeGenerator. No instruction encodings for VMX/AltiVec/VSX vectors in the assembler. `moz.configure` blocks `--enable-wasm-simd` for PPC64.

**Target:** PPC64LE only (no BE support needed). On LE, register lane order matches Wasm SIMD's LE convention — standard VSX loads/stores produce correct results without byte-swap.

**CPU support:** Both POWER8 and POWER9, with runtime detection (`CPUInfo::HasPOWER9()`). POWER9-specific fast paths for lane extract/insert (`vextublx`/`vinsblx`), popcount (`vpopctb`), count trailing zeros (`vctzb`/`vctzw`). POWER8 gets fallback sequences (scalar roundtrip for lane ops, lookup table or bit manipulation for popcount/ctz).

**AltiVec/VSX fitness:** Strong. `vperm` directly implements `I8x16Shuffle`; full integer SIMD (i8x16 through i64x2); full float SIMD (f32x4, f64x2) via VSX. Main gaps: no i64x2 multiply (needs emulation), bitmask extraction needs multi-instruction sequence.

**Work breakdown (~4,000-6,000 lines):**

| File | Effort | Description |
|------|--------|-------------|
| `moz.configure` | ~5 lines | Add `ppc64` to SIMD-allowed CPUs, add `SupportsWasmSimd()` |
| `Architecture-ppc64.h` | Significant | Add `Simd128` to FloatRegisters::Kind, expand SetType to 96+ bits, define ReturnSimd128Reg/ScratchSimd128Reg, update NonVolatileMask (VR20-31 are callee-saved) |
| `Assembler-ppc64.h/.cpp` | ~200-500 lines | VMX/VSX instruction encodings (vaddu*, vmul*, vperm, vsel, vcmp*, vand/vor/vxor, lvx/stvx, lxv/stxv) |
| `MacroAssembler-ppc64.h/.cpp` | ~1000-2000 lines | SIMD helpers, wasmLoad/StoreSimd, PushRegsInMask/PopRegsInMask for 128-bit |
| `Lowering-ppc64.cpp` | ~400-600 lines | Replace 11 stubs with per-SimdOp register constraints |
| `CodeGenerator-ppc64.cpp` | ~1500-2500 lines | Replace 19 stubs with ~230 SimdOp case implementations |

**Known browser crash:**

#### Bug 16: Wasm tiering crash on content-heavy pages [WORKAROUND IN PLACE]

**Symptom:** Content process SIGSEGV at small addresses (PC=0x188, 0xec30, 0x300c). Backtraces initially appeared to show irregexp or IC stub code, but these were **stale stack frames** — the crash corrupted the call stack, causing the unwinder to pick up frames from prior function calls.

**Actual root cause: Wasm tier-1→tier-2 dispatch loads corrupt function pointer from tiering jump table.**

**Root cause (hypothesis):** The irregexp code generator uses `PatchDataWithValueCheck` to patch label offsets and backtrack code base addresses into load64 literal pool stanzas. On PPC64, each load64 stanza is 8 instructions (mflr/bcl/mflr/mtlr/ld/b/.quad). The patching writes to `inst+6..inst+7` (the `.quad` data).

The irregexp code also calls C++ helper functions (`GrowBacktrackStack`, `CaseInsensitiveCompare`, `IsCharacterInRangeArray`) via `callWithABI`, which embeds function pointers in separate load64 stanzas. If a `labelPatch` accidentally targets or overlaps a `callWithABI` stanza, it overwrites the function pointer with a small code offset like `0x188`.

**Evidence:**
- Crash PC = `0x188` = null + vtable-like offset, loaded via `mtctr r12; bctrl`
- LR points to `irregexp::Execute` just after `CALL_GENERATED_1(function, &data)` — the regexp code was executing
- r25 = regexp code base address (matches `code` parameter in backtrace)
- The crash does NOT reproduce in the SM shell jit-tests (regexp tests pass)
- The crash does NOT reproduce with JIT disabled (`--setpref javascript.options.ion=false`)
- Works fine on non-JIT Firefox

**Files involved:**
- `js/src/irregexp/RegExpNativeMacroAssembler.cpp:1053-1062` — label and backtrack patching
- `js/src/jit/ppc64/Assembler-ppc64.cpp:1704-1714` — `PatchDataWithValueCheck`
- `js/src/jit/ppc64/Assembler-ppc64.cpp:1659-1666` — `UpdateLoad64Value`
- `js/src/jit/ppc64/MacroAssembler-ppc64.h:758-771` — `movWithPatch`
- `js/src/jit/ppc64/MacroAssembler-ppc64.cpp:566-582` — `call(ImmPtr)`

**Update (2026-04-12):** Added assertion to `UpdateLoad64Value` — it does NOT fire. The literal pool stanzas are correct. The corruption comes from a different path.

A second crash on vanityfair.com shows `PC=0x300c` in IC stub code: `ld r4,[r3+40]; ld r4,[r4]; mtctr r4; bctrl`. The function pointer `0x300c` was loaded via double dereference from an object field — NOT from a literal pool. This is a separate bug from the regexp crash.

Both crashes share the pattern of small values appearing where absolute function pointers should be.

**IC stub crash analysis (vanityfair.com, PC=0x300c):**
JIT code does `ld r4,[r3+40]; ld r4,[r4]; callJit(r4)`. This is loading a JitCode entry point via double dereference from an object field. The value `0x300c` is at `**(r3+40)` — either the object slot or the JitCode's raw pointer is corrupted.

The `callJit(Register)` path (`call(Register)` → `movePtr(r4, r12); mtctr r12; bctrl`) is correct. The bug is in the DATA, not the code generation.

**All 13,400 SM shell jit-tests pass.** The crash only occurs with real browser DOM objects.

**Bisect results (2026-04-12, Google Maps — reliable crasher):**
- Full Ion: CRASHED
- No Ion: survived (hung — too slow without JIT)
- No LICM: survived (hung)
- No sink: survived (hung)
- No edge case analysis: survived (hung)
- No inlining / No GVN / No range analysis / offthread off / no native regexp: CRASHED

The "survived" cases are not truly functional — they hang because the page is too slow without those optimizations. The crash requires Ion's LICM, sink, or edge case analysis to be active. However, disabling these just makes the page hang (too slow) — not truly "fix" it. Only disabling Ion entirely prevents the crash.

**Deep investigation (2026-04-12):**
- Scratch pool conflict: ruled out — r11/r12 are excluded from CacheIR allocator
- GC pointer relocation: `TraceOneDataRelocation` + `UpdateLoad64Value` + `FlushICache` looks correct
- Nursery barriers: handled via `embedsNurseryPointers_` + store buffer
- `loadPrivate`: just `loadPtr` (64-bit load), same as x64
- `loadJitCodeRaw`: `loadPrivate(func+40) + loadPtr(dest+0)` matches crash disassembly exactly
- The crash value `0x3124` looks like a code-internal offset, not a valid pointer
- Core dump register analysis shows r4 ≠ r12 after `mr r12, r4`, which is physically impossible — suggests the core dump register state may not be fully reliable for the crashing thread on PPC64

**Next steps:** Need dynamic tracing (hardware watchpoint on BaseScript::jitCodeRaw_, or `perf record` with LBR to capture the last branch before crash). Cannot reproduce in SM shell — requires real DOM objects.

**Ruled out:**
- I-cache coherency: `MEMBARRIER_CMD_PRIVATE_EXPEDITED_SYNC_CORE` works on PPC64 (syscall 365, NOT 324). Earlier Python test used the wrong syscall number.
- GC compacting: crash reproduces with `gc_compacting=false`.
- Literal pool patching: assertion in `UpdateLoad64Value` doesn't fire.
- The IC stub crash (`ld r4,[r3+40]; ld r4,[r4]; callJit(r4)`) loads r4 from an object, but r4 in the core dump differs from CTR — the function pointer was 0x300c when called but r4 was modified by the time the dump was taken, suggesting the fault address is genuinely 0x300c (not stale cache).

**Critical finding (2026-04-13): NOT an irregexp or Ion bug.**

Disabling ALL JIT tiers (`ion=false`, `baselinejit=false`, `native_regexp=false`) — confirmed prefs took effect in `prefs.js` — the crash STILL occurs. The new crash is at `PC=CTR=r12=0xec30` (different from the original 0x188 but same pattern: small value as function pointer).

The crashing code is in a **JIT trampoline** (always-generated, not controlled by those prefs):
```
ld r19, 80(r18)        ; load from object
ld r11, 22624(r19)     ; load function pointer from dispatch table
mtctr r11              ; r11 = 0xec30 (garbage)
bctr                   ; CRASH
```

The dispatch table entry at offset 22624 (0x5860) contains a bad value. The code memory at the crash site was in the JIT executable pool (`0x332be6190000-0x332be6f80000`), confirming this is trampoline code.

**This means the bug is in the trampoline/stub infrastructure** — code generated in `Trampoline-ppc64.cpp` or the VM entry/exit stubs. These are always active regardless of JIT tier prefs. The crash involves loading a corrupted function pointer from a dispatch table, suggesting either:
1. A wrong offset in the trampoline's table lookup (off-by-N in struct layout)
2. A GC-related pointer invalidation in stub data
3. A PPC64-specific ABI mismatch in how trampolines set up calls

**Root cause identified (2026-04-13): Wasm tiering jump table dispatch.**

Disabling Wasm (`javascript.options.wasm=false`) — Google Maps SURVIVES. The crash is in the **Wasm tiering prologue**: `Instance->jumpTable_[funcIndex]` loads a garbage value.

The crashing code is the Wasm tier-1→tier-2 dispatch prologue:
```
ld r19, 80(r18)        ; r19 = Instance->jumpTable_  (r18 = InstanceReg)
ld r11, 22624(r19)     ; r11 = jumpTable_[2828]  (func #2828)
mtctr r11              ; garbage value 0xec30
bctr                   ; CRASH
```

Key files: `wasm/WasmFrameIter.cpp:1066-1069` (tiering prologue codegen), `wasm/WasmCode.h` (JumpTables class), `wasm/WasmInstance.h` (Instance::offsetOfJumpTable).

**Confirmed (2026-04-13):** `wasm_optimizingjit=false` (baseline-only, no tiering) — Google Maps SURVIVES initially. But JetStream 3.0 crashes even with tiering disabled — the bug is BROADER than tiering.

**Root cause found (JetStream crash):** A load64 literal pool stanza in Wasm-generated code contains `0x1ae0` (a small code offset) instead of an absolute function pointer. The stanza was **never patched/relocated** to an absolute address. This is the same class of bug across all crashes:
- 0x188 (Google Maps) — unpatched code offset in literal pool
- 0xec30 (Google Maps, all-JIT-disabled) — unpatched value from Wasm dispatch table 
- 0x1ae0 (JetStream) — unpatched literal pool value `0x0000000000001ae0`

**The core bug is in PPC64's long-branch resolution for Wasm code.** When a branch exceeds 26-bit range, `bind()` at line 1419-1422 of `Assembler-ppc64.cpp` detects a pre-existing load64 stanza (bcl marker) and calls `addLongJump` to create a CodeLabel for later patching. The CodeLabel should be collected into `linkData.internalLinks` and processed by `StaticallyLink` → `Bind()`, which calls `UpdateLoad64Value(inst, base + target)`. But the stanza retains its raw buffer offset (e.g., 0x1ae0) — meaning the CodeLabel is lost or `Bind()` was called with base=0.

**Resolution (2026-04-13):** Both bugs traced to the same root cause — missing `addLongJump` in PPC64's `ma_b()` for bound out-of-range labels. The fix in `ma_b()`, `call(Label*)`, and `jump(Label*)` resolved both the baseline codegen crash AND the tiering dispatch crash (tier-2 code had unpatched long branches, causing cascading corruption in the tiering jump table).

Wasm tiering re-enabled. Google Maps, JetStream 3.0, and Speedometer 3.1 all work.

#### Bug 17: JIT infinite loop on Speedometer TodoMVC-jQuery [FIXED]

**Symptom:** Content process spins at 100% CPU in JIT-generated code during Speedometer 3.1 TodoMVC-jQuery test.

**Root cause:** `PatchWrite_NearCall` (OSI invalidation) wrote a load64 stanza into r16 (SavedScratchRegister) where the `.quad` target pointed to the `bctrl` instruction within the stanza itself — an infinite self-call.

**Investigation method:** Added a sanity check in `PatchWrite_NearCall` that detects when `dest` falls inside the stanza `[start, start+40)`, and a second check in `Ion.cpp` invalidation loop comparing `osiPatchPoint` vs `invalidateEpilogue`. This revealed:
```
osiOff=0x139c epiOff=0x13c0 → difference = 0x24 = 36 bytes
```
The invalidation epilogue was only 36 bytes after the last OSI point — INSIDE the 40-byte patch region.

**Fix:** `generateInvalidateEpilogue()` in `CodeGenerator-ppc64.cpp` padded only 8 bytes (2 nops) before the epilogue label. On PPC64, `PatchWrite_NearCallSize = 40` bytes. The last OSI call stanza can extend up to 40 bytes past its start offset. Changed padding from `sizeof(void*)` to `PatchWrite_NearCallSize()` to ensure the epilogue is always past any stanza.

**Instrumentation methodology (reusable for similar issues):**
1. Add a bounds check in `PatchWrite_NearCall`: if `dest` is inside `[inst, inst+10)`, print diagnostic and/or trap
2. Add offset logging in the caller (`Ion.cpp` invalidation loop): print `osiOff`, `epiOff`, `resumePC`, `codeSize`
3. The overlap between stanza range and epilogue offset immediately reveals insufficient padding
4. This same pattern may apply to other PPC64 code paths that assume small instruction sizes — always check that padding/spacing accounts for `PatchWrite_NearCallSize = 40` bytes

**Known debug-only issues (not blocking upstream):**
- 2 oomTest crashes (bug1532265, bug1994989) — assembler buffer OOM interaction
- 2-3 Bug 2 bailout loop (compare-select-i32-i64) — intermittent, off-thread compilation
- 4 wasm GC cast (cast-abstract.js) — SIGSEGV in GC type downcasts

**Test machine:** `tle@192.168.1.247` — Fedora 44, ppc64le, POWER9, 32 cores, 64GB RAM, GCC 16.0.1, clang 22.1.1

**Build notes:**
- Full Firefox build with GCC is extremely memory-hungry. `-j8` and above cause OOM on 64GB RAM (GCC linking large TUs like libxul can use several GB per process).
- **Use `-j4` for full builds** (`./mach build -j4`). Safe ceiling for 64GB.
- `./mach build binaries` only works if a prior full build completed successfully. After a clobber or interrupted build, must do a full `./mach build`.
- Always use `nohup` + redirect to `/tmp/build.log` for long builds so they survive SSH drops:
  `nohup bash -c "MOZCONFIG=obj-ff-ppc64/.mozconfig ./mach build -j4 > /tmp/build.log 2>&1" &`
- Mozconfig: `obj-ff-ppc64/.mozconfig` (release, GCC, lld, no tests, no debug)

### Lessons Learned — PPC64 Long-Branch and Stanza Bugs (2026-04-13)

**Root cause:** PPC64's `ma_b()`, `call(Label*)`, and `jump(Label*)` had no long-range path for already-bound labels. When a label was bound but beyond the instruction's displacement range, the code either wrote raw buffer offsets into load64 stanzas (never relocated to absolute addresses) or fell through to the unbound-label trap path (never resolved). This caused browser crashes (Wasm), infinite loops (Ion OSI), and stale code offsets across all JIT tiers.

**Why other backends don't have this bug:**

| Backend | How bound out-of-range is handled |
|---------|-----------------------------------|
| x86/x64 | N/A — `rel32` covers all JIT code (process-wide 2GB limit) |
| ARM64 | Trusts 128MB process limit for `B`/`BL`; conditional branches use `LabelIsOutOfRange` + invert-and-skip |
| LA64/MIPS64 | **Always** emit long form for bound labels (`ma_liPatchable + addLongJump`), never attempt short |
| RISC-V64 | `isNear()` / `BranchShort()` return-value check, fallback to `auipc+jalr` |
| PPC64 (was buggy) | Only handled unbound labels with trap stanzas; bound out-of-range silently produced wrong code |

**Why jit-tests didn't catch it:**
1. Shell tests compile single functions — labels within one function are always in range
2. Wasm test modules are small (<100 functions); browser loads 3000+ function modules (Google Maps)
3. OSI invalidation overlap requires Ion invalidation under type pressure — rare in synthetic tests
4. The bug is data-dependent: only manifests when code size exceeds ~32KB (conditional) or ~64MB (unconditional)

**Audit pattern for future porting work:** Every `label->bound()` path must have both short AND long forms:
```
if (label->bound()) {
    if (inRange(offset)) { /* short branch */ return; }
    // MUST have long-range path here:
    // 1. Emit load64 stanza with INVALID_OFFSET placeholder
    // 2. Call addLongJump(stanza, target) to register for relocation
    // 3. Emit mtctr + bctr (or bctrl for calls)
}
// Unbound: emit trap stanza for later resolution by bind()
```

**PPC64-specific size assumptions to audit:**
- `PatchWrite_NearCallSize = 40 bytes` (10 instructions) — any padding or spacing that assumes smaller call sizes (e.g., `sizeof(void*)` = 8) will be insufficient
- `ensureOsiSpace` pads 40 bytes between OSI points — but the invalidation epilogue also needs 40 bytes of clearance
- Conditional branches (BC-form) have only 16-bit displacement (±32KB); unconditional branches (B-form) have 26-bit (±32MB)

### Key Fixes (2026-04-09 — 2026-04-10)

| Commit | Fix | Impact |
|--------|-----|--------|
| `6bc67a94b9b9` | Zero-extend wasm i32 args in builtin thunks | -116 failures |
| `6f641d003177` | fcpsgn for copysign (replaces broken branch-based impl) | -1 |
| `bed5f07badaa` | QEMU-style FlushICache (dcbst+sync+icbi+sync+isync) | testFloat32 intermittent fix |
| `c2ee4bf17d90` | Eliminate ScratchRegister (r0) — pool-based only | Enables literal pool, fixes testFloat32 |
| `ae37ee0b016f` | Literal pool load64 (atomic 8-byte data patching) | -2 (waitAsync) |
| `3bc72508f754` | Fix DoubleCondition branch offset in ma_b | -12 (conversion/trunc_sat) |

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
- r0=NonAllocatable (not base in ld/st), r1=SP, r2=TOC, r3=ReturnReg, r11/r12=ScratchPool (2 regs), r13=TLS, r16=SavedScratch, r31=FP
- f0=ScratchDoubleReg, f1=ReturnDoubleReg
- 8 GPR args (r3-r10), 13 FPR args (f1-f13)
- 64-bit immediates via PC-relative literal pool (mflr/bcl/mflr/mtlr/ld/b/.quad = 8 instructions)
- Branches via trap word placeholders, resolved to short or long (load-to-CTR + bctr)
- POWER9 instructions: cnttzd, cnttzw, xxbrd, mtvsrd/mfvsrd, fcpsgn, popcntd/w
- No SIMD support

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

**jit-test results — GCC release build (`obj-sm-release`, 2026-04-12): 0 failures.** 1 timeout (bug1510684.js, pre-existing).

**jit-test results — clang debug+opt build (`obj-sm-dbgopt`, 2026-04-12):**

| Category | Variants | Tests | Notes |
|----------|----------|-------|-------|
| Bug 2 (bailout loop) | 2-3 | compare-select-i32-i64.js | Debug-only, intermittent |
| wasm/gc/cast-abstract | 4 | wasm/gc/cast-abstract.js | Debug-only, SIGSEGV in GC downcast |
| oomTest crashes | 2 | bug1532265.js, bug1994989.js | Debug-only, OOM interaction |
| **Total** | **8-9** | **4 unique tests** | |

**jstest results (debug+opt):** PASS except pre-existing non-PPC64 regressions (JSPI feature flag, Intl locale data, RegExp unicode data).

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

**Tests affected (debug only, bailout loop):** compare-select-i32-i64.js (2-3 variants, intermittent). conversion.js, conversions.wast.js, bug1762899.js are now FIXED.

### Phase 3f: WASM Bug Fixes [DONE]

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
| + FlushExecutionContext isync | 15 | 12 | wasm debug+opt only |
| GCC release build (2026-04-09) | 132 | 0 | First proper wasm-enabled release run |
| + i32 zero-extend in builtin thunks | 16 | 0 | -116 (Bug 4) |
| + fcpsgn for copysign | 15 | 0 | -1 (bug1762899) |
| + QEMU-style FlushICache | 14 | 0 | testFloat32 intermittent fix |
| + Eliminate ScratchRegister (r0) | 14 | 0 | Enables literal pool |
| + Literal pool load64 | 13 | 0 | -2 (waitAsync) |
| + DoubleCondition branch offset fix | **0** | **0** | **-12 (conversion/trunc_sat). ALL PASS.** |

**How to run tests (on `tle@192.168.1.247`):**
```bash
cd ~/Work/firefox
python3 js/src/jit-test/jit_test.py obj-sm-release/dist/bin/js --timeout 300
python3 ./mach jstests --timeout 300  # needs mozconfig pointing at target build
```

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

## Phase 6: Simulator [DONE]

Enables cross-development and testing on x86_64/ARM64 hosts.

| File | Est. Lines |
|------|------:|
| `Simulator-ppc64.h` | ~380 |
| `Simulator-ppc64.cpp` | ~4,400 |
| `GenerateABIFunctionType.py` additions | ~80 |
| Build system / integration changes | ~50 (across 10 files) |

---

## Execution Status

1. **Phase 0** — Build system [DONE]
2. **Phase 1** — Shared header wiring [DONE]
3. **Phase 2** — Stub files in `js/src/jit/ppc64/` [DONE]
4. **Phase 3a** — Assembler-ppc64.h/cpp [DONE]
5. **Phase 3b** — MacroAssembler/CodeGen/Lowering stubs [DONE]
6. **Phase 3c** — Trampoline + critical path implementations [DONE]
7. **Phase 3d** — CodeGenerator, Lowering, MacroAssembler stubs [DONE]
8. **Phase 3e** — Runtime Bug Fixes [DONE]
9. **Phase 4** — WASM implementation [DONE]
10. **Phase 3f** — WASM bug fixes [DONE]
11. **Phase 5** — RegExp + Misc [DONE]
12. **Full Firefox build** — [DONE — GCC + lld]
13. **0 jit-test failures on GCC release** — [DONE]
14. **0 jstest PPC64-specific regressions** — [DONE]
15. Debug build testing — [DONE — 8-9 failures, all pre-existing non-scratch-pool issues]
16. Clang support — [TODO — NSS ppc-gcm.s]
17. Upstream submission — [IN PROGRESS — cleanup done, squashing pending]
18. **Phase 6** — Simulator [DONE — 91% jit-test pass rate]

### Phase 6 Status: Simulator

**Builds on:** macOS aarch64, ARM64 Linux (Fedora 43). Zero warnings.

**jit-test results (ARM64 Linux, 2026-04-11):** 1,149 failures / ~13,400 tests (**91.4% pass rate**)
- 619 wrong results (exit code 3)
- 532 crashes (SIGSEGV)
- 0 timeouts

**Working:** Arithmetic, strings, objects, arrays, closures, classes, arrow functions, regex, Map/Set, Promises, generators, try/catch, switch, loops (local & let), template literals, destructuring, spread, async/await, Proxy, recursion, conditionals, bitwise ops.

**Known remaining issues:**
- FP-intensive loops with mixed int/float operations crash (suspected additional instruction decode issue)
- Some complex baseline-compiled code paths crash (stack corruption from recursive `callInternal`)
- ~619 tests produce wrong results (likely FP precision or specific instruction behavior)

**Critical bugs fixed:**
- `end_sim_pc` must be 4-byte aligned (blr masks `& ~3`)
- MD-form split bit fields: mb[0:4] in bits 10:6, mb[5] in bit 5 → decode as `bits(10,6) | (bit(5) << 5)`. **Not** `bits(10,5)` directly.
- MD-form SH: sh[0:4] in bits 15:11, sh[5] in bit 1 → `bits(15,11) | (bit(1) << 5)`.
- Same split pattern in `sradi` (XS-form).
- Always verify simulator field decode against the assembler's `DEF_MDFORM` / `DEF_XSFORM` encode macros.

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
