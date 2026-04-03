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

inline bool is_intN(int64_t x, unsigned n) {
  MOZ_ASSERT((0 < n) && (n < 64));
  int64_t limit = static_cast<int64_t>(1) << (n - 1);
  return (-limit <= x) && (x < limit);
}

inline bool is_uintN(uint64_t x, unsigned n) {
  MOZ_ASSERT((0 < n) && (n < 64));
  return !(x >> n);
}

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
    if (address.scale == TimesOne) {
      as_add(dest, address.base, address.index);
    } else {
      x_sldi(ScratchRegister, address.index, address.scale);
      as_add(dest, address.base, ScratchRegister);
    }
  }

  void computeEffectiveAddress(const Address& address, Register dest) {
    if (address.offset == 0) {
      if (dest != address.base) {
        xs_mr(dest, address.base);
      }
    } else if (is_intN(address.offset, 16)) {
      as_addi(dest, address.base, address.offset);
    } else {
      UseScratchRegisterScope temps(*this);
      Register scratch = temps.Acquire();
      MOZ_ASSERT(scratch != dest);
      movePtr(ImmWord(address.offset), scratch);
      as_add(dest, address.base, scratch);
    }
  }
  void computeEffectiveAddress(const BaseIndex& address, Register dest) {
    computeScaledAddress(address, dest);
    if (address.offset) {
      if (is_intN(address.offset, 16)) {
        as_addi(dest, dest, address.offset);
      } else {
        UseScratchRegisterScope temps(*this);
        Register scratch = temps.Acquire();
        MOZ_ASSERT(scratch != dest);
        movePtr(ImmWord(address.offset), scratch);
        as_add(dest, dest, scratch);
      }
    }
  }

  // ===============================================================
  // Move instructions

  void mov(Register src, Register dest) { xs_mr(dest, src); }
  void mov(ImmWord imm, Register dest) { movePtr(imm, dest); }
  void mov(ImmPtr imm, Register dest) {
    mov(ImmWord(uintptr_t(imm.value)), dest);
  }
  void mov(CodeLabel* label, Register dest) {
    BufferOffset bo = writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    WriteLoad64Instructions((Instruction*)editSrc(bo), dest,
                            LabelBase::INVALID_OFFSET);
    label->patchAt()->bind(bo.getOffset());
  }
  void mov(Register src, Address dest) { MOZ_CRASH("NYI-IC"); }
  void mov(Address src, Register dest) { MOZ_CRASH("NYI-IC"); }

  void move32(Imm32 imm, Register dest) {
    if (is_intN(imm.value, 16)) {
      xs_li(dest, (int16_t)imm.value);
    } else if (is_uintN((uint32_t)imm.value, 16)) {
      xs_li(dest, 0);
      as_ori(dest, dest, (uint16_t)imm.value);
    } else {
      xs_lis(dest, (int16_t)((uint32_t)imm.value >> 16));
      if (imm.value & 0xffff) {
        as_ori(dest, dest, (uint16_t)imm.value);
      }
    }
  }
  void move32(Register src, Register dest) {
    if (src != dest) {
      xs_mr(dest, src);
    }
  }

  void movePtr(Register src, Register dest) {
    if (src != dest) {
      xs_mr(dest, src);
    }
  }
  void movePtr(ImmWord imm, Register dest) {
    if (imm.value == 0) {
      xs_li(dest, 0);
    } else if (is_intN((intptr_t)imm.value, 16)) {
      xs_li(dest, (int16_t)imm.value);
    } else if (is_uintN(imm.value, 16)) {
      xs_li(dest, 0);
      as_ori(dest, dest, (uint16_t)imm.value);
    } else {
      BufferOffset bo = writeInst(NopInst);
      writeInst(NopInst);
      writeInst(NopInst);
      writeInst(NopInst);
      writeInst(NopInst);
      WriteLoad64Instructions((Instruction*)editSrc(bo), dest,
                              (uint64_t)imm.value);
    }
  }
  void movePtr(ImmPtr imm, Register dest) {
    movePtr(ImmWord(uintptr_t(imm.value)), dest);
  }
  void movePtr(wasm::SymbolicAddress imm, Register dest) {
    append(wasm::SymbolicAccess(CodeOffset(currentOffset()), imm));
    BufferOffset bo = writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    WriteLoad64Instructions((Instruction*)editSrc(bo), dest, (uint64_t)-1);
  }
  void movePtr(ImmGCPtr imm, Register dest) {
    Assembler::writeDataRelocation(imm);
    BufferOffset bo = writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    WriteLoad64Instructions((Instruction*)editSrc(bo), dest,
                            (uint64_t)uintptr_t(imm.value));
  }

  void moveFloat32(FloatRegister src, FloatRegister dest) {
    if (src != dest) {
      as_fmr(dest, src);
    }
  }
  void moveDouble(FloatRegister src, FloatRegister dest) {
    if (src != dest) {
      as_fmr(dest, src);
    }
  }

  // ===============================================================
  // Branch functions

  void branch(JitCode* c) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    BufferOffset bo = m_buffer.nextOffset();
    addPendingJump(bo, ImmPtr(c->raw()), RelocationKind::JITCODE);
    BufferOffset boLoad = writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    WriteLoad64Instructions((Instruction*)editSrc(boLoad), scratch,
                            (uint64_t)uintptr_t(c->raw()));
    xs_mtctr(scratch);
    as_bctr();
  }
  void branch(const Register reg) {
    xs_mtctr(reg);
    as_bctr();
  }

  void jump(Label* label) {
    if (label->bound()) {
      int32_t offset = label->offset() - currentOffset();
      if (JOffImm26::IsInRange(offset)) {
        as_b(offset);
        writeInst(NopInst);
        return;
      }
    }
    BufferOffset bo = xs_trap_tagged(BTag);
    writeInst(label->used() ? label->offset() : LabelBase::INVALID_OFFSET);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    label->use(bo.getOffset());
  }
  void jump(Register reg) {
    xs_mtctr(reg);
    as_bctr();
  }
  void jump(const Address& address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    loadPtr(address, scratch);
    xs_mtctr(scratch);
    as_bctr();
  }
  void jump(JitCode* code) { branch(code); }
  void jump(ImmPtr ptr) {
    BufferOffset bo = m_buffer.nextOffset();
    addPendingJump(bo, ptr, RelocationKind::HARDCODED);
    BufferOffset boLoad = writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    WriteLoad64Instructions((Instruction*)editSrc(boLoad), SecondScratchReg,
                            (uint64_t)uintptr_t(ptr.value));
    xs_mtctr(SecondScratchReg);
    as_bctr();
  }
  void jump(TrampolinePtr code) { jump(ImmPtr(code.value)); }

  void nop() { writeInst(NopInst); }
  void breakpoint(uint32_t value = 0) { xs_trap(); }

  inline void retn(Imm32 n);

  // ===============================================================
  // Stack operations

  void push(Imm32 imm) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    move32(imm, scratch);
    push(scratch);
  }
  void push(ImmWord imm) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(imm, scratch);
    push(scratch);
  }
  void push(ImmGCPtr imm) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(imm, scratch);
    push(scratch);
  }
  void push(const Address& address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    loadPtr(address, scratch);
    push(scratch);
  }
  void push(Register reg) { as_stdu(reg, StackPointer, -8); }
  void push(FloatRegister reg) { as_stfdu(reg, StackPointer, -8); }
  void pop(Register reg) {
    as_ld(reg, StackPointer, 0);
    as_addi(StackPointer, StackPointer, 8);
  }
  void pop(FloatRegister reg) {
    as_lfd(reg, StackPointer, 0);
    as_addi(StackPointer, StackPointer, 8);
  }

  CodeOffset pushWithPatch(ImmWord imm) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    CodeOffset offset = movWithPatch(imm, scratch);
    push(scratch);
    return offset;
  }
  CodeOffset movWithPatch(ImmWord imm, Register dest) {
    CodeOffset offset = CodeOffset(currentOffset());
    BufferOffset bo = writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    writeInst(NopInst);
    WriteLoad64Instructions((Instruction*)editSrc(bo), dest,
                            (uint64_t)imm.value);
    return offset;
  }
  CodeOffset movWithPatch(ImmPtr imm, Register dest) {
    return movWithPatch(ImmWord(uintptr_t(imm.value)), dest);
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
    if (is_intN(address.offset, 16)) {
      return FaultingCodeOffset(
          as_lwz(dest, address.base, address.offset).getOffset());
    }
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    MOZ_ASSERT(scratch != dest);
    movePtr(ImmWord(address.offset), scratch);
    return FaultingCodeOffset(as_lwzx(dest, address.base, scratch).getOffset());
  }
  FaultingCodeOffset load32(const BaseIndex& address, Register dest) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    computeScaledAddress(address, scratch);
    if (is_intN(address.offset, 16)) {
      return FaultingCodeOffset(
          as_lwz(dest, scratch, address.offset).getOffset());
    }
    MOZ_ASSERT(scratch != dest);
    movePtr(ImmWord(address.offset), dest);
    as_add(scratch, scratch, dest);
    return FaultingCodeOffset(as_lwz(dest, scratch, 0).getOffset());
  }
  void load32(AbsoluteAddress address, Register dest) {
    movePtr(ImmWord((uintptr_t)address.addr), dest);
    as_lwz(dest, dest, 0);
  }
  void load32(wasm::SymbolicAddress address, Register dest) {
    movePtr(address, dest);
    as_lwz(dest, dest, 0);
  }
  template <typename S>
  void load32Unaligned(const S& src, Register dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  FaultingCodeOffset load64(const Address& address, Register64 dest) {
    return loadPtr(address, dest.reg);
  }
  FaultingCodeOffset load64(const BaseIndex& address, Register64 dest) {
    return loadPtr(address, dest.reg);
  }
  template <typename S>
  void load64Unaligned(const S& src, Register64 dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  FaultingCodeOffset loadPtr(const Address& address, Register dest) {
    if (is_intN(address.offset, 16)) {
      return FaultingCodeOffset(
          as_ld(dest, address.base, address.offset).getOffset());
    }
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    MOZ_ASSERT(scratch != dest);
    movePtr(ImmWord(address.offset), scratch);
    return FaultingCodeOffset(as_ldx(dest, address.base, scratch).getOffset());
  }
  FaultingCodeOffset loadPtr(const BaseIndex& src, Register dest) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    computeScaledAddress(src, scratch);
    if (is_intN(src.offset, 16)) {
      return FaultingCodeOffset(as_ld(dest, scratch, src.offset).getOffset());
    }
    MOZ_ASSERT(scratch != dest);
    movePtr(ImmWord(src.offset), dest);
    as_add(scratch, scratch, dest);
    return FaultingCodeOffset(as_ld(dest, scratch, 0).getOffset());
  }
  void loadPtr(AbsoluteAddress address, Register dest) {
    movePtr(ImmWord((uintptr_t)address.addr), dest);
    as_ld(dest, dest, 0);
  }
  void loadPtr(wasm::SymbolicAddress address, Register dest) {
    movePtr(address, dest);
    as_ld(dest, dest, 0);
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

  BufferOffset ret() {
    // Pop saved LR from stack, restore to LR, branch.
    as_ld(ScratchRegister, StackPointer, 0);
    as_addi(StackPointer, StackPointer, 8);
    xs_mtlr(ScratchRegister);
    return as_blr();
  }

  void j(Label* dest) { jump(dest); }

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
    if (is_intN(address.offset, 16)) {
      return FaultingCodeOffset(
          as_stw(src, address.base, address.offset).getOffset());
    }
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(ImmWord(address.offset), scratch);
    return FaultingCodeOffset(as_stwx(src, address.base, scratch).getOffset());
  }
  FaultingCodeOffset store32(Register src, const BaseIndex& address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    computeScaledAddress(address, scratch);
    if (is_intN(address.offset, 16)) {
      return FaultingCodeOffset(
          as_stw(src, scratch, address.offset).getOffset());
    }
    movePtr(ImmWord(address.offset), ScratchRegister);
    as_add(scratch, scratch, ScratchRegister);
    return FaultingCodeOffset(as_stw(src, scratch, 0).getOffset());
  }
  void store32(Register src, AbsoluteAddress address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(ImmWord((uintptr_t)address.addr), scratch);
    as_stw(src, scratch, 0);
  }
  void store32(Imm32 src, const Address& address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    move32(src, scratch);
    store32(scratch, address);
  }
  void store32(Imm32 src, const BaseIndex& address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    move32(src, scratch);
    store32(scratch, address);
  }
  template <typename T>
  void store32Unaligned(Register src, const T& dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  void store64(Imm64 imm, Address address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(ImmWord(imm.value), scratch);
    storePtr(scratch, address);
  }
  void store64(Imm64 imm, const BaseIndex& address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(ImmWord(imm.value), scratch);
    storePtr(scratch, address);
  }
  FaultingCodeOffset store64(Register64 src, Address address) {
    return storePtr(src.reg, address);
  }
  FaultingCodeOffset store64(Register64 src, const BaseIndex& address) {
    return storePtr(src.reg, address);
  }
  template <typename T>
  void store64Unaligned(Register64 src, const T& dest) {
    MOZ_CRASH("PPC64: NYI");
  }

  template <typename T>
  void storePtr(ImmWord imm, T address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(imm, scratch);
    storePtr(scratch, address);
  }
  template <typename T>
  void storePtr(ImmPtr imm, T address) {
    storePtr(ImmWord(uintptr_t(imm.value)), address);
  }
  template <typename T>
  void storePtr(ImmGCPtr imm, T address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(imm, scratch);
    storePtr(scratch, address);
  }
  void storePtr(Register src, AbsoluteAddress dest) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(ImmWord((uintptr_t)dest.addr), scratch);
    as_std(src, scratch, 0);
  }
  FaultingCodeOffset storePtr(Register src, const Address& address) {
    if (is_intN(address.offset, 16)) {
      return FaultingCodeOffset(
          as_std(src, address.base, address.offset).getOffset());
    }
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    movePtr(ImmWord(address.offset), scratch);
    return FaultingCodeOffset(as_stdx(src, address.base, scratch).getOffset());
  }
  FaultingCodeOffset storePtr(Register src, const BaseIndex& address) {
    UseScratchRegisterScope temps(*this);
    Register scratch = temps.Acquire();
    computeScaledAddress(address, scratch);
    if (is_intN(address.offset, 16)) {
      return FaultingCodeOffset(
          as_std(src, scratch, address.offset).getOffset());
    }
    movePtr(ImmWord(address.offset), ScratchRegister);
    as_add(scratch, scratch, ScratchRegister);
    return FaultingCodeOffset(as_std(src, scratch, 0).getOffset());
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

  void abiret() { as_blr(); }

  void profilerEnterFrame(Register framePtr, Register scratch) {
    MOZ_CRASH("PPC64: NYI");
  }
  void profilerExitFrame() { MOZ_CRASH("PPC64: NYI"); }
};

typedef MacroAssemblerPPC64Compat MacroAssemblerSpecific;

}  // namespace jit
}  // namespace js

#endif /* jit_ppc64_MacroAssembler_ppc64_h */
