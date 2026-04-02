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
 protected:
  MacroAssembler& asMasm();
  const MacroAssembler& asMasm() const;

 public:
  FaultingCodeOffset loadFloat16(const Address& addr, FloatRegister dest,
                                 Register) {
    MOZ_CRASH("Not supported for this target");
  }
  FaultingCodeOffset loadFloat16(const BaseIndex& src, FloatRegister dest,
                                 Register) {
    MOZ_CRASH("Not supported for this target");
  }
};

class MacroAssemblerPPC64Compat : public MacroAssemblerPPC64 {
 public:
  using MacroAssemblerPPC64::MacroAssemblerPPC64;

  MacroAssemblerPPC64Compat() {}

  bool buildOOLFakeExitFrame(void* fakeReturnAddr) { MOZ_CRASH("PPC64: NYI"); }

  // ===============================================================
  // Conversion functions

  void convertBoolToInt32(Register src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertInt32ToDouble(Register src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertInt32ToDouble(const Address& src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertInt32ToDouble(const BaseIndex& src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertUInt32ToDouble(Register src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertUInt32ToFloat32(Register src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertDoubleToFloat32(FloatRegister src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertDoubleToInt32(FloatRegister src, Register dest, Label* fail,
                            bool negativeZeroCheck = true) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertDoubleToPtr(FloatRegister src, Register dest, Label* fail,
                          bool negativeZeroCheck = true) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertFloat32ToInt32(FloatRegister src, Register dest, Label* fail,
                             bool negativeZeroCheck = true) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertFloat32ToDouble(FloatRegister src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertInt32ToFloat32(Register src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertInt32ToFloat32(const Address& src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void convertUInt64ToDouble(Register src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void convertDoubleToFloat16(FloatRegister src, FloatRegister dest) {
    MOZ_CRASH("Not supported for this target");
  }
  void convertFloat16ToDouble(FloatRegister src, FloatRegister dest) {
    MOZ_CRASH("Not supported for this target");
  }
  void convertFloat32ToFloat16(FloatRegister src, FloatRegister dest) {
    MOZ_CRASH("Not supported for this target");
  }
  void convertFloat16ToFloat32(FloatRegister src, FloatRegister dest) {
    MOZ_CRASH("Not supported for this target");
  }
  void convertInt32ToFloat16(Register src, FloatRegister dest) {
    MOZ_CRASH("Not supported for this target");
  }

  // ===============================================================
  // Effective address computation

  void computeScaledAddress(const BaseIndex& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void computeEffectiveAddress(const Address& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void computeEffectiveAddress(const BaseIndex& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  // ===============================================================
  // Move instructions

  void mov(Register src, Register dest) { MOZ_CRASH("PPC64: NYI"); }
  void mov(ImmWord imm, Register dest) { MOZ_CRASH("PPC64: NYI"); }
  void mov(ImmPtr imm, Register dest) { MOZ_CRASH("PPC64: NYI"); }
  void mov(CodeLabel* label, Register dest) { MOZ_CRASH("PPC64: NYI"); }
  void mov(Register src, Address dest) { MOZ_CRASH("PPC64: NYI"); }
  void mov(Address src, Register dest) { MOZ_CRASH("PPC64: NYI"); }

  void move32(Imm32 imm, Register dest) { MOZ_CRASH("PPC64: NYI"); }
  void move32(Register src, Register dest) { MOZ_CRASH("PPC64: NYI"); }

  void movePtr(Register src, Register dest) { MOZ_CRASH("PPC64: NYI"); }
  void movePtr(ImmWord imm, Register dest) { MOZ_CRASH("PPC64: NYI"); }
  void movePtr(ImmPtr imm, Register dest) { MOZ_CRASH("PPC64: NYI"); }
  void movePtr(wasm::SymbolicAddress imm, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void movePtr(ImmGCPtr imm, Register dest) { MOZ_CRASH("PPC64: NYI"); }

  void moveFloat32(FloatRegister src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void moveDouble(FloatRegister src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  // ===============================================================
  // Branch functions

  void branch(JitCode* c) { MOZ_CRASH("PPC64: NYI"); }
  void branch(const Register reg) { MOZ_CRASH("PPC64: NYI"); }

  void jump(Label* label) { MOZ_CRASH("PPC64: NYI"); }
  void jump(Register reg) { MOZ_CRASH("PPC64: NYI"); }
  void jump(const Address& address) { MOZ_CRASH("PPC64: NYI"); }
  void jump(JitCode* code) { MOZ_CRASH("PPC64: NYI"); }
  void jump(ImmPtr ptr) { MOZ_CRASH("PPC64: NYI"); }
  void jump(TrampolinePtr code) { MOZ_CRASH("PPC64: NYI"); }

  void nop() { MOZ_CRASH("PPC64: NYI"); }
  void breakpoint(uint32_t value = 0) { MOZ_CRASH("PPC64: NYI"); }

  inline void retn(Imm32 n);

  // ===============================================================
  // Stack operations

  void push(Imm32 imm) { MOZ_CRASH("PPC64: NYI"); }
  void push(ImmWord imm) { MOZ_CRASH("PPC64: NYI"); }
  void push(ImmGCPtr imm) { MOZ_CRASH("PPC64: NYI"); }
  void push(const Address& address) { MOZ_CRASH("PPC64: NYI"); }
  void push(Register reg) { MOZ_CRASH("PPC64: NYI"); }
  void push(FloatRegister reg) { MOZ_CRASH("PPC64: NYI"); }
  void pop(Register reg) { MOZ_CRASH("PPC64: NYI"); }
  void pop(FloatRegister reg) { MOZ_CRASH("PPC64: NYI"); }

  CodeOffset pushWithPatch(ImmWord imm) { MOZ_CRASH("PPC64: NYI"); }
  CodeOffset movWithPatch(ImmWord imm, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  CodeOffset movWithPatch(ImmPtr imm, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  // ===============================================================
  // Tag/unbox operations

  void splitTag(Register src, Register dest) { MOZ_CRASH("PPC64: NYI"); }
  void splitTag(const ValueOperand& operand, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void splitTagForTest(const ValueOperand& value, ScratchTagScope& tag) {
    MOZ_CRASH("PPC64: NYI");
  }

  void unboxNonDouble(const ValueOperand& operand, Register dest,
                      JSValueType type) {
    MOZ_CRASH("PPC64: NYI");
  }
  template <typename T>
  void unboxNonDouble(T src, Register dest, JSValueType type) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxNonDouble(Register src, Register dest, JSValueType type) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxGCThingForGCBarrier(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxGCThingForGCBarrier(const ValueOperand& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxWasmAnyRefGCThingForGCBarrier(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void getGCThingValueChunk(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void getGCThingValueChunk(const ValueOperand& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void boxDouble(FloatRegister src, const ValueOperand& dest, FloatRegister) {
    MOZ_CRASH("PPC64: NYI");
  }
  void boxNonDouble(JSValueType type, Register src, const ValueOperand& dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void boxNonDouble(Register type, Register src, const ValueOperand& dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxInt32(const ValueOperand& operand, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxInt32(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxInt32(const BaseIndex& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxBoolean(const ValueOperand& operand, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxBoolean(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxBoolean(const BaseIndex& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxDouble(const ValueOperand& operand, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxDouble(const Address& src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxDouble(const BaseIndex& src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxString(const ValueOperand& operand, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxString(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxSymbol(const ValueOperand& operand, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxSymbol(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxBigInt(const ValueOperand& operand, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxBigInt(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxObject(const ValueOperand& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxObject(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxObject(const BaseIndex& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxValue(const ValueOperand& src, AnyRegister dest, JSValueType type) {
    MOZ_CRASH("PPC64: NYI");
  }
  void unboxObjectOrNull(const Address& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void tagValue(JSValueType type, Register payload, ValueOperand dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void boxValue(JSValueType type, Register src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void boxValue(Register type, Register src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  // ===============================================================
  // Value store/load/push/pop

  void storeValue(ValueOperand val, const Address& dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void storeValue(ValueOperand val, const BaseIndex& dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void storeValue(JSValueType type, Register reg, Address dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void storeValue(JSValueType type, Register reg, BaseIndex dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void storeValue(const Value& val, Address dest) { MOZ_CRASH("PPC64: NYI"); }
  void storeValue(const Value& val, BaseIndex dest) { MOZ_CRASH("PPC64: NYI"); }
  void storeValue(const Address& src, const Address& dest, Register temp) {
    MOZ_CRASH("PPC64: NYI");
  }

  void storePrivateValue(Register src, const Address& dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void storePrivateValue(ImmGCPtr imm, const Address& dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void loadValue(Address src, ValueOperand val) { MOZ_CRASH("PPC64: NYI"); }
  void loadValue(const BaseIndex& src, ValueOperand val) {
    MOZ_CRASH("PPC64: NYI");
  }
  void loadUnalignedValue(const Address& src, ValueOperand dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void pushValue(ValueOperand val) { MOZ_CRASH("PPC64: NYI"); }
  void popValue(ValueOperand val) { MOZ_CRASH("PPC64: NYI"); }
  void pushValue(const Value& val) { MOZ_CRASH("PPC64: NYI"); }
  void pushValue(JSValueType type, Register reg) { MOZ_CRASH("PPC64: NYI"); }
  void pushValue(const Address& addr) { MOZ_CRASH("PPC64: NYI"); }
  void pushValue(const BaseIndex& addr, Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }

  // ===============================================================
  // Load instructions

  FaultingCodeOffset load8SignExtend(const Address& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset load8SignExtend(const BaseIndex& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset load8ZeroExtend(const Address& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset load8ZeroExtend(const BaseIndex& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset load16SignExtend(const Address& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset load16SignExtend(const BaseIndex& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  template <typename S>
  void load16UnalignedSignExtend(const S& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset load16ZeroExtend(const Address& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset load16ZeroExtend(const BaseIndex& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  template <typename S>
  void load16UnalignedZeroExtend(const S& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  FaultingCodeOffset load32(const Address& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset load32(const BaseIndex& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void load32(AbsoluteAddress address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void load32(wasm::SymbolicAddress address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  template <typename S>
  void load32Unaligned(const S& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  FaultingCodeOffset load64(const Address& address, Register64 dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset load64(const BaseIndex& address, Register64 dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  template <typename S>
  void load64Unaligned(const S& src, Register64 dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  FaultingCodeOffset loadPtr(const Address& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset loadPtr(const BaseIndex& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void loadPtr(AbsoluteAddress address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void loadPtr(wasm::SymbolicAddress address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void loadPrivate(const Address& address, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  FaultingCodeOffset loadDouble(const Address& addr, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset loadDouble(const BaseIndex& src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset loadFloat32(const Address& addr, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset loadFloat32(const BaseIndex& src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void loadConstantDouble(double dp, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void loadConstantFloat32(float f, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void notBoolean(const ValueOperand& val) { MOZ_CRASH("PPC64: NYI"); }

  [[nodiscard]] Register extractTag(const Address& address, Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  [[nodiscard]] Register extractTag(const BaseIndex& address,
                                    Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  [[nodiscard]] Register extractTag(const ValueOperand& value,
                                    Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }

  [[nodiscard]] Register extractObject(const Address& address,
                                       Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  [[nodiscard]] Register extractObject(const ValueOperand& value,
                                       Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  [[nodiscard]] Register extractInt32(const ValueOperand& value,
                                      Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  [[nodiscard]] Register extractString(const ValueOperand& value,
                                       Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  [[nodiscard]] Register extractSymbol(const ValueOperand& value,
                                       Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  [[nodiscard]] Register extractBoolean(const ValueOperand& value,
                                        Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }

  void testObjectSet(Condition cond, const ValueOperand& value,
                     Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  void testUndefinedSet(Condition cond, const ValueOperand& value,
                        Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  void testNullSet(Condition cond, const ValueOperand& value,
                   Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }

  BufferOffset ret() { MOZ_CRASH("PPC64: NYI"); }

  void j(Label* dest) { MOZ_CRASH("PPC64: NYI"); }

  void getWasmAnyRefGCThingChunk(Register anyref, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  template <typename T>
  void loadUnboxedValue(const T& address, MIRType type, AnyRegister dest) {
    if (dest.isFloat()) {
      loadInt32OrDouble(address, dest.fpu());
    } else {
      unboxNonDouble(address, dest.gpr(), ValueTypeFromMIRType(type));
    }
  }

  void loadInt32OrDouble(const Address& src, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void loadInt32OrDouble(const BaseIndex& addr, FloatRegister dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  // ===============================================================
  // Store instructions

  FaultingCodeOffset store8(Register src, const Address& address) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset store8(Register src, const BaseIndex& address) {
    MOZ_CRASH("PPC64: NYI");
  }
  void store8(Imm32 imm, const Address& address) { MOZ_CRASH("PPC64: NYI"); }
  void store8(Imm32 imm, const BaseIndex& address) { MOZ_CRASH("PPC64: NYI"); }

  FaultingCodeOffset store16(Register src, const Address& address) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset store16(Register src, const BaseIndex& address) {
    MOZ_CRASH("PPC64: NYI");
  }
  void store16(Imm32 imm, const Address& address) { MOZ_CRASH("PPC64: NYI"); }
  void store16(Imm32 imm, const BaseIndex& address) { MOZ_CRASH("PPC64: NYI"); }
  template <typename T>
  void store16Unaligned(Register src, const T& dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  FaultingCodeOffset store32(Register src, const Address& address) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset store32(Register src, const BaseIndex& address) {
    MOZ_CRASH("PPC64: NYI");
  }
  void store32(Register src, AbsoluteAddress address) {
    MOZ_CRASH("PPC64: NYI");
  }
  void store32(Imm32 src, const Address& address) { MOZ_CRASH("PPC64: NYI"); }
  void store32(Imm32 src, const BaseIndex& address) { MOZ_CRASH("PPC64: NYI"); }
  template <typename T>
  void store32Unaligned(Register src, const T& dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void store64(Imm64 imm, Address address) { MOZ_CRASH("PPC64: NYI"); }
  void store64(Imm64 imm, const BaseIndex& address) { MOZ_CRASH("PPC64: NYI"); }
  FaultingCodeOffset store64(Register64 src, Address address) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset store64(Register64 src, const BaseIndex& address) {
    MOZ_CRASH("PPC64: NYI");
  }
  template <typename T>
  void store64Unaligned(Register64 src, const T& dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  template <typename T>
  void storePtr(ImmWord imm, T address) {
    MOZ_CRASH("PPC64: NYI");
  }
  template <typename T>
  void storePtr(ImmPtr imm, T address) {
    MOZ_CRASH("PPC64: NYI");
  }
  template <typename T>
  void storePtr(ImmGCPtr imm, T address) {
    MOZ_CRASH("PPC64: NYI");
  }
  void storePtr(Register src, AbsoluteAddress dest) { MOZ_CRASH("PPC64: NYI"); }
  FaultingCodeOffset storePtr(Register src, const Address& address) {
    MOZ_CRASH("PPC64: NYI");
  }
  FaultingCodeOffset storePtr(Register src, const BaseIndex& address) {
    MOZ_CRASH("PPC64: NYI");
  }

  // ===============================================================
  // Misc

  void handleFailureWithHandlerTail(Label* profilerExitTail, Label* bailoutTail,
                                    uint32_t* returnValueCheckOffset) {
    MOZ_CRASH("PPC64: NYI");
  }

  inline void incrementInt32Value(const Address& addr);

  void zeroDouble(FloatRegister reg) { MOZ_CRASH("PPC64: NYI"); }

  void writeCodePointer(CodeLabel* label) { MOZ_CRASH("PPC64: NYI"); }
  void writeDataRelocation(const Value& val) { MOZ_CRASH("PPC64: NYI"); }

  CodeOffset toggledJump(Label* label) { MOZ_CRASH("PPC64: NYI"); }
  CodeOffset toggledCall(JitCode* target, bool enabled) {
    MOZ_CRASH("PPC64: NYI");
  }
  static size_t ToggledCallSize(uint8_t* code) { MOZ_CRASH("PPC64: NYI"); }

  void checkStackAlignment() {}

  static void calculateAlignedStackPointer(void** stackPointer) {
    MOZ_CRASH("PPC64: NYI");
  }

  void cmpPtrSet(Assembler::Condition cond, Address lhs, ImmPtr rhs,
                 Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void cmpPtrSet(Assembler::Condition cond, Register lhs, Address rhs,
                 Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void cmpPtrSet(Assembler::Condition cond, Address lhs, Register rhs,
                 Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }
  void cmp32Set(Assembler::Condition cond, Register lhs, Address rhs,
                Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void lea(Operand addr, Register dest) { MOZ_CRASH("PPC64: NYI"); }

  void abiret() { MOZ_CRASH("PPC64: NYI"); }

  void profilerEnterFrame(Register framePtr, Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  void profilerExitFrame() { MOZ_CRASH("PPC64: NYI"); }
};

typedef MacroAssemblerPPC64Compat MacroAssemblerSpecific;

}  // namespace jit
}  // namespace js

#endif /* jit_ppc64_MacroAssembler_ppc64_h */
