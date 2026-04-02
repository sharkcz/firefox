/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef jit_ppc64_MacroAssembler_ppc64_h
#define jit_ppc64_MacroAssembler_ppc64_h

#include "jit/MoveResolver.h"
#include "jit/ppc64/Assembler-ppc64.h"
#include "wasm/WasmBuiltins.h"

namespace js {
namespace jit {

enum LoadStoreSize {
  SizeByte = 8,
  SizeHalfWord = 16,
  SizeWord = 32,
  SizeDouble = 64
};

enum LoadStoreExtension { ZeroExtend = 0, SignExtend = 1 };

static Register CallReg = r12;

struct ImmShiftedTag : public ImmWord {
  explicit ImmShiftedTag(JSValueShiftedTag shtag) : ImmWord((uintptr_t)shtag) {}
  explicit ImmShiftedTag(JSValueType type)
      : ImmWord(((uintptr_t)JSVAL_TYPE_TO_SHIFTED_TAG(type))) {}
};

struct ImmTag : public Imm32 {
  explicit ImmTag(JSValueTag tag) : Imm32(tag) {}
};

class ScratchTagScope : public AutoRegisterScope {
 public:
  ScratchTagScope(MacroAssembler& masm, const ValueOperand&)
      : AutoRegisterScope(masm, ScratchRegister) {}
};

class ScratchTagScopeRelease {
  ScratchTagScope* ts_;

 public:
  explicit ScratchTagScopeRelease(ScratchTagScope* ts) : ts_(ts) {
    ts_->release();
  }
  ~ScratchTagScopeRelease() { ts_->reacquire(); }
};

class MacroAssemblerPPC64 : public Assembler {
 public:
  // Stub -- methods will be fleshed out later.
};

class MacroAssemblerPPC64Compat : public MacroAssemblerPPC64 {
 public:
  using MacroAssemblerPPC64::MacroAssemblerPPC64;

  void buildFakeExitFrame(Register scratch, FakeExitFrame* f) {
    MOZ_CRASH("PPC64 MacroAssembler stub");
  }
  void buildOOLFakeExitFrame(void* fakeReturnAddr) {
    MOZ_CRASH("PPC64 MacroAssembler stub");
  }

  void moveFloat32(FloatRegister src, FloatRegister dest) {
    MOZ_CRASH("PPC64 MacroAssembler stub");
  }

  void profilerEnterFrame(Register framePtr, Register scratch) {
    MOZ_CRASH("PPC64 MacroAssembler stub");
  }
  void profilerExitFrame() { MOZ_CRASH("PPC64 MacroAssembler stub"); }

  void abiret() { MOZ_CRASH("PPC64 MacroAssembler stub"); }
};

typedef MacroAssemblerPPC64Compat MacroAssemblerSpecific;

}  // namespace jit
}  // namespace js

#endif /* jit_ppc64_MacroAssembler_ppc64_h */
