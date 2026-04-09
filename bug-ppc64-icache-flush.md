# Bug: PPC64 JIT crashes — non-atomic 5-instruction load64 patching + missing ICache flush

**Product:** Core
**Component:** JavaScript Engine: JIT
**Severity:** Major

## Summary

We are porting SpiderMonkey's JIT to PPC64 little-endian (POWER9+, ELFv2 ABI). The port is largely functional — 15 test failures remain from an initial 1236. All 15 share one root cause: `FlushICache` is a no-op on PPC64.

## Root Cause

GCC's `__builtin___clear_cache(start, end)` compiles to a single `blr` (return) on PPC64 Linux — a complete no-op. Confirmed by disassembly:

```
flush:
    blr
```

GCC assumes the kernel handles ICache coherency via `mprotect` page protection transitions. SpiderMonkey's `FlushICache` on PPC64 calls `__builtin___clear_cache`, so it does nothing.

PPC64 has incoherent instruction and data caches (unlike x86). The kernel flushes ICache on `mprotect` W^X transitions, which is why the no-op works for ~13,400 tests. The 15 failures indicate code paths that modify JIT code without going through `mprotect`.

## ARM64 Comparison

ARM64 also has incoherent ICache. Its `__builtin___clear_cache` generates a real function call (`bl __clear_cache`) that performs proper cache maintenance. All 15 failing PPC64 tests **pass on ARM64** (tested on aarch64, Fedora, GCC 15.2.1, same SpiderMonkey source).

| | PPC64 | ARM64 |
|---|---|---|
| `__builtin___clear_cache` | no-op (`blr`) | Real (`bl __clear_cache`) |
| conversion.js (7 variants) | FAIL | PASS |
| conversions.wast.js (5) | FAIL | PASS |
| testFloat32-correctness.js (1) | FAIL (intermittent) | PASS |
| waitAsync.js (1) | FAIL | PASS |
| waitAsync-delete-sab.js (1) | FAIL | PASS |

## How Other PPC64 JIT Engines Handle This

Every major PPC64 JIT engine uses explicit `dcbst->sync->icbi->isync`. None rely on `__builtin___clear_cache`.

### QEMU (`util/cacheflush.c`)

```c
// dcbst loop over data-write address
for (p = b; p < e; p += dsize)
    asm volatile ("dcbst 0,%0" : : "r"(p) : "memory");
asm volatile ("sync" : : : "memory");
// icbi loop over instruction-execute address
for (p = b; p < e; p += isize)
    asm volatile ("icbi 0,%0" : : "r"(p) : "memory");
asm volatile ("sync" : : : "memory");
asm volatile ("isync" : : : "memory");
```

- Cache line size: runtime detection via `AT_ICACHEBSIZE`/`AT_DCACHEBSIZE`
- Checks `PPC_FEATURE_ICACHE_SNOOP` for POWER9+ fast path
- Extra `sync` between icbi loop and isync

### LuaJIT (`vm_ppc.dasc`)

```asm
->vm_cachesync:
  // dcbst loop, 32-byte stride
  dcbst r0, CARG1
  ...
  sync
  // icbi loop, 32-byte stride
  icbi r0, CARG3
  ...
  isync
  blr
```

- Cache line size: hardcoded 32 bytes

### Linux kernel (`arch/powerpc/mm/cacheflush.c`)

```c
// clean_dcache_range: dcbst loop + mb(sync)
// invalidate_icache_range: icbi loop + mb(sync) + isync
```

- Cache line size: runtime from device tree
- Extra `sync` (mb) after icbi loop before isync — more conservative

### LLVM compiler-rt (`clear_cache.c`)

```c
// dcbf loop (heavier than dcbst) + sync + icbi loop + isync
```

- Cache line size: hardcoded 32 bytes
- Uses `dcbf` instead of `dcbst`

### Summary Table

| Project | dcbst | sync | icbi | sync | isync | Line Size |
|---------|-------|------|------|------|-------|-----------|
| QEMU | loop | yes | loop | **yes** | yes | Runtime |
| LuaJIT | loop | yes | loop | no | yes | 32 |
| Linux kernel | loop | yes | loop | **yes** | yes | Runtime |
| LLVM compiler-rt | dcbf loop | yes | loop | no | yes | 32 |
| glibc | single | yes | single | no | sync+isync | Per-slot |
| **SpiderMonkey PPC64** | **none** | -- | -- | -- | -- | -- |

The kernel and QEMU both include an extra `sync` after the `icbi` loop before `isync`. This may be important for correctness on some POWER implementations.

## Failing Tests (15 total)

Environment: Fedora 44, ppc64le, POWER9, 64KB pages, GCC 16.0.1, SpiderMonkey standalone js shell, release build (-O2).

- `wasm/conversion.js` (7 variants): SIGTRAP at unpatched trap words in wasm code after ~200+ module compilations. Both `--wasm-compiler=baseline` and `--wasm-compiler=optimizing`. Passes with explicit `gc()` between test iterations.
- `wasm/spec/spec/conversions.wast.js` (5 variants): Same root cause.
- `ion/testFloat32-correctness.js` (1 variant): Intermittent SIGSEGV.
- `atomics/waitAsync.js` (1 variant): SIGSEGV when Ion compiles timeout spin loop while `Atomics.waitAsync` timer fires on a helper thread. Passes with `--no-ion`.
- `atomics/waitAsync-delete-sab.js` (1 variant): Same as waitAsync.js.

All 15 pass under `--no-ion --no-baseline` (interpreter only).

## GDB Analysis

At crash sites, the 5-instruction PPC64 load64 sequence (`lis+ori+sldi+oris+ori`) produces wrong addresses. Raw memory bytes contain correct encodings, but the CPU executes different (stale) instructions — classic ICache incoherency from a prior code region occupant.

## Root Cause: Non-atomic Multi-instruction Patching

PPC64 encodes 64-bit absolute addresses using a 5-instruction sequence (`lis+ori+rldicr+oris+ori`). When `PatchDataWithValueCheck` / `UpdateLoad64Value` patches this sequence, it modifies 4 instruction words sequentially. This is **not atomic** — if the CPU is executing the sequence on another thread or core while it's being patched, it observes a mix of old and new immediate values, producing a garbage address that causes SIGSEGV.

GDB confirms: at crash sites, r11 contains a value that doesn't match the encoded instructions — consistent with a partially-applied patch (e.g., upper half from old value, lower half from new value).

**ARM64 doesn't have this problem** because it uses literal pools: the 64-bit value is stored as data near the code, loaded via a single `ldr x, [pc, #offset]`. Patching is a single aligned 64-bit data write — atomic on ARM64.

All other RISC backends (LA64, MIPS64, RV64) have the same non-atomic patching pattern and likely have latent versions of this bug.

**Where patching happens without protection:**
- `CodeGenerator.cpp:17744-17780`: `PatchDataWithValueCheck` after `linker.newCode()` (code already RX)
- `IonCacheIRCompiler.cpp`: IC stub patching after `linker.newCode()`
- `Assembler-ppc64.cpp`: `PatchWrite_NearCall`, `ToggleCall`, `ToggleToJmp/ToCmp`

## What We Tried

1. **Explicit `dcbst+sync+icbi+isync` (128-byte stride):** Made things worse. Likely because (a) missing `sync` after icbi loop, and (b) 128-byte stride too large (should be 32).
2. **`FlushExecutionContextForAllThreads()` (membarrier):** No improvement.
3. **ICache flush after code sweep in `ExecutableAllocator::poisonCode`:** Partial fix (testFloat32 intermittently).
4. **Revert to no-op:** Same 15 failures.

## Questions for Upstream

1. Are there code paths that modify JIT code memory without calling `ReprotectRegion` (and thus without triggering `mprotect`)? Code patching, IC stubs, and link buffer finalization are candidates.
2. `ExecutableAllocator::poisonCode` skips ICache flush ("We don't flush the ICache here to not add extra overhead"). On PPC64, should this path flush since the kernel only flushes on `mprotect`?
3. For concurrent JIT compilation (Ion off-thread, helper thread async ops), is `FlushICache` assumed to be sufficient, or is `FlushExecutionContextForAllThreads` also needed?
4. Does `AutoWritableJitCode` go through `mprotect` on both W->RX transitions?

## Workarounds

- `gc()` between heavy module creation sequences fixes conversion.js
- `--no-ion` fixes waitAsync variants
- `--no-ion --no-baseline` (interpreter only) passes all 15
