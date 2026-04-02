/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef jit_ppc64_Assembler_ppc64_h
#define jit_ppc64_Assembler_ppc64_h

#include "jit/CompactBuffer.h"
#include "jit/JitCode.h"
#include "jit/JitSpewer.h"
#include "jit/ppc64/Architecture-ppc64.h"
#include "jit/shared/Assembler-shared.h"
#include "jit/shared/Disassembler-shared.h"
#include "jit/shared/IonAssemblerBuffer.h"
#include "wasm/WasmTypeDecls.h"

namespace js {
namespace jit {

// GPR register constants.
static constexpr Register r0{Registers::r0};
static constexpr Register r1{Registers::r1};
static constexpr Register r2{Registers::r2};
static constexpr Register r3{Registers::r3};
static constexpr Register r4{Registers::r4};
static constexpr Register r5{Registers::r5};
static constexpr Register r6{Registers::r6};
static constexpr Register r7{Registers::r7};
static constexpr Register r8{Registers::r8};
static constexpr Register r9{Registers::r9};
static constexpr Register r10{Registers::r10};
static constexpr Register r11{Registers::r11};
static constexpr Register r12{Registers::r12};
static constexpr Register r13{Registers::r13};
static constexpr Register r14{Registers::r14};
static constexpr Register r15{Registers::r15};
static constexpr Register r16{Registers::r16};
static constexpr Register r17{Registers::r17};
static constexpr Register r18{Registers::r18};
static constexpr Register r19{Registers::r19};
static constexpr Register r20{Registers::r20};
static constexpr Register r21{Registers::r21};
static constexpr Register r22{Registers::r22};
static constexpr Register r23{Registers::r23};
static constexpr Register r24{Registers::r24};
static constexpr Register r25{Registers::r25};
static constexpr Register r26{Registers::r26};
static constexpr Register r27{Registers::r27};
static constexpr Register r28{Registers::r28};
static constexpr Register r29{Registers::r29};
static constexpr Register r30{Registers::r30};
static constexpr Register r31{Registers::r31};

// FPR register constants.
static constexpr FloatRegister f0{FloatRegisters::f0, FloatRegisters::Double};
static constexpr FloatRegister f1{FloatRegisters::f1, FloatRegisters::Double};
static constexpr FloatRegister f2{FloatRegisters::f2, FloatRegisters::Double};
static constexpr FloatRegister f3{FloatRegisters::f3, FloatRegisters::Double};
static constexpr FloatRegister f4{FloatRegisters::f4, FloatRegisters::Double};
static constexpr FloatRegister f5{FloatRegisters::f5, FloatRegisters::Double};
static constexpr FloatRegister f6{FloatRegisters::f6, FloatRegisters::Double};
static constexpr FloatRegister f7{FloatRegisters::f7, FloatRegisters::Double};
static constexpr FloatRegister f8{FloatRegisters::f8, FloatRegisters::Double};
static constexpr FloatRegister f9{FloatRegisters::f9, FloatRegisters::Double};
static constexpr FloatRegister f10{FloatRegisters::f10, FloatRegisters::Double};
static constexpr FloatRegister f11{FloatRegisters::f11, FloatRegisters::Double};
static constexpr FloatRegister f12{FloatRegisters::f12, FloatRegisters::Double};
static constexpr FloatRegister f13{FloatRegisters::f13, FloatRegisters::Double};
static constexpr FloatRegister f14{FloatRegisters::f14, FloatRegisters::Double};
static constexpr FloatRegister f15{FloatRegisters::f15, FloatRegisters::Double};
static constexpr FloatRegister f16{FloatRegisters::f16, FloatRegisters::Double};
static constexpr FloatRegister f17{FloatRegisters::f17, FloatRegisters::Double};
static constexpr FloatRegister f18{FloatRegisters::f18, FloatRegisters::Double};
static constexpr FloatRegister f19{FloatRegisters::f19, FloatRegisters::Double};
static constexpr FloatRegister f20{FloatRegisters::f20, FloatRegisters::Double};
static constexpr FloatRegister f21{FloatRegisters::f21, FloatRegisters::Double};
static constexpr FloatRegister f22{FloatRegisters::f22, FloatRegisters::Double};
static constexpr FloatRegister f23{FloatRegisters::f23, FloatRegisters::Double};
static constexpr FloatRegister f24{FloatRegisters::f24, FloatRegisters::Double};
static constexpr FloatRegister f25{FloatRegisters::f25, FloatRegisters::Double};
static constexpr FloatRegister f26{FloatRegisters::f26, FloatRegisters::Double};
static constexpr FloatRegister f27{FloatRegisters::f27, FloatRegisters::Double};
static constexpr FloatRegister f28{FloatRegisters::f28, FloatRegisters::Double};
static constexpr FloatRegister f29{FloatRegisters::f29, FloatRegisters::Double};
static constexpr FloatRegister f30{FloatRegisters::f30, FloatRegisters::Double};
static constexpr FloatRegister f31{FloatRegisters::f31, FloatRegisters::Double};

static constexpr Register InvalidReg{Registers::Invalid};
static constexpr FloatRegister InvalidFloatReg;

static constexpr Register StackPointer = r1;
static constexpr Register FramePointer = r31;
static constexpr Register ReturnReg = r3;
static constexpr Register64 ReturnReg64(ReturnReg);
static constexpr FloatRegister ReturnFloat32Reg{FloatRegisters::f1,
                                                FloatRegisters::Single};
static constexpr FloatRegister ReturnDoubleReg = f1;
static constexpr FloatRegister ReturnSimd128Reg = InvalidFloatReg;

// r16 is non-volatile and non-allocatable, used as a saved scratch.
static constexpr Register SavedScratchRegister = r16;

// r0 cannot be used as a base register in load/store.
static constexpr Register ScratchRegister = r0;
static constexpr Register SecondScratchReg = r12;
static constexpr Register ThirdScratchReg = r11;

static constexpr FloatRegister ScratchFloat32Reg{FloatRegisters::f0,
                                                 FloatRegisters::Single};
static constexpr FloatRegister ScratchDoubleReg = f0;
static constexpr FloatRegister ScratchSimd128Reg = InvalidFloatReg;

struct ScratchFloat32Scope : public AutoFloatRegisterScope {
  explicit ScratchFloat32Scope(MacroAssembler& masm)
      : AutoFloatRegisterScope(masm, ScratchFloat32Reg) {}
};

struct ScratchDoubleScope : public AutoFloatRegisterScope {
  explicit ScratchDoubleScope(MacroAssembler& masm)
      : AutoFloatRegisterScope(masm, ScratchDoubleReg) {}
};

class Assembler;

static constexpr Register OsrFrameReg = r6;
static constexpr Register PreBarrierReg = r4;
static constexpr Register InterpreterPCReg = r17;
static constexpr Register ArgumentsRectifierReg = r19;

static constexpr Register CallTempReg0 = r8;
static constexpr Register CallTempReg1 = r9;
static constexpr Register CallTempReg2 = r10;
static constexpr Register CallTempReg3 = r7;
static constexpr Register CallTempReg4 = r5;
static constexpr Register CallTempReg5 = r6;

static constexpr Register CallTempNonArgRegs[] = {r10, r9, r8, r7};
static const uint32_t NumCallTempNonArgRegs = std::size(CallTempNonArgRegs);

static constexpr Register IntArgReg0 = r3;
static constexpr Register IntArgReg1 = r4;
static constexpr Register IntArgReg2 = r5;
static constexpr Register IntArgReg3 = r6;
static constexpr Register IntArgReg4 = r7;
static constexpr Register IntArgReg5 = r8;
static constexpr Register IntArgReg6 = r9;
static constexpr Register IntArgReg7 = r10;

// Registers used by RegExpMatcher and RegExpExecMatch stubs.
static constexpr Register RegExpMatcherRegExpReg = CallTempReg0;
static constexpr Register RegExpMatcherStringReg = CallTempReg1;
static constexpr Register RegExpMatcherLastIndexReg = CallTempReg2;

// Registers used by RegExpExecTest stub (do not use ReturnReg).
static constexpr Register RegExpExecTestRegExpReg = CallTempReg0;
static constexpr Register RegExpExecTestStringReg = CallTempReg1;

// Registers used by RegExpSearcher stub (do not use ReturnReg).
static constexpr Register RegExpSearcherRegExpReg = CallTempReg0;
static constexpr Register RegExpSearcherStringReg = CallTempReg1;
static constexpr Register RegExpSearcherLastIndexReg = CallTempReg2;

static constexpr Register JSReturnReg_Type = r6;
static constexpr Register JSReturnReg_Data = r5;
static constexpr Register JSReturnReg = r5;
static constexpr ValueOperand JSReturnOperand = ValueOperand(JSReturnReg);

static constexpr Register ABINonArgReg0 = r19;
static constexpr Register ABINonArgReg1 = r20;
static constexpr Register ABINonArgReg2 = r21;
static constexpr Register ABINonArgReg3 = r22;
static constexpr Register ABINonArgReturnReg0 = r29;
static constexpr Register ABINonArgReturnReg1 = r30;
static constexpr Register ABINonVolatileReg = r14;
static constexpr Register ABINonArgReturnVolatileReg = r11;

static constexpr FloatRegister ABINonArgDoubleReg{FloatRegisters::f14,
                                                  FloatRegisters::Double};

// Wasm instance pointer register. Preserved across wasm function calls.
static constexpr Register InstanceReg = r18;
static constexpr Register HeapReg = r24;
static constexpr Register GlobalReg = r23;

// Wasm table call registers.
static constexpr Register WasmTableCallScratchReg0 = ABINonArgReg0;
static constexpr Register WasmTableCallScratchReg1 = ABINonArgReg1;
static constexpr Register WasmTableCallSigReg = ABINonArgReg2;
static constexpr Register WasmTableCallIndexReg = ABINonArgReg3;

// Wasm ref call registers.
static constexpr Register WasmCallRefCallScratchReg0 = ABINonArgReg0;
static constexpr Register WasmCallRefCallScratchReg1 = ABINonArgReg1;
static constexpr Register WasmCallRefCallScratchReg2 = ABINonArgReg2;
static constexpr Register WasmCallRefReg = ABINonArgReg3;

// Wasm tail call scratch registers.
static constexpr Register WasmTailCallInstanceScratchReg = ABINonArgReg1;
static constexpr Register WasmTailCallRAScratchReg = ABINonArgReg0;
static constexpr Register WasmTailCallFPScratchReg = ABINonArgReg3;

// Register used as a scratch along the return path in the fast js -> wasm stub
// code. Must not overlap ReturnReg, JSReturnOperand, or InstanceReg.
// Must be volatile.
static constexpr Register WasmJitEntryReturnScratch = r10;

static constexpr uint32_t ABIStackAlignment = 16;
static constexpr uint32_t CodeAlignment = 16;
static constexpr uint32_t JitStackAlignment = 16;

static constexpr uint32_t JitStackValueAlignment =
    JitStackAlignment / sizeof(Value);
static_assert(JitStackAlignment % sizeof(Value) == 0 &&
                  JitStackValueAlignment >= 1,
              "Stack alignment should be a non-zero multiple of sizeof(Value)");

static constexpr uint32_t SimdMemoryAlignment = 16;
static_assert(
    CodeAlignment % SimdMemoryAlignment == 0,
    "Code alignment should be larger than any of the alignments "
    "which are used for the constant sections of the code buffer. "
    "Thus it should be larger than the alignment for SIMD constants.");

static constexpr uint32_t WasmStackAlignment = SimdMemoryAlignment;
static const uint32_t WasmTrapInstructionLength = 4;

static constexpr uint32_t WasmCheckedCallEntryOffset = 0u;
static constexpr uint32_t WasmCheckedTailEntryOffset = 32u;

static constexpr Scale ScalePointer = TimesEight;

class ABIArgGenerator {
  uint32_t stackOffset_;
  uint32_t usedGPRs_;
  uint32_t usedFPRs_;
  ABIArg current_;

 public:
  ABIArgGenerator();
  ABIArg next(MIRType argType);
  ABIArg& current() { return current_; }

  uint32_t stackBytesConsumedSoFar() const { return stackOffset_; }
  void increaseStackOffset(uint32_t bytes) { stackOffset_ += bytes; }
};

static constexpr uint32_t NumIntArgRegs = 8;
static constexpr uint32_t NumFloatArgRegs = 13;

static inline bool GetIntArgReg(uint32_t usedIntArgs, Register* out) {
  if (usedIntArgs < NumIntArgRegs) {
    *out = Register::FromCode(r3.code() + usedIntArgs);
    return true;
  }
  return false;
}

static inline bool GetFloatArgReg(uint32_t usedFloatArgs, FloatRegister* out) {
  if (usedFloatArgs < NumFloatArgRegs) {
    *out = FloatRegister::FromCode(f1.code() + usedFloatArgs);
    return true;
  }
  return false;
}

static inline bool GetTempRegForIntArg(uint32_t usedIntArgs,
                                       uint32_t usedFloatArgs, Register* out) {
  MOZ_ASSERT(usedFloatArgs == 0);

  if (GetIntArgReg(usedIntArgs, out)) {
    return true;
  }

  usedIntArgs -= NumIntArgRegs;
  if (usedIntArgs >= NumCallTempNonArgRegs) {
    return false;
  }
  *out = CallTempNonArgRegs[usedIntArgs];
  return true;
}

// PPC64 instruction encoding. Stub -- will be fleshed out later.
class Instruction;
class InstImm;
class BOffImm;

class Assembler : public AssemblerShared {
 public:
  Assembler() { MOZ_CRASH("PPC64 Assembler stub"); }

  static Condition InvertCondition(Condition cond) {
    MOZ_CRASH("PPC64 Assembler stub");
  }
  static DoubleCondition InvertCondition(DoubleCondition cond) {
    MOZ_CRASH("PPC64 Assembler stub");
  }

  void executableCopy(uint8_t* buffer) { MOZ_CRASH("PPC64 Assembler stub"); }

  static uint32_t PatchWrite_NearCallSize() {
    MOZ_CRASH("PPC64 Assembler stub");
  }

  static void PatchWrite_NearCall(CodeLocationLabel start,
                                  CodeLocationLabel toCall) {
    MOZ_CRASH("PPC64 Assembler stub");
  }
  static void PatchDataWithValueCheck(CodeLocationLabel label, ImmPtr newValue,
                                      ImmPtr expectedValue) {
    MOZ_CRASH("PPC64 Assembler stub");
  }
  static void PatchDataWithValueCheck(CodeLocationLabel label,
                                      PatchedImmPtr newValue,
                                      PatchedImmPtr expectedValue) {
    MOZ_CRASH("PPC64 Assembler stub");
  }

  static void ToggleCall(CodeLocationLabel inst_, bool enabled) {
    MOZ_CRASH("PPC64 Assembler stub");
  }
};  // Assembler

}  // namespace jit
}  // namespace js

#endif /* jit_ppc64_Assembler_ppc64_h */
