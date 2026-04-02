/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "jit/ppc64/MacroAssembler-ppc64.h"

#include "jit/Bailouts.h"
#include "jit/BaselineFrame.h"
#include "jit/JitFrames.h"
#include "jit/JitRuntime.h"
#include "jit/MacroAssembler.h"
#include "jit/MoveEmitter.h"
#include "jit/ppc64/SharedICRegisters-ppc64.h"
#include "vm/JitActivation.h"
#include "vm/JSContext.h"

#include "jit/MacroAssembler-inl.h"

namespace js {
namespace jit {

MacroAssembler& MacroAssemblerPPC64::asMasm() {
  return *static_cast<MacroAssembler*>(this);
}

const MacroAssembler& MacroAssemblerPPC64::asMasm() const {
  return *static_cast<const MacroAssembler*>(this);
}

void MacroAssembler::subFromStackPtr(Imm32 imm32) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::clampDoubleToUint8(FloatRegister input, Register output) {
  Label positive, below255, done;
  ScratchDoubleScope fpscratch(asMasm());

  // <= 0 or NaN --> 0
  zeroDouble(fpscratch);
  branchDouble(DoubleGreaterThan, input, fpscratch, &positive);
  {
    move32(Imm32(0), output);
    jump(&done);
  }

  bind(&positive);

  // >= 255 --> 255
  loadConstantDouble(255.0, fpscratch);
  branchDouble(DoubleLessThan, input, fpscratch, &below255);
  {
    move32(Imm32(255), output);
    jump(&done);
  }

  bind(&below255);

  // Round to nearest and convert to int32.
  as_frin(fpscratch, input);
  as_fctiwz(fpscratch, fpscratch);
  // fctiwz puts result in low 32 bits of FPR. Move to GPR.
  as_mfvsrd(output, fpscratch);
  // Sign-extend the low 32 bits.
  as_extsw(output, output);

  bind(&done);
}

//{{{ check_macroassembler_style

void MacroAssembler::widenInt32(Register r) {
  move32To64SignExtend(r, Register64(r));
}

// Stack operations.
void MacroAssembler::Push(Register reg) { MOZ_CRASH("PPC64: NYI"); }
void MacroAssembler::Push(const Imm32 imm) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::Push(const ImmWord imm) {
  push(imm);
  adjustFrame(int32_t(sizeof(intptr_t)));
}

void MacroAssembler::Push(const ImmPtr imm) {
  Push(ImmWord(uintptr_t(imm.value)));
}

void MacroAssembler::Push(const ImmGCPtr ptr) {
  push(ptr);
  adjustFrame(int32_t(sizeof(intptr_t)));
}

void MacroAssembler::PushBoxed(FloatRegister reg) {
  subFromStackPtr(Imm32(sizeof(double)));
  boxDouble(reg, Address(getStackPointer(), 0));
  adjustFrame(sizeof(double));
}

void MacroAssembler::Pop(Register reg) { MOZ_CRASH("PPC64: NYI"); }
void MacroAssembler::PushRegsInMask(LiveRegisterSet set) {
  MOZ_CRASH("PPC64: NYI");
}
void MacroAssembler::PopRegsInMaskIgnore(LiveRegisterSet set,
                                         LiveRegisterSet ignore) {
  MOZ_CRASH("PPC64: NYI");
}

// Call operations.
CodeOffset MacroAssembler::call(Register reg) { MOZ_CRASH("PPC64: NYI"); }
CodeOffset MacroAssembler::call(Label* label) { MOZ_CRASH("PPC64: NYI"); }
CodeOffset MacroAssembler::call(const Address& addr) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::call(ImmPtr target) {
  BufferOffset bo = m_buffer.nextOffset();
  addPendingJump(bo, target, RelocationKind::HARDCODED);
  uint64_t addr = uintptr_t(target.value);
  // 5-instruction load64 into CallReg: lis+ori+rldicr+oris+ori
  as_addis(CallReg, r0, (addr >> 48) & 0xffff, /* lis */ true);
  as_ori(CallReg, CallReg, (addr >> 32) & 0xffff);
  as_rldicr(CallReg, CallReg, 32, 31);
  as_oris(CallReg, CallReg, (addr >> 16) & 0xffff);
  as_ori(CallReg, CallReg, addr & 0xffff);
  xs_mtctr(CallReg);
  as_bctr(LinkB);
}

CodeOffset MacroAssembler::call(wasm::SymbolicAddress target) {
  movePtr(target, CallReg);
  return call(CallReg);
}

void MacroAssembler::callWithABINoProfiler(const Address& fun, ABIType result) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::callWithABIPre(uint32_t* stackAdjust, bool callFromWasm) {
  MOZ_ASSERT(inCall_);
  uint32_t stackForCall = abiArgs_.stackBytesConsumedSoFar();

  // Reserve place for LR save.
  stackForCall += sizeof(intptr_t);

  if (dynamicAlignment_) {
    stackForCall += ComputeByteAlignment(stackForCall, ABIStackAlignment);
  } else {
    uint32_t alignmentAtPrologue = callFromWasm ? sizeof(wasm::Frame) : 0;
    stackForCall += ComputeByteAlignment(
        stackForCall + framePushed() + alignmentAtPrologue, ABIStackAlignment);
  }

  *stackAdjust = stackForCall;
  reserveStack(stackForCall);

  // Save LR. Restore it in callWithABIPost.
  xs_mflr(ScratchRegister);
  storePtr(ScratchRegister,
           Address(StackPointer, stackForCall - sizeof(intptr_t)));

  // Position all arguments.
  {
    enoughMemory_ &= moveResolver_.resolve();
    if (!enoughMemory_) {
      return;
    }

    MoveEmitter emitter(*this);
    emitter.emit(moveResolver_);
    emitter.finish();
  }

  assertStackAlignment(ABIStackAlignment);
}

void MacroAssembler::callWithABIPost(uint32_t stackAdjust, ABIType result) {
  // Restore LR value (as stored in callWithABIPre).
  loadPtr(Address(StackPointer, stackAdjust - sizeof(intptr_t)),
          ScratchRegister);
  xs_mtlr(ScratchRegister);

  if (dynamicAlignment_) {
    // Restore SP from stack (as stored in setupUnalignedABICall).
    loadPtr(Address(StackPointer, stackAdjust), StackPointer);
    adjustFrame(-stackAdjust);
  } else {
    freeStack(stackAdjust);
  }

#ifdef DEBUG
  MOZ_ASSERT(inCall_);
  inCall_ = false;
#endif
}

// Value operations.
void MacroAssembler::moveValue(const ValueOperand& src,
                               const ValueOperand& dest) {
  MOZ_CRASH("PPC64: NYI");
}
void MacroAssembler::moveValue(const Value& src, const ValueOperand& dest) {
  MOZ_CRASH("PPC64: NYI");
}

// Branch operations.
void MacroAssembler::branchTestValue(Condition cond, const ValueOperand& lhs,
                                     const Value& rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}
void MacroAssembler::branchTestNaNValue(Condition cond, const ValueOperand& val,
                                        Register temp, Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  MOZ_ASSERT(val.valueReg() != scratch);

  // Strip the sign bit: rldicl temp, val, 1, 1  (rotate left 1, mask from bit
  // 1)
  as_rldicl(temp, val.valueReg(), 1, 1);

  // Load canonical NaN (with sign bit 0) and strip its sign bit too.
  static_assert(JS::detail::CanonicalizedNaNSignBit == 0);
  moveValue(DoubleValue(JS::GenericNaN()), ValueOperand(scratch));
  as_rldicl(scratch, scratch, 1, 1);

  branchPtr(cond, temp, scratch, label);
}

void MacroAssembler::branchPtrInNurseryChunk(Condition cond, Register ptr,
                                             Register temp, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}
void MacroAssembler::branchValueIsNurseryCell(Condition cond,
                                              ValueOperand value, Register temp,
                                              Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

// Patching / near address operations.
CodeOffset MacroAssembler::nopPatchableToCall() { MOZ_CRASH("PPC64: NYI"); }
CodeOffset MacroAssembler::moveNearAddressWithPatch(Register dest) {
  MOZ_CRASH("PPC64: NYI");
}
// static
void MacroAssembler::patchNearAddressMove(CodeLocationLabel loc,
                                          CodeLocationLabel target) {
  MOZ_CRASH("PPC64: NYI");
}

// Return address operations (link register architectures).
void MacroAssembler::pushReturnAddress() { MOZ_CRASH("PPC64: NYI"); }
void MacroAssembler::popReturnAddress() { MOZ_CRASH("PPC64: NYI"); }

// ABI setup.
void MacroAssembler::setupUnalignedABICall(Register scratch) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Arithmetic helpers.

void MacroAssembler::flexibleDivMod32(Register lhs, Register rhs,
                                      Register divOutput, Register remOutput,
                                      bool isUnsigned, const LiveRegisterSet&) {
  MOZ_ASSERT(lhs != divOutput && lhs != remOutput, "lhs is preserved");
  MOZ_ASSERT(rhs != divOutput && rhs != remOutput, "rhs is preserved");

  // PPC64 has no modulus instruction. Compute: rem = lhs - (lhs/rhs)*rhs
  if (isUnsigned) {
    as_divwu(divOutput, lhs, rhs);
  } else {
    as_divw(divOutput, lhs, rhs);
  }
  as_mullw(remOutput, divOutput, rhs);
  as_subf(remOutput, remOutput, lhs);
}

void MacroAssembler::shiftIndex32AndAdd(Register indexTemp32, int shift,
                                        Register pointer) {
  if (IsShiftInScaleRange(shift)) {
    computeEffectiveAddress(
        BaseIndex(pointer, indexTemp32, ShiftToScale(shift)), pointer);
    return;
  }
  lshift32(Imm32(shift), indexTemp32);
  addPtr(indexTemp32, pointer);
}

void MacroAssembler::convertInt64ToDouble(Register64 src, FloatRegister dest) {
  as_mtvsrd(dest, src.reg);
  as_fcfid(dest, dest);
}

void MacroAssembler::nearbyIntDouble(RoundingMode mode, FloatRegister src,
                                     FloatRegister dest) {
  switch (mode) {
    case RoundingMode::NearestTiesToEven:
      as_frin(dest, src);
      break;
    case RoundingMode::TowardsZero:
      as_friz(dest, src);
      break;
    case RoundingMode::Up:
      as_frip(dest, src);
      break;
    case RoundingMode::Down:
      as_frim(dest, src);
      break;
    default:
      MOZ_CRASH("Unexpected rounding mode");
  }
}

void MacroAssembler::nearbyIntFloat32(RoundingMode mode, FloatRegister src,
                                      FloatRegister dest) {
  // PPC FP rounding instructions operate on double-precision.
  // For single-precision, we round as double then round back to single.
  // The frsp instruction handles the double->single conversion.
  nearbyIntDouble(mode, src, dest);
  as_frsp(dest, dest);
}

// ===============================================================
// Far jump support.

CodeOffset MacroAssembler::farJumpWithPatch() {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();

  // Emit a 5-instruction load64 sequence with a placeholder value.
  // This will be patched later by patchFarJump via UpdateLoad64Value.
  CodeOffset loadOffset(currentOffset());
  // lis scratch, 0
  as_addis(scratch, r0, 0, /* lis */ true);
  // ori scratch, scratch, 0
  as_ori(scratch, scratch, 0);
  // rldicr scratch, scratch, 32, 31
  as_rldicr(scratch, scratch, 32, 31);
  // oris scratch, scratch, 0
  as_oris(scratch, scratch, 0);
  // ori scratch, scratch, 0
  as_ori(scratch, scratch, 0);

  xs_mtctr(scratch);
  as_bctr();

  return loadOffset;
}

// ===============================================================
// Wasm support.

FaultingCodeOffset MacroAssembler::wasmTrapInstruction() {
  FaultingCodeOffset fco = FaultingCodeOffset(currentOffset());
  xs_trap();
  return fco;
}

// PPC64 SlowCallMarker: `ori r0, r0, 0` -- a NOP-like instruction
// that won't appear in normal code generation.
// ori r0, r0, 0 = 0x60000000 -- that's actually PPC_nop.
// Use a distinguishable encoding: `ori r12, r12, 0` = 0x618C0000
static const int32_t SlowCallMarker = 0x618C0000;

void MacroAssembler::wasmMarkCallAsSlow() {
  // Emit: ori r12, r12, 0
  as_ori(CallReg, CallReg, 0);
}

void MacroAssembler::wasmCheckSlowCallsite(Register ra_, Label* notSlow,
                                           Register temp1, Register temp2) {
  MOZ_ASSERT(ra_ != temp2);
  load32(Address(ra_, 0), temp2);
  branch32(Assembler::NotEqual, temp2, Imm32(SlowCallMarker), notSlow);
}

CodeOffset MacroAssembler::wasmMarkedSlowCall(const wasm::CallSiteDesc& desc,
                                              const Register reg) {
  CodeOffset offset = call(desc, reg);
  wasmMarkCallAsSlow();
  return offset;
}

// ===============================================================
// Additional stack operations.

void MacroAssembler::Push(FloatRegister f) { MOZ_CRASH("PPC64: NYI"); }
void MacroAssembler::Pop(FloatRegister f) { MOZ_CRASH("PPC64: NYI"); }
void MacroAssembler::Pop(const ValueOperand& val) { MOZ_CRASH("PPC64: NYI"); }

// static
size_t MacroAssembler::PushRegsInMaskSizeInBytes(LiveRegisterSet set) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::storeRegsInMask(LiveRegisterSet set, Address dest,
                                     Register scratch) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flush() {}

void MacroAssembler::freeStackTo(uint32_t framePushed) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Additional call / patch operations.

void MacroAssembler::call(JitCode* c) { MOZ_CRASH("PPC64: NYI"); }

CodeOffset MacroAssembler::callWithPatch() { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::patchCall(uint32_t callerOffset, uint32_t calleeOffset) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::patchFarJump(CodeOffset farJump, uint32_t targetOffset) {
  MOZ_CRASH("PPC64: NYI");
}

// static
void MacroAssembler::patchFarJump(uint8_t* farJump, uint8_t* target) {
  MOZ_CRASH("PPC64: NYI");
}

// static
void MacroAssembler::patchNopToCall(uint8_t* callsite, uint8_t* target) {
  MOZ_CRASH("PPC64: NYI");
}

// static
void MacroAssembler::patchCallToNop(uint8_t* callsite) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::patchMove32(CodeOffset offset, Imm32 n) {
  MOZ_CRASH("PPC64: NYI");
}

uint32_t MacroAssembler::pushFakeReturnAddress(Register scratch) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::callWithABINoProfiler(Register fun, ABIType result) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Additional arithmetic helpers.

void MacroAssembler::flexibleRemainder32(Register lhs, Register rhs,
                                         Register dest, bool isUnsigned,
                                         const LiveRegisterSet&) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flexibleQuotientPtr(Register lhs, Register rhs,
                                         Register dest, bool isUnsigned,
                                         const LiveRegisterSet&) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flexibleRemainderPtr(Register lhs, Register rhs,
                                          Register dest, bool isUnsigned,
                                          const LiveRegisterSet&) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Rounding helpers.

void MacroAssembler::floorDoubleToInt32(FloatRegister src, Register dest,
                                        Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::floorFloat32ToInt32(FloatRegister src, Register dest,
                                         Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::ceilDoubleToInt32(FloatRegister src, Register dest,
                                       Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::ceilFloat32ToInt32(FloatRegister src, Register dest,
                                        Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::truncDoubleToInt32(FloatRegister src, Register dest,
                                        Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::truncFloat32ToInt32(FloatRegister src, Register dest,
                                         Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::roundDoubleToInt32(FloatRegister src, Register dest,
                                        FloatRegister temp, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::roundFloat32ToInt32(FloatRegister src, Register dest,
                                         FloatRegister temp, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// FP conversion / copy-sign.

void MacroAssembler::convertIntPtrToDouble(Register src, FloatRegister dest) {
  convertInt64ToDouble(Register64(src), dest);
}

void MacroAssembler::copySignDouble(FloatRegister lhs, FloatRegister rhs,
                                    FloatRegister output) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::copySignFloat32(FloatRegister lhs, FloatRegister rhs,
                                     FloatRegister output) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// GC / nursery helpers.

void MacroAssembler::loadStoreBuffer(Register ptr, Register buffer) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchValueIsNurseryCell(Condition cond,
                                              const Address& address,
                                              Register temp, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Template instantiations.

template <typename T>
void MacroAssembler::storeUnboxedValue(const ConstantOrRegister& value,
                                       MIRType valueType, const T& dest) {
  MOZ_ASSERT(valueType < MIRType::Value);

  if (valueType == MIRType::Double) {
    boxDouble(value.reg().typedReg().fpu(), dest);
    return;
  }

  if (value.constant()) {
    storeValue(value.value(), dest);
  } else {
    storeValue(ValueTypeFromMIRType(valueType), value.reg().typedReg().gpr(),
               dest);
  }
}

template void MacroAssembler::storeUnboxedValue(const ConstantOrRegister& value,
                                                MIRType valueType,
                                                const Address& dest);
template void MacroAssembler::storeUnboxedValue(
    const ConstantOrRegister& value, MIRType valueType,
    const BaseObjectElementIndex& dest);

// ===============================================================
// Misc stubs.

void MacroAssembler::comment(const char* msg) {}

void MacroAssembler::speculationBarrier() { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::atomicPause() {
  // PPC64 yield hint for spin-wait loops.
  // TODO: emit `or 27,27,27` (yield hint) when we have the encoding.
}

void MacroAssembler::enterFakeExitFrameForWasm(Register cxreg, Register scratch,
                                               ExitFrameType type) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmBoundsCheck32(Condition cond, Register index,
                                       Register boundsCheckLimit,
                                       Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmBoundsCheck32(Condition cond, Register index,
                                       Address boundsCheckLimit, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmBoundsCheck64(Condition cond, Register64 index,
                                       Register64 boundsCheckLimit,
                                       Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmBoundsCheck64(Condition cond, Register64 index,
                                       Address boundsCheckLimit, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

CodeOffset MacroAssembler::move32WithPatch(Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

CodeOffset MacroAssembler::sub32FromMemAndBranchIfNegativeWithPatch(
    Address address, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

bool MacroAssembler::convertUInt64ToDoubleNeedsTemp() { return false; }

void MacroAssembler::call(ImmWord imm) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::convertUInt64ToDouble(Register64 src, FloatRegister dest,
                                           Register temp) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flexibleQuotient32(
    Register lhs, Register rhs, Register dest, bool isUnsigned,
    const LiveRegisterSet& volatileLiveRegs) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::oolWasmTruncateCheckF32ToI32(
    FloatRegister input, Register output, TruncFlags flags,
    const wasm::TrapSiteDesc& trapSiteDesc, Label* rejoin) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::oolWasmTruncateCheckF32ToI64(
    FloatRegister input, Register64 output, TruncFlags flags,
    const wasm::TrapSiteDesc& trapSiteDesc, Label* rejoin) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::oolWasmTruncateCheckF64ToI32(
    FloatRegister input, Register output, TruncFlags flags,
    const wasm::TrapSiteDesc& trapSiteDesc, Label* rejoin) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::oolWasmTruncateCheckF64ToI64(
    FloatRegister input, Register64 output, TruncFlags flags,
    const wasm::TrapSiteDesc& trapSiteDesc, Label* rejoin) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::PopStackPtr() { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::patchSub32FromMemAndBranchIfNegative(CodeOffset offset,
                                                          Imm32 imm) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmAtomicExchange64(const wasm::MemoryAccessDesc& access,
                                          const Address& mem, Register64 value,
                                          Register64 output) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmAtomicExchange64(const wasm::MemoryAccessDesc& access,
                                          const BaseIndex& mem,
                                          Register64 value, Register64 output) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmCompareExchange64(const wasm::MemoryAccessDesc& access,
                                           const Address& mem,
                                           Register64 expected,
                                           Register64 replacement,
                                           Register64 output) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmCompareExchange64(const wasm::MemoryAccessDesc& access,
                                           const BaseIndex& mem,
                                           Register64 expected,
                                           Register64 replacement,
                                           Register64 output) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmTruncateDoubleToInt32(FloatRegister input,
                                               Register output,
                                               bool isSaturating,
                                               Label* oolEntry) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmTruncateDoubleToUInt32(FloatRegister input,
                                                Register output,
                                                bool isSaturating,
                                                Label* oolEntry) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmTruncateFloat32ToInt32(FloatRegister input,
                                                Register output,
                                                bool isSaturating,
                                                Label* oolEntry) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmTruncateFloat32ToUInt32(FloatRegister input,
                                                 Register output,
                                                 bool isSaturating,
                                                 Label* oolEntry) {
  MOZ_CRASH("PPC64: NYI");
}

//}}} check_macroassembler_style

}  // namespace jit
}  // namespace js
