/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "jit/ppc64/Architecture-ppc64.h"

#ifndef JS_SIMULATOR
#  include <sys/auxv.h>
#endif

#include "jit/FlushICache.h"  // js::jit::FlushICache
#include "jit/RegisterSets.h"

namespace js {
namespace jit {

Registers::Code Registers::FromName(const char* name) {
  for (size_t i = 0; i < Total; i++) {
    if (strcmp(GetName(i), name) == 0) {
      return Code(i);
    }
  }

  return Invalid;
}

FloatRegisters::Code FloatRegisters::FromName(const char* name) {
  for (size_t i = 0; i < Total; i++) {
    if (strcmp(GetName(i), name) == 0) {
      return Code(i);
    }
  }

  return Invalid;
}

FloatRegisterSet FloatRegister::ReduceSetForPush(const FloatRegisterSet& s) {
#ifdef ENABLE_WASM_SIMD
#  error "Needs more careful logic if SIMD is enabled"
#endif

  LiveFloatRegisterSet ret;
  for (FloatRegisterIterator iter(s); iter.more(); ++iter) {
    ret.addUnchecked(FromCode((*iter).encoding()));
  }
  return ret.set();
}

uint32_t FloatRegister::GetPushSizeInBytes(const FloatRegisterSet& s) {
#ifdef ENABLE_WASM_SIMD
#  error "Needs more careful logic if SIMD is enabled"
#endif

  return s.size() * sizeof(double);
}

uint32_t FloatRegister::getRegisterDumpOffsetInBytes() {
#ifdef ENABLE_WASM_SIMD
#  error "Needs more careful logic if SIMD is enabled"
#endif

  return encoding() * sizeof(double);
}

static bool sPOWER9Detected = false;
static bool sCPUFlagsComputed = false;

void ComputePPC64Flags() {
  if (sCPUFlagsComputed) {
    return;
  }
  sCPUFlagsComputed = true;
#ifndef JS_SIMULATOR
  unsigned long hwcap2 = getauxval(AT_HWCAP2);
  // PPC_FEATURE2_ARCH_3_00 = 0x00800000 (ISA 3.0 / POWER9)
  sPOWER9Detected = (hwcap2 & 0x00800000) != 0;
  // Allow forcing POWER8 mode for testing: MOZ_PPC64_FORCE_POWER8=1
  const char* forceP8 = getenv("MOZ_PPC64_FORCE_POWER8");
  if (forceP8 && forceP8[0] == '1') {
    sPOWER9Detected = false;
  }
#endif
}

bool HasPOWER9() {
  MOZ_ASSERT(sCPUFlagsComputed);
  return sPOWER9Detected;
}

bool CPUFlagsHaveBeenComputed() { return sCPUFlagsComputed; }

uint32_t GetPPC64Flags() { return sPOWER9Detected ? 1 : 0; }

#ifndef JS_SIMULATOR
// Cache line sizes, detected once at startup from ELF auxiliary vector.
// Fallback to 32 bytes (safe minimum per LuaJIT/LLVM compiler-rt).
static size_t sDCacheLineSize = 0;
static size_t sICacheLineSize = 0;

static void EnsureCacheLineSizes() {
  if (MOZ_LIKELY(sICacheLineSize != 0)) {
    return;
  }
  sICacheLineSize = getauxval(AT_ICACHEBSIZE);
  sDCacheLineSize = getauxval(AT_DCACHEBSIZE);
  if (!sICacheLineSize) {
    sICacheLineSize = 32;
  }
  if (!sDCacheLineSize) {
    sDCacheLineSize = 32;
  }
}
#endif

void FlushICache(void* code, size_t size) {
#if defined(JS_SIMULATOR)
  js::jit::SimulatorProcess::FlushICache(code, size);
#else
  // PPC64 has incoherent I/D caches. GCC's __builtin___clear_cache is a
  // no-op on PPC64 Linux, so we implement the flush explicitly.
  // This follows the same approach as QEMU (util/cacheflush.c) and the
  // Linux kernel (arch/powerpc/mm/cacheflush.c):
  //   dcbst loop -> sync -> icbi loop -> sync -> isync
  if (!size) {
    return;
  }
  EnsureCacheLineSizes();

  uintptr_t start = reinterpret_cast<uintptr_t>(code);
  uintptr_t end = start + size;

  // Step 1: Write back data cache to memory.
  for (uintptr_t addr = start & ~(sDCacheLineSize - 1); addr < end;
       addr += sDCacheLineSize) {
    asm volatile("dcbst 0, %0" : : "r"(addr) : "memory");
  }
  asm volatile("sync" ::: "memory");

  // Step 2: Invalidate instruction cache.
  for (uintptr_t addr = start & ~(sICacheLineSize - 1); addr < end;
       addr += sICacheLineSize) {
    asm volatile("icbi 0, %0" : : "r"(addr) : "memory");
  }
  // The extra sync before isync matches the Linux kernel and QEMU.
  // It ensures all icbi operations complete before the pipeline flush.
  asm volatile("sync" ::: "memory");
  asm volatile("isync" ::: "memory");
#endif
}

void FlushExecutionContext() {
#if !defined(JS_SIMULATOR)
  // PPC64's isync flushes the instruction pipeline on the current core,
  // ensuring any previously invalidated icache entries are discarded and
  // instructions are re-fetched from coherent memory.
  asm volatile("isync" ::: "memory");
#endif
}

}  // namespace jit
}  // namespace js
