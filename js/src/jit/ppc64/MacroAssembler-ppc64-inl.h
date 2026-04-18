/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef jit_ppc64_MacroAssembler_ppc64_inl_h
#define jit_ppc64_MacroAssembler_ppc64_inl_h

#include "jit/ppc64/MacroAssembler-ppc64.h"

namespace js {
namespace jit {

//{{{ check_macroassembler_style

// ===============================================================
// Move instructions

void MacroAssembler::move64(Register64 src, Register64 dest) {
  movePtr(src.reg, dest.reg);
}

void MacroAssembler::move64(Imm64 imm, Register64 dest) {
  movePtr(ImmWord(imm.value), dest.reg);
}

void MacroAssembler::moveDoubleToGPR64(FloatRegister src, Register64 dest) {
  as_mfvsrd(dest.reg, src);
}

void MacroAssembler::moveGPR64ToDouble(Register64 src, FloatRegister dest) {
  as_mtvsrd(dest, src.reg);
}

void MacroAssembler::moveLowDoubleToGPR(FloatRegister src, Register dest) {
  MOZ_CRASH("Not supported for this target");
}

void MacroAssembler::move64To32(Register64 src, Register dest) {
  as_extsw(dest, src.reg);
}

void MacroAssembler::move32To64ZeroExtend(Register src, Register64 dest) {
  // clrldi dest, src, 32 — clear upper 32 bits.
  as_rldicl(dest.reg, src, 0, 32);
}

void MacroAssembler::move8To64SignExtend(Register src, Register64 dest) {
  as_extsb(dest.reg, src);
}

void MacroAssembler::move16To64SignExtend(Register src, Register64 dest) {
  as_extsh(dest.reg, src);
}

void MacroAssembler::move32To64SignExtend(Register src, Register64 dest) {
  as_extsw(dest.reg, src);
}

void MacroAssembler::moveFloat32ToGPR(FloatRegister src, Register dest) {
  // FPR holds double-format value (PPC convention). Convert to
  // single-precision bits in bits 0:31 of the VSR, then extract.
  as_xscvdpspn(ScratchDoubleReg, src);
  as_mfvsrd(dest, ScratchDoubleReg);
  x_srdi(dest, dest, 32);
}

void MacroAssembler::moveGPRToFloat32(Register src, FloatRegister dest) {
  // Place raw single-precision bits in VSR bits 0:31, then convert
  // to double-precision format (matching PPC's FPR convention, like lfs).
  if (HasPOWER9()) {
    // mtvsrws splats the 32-bit word to both halves of the VSR.
    as_mtvsrws(dest, src);
  } else {
    // POWER8: shift GPR left 32 bits to place float bits in upper word,
    // then move to VSR. xscvspdpn reads from bits 0:31.
    UseScratchRegisterScope temps(*this);
    Register tmp = temps.Acquire();
    x_sldi(tmp, src, 32);
    as_mtvsrd(dest, tmp);
  }
  as_xscvspdpn(dest, dest);
}

void MacroAssembler::moveFloat16ToGPR(FloatRegister src, Register dest) {
  MOZ_CRASH("Not supported for this target");
}

void MacroAssembler::moveGPRToFloat16(Register src, FloatRegister dest) {
  MOZ_CRASH("Not supported for this target");
}

void MacroAssembler::move8ZeroExtend(Register src, Register dest) {
  // rlwinm dest, src, 0, 24, 31 — mask to low 8 bits.
  as_rlwinm(dest, src, 0, 24, 31);
}

void MacroAssembler::move8SignExtend(Register src, Register dest) {
  as_extsb(dest, src);
}

void MacroAssembler::move16SignExtend(Register src, Register dest) {
  as_extsh(dest, src);
}

void MacroAssembler::move8SignExtendToPtr(Register src, Register dest) {
  as_extsb(dest, src);
}

void MacroAssembler::move16SignExtendToPtr(Register src, Register dest) {
  as_extsh(dest, src);
}

void MacroAssembler::move32SignExtendToPtr(Register src, Register dest) {
  as_extsw(dest, src);
}

void MacroAssembler::move32ZeroExtendToPtr(Register src, Register dest) {
  as_rldicl(dest, src, 0, 32);
}

// ===============================================================
// Load instructions

void MacroAssembler::load32SignExtendToPtr(const Address& src, Register dest) {
  load32(src, dest);
  as_extsw(dest, dest);
}

void MacroAssembler::loadAbiReturnAddress(Register dest) { xs_mflr(dest); }

// ===============================================================
// Logical instructions

void MacroAssembler::not32(Register reg) {
  x_not(reg, reg);
  as_extsw(reg, reg);
}

void MacroAssembler::notPtr(Register reg) { x_not(reg, reg); }

void MacroAssembler::andPtr(Register src, Register dest) {
  as_and_(dest, dest, src);
}

void MacroAssembler::andPtr(Imm32 imm, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord(uintptr_t(intptr_t(imm.value))), scratch);
  as_and_(dest, dest, scratch);
}

void MacroAssembler::andPtr(Imm32 imm, Register src, Register dest) {
  if (src != dest) {
    xs_mr(dest, src);
  }
  andPtr(imm, dest);
}

void MacroAssembler::and64(Imm64 imm, Register64 dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord(imm.value), scratch);
  as_and_(dest.reg, dest.reg, scratch);
}

void MacroAssembler::and64(Register64 src, Register64 dest) {
  as_and_(dest.reg, dest.reg, src.reg);
}

void MacroAssembler::and32(Register src, Register dest) {
  as_and_(dest, dest, src);
  as_extsw(dest, dest);
}

void MacroAssembler::and32(Imm32 imm, Register dest) {
  uint32_t uimm = uint32_t(imm.value);
  if (is_uintN(uimm, 16)) {
    as_andi_rc(dest, dest, uimm);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    move32(imm, scratch);
    as_and_(dest, dest, scratch);
  }
  as_extsw(dest, dest);
}

void MacroAssembler::and32(Imm32 imm, Register src, Register dest) {
  if (src != dest) {
    xs_mr(dest, src);
  }
  and32(imm, dest);
}

void MacroAssembler::and32(Imm32 imm, const Address& dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(dest, scratch);
  and32(imm, scratch);
  store32(scratch, dest);
}

void MacroAssembler::and32(const Address& src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(src, scratch);
  as_and_(dest, dest, scratch);
  as_extsw(dest, dest);
}

void MacroAssembler::or64(Imm64 imm, Register64 dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord(imm.value), scratch);
  as_or_(dest.reg, dest.reg, scratch);
}

void MacroAssembler::or32(Register src, Register dest) {
  as_or_(dest, dest, src);
  as_extsw(dest, dest);
}

void MacroAssembler::or32(Imm32 imm, Register dest) {
  uint32_t uimm = uint32_t(imm.value);
  uint16_t lo = uimm & 0xFFFF;
  uint16_t hi = (uimm >> 16) & 0xFFFF;
  if (hi == 0) {
    as_ori(dest, dest, lo);
  } else if (lo == 0) {
    as_oris(dest, dest, hi);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    move32(imm, scratch);
    as_or_(dest, dest, scratch);
  }
  as_extsw(dest, dest);
}

void MacroAssembler::or32(Imm32 imm, Register src, Register dest) {
  if (src != dest) {
    xs_mr(dest, src);
  }
  or32(imm, dest);
}

void MacroAssembler::or32(Imm32 imm, const Address& dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(dest, scratch);
  or32(imm, scratch);
  store32(scratch, dest);
}

void MacroAssembler::xor64(Imm64 imm, Register64 dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord(imm.value), scratch);
  as_xor_(dest.reg, dest.reg, scratch);
}

void MacroAssembler::orPtr(Register src, Register dest) {
  as_or_(dest, dest, src);
}

void MacroAssembler::orPtr(Imm32 imm, Register dest) {
  uint32_t uimm = uint32_t(imm.value);
  uint16_t lo = uimm & 0xFFFF;
  uint16_t hi = (uimm >> 16) & 0xFFFF;
  if (imm.value >= 0 && hi == 0) {
    as_ori(dest, dest, lo);
  } else if (imm.value >= 0 && lo == 0) {
    as_oris(dest, dest, hi);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    movePtr(ImmWord(uintptr_t(intptr_t(imm.value))), scratch);
    as_or_(dest, dest, scratch);
  }
}

void MacroAssembler::orPtr(Imm32 imm, Register src, Register dest) {
  if (src != dest) {
    xs_mr(dest, src);
  }
  orPtr(imm, dest);
}

void MacroAssembler::or64(Register64 src, Register64 dest) {
  as_or_(dest.reg, dest.reg, src.reg);
}

void MacroAssembler::xor64(Register64 src, Register64 dest) {
  as_xor_(dest.reg, dest.reg, src.reg);
}

void MacroAssembler::xorPtr(Register src, Register dest) {
  as_xor_(dest, dest, src);
}

void MacroAssembler::xorPtr(Imm32 imm, Register dest) {
  uint32_t uimm = uint32_t(imm.value);
  uint16_t lo = uimm & 0xFFFF;
  uint16_t hi = (uimm >> 16) & 0xFFFF;
  if (imm.value >= 0 && hi == 0) {
    as_xori(dest, dest, lo);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    movePtr(ImmWord(uintptr_t(intptr_t(imm.value))), scratch);
    as_xor_(dest, dest, scratch);
  }
}

void MacroAssembler::xorPtr(Imm32 imm, Register src, Register dest) {
  if (src != dest) {
    xs_mr(dest, src);
  }
  xorPtr(imm, dest);
}

void MacroAssembler::xor32(Register src, Register dest) {
  as_xor_(dest, dest, src);
  as_extsw(dest, dest);
}

void MacroAssembler::xor32(Imm32 imm, Register dest) {
  uint32_t uimm = uint32_t(imm.value);
  if (is_uintN(uimm, 16)) {
    as_xori(dest, dest, uimm);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    move32(imm, scratch);
    as_xor_(dest, dest, scratch);
  }
  as_extsw(dest, dest);
}

void MacroAssembler::xor32(Imm32 imm, Register src, Register dest) {
  if (src != dest) {
    xs_mr(dest, src);
  }
  xor32(imm, dest);
}

void MacroAssembler::xor32(Imm32 imm, const Address& dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(dest, scratch);
  xor32(imm, scratch);
  store32(scratch, dest);
}

void MacroAssembler::xor32(const Address& src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(src, scratch);
  xor32(scratch, dest);
}

// ===============================================================
// Swap instructions

void MacroAssembler::byteSwap16SignExtend(Register reg) {
  // Byte-reverse low 16 bits via sthbrx/lhbrx pattern, or use rotate+mask.
  // rlwinm tmp, reg, 8, 16, 23 — shift left byte within halfword
  // But simplest: use load/store byte-reverse. Since we have the value in reg,
  // rotate and mask approach:
  // Swap bytes: (reg << 8) | (reg >> 8), masked to 16 bits, then sign-extend.
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  as_rlwinm(scratch, reg, 8, 16, 23);  // scratch = (reg<<8) & 0xFF00
  as_rlwinm(reg, reg, 24, 24, 31);     // reg = (reg>>8) & 0xFF
  as_or_(reg, reg, scratch);
  as_extsh(reg, reg);
}

void MacroAssembler::byteSwap16ZeroExtend(Register reg) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  as_rlwinm(scratch, reg, 8, 16, 23);
  as_rlwinm(reg, reg, 24, 24, 31);
  as_or_(reg, reg, scratch);
  // Already masked to 16 bits by rlwinm, but ensure clean.
  as_rldicl(reg, reg, 0, 48);
}

void MacroAssembler::byteSwap32(Register reg) {
  // Use stwbrx/lwbrx via stack, or synthesize.
  // Four-byte reverse: rotate approach.
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  // scratch = rotate reg left 8, mask bytes 0,3
  as_rlwinm(scratch, reg, 8, 0, 31);    // rotl32 by 8
  as_rlwimi(scratch, reg, 24, 0, 7);    // insert byte 0
  as_rlwimi(scratch, reg, 24, 16, 23);  // insert byte 2
  // Sign-extend to 64 bits (as 32-bit value).
  as_extsw(reg, scratch);
}

void MacroAssembler::byteSwap64(Register64 reg64) {
  if (HasPOWER9()) {
    as_mtvsrd(ScratchDoubleReg, reg64.reg);
    as_xxbrd(ScratchDoubleReg, ScratchDoubleReg);
    as_mfvsrd(reg64.reg, ScratchDoubleReg);
  } else {
    // POWER8: byte-swap via stack using stwbrx (word byte-reverse store).
    // stwbrx RS,RA,RB stores RS byte-reversed at RA+RB.
    // For 64-bit swap: store high word reversed at addr+0, low word at addr+4.
    Register r = reg64.reg;
    UseScratchRegisterScope temps(*this);
    Register tmp = temps.Acquire();
    as_stdu(StackPointer, StackPointer, -16);
    // Store low 32 bits byte-reversed at SP+12.
    as_addi(tmp, StackPointer, 12);
    as_stwbrx(r, r0, tmp);     // r0 as RA = 0, so addr = tmp
    // Store high 32 bits byte-reversed at SP+8.
    x_srdi(r, r, 32);
    as_addi(tmp, StackPointer, 8);
    as_stwbrx(r, r0, tmp);     // addr = tmp
    // Load reversed 64-bit value from SP+8.
    as_ld(r, StackPointer, 8);
    as_addi(StackPointer, StackPointer, 16);
  }
}

// ===============================================================
// Arithmetic functions

void MacroAssembler::addPtr(Register src, Register dest) {
  as_add(dest, dest, src);
}

void MacroAssembler::addPtr(Imm32 imm, Register dest) {
  int32_t val = imm.value;
  if (is_intN(val, 16)) {
    as_addi(dest, dest, val);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    movePtr(ImmWord(int64_t(val)), scratch);
    as_add(dest, dest, scratch);
  }
}

void MacroAssembler::addPtr(ImmWord imm, Register dest) {
  if (is_intN(int64_t(imm.value), 16)) {
    as_addi(dest, dest, int16_t(imm.value));
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    movePtr(imm, scratch);
    as_add(dest, dest, scratch);
  }
}

void MacroAssembler::add64(Register64 src, Register64 dest) {
  as_add(dest.reg, dest.reg, src.reg);
}

void MacroAssembler::add64(Imm32 imm, Register64 dest) {
  addPtr(Imm32(imm.value), dest.reg);
}

void MacroAssembler::add64(Imm64 imm, Register64 dest) {
  if (is_intN(int64_t(imm.value), 16)) {
    as_addi(dest.reg, dest.reg, int16_t(imm.value));
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    MOZ_ASSERT(dest.reg != scratch);
    movePtr(ImmWord(imm.value), scratch);
    as_add(dest.reg, dest.reg, scratch);
  }
}

void MacroAssembler::add32(Register src, Register dest) {
  as_add(dest, dest, src);
  as_extsw(dest, dest);
}

void MacroAssembler::add32(Imm32 imm, Register dest) {
  if (is_intN(imm.value, 16)) {
    as_addi(dest, dest, imm.value);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    move32(imm, scratch);
    as_add(dest, dest, scratch);
  }
  as_extsw(dest, dest);
}

void MacroAssembler::add32(Imm32 imm, Register src, Register dest) {
  move32(src, dest);
  add32(imm, dest);
}

void MacroAssembler::add32(Imm32 imm, const Address& dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(dest, scratch);
  add32(imm, scratch);
  store32(scratch, dest);
}

void MacroAssembler::add32(const Address& src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(src, scratch);
  as_add(dest, dest, scratch);
  as_extsw(dest, dest);
}

void MacroAssembler::addPtr(Imm32 imm, const Address& dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(dest, scratch);
  addPtr(imm, scratch);
  storePtr(scratch, dest);
}

void MacroAssembler::addPtr(const Address& src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(src, scratch);
  addPtr(scratch, dest);
}

void MacroAssembler::addDouble(FloatRegister src, FloatRegister dest) {
  as_fadd(dest, dest, src);
}

void MacroAssembler::addFloat32(FloatRegister src, FloatRegister dest) {
  as_fadds(dest, dest, src);
}

CodeOffset MacroAssembler::sub32FromStackPtrWithPatch(Register dest) {
  CodeOffset offset = CodeOffset(currentOffset());
  emitLoad64Stanza(dest, 0);
  as_subf(dest, dest, StackPointer);
  return offset;
}

void MacroAssembler::patchSub32FromStackPtr(CodeOffset offset, Imm32 imm) {
  Instruction* inst = (Instruction*)editSrc(BufferOffset(offset.offset()));
  UpdateLoad64Value(inst, uint64_t(int64_t(imm.value)));
}

void MacroAssembler::subPtr(Register src, Register dest) {
  as_subf(dest, src, dest);
}

void MacroAssembler::subPtr(Imm32 imm, Register dest) {
  if (is_intN(-int64_t(imm.value), 16)) {
    as_addi(dest, dest, -imm.value);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    movePtr(ImmWord(int64_t(imm.value)), scratch);
    as_subf(dest, scratch, dest);
  }
}

void MacroAssembler::sub64(Register64 src, Register64 dest) {
  as_subf(dest.reg, src.reg, dest.reg);
}

void MacroAssembler::sub64(Imm64 imm, Register64 dest) {
  if (is_intN(-int64_t(imm.value), 16)) {
    as_addi(dest.reg, dest.reg, int16_t(-int64_t(imm.value)));
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    MOZ_ASSERT(dest.reg != scratch);
    movePtr(ImmWord(imm.value), scratch);
    as_subf(dest.reg, scratch, dest.reg);
  }
}

void MacroAssembler::sub32(Register src, Register dest) {
  as_subf(dest, src, dest);
  as_extsw(dest, dest);
}

void MacroAssembler::sub32(Imm32 imm, Register dest) {
  if (is_intN(-int64_t(imm.value), 16)) {
    as_addi(dest, dest, -imm.value);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    move32(imm, scratch);
    as_subf(dest, scratch, dest);
  }
  as_extsw(dest, dest);
}

void MacroAssembler::sub32(const Address& src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(src, scratch);
  as_subf(dest, scratch, dest);
  as_extsw(dest, dest);
}

void MacroAssembler::subPtr(Register src, const Address& dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(dest, scratch);
  as_subf(scratch, src, scratch);
  storePtr(scratch, dest);
}

void MacroAssembler::subPtr(const Address& addr, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(addr, scratch);
  as_subf(dest, scratch, dest);
}

void MacroAssembler::subDouble(FloatRegister src, FloatRegister dest) {
  as_fsub(dest, dest, src);
}

void MacroAssembler::subFloat32(FloatRegister src, FloatRegister dest) {
  as_fsubs(dest, dest, src);
}

void MacroAssembler::mul64(const Register64& rhs, const Register64& srcDest) {
  as_mulld(srcDest.reg, srcDest.reg, rhs.reg);
}

void MacroAssembler::mul64(Imm64 imm, const Register64& dest) {
  if (is_intN(int64_t(imm.value), 16)) {
    as_mulli(dest.reg, dest.reg, int16_t(imm.value));
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    MOZ_ASSERT(dest.reg != scratch);
    movePtr(ImmWord(imm.value), scratch);
    as_mulld(dest.reg, dest.reg, scratch);
  }
}

void MacroAssembler::mul64(Imm64 imm, const Register64& dest,
                           const Register temp) {
  MOZ_ASSERT(temp == Register::Invalid());
  mul64(imm, dest);
}

void MacroAssembler::mul64(const Register64& src, const Register64& dest,
                           const Register temp) {
  MOZ_ASSERT(temp == Register::Invalid());
  as_mulld(dest.reg, dest.reg, src.reg);
}

void MacroAssembler::mulPtr(Register rhs, Register srcDest) {
  as_mulld(srcDest, srcDest, rhs);
}

void MacroAssembler::mulPtr(ImmWord rhs, Register srcDest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  MOZ_ASSERT(srcDest != scratch);
  movePtr(rhs, scratch);
  mulPtr(scratch, srcDest);
}

void MacroAssembler::mulBy3(Register src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  MOZ_ASSERT(src != scratch);
  as_add(scratch, src, src);
  as_add(dest, scratch, src);
}

void MacroAssembler::mul32(Register rhs, Register srcDest) {
  as_mullw(srcDest, srcDest, rhs);
  as_extsw(srcDest, srcDest);
}

void MacroAssembler::mul32(Imm32 imm, Register srcDest) {
  if (is_intN(imm.value, 16)) {
    as_mulli(srcDest, srcDest, imm.value);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    move32(imm, scratch);
    as_mullw(srcDest, srcDest, scratch);
  }
  as_extsw(srcDest, srcDest);
}

void MacroAssembler::mulHighUnsigned32(Imm32 imm, Register src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  MOZ_ASSERT(src != scratch);
  move32(imm, scratch);
  as_mulhwu(dest, src, scratch);
  as_extsw(dest, dest);
}

void MacroAssembler::mulFloat32(FloatRegister src, FloatRegister dest) {
  as_fmuls(dest, dest, src);
}

void MacroAssembler::mulDouble(FloatRegister src, FloatRegister dest) {
  as_fmul(dest, dest, src);
}

void MacroAssembler::mulDoublePtr(ImmPtr imm, Register temp,
                                  FloatRegister dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(imm, scratch);
  as_lfd(ScratchDoubleReg, scratch, 0);
  as_fmul(dest, dest, ScratchDoubleReg);
}

void MacroAssembler::inc64(AbsoluteAddress dest) {
  UseScratchRegisterScope temps(asMasm());
  Register addrReg = temps.Acquire();
  movePtr(ImmWord(uintptr_t(dest.addr)), addrReg);
  Register scratch = SecondScratchReg;
  as_ld(scratch, addrReg, 0);
  as_addi(scratch, scratch, 1);
  as_std(scratch, addrReg, 0);
}

void MacroAssembler::divFloat32(FloatRegister src, FloatRegister dest) {
  as_fdivs(dest, dest, src);
}

void MacroAssembler::divDouble(FloatRegister src, FloatRegister dest) {
  as_fdiv(dest, dest, src);
}

void MacroAssembler::quotient32(Register lhs, Register rhs, Register dest,
                                bool isUnsigned) {
  if (isUnsigned) {
    as_divwu(dest, lhs, rhs);
  } else {
    as_divw(dest, lhs, rhs);
  }
  as_extsw(dest, dest);
}

void MacroAssembler::quotient64(Register lhs, Register rhs, Register dest,
                                bool isUnsigned) {
  if (isUnsigned) {
    as_divdu(dest, lhs, rhs);
  } else {
    as_divd(dest, lhs, rhs);
  }
}

void MacroAssembler::remainder32(Register lhs, Register rhs, Register dest,
                                 bool isUnsigned) {
  if (HasPOWER9()) {
    if (isUnsigned) {
      as_moduw(dest, lhs, rhs);
    } else {
      as_modsw(dest, lhs, rhs);
    }
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    if (isUnsigned) {
      as_divwu(scratch, lhs, rhs);
      as_mullw(scratch, scratch, rhs);
    } else {
      as_divw(scratch, lhs, rhs);
      as_mullw(scratch, scratch, rhs);
    }
    as_subf(dest, scratch, lhs);
  }
  as_extsw(dest, dest);
}

void MacroAssembler::remainder64(Register lhs, Register rhs, Register dest,
                                 bool isUnsigned) {
  if (HasPOWER9()) {
    if (isUnsigned) {
      as_modud(dest, lhs, rhs);
    } else {
      as_modsd(dest, lhs, rhs);
    }
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    if (isUnsigned) {
      as_divdu(scratch, lhs, rhs);
      as_mulld(scratch, scratch, rhs);
    } else {
      as_divd(scratch, lhs, rhs);
      as_mulld(scratch, scratch, rhs);
    }
    as_subf(dest, scratch, lhs);
  }
}

void MacroAssembler::neg64(Register64 reg) { as_neg(reg.reg, reg.reg); }

void MacroAssembler::negPtr(Register reg) { as_neg(reg, reg); }

void MacroAssembler::neg32(Register reg) {
  as_neg(reg, reg);
  as_extsw(reg, reg);
}

void MacroAssembler::negateDouble(FloatRegister reg) { as_fneg(reg, reg); }

void MacroAssembler::negateFloat(FloatRegister reg) { as_fneg(reg, reg); }

void MacroAssembler::abs32(Register src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  as_srawi(scratch, src, 31);
  as_xor_(dest, src, scratch);
  as_subf(dest, scratch, dest);
  as_extsw(dest, dest);
}

void MacroAssembler::absFloat32(FloatRegister src, FloatRegister dest) {
  as_fabs(dest, src);
}

void MacroAssembler::absDouble(FloatRegister src, FloatRegister dest) {
  as_fabs(dest, src);
}

void MacroAssembler::sqrtFloat32(FloatRegister src, FloatRegister dest) {
  as_fsqrts(dest, src);
}

void MacroAssembler::sqrtDouble(FloatRegister src, FloatRegister dest) {
  as_fsqrt(dest, src);
}

void MacroAssembler::min32(Register lhs, Register rhs, Register dest) {
  as_cmpw(lhs, rhs);
  // isel rt, ra, rb, cond: rt = (CR[cond] set) ? ra : rb
  // LessThan set if lhs < rhs (signed), so pick lhs; else rhs = min.
  as_isel(dest, lhs, rhs, LessThan, cr0);
}

void MacroAssembler::min32(Register lhs, Imm32 rhs, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  move32(rhs, scratch);
  min32(lhs, scratch, dest);
}

void MacroAssembler::max32(Register lhs, Register rhs, Register dest) {
  as_cmpw(lhs, rhs);
  // GT set if lhs > rhs (signed), so pick lhs; else rhs = max.
  as_isel(dest, lhs, rhs, GreaterThan, cr0);
}

void MacroAssembler::max32(Register lhs, Imm32 rhs, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  move32(rhs, scratch);
  max32(lhs, scratch, dest);
}

void MacroAssembler::minPtr(Register lhs, Register rhs, Register dest) {
  as_cmpd(lhs, rhs);
  as_isel(dest, lhs, rhs, LessThan, cr0);
}

void MacroAssembler::minPtr(Register lhs, ImmWord rhs, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(rhs, scratch);
  minPtr(lhs, scratch, dest);
}

void MacroAssembler::maxPtr(Register lhs, Register rhs, Register dest) {
  as_cmpd(lhs, rhs);
  as_isel(dest, lhs, rhs, GreaterThan, cr0);
}

void MacroAssembler::maxPtr(Register lhs, ImmWord rhs, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(rhs, scratch);
  maxPtr(lhs, scratch, dest);
}

void MacroAssembler::minFloat32(FloatRegister other, FloatRegister srcDest,
                                bool handleNaN) {
  if (HasPOWER9()) {
    // xsminjdp matches ECMA-262 Math.min semantics for ±0 and NaN.
    // Float32 values are stored as doubles in PPC FPRs; the J-form
    // result is bit-exact for values representable in float32 (which
    // includes every NaN/±0/±Inf corner case JS observes). 1 insn.
    as_xsminjdp(srcDest, srcDest, other);
    return;
  }
  Label done, nan, equal;
  as_fcmpu(srcDest, other);
  if (handleNaN) {
    ma_b(Assembler::DoubleUnordered, &nan);
  }
  // Handle +0 vs -0.
  ma_b(Assembler::DoubleEqual, &equal);
  ma_b(Assembler::DoubleLessThan, &done);
  as_fmr(srcDest, other);
  jump(&done);

  bind(&equal);
  // Both operands are equal. Check if they're zero.
  loadConstantFloat32(0.0f, ScratchFloat32Reg);
  as_fcmpu(srcDest, ScratchFloat32Reg);
  // If not zero, they're identical; keep srcDest.
  ma_b(Assembler::DoubleNotEqual, &done);
  // Both are some combination of +0/-0. For min, result should be -0
  // if either is -0: -((-srcDest) - other) gives -0 when either is -0.
  as_fneg(ScratchFloat32Reg, srcDest);
  as_fsubs(ScratchFloat32Reg, ScratchFloat32Reg, other);
  as_fneg(srcDest, ScratchFloat32Reg);
  jump(&done);

  if (handleNaN) {
    bind(&nan);
    as_fadds(srcDest, srcDest, other);
  }
  bind(&done);
}

void MacroAssembler::minDouble(FloatRegister other, FloatRegister srcDest,
                               bool handleNaN) {
  if (HasPOWER9()) {
    // xsminjdp matches ECMA-262 Math.min semantics exactly (verified
    // empirically across 19 corner cases including ±0 and NaN). 1 insn
    // vs ~12 for the fcmpu/branch fallback. POWER8 fallback follows.
    as_xsminjdp(srcDest, srcDest, other);
    return;
  }
  Label done, nan, equal;
  as_fcmpu(srcDest, other);
  if (handleNaN) {
    ma_b(Assembler::DoubleUnordered, &nan);
  }
  // Handle +0 vs -0.
  ma_b(Assembler::DoubleEqual, &equal);
  ma_b(Assembler::DoubleLessThan, &done);
  as_fmr(srcDest, other);
  jump(&done);

  bind(&equal);
  loadConstantDouble(0.0, ScratchDoubleReg);
  as_fcmpu(srcDest, ScratchDoubleReg);
  ma_b(Assembler::DoubleNotEqual, &done);
  // -((-srcDest) - other) gives -0 when either is -0.
  as_fneg(ScratchDoubleReg, srcDest);
  as_fsub(ScratchDoubleReg, ScratchDoubleReg, other);
  as_fneg(srcDest, ScratchDoubleReg);
  jump(&done);

  if (handleNaN) {
    bind(&nan);
    as_fadd(srcDest, srcDest, other);
  }
  bind(&done);
}

void MacroAssembler::maxFloat32(FloatRegister other, FloatRegister srcDest,
                                bool handleNaN) {
  if (HasPOWER9()) {
    // See minFloat32 above for the float32 ↔ J-form bit-exactness note.
    as_xsmaxjdp(srcDest, srcDest, other);
    return;
  }
  Label done, nan, equal;
  as_fcmpu(srcDest, other);
  if (handleNaN) {
    ma_b(Assembler::DoubleUnordered, &nan);
  }
  // Handle +0 vs -0.
  ma_b(Assembler::DoubleEqual, &equal);
  ma_b(Assembler::DoubleGreaterThan, &done);
  as_fmr(srcDest, other);
  jump(&done);

  bind(&equal);
  loadConstantFloat32(0.0f, ScratchFloat32Reg);
  as_fcmpu(srcDest, ScratchFloat32Reg);
  ma_b(Assembler::DoubleNotEqual, &done);
  // -0 + -0 = -0 and -0 + 0 = +0.
  as_fadds(srcDest, srcDest, other);
  jump(&done);

  if (handleNaN) {
    bind(&nan);
    as_fadds(srcDest, srcDest, other);
  }
  bind(&done);
}

void MacroAssembler::maxDouble(FloatRegister other, FloatRegister srcDest,
                               bool handleNaN) {
  if (HasPOWER9()) {
    // See minDouble above for the J-form semantics note.
    as_xsmaxjdp(srcDest, srcDest, other);
    return;
  }
  Label done, nan, equal;
  as_fcmpu(srcDest, other);
  if (handleNaN) {
    ma_b(Assembler::DoubleUnordered, &nan);
  }
  // Handle +0 vs -0.
  ma_b(Assembler::DoubleEqual, &equal);
  ma_b(Assembler::DoubleGreaterThan, &done);
  as_fmr(srcDest, other);
  jump(&done);

  bind(&equal);
  loadConstantDouble(0.0, ScratchDoubleReg);
  as_fcmpu(srcDest, ScratchDoubleReg);
  ma_b(Assembler::DoubleNotEqual, &done);
  // -0 + -0 = -0 and -0 + 0 = +0.
  as_fadd(srcDest, srcDest, other);
  jump(&done);

  if (handleNaN) {
    bind(&nan);
    as_fadd(srcDest, srcDest, other);
  }
  bind(&done);
}

// ===============================================================
// Shift functions

void MacroAssembler::lshift32(Register src, Register dest) {
  UseScratchRegisterScope temps(*this);
  Register masked = temps.Acquire();
  as_rlwinm(masked, src, 0, 27, 31);
  as_slw(dest, dest, masked);
  as_extsw(dest, dest);
}

void MacroAssembler::lshift32(Imm32 imm, Register dest) {
  lshift32(imm, dest, dest);
}

void MacroAssembler::lshift32(Imm32 imm, Register src, Register dest) {
  x_slwi(dest, src, imm.value & 0x1f);
  as_extsw(dest, dest);
}

void MacroAssembler::flexibleLshift32(Register src, Register dest) {
  lshift32(src, dest);
}

void MacroAssembler::lshift64(Register shift, Register64 dest) {
  // PPC64 sld uses a 7-bit shift field; shifts >= 64 produce 0.
  // Wasm i64.shl requires shift count modulo 64, so mask to 6 bits.
  UseScratchRegisterScope temps(asMasm());
  Register masked = temps.Acquire();
  as_rldicl(masked, shift, 0, 58);  // clrldi: keep low 6 bits
  as_sld(dest.reg, dest.reg, masked);
}

void MacroAssembler::lshift64(Imm32 imm, Register64 dest) {
  MOZ_ASSERT(0 <= imm.value && imm.value < 64);
  x_sldi(dest.reg, dest.reg, imm.value);
}

void MacroAssembler::lshiftPtr(Register shift, Register dest) {
  as_sld(dest, dest, shift);
}

void MacroAssembler::lshiftPtr(Imm32 imm, Register dest) {
  lshiftPtr(imm, dest, dest);
}

void MacroAssembler::lshiftPtr(Imm32 imm, Register src, Register dest) {
  MOZ_ASSERT(0 <= imm.value && imm.value < 64);
  x_sldi(dest, src, imm.value);
}

void MacroAssembler::flexibleLshiftPtr(Register shift, Register srcDest) {
  lshiftPtr(shift, srcDest);
}

void MacroAssembler::rshift32(Register src, Register dest) {
  UseScratchRegisterScope temps(*this);
  Register masked = temps.Acquire();
  as_rlwinm(masked, src, 0, 27, 31);
  as_srw(dest, dest, masked);
  as_extsw(dest, dest);
}

void MacroAssembler::rshift32(Imm32 imm, Register dest) {
  rshift32(imm, dest, dest);
}

void MacroAssembler::rshift32(Imm32 imm, Register src, Register dest) {
  x_srwi(dest, src, imm.value & 0x1f);
  as_extsw(dest, dest);
}

void MacroAssembler::flexibleRshift32(Register src, Register dest) {
  rshift32(src, dest);
}

void MacroAssembler::rshift32Arithmetic(Register src, Register dest) {
  UseScratchRegisterScope temps(*this);
  Register masked = temps.Acquire();
  as_rlwinm(masked, src, 0, 27, 31);
  as_sraw(dest, dest, masked);
}

void MacroAssembler::rshift32Arithmetic(Imm32 imm, Register dest) {
  rshift32Arithmetic(imm, dest, dest);
}

void MacroAssembler::rshift32Arithmetic(Imm32 imm, Register src,
                                        Register dest) {
  as_srawi(dest, src, imm.value & 0x1f);
}

void MacroAssembler::flexibleRshift32Arithmetic(Register src, Register dest) {
  rshift32Arithmetic(src, dest);
}

void MacroAssembler::rshift64(Register shift, Register64 dest) {
  UseScratchRegisterScope temps(asMasm());
  Register masked = temps.Acquire();
  as_rldicl(masked, shift, 0, 58);
  as_srd(dest.reg, dest.reg, masked);
}

void MacroAssembler::rshift64(Imm32 imm, Register64 dest) {
  MOZ_ASSERT(0 <= imm.value && imm.value < 64);
  x_srdi(dest.reg, dest.reg, imm.value);
}

void MacroAssembler::rshift64Arithmetic(Imm32 imm, Register64 dest) {
  MOZ_ASSERT(0 <= imm.value && imm.value < 64);
  as_sradi(dest.reg, dest.reg, imm.value);
}

void MacroAssembler::rshift64Arithmetic(Register shift, Register64 dest) {
  UseScratchRegisterScope temps(asMasm());
  Register masked = temps.Acquire();
  as_rldicl(masked, shift, 0, 58);
  as_srad(dest.reg, dest.reg, masked);
}

void MacroAssembler::rshiftPtr(Register shift, Register dest) {
  as_srd(dest, dest, shift);
}

void MacroAssembler::rshiftPtr(Imm32 imm, Register dest) {
  rshiftPtr(imm, dest, dest);
}

void MacroAssembler::rshiftPtr(Imm32 imm, Register src, Register dest) {
  MOZ_ASSERT(0 <= imm.value && imm.value < 64);
  x_srdi(dest, src, imm.value);
}

void MacroAssembler::flexibleRshiftPtr(Register shift, Register srcDest) {
  rshiftPtr(shift, srcDest);
}

void MacroAssembler::rshiftPtrArithmetic(Imm32 imm, Register dest) {
  rshiftPtrArithmetic(imm, dest, dest);
}

void MacroAssembler::rshiftPtrArithmetic(Imm32 imm, Register src,
                                         Register dest) {
  MOZ_ASSERT(0 <= imm.value && imm.value < 64);
  as_sradi(dest, src, imm.value);
}

void MacroAssembler::rshiftPtrArithmetic(Register shift, Register dest) {
  as_srad(dest, dest, shift);
}

void MacroAssembler::flexibleRshiftPtrArithmetic(Register shift,
                                                 Register srcDest) {
  rshiftPtrArithmetic(shift, srcDest);
}

// ===============================================================
// Rotation functions

void MacroAssembler::rotateLeft(Register count, Register input, Register dest) {
  // PPC rotlw is rlwnm with full mask: rlwnm dest, input, count, 0, 31
  as_rlwnm(dest, input, count, 0, 31);
  as_extsw(dest, dest);
}

void MacroAssembler::rotateLeft(Imm32 count, Register input, Register dest) {
  as_rlwinm(dest, input, count.value & 31, 0, 31);
  as_extsw(dest, dest);
}

void MacroAssembler::rotateLeft64(Register count, Register64 src,
                                  Register64 dest, Register temp) {
  MOZ_ASSERT(temp == Register::Invalid());
  // rldcl dest, src, count, 0 — rotate left doubleword then clear left 0 bits.
  as_rldcl(dest.reg, src.reg, count, 0);
}

void MacroAssembler::rotateLeft64(Imm32 count, Register64 src, Register64 dest,
                                  Register temp) {
  MOZ_ASSERT(temp == Register::Invalid());
  // rldicl dest, src, count, 0 — rotate left doubleword immediate then clear.
  as_rldicl(dest.reg, src.reg, count.value & 63, 0);
}

void MacroAssembler::rotateRight(Register count, Register input,
                                 Register dest) {
  // rotateRight(n) = rotateLeft(32-n). Negate count mod 32.
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  as_subfic(scratch, count, 32);
  as_rlwnm(dest, input, scratch, 0, 31);
  as_extsw(dest, dest);
}

void MacroAssembler::rotateRight(Imm32 count, Register input, Register dest) {
  rotateLeft(Imm32((32 - count.value) & 31), input, dest);
}

void MacroAssembler::rotateRight64(Register count, Register64 src,
                                   Register64 dest, Register temp) {
  MOZ_ASSERT(temp == Register::Invalid());
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  as_subfic(scratch, count, 64);
  as_rldcl(dest.reg, src.reg, scratch, 0);
}

void MacroAssembler::rotateRight64(Imm32 count, Register64 src, Register64 dest,
                                   Register temp) {
  MOZ_ASSERT(temp == Register::Invalid());
  rotateLeft64(Imm32((64 - count.value) & 63), src, dest, temp);
}

// ===============================================================
// Bit counting functions

void MacroAssembler::clz64(Register64 src, Register64 dest) {
  as_cntlzd(dest.reg, src.reg);
}

void MacroAssembler::ctz64(Register64 src, Register64 dest) {
  if (HasPOWER9()) {
    as_cnttzd(dest.reg, src.reg);
  } else {
    UseScratchRegisterScope temps(*this);
    Register tmp = temps.Acquire();
    // Compare BEFORE clobbering dest (may alias src).
    as_cmpdi(src.reg, 0);
    as_neg(tmp, src.reg);
    as_and_(tmp, src.reg, tmp);    // tmp = x & -x (isolate lowest bit)
    as_cntlzd(tmp, tmp);           // tmp = clz(isolated bit)
    as_subfic(dest.reg, tmp, 63);  // dest = 63 - clz = ctz (for nonzero)
    xs_li(tmp, 64);
    as_isel(dest.reg, tmp, dest.reg, Equal);  // CR0[eq] → 64 if src==0
  }
}

void MacroAssembler::popcnt64(Register64 input, Register64 output,
                              Register tmp) {
  as_popcntd(output.reg, input.reg);
}

void MacroAssembler::clz32(Register src, Register dest, bool knownNotZero) {
  as_cntlzw(dest, src);
}

void MacroAssembler::ctz32(Register src, Register dest, bool knownNotZero) {
  if (HasPOWER9()) {
    as_cnttzw(dest, src);
  } else {
    UseScratchRegisterScope temps(*this);
    Register tmp = temps.Acquire();
    if (!knownNotZero) {
      as_cmpwi(src, 0);  // compare BEFORE clobbering dest (may alias src)
    }
    as_neg(tmp, src);
    as_and_(tmp, src, tmp);
    as_cntlzw(tmp, tmp);
    as_subfic(dest, tmp, 31);
    if (!knownNotZero) {
      xs_li(tmp, 32);
      as_isel(dest, tmp, dest, Equal);  // CR0[eq] → 32 if src==0
    }
  }
}

void MacroAssembler::popcnt32(Register input, Register output, Register tmp) {
  as_popcntw(output, input);
  // popcntw gives per-word results; on 64-bit the low word count is in
  // bits 32:63, so just mask to 32 bits.
  as_rlwinm(output, output, 0, 0, 31);
}

// ===============================================================
// Condition functions

void MacroAssembler::cmp8Set(Condition cond, Address lhs, Imm32 rhs,
                             Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  MOZ_ASSERT(scratch != lhs.base);
  bool isUnsigned = (cond & Assembler::ConditionUnsigned) != 0;
  if (isUnsigned) {
    load8ZeroExtend(lhs, scratch);
    Condition c = ma_cmp(scratch, Imm32(uint8_t(rhs.value)), cond, true);
    ma_cmp_set(dest, c);
  } else {
    load8SignExtend(lhs, scratch);
    Condition c = ma_cmp(scratch, Imm32(int8_t(rhs.value)), cond, true);
    ma_cmp_set(dest, c);
  }
}

void MacroAssembler::cmp16Set(Condition cond, Address lhs, Imm32 rhs,
                              Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  MOZ_ASSERT(scratch != lhs.base);
  bool isUnsigned = (cond & Assembler::ConditionUnsigned) != 0;
  if (isUnsigned) {
    load16ZeroExtend(lhs, scratch);
    Condition c = ma_cmp(scratch, Imm32(uint16_t(rhs.value)), cond, true);
    ma_cmp_set(dest, c);
  } else {
    load16SignExtend(lhs, scratch);
    Condition c = ma_cmp(scratch, Imm32(int16_t(rhs.value)), cond, true);
    ma_cmp_set(dest, c);
  }
}

template <typename T1, typename T2>
void MacroAssembler::cmp32Set(Condition cond, T1 lhs, T2 rhs, Register dest) {
  Condition c = ma_cmp(lhs, rhs, cond, true);
  ma_cmp_set(dest, c);
}

void MacroAssembler::cmp64Set(Condition cond, Register64 lhs, Register64 rhs,
                              Register dest) {
  Condition c = ma_cmp(lhs.reg, rhs.reg, cond);
  ma_cmp_set(dest, c);
}

void MacroAssembler::cmp64Set(Condition cond, Register64 lhs, Imm64 rhs,
                              Register dest) {
  Condition c = ma_cmp(lhs.reg, ImmWord(uint64_t(rhs.value)), cond);
  ma_cmp_set(dest, c);
}

void MacroAssembler::cmp64Set(Condition cond, Address lhs, Register64 rhs,
                              Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs.reg, cond);
  ma_cmp_set(dest, c);
}

void MacroAssembler::cmp64Set(Condition cond, Address lhs, Imm64 rhs,
                              Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, ImmWord(uint64_t(rhs.value)), cond);
  ma_cmp_set(dest, c);
}

template <typename T1, typename T2>
void MacroAssembler::cmpPtrSet(Condition cond, T1 lhs, T2 rhs, Register dest) {
  Condition c = ma_cmp(lhs, rhs, cond);
  ma_cmp_set(dest, c);
}

// ===============================================================
// Branch functions

void MacroAssembler::branch8(Condition cond, const Address& lhs, Imm32 rhs,
                             Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  bool isUnsigned = (cond & Assembler::ConditionUnsigned) != 0;
  if (isUnsigned) {
    load8ZeroExtend(lhs, scratch);
  } else {
    load8SignExtend(lhs, scratch);
  }
  Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch8(Condition cond, const BaseIndex& lhs, Register rhs,
                             Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load8ZeroExtend(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch16(Condition cond, const Address& lhs, Imm32 rhs,
                              Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  bool isUnsigned = (cond & Assembler::ConditionUnsigned) != 0;
  if (isUnsigned) {
    load16ZeroExtend(lhs, scratch);
  } else {
    load16SignExtend(lhs, scratch);
  }
  Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch32(Condition cond, Register lhs, Register rhs,
                              Label* label) {
  Condition c = ma_cmp(lhs, rhs, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch32(Condition cond, Register lhs, Imm32 imm,
                              Label* label) {
  Condition c = ma_cmp(lhs, imm, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch32(Condition cond, const Address& lhs, Register rhs,
                              Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch32(Condition cond, const Address& lhs, Imm32 rhs,
                              Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch32(Condition cond, const AbsoluteAddress& lhs,
                              Register rhs, Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord((uintptr_t)lhs.addr), scratch);
  load32(Address(scratch, 0), scratch);
  Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch32(Condition cond, const AbsoluteAddress& lhs,
                              Imm32 rhs, Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord((uintptr_t)lhs.addr), scratch);
  load32(Address(scratch, 0), scratch);
  Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch32(Condition cond, const BaseIndex& lhs, Imm32 rhs,
                              Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch32(Condition cond, wasm::SymbolicAddress addr,
                              Imm32 imm, Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(addr, scratch);
  load32(Address(scratch, 0), scratch);
  Condition c = ma_cmp(scratch, imm, cond, true);
  ma_b(c, label);
}

void MacroAssembler::branch64(Condition cond, Register64 lhs, Imm64 val,
                              Label* success, Label* fail) {
  Condition c = ma_cmp(lhs.reg, ImmWord(uint64_t(val.value)), cond);
  if (fail) {
    ma_b(c, success);
    jump(fail);
  } else {
    ma_b(c, success);
  }
}

void MacroAssembler::branch64(Condition cond, Register64 lhs, Register64 rhs,
                              Label* success, Label* fail) {
  Condition c = ma_cmp(lhs.reg, rhs.reg, cond);
  if (fail) {
    ma_b(c, success);
    jump(fail);
  } else {
    ma_b(c, success);
  }
}

void MacroAssembler::branch64(Condition cond, const Address& lhs, Imm64 val,
                              Label* success, Label* fail) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, ImmWord(uint64_t(val.value)), cond);
  if (fail) {
    ma_b(c, success);
    jump(fail);
  } else {
    ma_b(c, success);
  }
}

void MacroAssembler::branch64(Condition cond, const Address& lhs,
                              Register64 rhs, Label* success, Label* fail) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs.reg, cond);
  if (fail) {
    ma_b(c, success);
    jump(fail);
  } else {
    ma_b(c, success);
  }
}

void MacroAssembler::branch64(Condition cond, const Address& lhs,
                              const Address& rhs, Register scratch,
                              Label* label) {
  loadPtr(rhs, scratch);
  branch64(cond, lhs, Register64(scratch), label, nullptr);
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, Register rhs,
                               Label* label) {
  Condition c = ma_cmp(lhs, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, Imm32 rhs,
                               Label* label) {
  Condition c = ma_cmp(lhs, ImmWord(int64_t(rhs.value)), cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, ImmPtr rhs,
                               Label* label) {
  Condition c = ma_cmp(lhs, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, ImmGCPtr rhs,
                               Label* label) {
  Condition c = ma_cmp(lhs, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, ImmWord rhs,
                               Label* label) {
  Condition c = ma_cmp(lhs, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, const Address& lhs, Register rhs,
                               Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, const Address& lhs, ImmPtr rhs,
                               Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, const Address& lhs, ImmGCPtr rhs,
                               Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, const Address& lhs, ImmWord rhs,
                               Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, const AbsoluteAddress& lhs,
                               Register rhs, Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord((uintptr_t)lhs.addr), scratch);
  loadPtr(Address(scratch, 0), scratch);
  Condition c = ma_cmp(scratch, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, const AbsoluteAddress& lhs,
                               ImmWord rhs, Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord((uintptr_t)lhs.addr), scratch);
  loadPtr(Address(scratch, 0), scratch);
  Condition c = ma_cmp(scratch, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, wasm::SymbolicAddress lhs,
                               Register rhs, Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(lhs, scratch);
  loadPtr(Address(scratch, 0), scratch);
  Condition c = ma_cmp(scratch, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, const BaseIndex& lhs,
                               Register rhs, Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPtr(Condition cond, const BaseIndex& lhs,
                               ImmWord rhs, Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond);
  ma_b(c, label);
}

void MacroAssembler::branchPrivatePtr(Condition cond, const Address& lhs,
                                      Register rhs, Label* label) {
  branchPtr(cond, lhs, rhs, label);
}

void MacroAssembler::branchFloat(DoubleCondition cond, FloatRegister lhs,
                                 FloatRegister rhs, Label* label) {
  as_fcmpu(lhs, rhs);
  ma_b(cond, label);
}

void MacroAssembler::branchTruncateFloat32MaybeModUint32(FloatRegister src,
                                                         Register dest,
                                                         Label* fail) {
  // Convert float32 to int64 (truncating toward zero), fail on NaN/overflow.
  as_fctidz(ScratchDoubleReg, src);
  as_mfvsrd(dest, ScratchDoubleReg);
  // PPC64 fctidz saturates to INT64_MIN on negative overflow/NaN,
  // and to INT64_MAX on positive overflow. Check both.
  asMasm().branchPtr(Assembler::Equal, dest, ImmWord(int64_t(INT64_MIN)), fail);
  asMasm().branchPtr(Assembler::Equal, dest, ImmWord(int64_t(INT64_MAX)), fail);
  // Truncate to uint32 (keep low 32 bits).
  as_rldicl(dest, dest, 0, 32);
}

void MacroAssembler::branchTruncateFloat32ToInt32(FloatRegister src,
                                                  Register dest, Label* fail) {
  convertFloat32ToInt32(src, dest, fail, false);
}

void MacroAssembler::branchDouble(DoubleCondition cond, FloatRegister lhs,
                                  FloatRegister rhs, Label* label) {
  as_fcmpu(lhs, rhs);
  ma_b(cond, label);
}

void MacroAssembler::branchTruncateDoubleMaybeModUint32(FloatRegister src,
                                                        Register dest,
                                                        Label* fail) {
  // Convert double to int64 (truncating toward zero), fail on NaN/overflow.
  as_fctidz(ScratchDoubleReg, src);
  as_mfvsrd(dest, ScratchDoubleReg);
  // PPC64 fctidz saturates to INT64_MIN on negative overflow/NaN,
  // and to INT64_MAX on positive overflow. Check both.
  asMasm().branchPtr(Assembler::Equal, dest, ImmWord(int64_t(INT64_MIN)), fail);
  asMasm().branchPtr(Assembler::Equal, dest, ImmWord(int64_t(INT64_MAX)), fail);
  // Truncate to uint32 (keep low 32 bits).
  as_rldicl(dest, dest, 0, 32);
}

void MacroAssembler::branchTruncateDoubleToInt32(FloatRegister src,
                                                 Register dest, Label* fail) {
  convertDoubleToInt32(src, dest, fail, false);
}

void MacroAssembler::branchInt64NotInPtrRange(Register64 src, Label* label) {
  // No-op on 64-bit.
}

void MacroAssembler::branchUInt64NotInPtrRange(Register64 src, Label* label) {
  // Branch if src >= 2^63 (sign bit set = out of signed ptr range).
  as_cmpdi(src.reg, 0);
  ma_b(Assembler::LessThan, label);
}

template <typename T>
void MacroAssembler::branchAdd32(Condition cond, T src, Register dest,
                                 Label* overflow) {
  switch (cond) {
    case Overflow: {
      // Do raw 64-bit add (no sign extension) so we can detect 32-bit overflow.
      // Both inputs should already be sign-extended 32-bit values, so the
      // 64-bit result is mathematically correct. If extsw(result) != result,
      // the 32-bit add overflowed.
      addPtr(src, dest);
      as_extsw(SecondScratchReg, dest);
      as_cmpd(dest, SecondScratchReg);
      as_extsw(dest, dest);
      ma_b(NotEqual, overflow);
      break;
    }
    case NonZero:
    case Zero:
      add32(src, dest);
      as_cmpdi(dest, 0);
      ma_b(cond == NonZero ? NotEqual : Equal, overflow);
      break;
    case Signed:
    case NotSigned:
      add32(src, dest);
      as_cmpdi(dest, 0);
      ma_b(cond == Signed ? LessThan : GreaterThanOrEqual, overflow);
      break;
    case CarryClear:
    case CarrySet: {
      // Unsigned 32-bit carry detection: save dest, do 32-bit add,
      // then unsigned-compare result with original. If result < original
      // (unsigned), a carry occurred.
      UseScratchRegisterScope temps(asMasm());
      Register scratch = temps.Acquire();
      move32(dest, scratch);
      add32(src, dest);
      as_cmplw(dest, scratch);
      ma_b(cond == CarrySet ? LessThan : GreaterThanOrEqual, overflow);
      break;
    }
    default:
      MOZ_CRASH("NYI");
  }
}

template <typename T>
void MacroAssembler::branchSub32(Condition cond, T src, Register dest,
                                 Label* overflow) {
  switch (cond) {
    case Overflow: {
      // Do raw 64-bit sub (no sign extension) so we can detect 32-bit overflow.
      subPtr(src, dest);
      as_extsw(SecondScratchReg, dest);
      as_cmpd(dest, SecondScratchReg);
      as_extsw(dest, dest);
      ma_b(NotEqual, overflow);
      break;
    }
    case NonZero:
    case Zero:
      sub32(src, dest);
      as_cmpdi(dest, 0);
      ma_b(cond == NonZero ? NotEqual : Equal, overflow);
      break;
    case Signed:
    case NotSigned:
      sub32(src, dest);
      as_cmpdi(dest, 0);
      ma_b(cond == Signed ? LessThan : GreaterThanOrEqual, overflow);
      break;
    default:
      MOZ_CRASH("NYI");
  }
}

template <typename T>
void MacroAssembler::branchMul32(Condition cond, T src, Register dest,
                                 Label* overflow) {
  MOZ_ASSERT(cond == Overflow);
  // Do raw 64-bit multiply (no sign extension) so we can detect 32-bit
  // overflow. as_mulld gives full 64-bit low result; if extsw(result) !=
  // result, overflow.
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  move32(src, scratch);
  as_mulld(dest, dest, scratch);
  as_extsw(SecondScratchReg, dest);
  as_cmpd(dest, SecondScratchReg);
  as_extsw(dest, dest);
  ma_b(NotEqual, overflow);
}

template <typename T>
void MacroAssembler::branchRshift32(Condition cond, T src, Register dest,
                                    Label* label) {
  MOZ_ASSERT(cond == Zero || cond == NonZero);
  rshift32(src, dest);
  branch32(cond == Zero ? Equal : NotEqual, dest, Imm32(0), label);
}

void MacroAssembler::branchNeg32(Condition cond, Register reg, Label* label) {
  MOZ_ASSERT(cond == Overflow);
  neg32(reg);
  branch32(Equal, reg, Imm32(INT32_MIN), label);
}

template <typename T>
void MacroAssembler::branchAddPtr(Condition cond, T src, Register dest,
                                  Label* label) {
  switch (cond) {
    case Overflow: {
      UseScratchRegisterScope temps(asMasm());
      Register scratch = temps.Acquire();
      movePtr(dest, scratch);  // scratch = old_dest
      addPtr(src, dest);       // dest = result = old_dest + src
      as_xor_(SecondScratchReg, dest,
              scratch);  // SecondScratch = result ^ old_dest
      as_subf(scratch, scratch,
              dest);  // scratch = result - old_dest = src_value
      as_xor_(scratch, scratch, dest);  // scratch = src_value ^ result
      as_and_(scratch, scratch, SecondScratchReg);
      // (old_dest ^ result) & (src_value ^ result): bit 63 set iff overflow
      as_cmpdi(scratch, 0);
      ma_b(LessThan, label);
      break;
    }
    case NonZero:
    case Zero:
      addPtr(src, dest);
      as_cmpdi(dest, 0);
      ma_b(cond == NonZero ? NotEqual : Equal, label);
      break;
    case Signed:
    case NotSigned:
      addPtr(src, dest);
      as_cmpdi(dest, 0);
      ma_b(cond == Signed ? LessThan : GreaterThanOrEqual, label);
      break;
    case CarryClear:
    case CarrySet: {
      // Unsigned 64-bit carry detection: save dest, do 64-bit add,
      // then unsigned-compare result with original. If result < original
      // (unsigned), a carry occurred.
      UseScratchRegisterScope temps(asMasm());
      Register scratch = temps.Acquire();
      movePtr(dest, scratch);
      addPtr(src, dest);
      as_cmpld(dest, scratch);
      ma_b(cond == CarrySet ? LessThan : GreaterThanOrEqual, label);
      break;
    }
    default:
      MOZ_CRASH("NYI");
  }
}

template <typename T>
void MacroAssembler::branchSubPtr(Condition cond, T src, Register dest,
                                  Label* label) {
  switch (cond) {
    case Overflow: {
      UseScratchRegisterScope temps(asMasm());
      Register scratch = temps.Acquire();
      movePtr(dest, scratch);  // scratch = old_dest
      subPtr(src, dest);       // dest = result = old_dest - src
      // Overflow if (old_dest ^ src_value) & (old_dest ^ result) has bit 63
      // set.
      as_subf(SecondScratchReg, dest,
              scratch);  // SecondScratch = old_dest - result = src_value
      as_xor_(SecondScratchReg, scratch,
              SecondScratchReg);        // old_dest ^ src_value
      as_xor_(scratch, scratch, dest);  // old_dest ^ result
      as_and_(scratch, scratch, SecondScratchReg);
      as_cmpdi(scratch, 0);
      ma_b(LessThan, label);
      break;
    }
    case NonZero:
    case Zero:
      subPtr(src, dest);
      as_cmpdi(dest, 0);
      ma_b(cond == NonZero ? NotEqual : Equal, label);
      break;
    case Signed:
    case NotSigned:
      subPtr(src, dest);
      as_cmpdi(dest, 0);
      ma_b(cond == Signed ? LessThan : GreaterThanOrEqual, label);
      break;
    default:
      MOZ_CRASH("NYI");
  }
}

void MacroAssembler::branchMulPtr(Condition cond, Register src, Register dest,
                                  Label* label) {
  MOZ_ASSERT(cond == Assembler::Overflow);
  as_mulldo(dest, dest, src);
  ma_b(Overflow, label);
}

void MacroAssembler::branchNegPtr(Condition cond, Register reg, Label* label) {
  MOZ_ASSERT(cond == Overflow);
  negPtr(reg);
  branchPtr(Assembler::Equal, reg, ImmWord(intptr_t(INTPTR_MIN)), label);
}

void MacroAssembler::decBranchPtr(Condition cond, Register lhs, Imm32 rhs,
                                  Label* label) {
  subPtr(rhs, lhs);
  branchPtr(cond, lhs, Imm32(0), label);
}

void MacroAssembler::branchTest32(Condition cond, Register lhs, Register rhs,
                                  Label* label) {
  MOZ_ASSERT(cond == Zero || cond == NonZero || cond == Signed ||
             cond == NotSigned);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  if (lhs != rhs) {
    as_and_(scratch, lhs, rhs);
    as_extsw(scratch, scratch);
    as_cmpdi(scratch, 0);
  } else {
    as_extsw(scratch, lhs);
    as_cmpdi(scratch, 0);
  }
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_b(base, label);
}

void MacroAssembler::branchTest32(Condition cond, Register lhs, Imm32 rhs,
                                  Label* label) {
  MOZ_ASSERT(cond == Zero || cond == NonZero || cond == Signed ||
             cond == NotSigned);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  if (is_uintN(rhs.value, 16)) {
    as_andi_rc(scratch, lhs, rhs.value);
  } else {
    move32(rhs, scratch);
    as_and_(scratch, lhs, scratch);
  }
  as_extsw(scratch, scratch);
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_b(base, label);
}

void MacroAssembler::branchTest32(Condition cond, const Address& lhs, Imm32 rhs,
                                  Label* label) {
  MOZ_ASSERT(cond == Zero || cond == NonZero || cond == Signed ||
             cond == NotSigned);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(lhs, scratch);
  if (is_uintN(rhs.value, 16)) {
    as_andi_rc(scratch, scratch, rhs.value);
  } else {
    Register scratch2 = temps.Acquire();
    move32(rhs, scratch2);
    as_and_(scratch, scratch, scratch2);
  }
  as_extsw(scratch, scratch);
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_b(base, label);
}

void MacroAssembler::branchTest32(Condition cond, const AbsoluteAddress& lhs,
                                  Imm32 rhs, Label* label) {
  MOZ_ASSERT(cond == Zero || cond == NonZero || cond == Signed ||
             cond == NotSigned);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord((uintptr_t)lhs.addr), scratch);
  load32(Address(scratch, 0), scratch);
  if (is_uintN(rhs.value, 16)) {
    as_andi_rc(scratch, scratch, rhs.value);
  } else {
    Register scratch2 = temps.Acquire();
    move32(rhs, scratch2);
    as_and_(scratch, scratch, scratch2);
  }
  as_extsw(scratch, scratch);
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_b(base, label);
}

void MacroAssembler::branchTestPtr(Condition cond, Register lhs, Register rhs,
                                   Label* label) {
  MOZ_ASSERT(cond == Zero || cond == NonZero || cond == Signed ||
             cond == NotSigned);
  if (lhs == rhs) {
    as_cmpdi(lhs, 0);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    as_and_(scratch, lhs, rhs);
    as_cmpdi(scratch, 0);
  }
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_b(base, label);
}

void MacroAssembler::branchTestPtr(Condition cond, Register lhs, Imm32 rhs,
                                   Label* label) {
  MOZ_ASSERT(cond == Zero || cond == NonZero || cond == Signed ||
             cond == NotSigned);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  if (is_uintN(rhs.value, 16)) {
    as_andi_rc(scratch, lhs, rhs.value);
  } else {
    move32(rhs, scratch);
    as_and_(scratch, lhs, scratch);
  }
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_b(base, label);
}

void MacroAssembler::branchTestPtr(Condition cond, Register lhs, ImmWord rhs,
                                   Label* label) {
  MOZ_ASSERT(cond == Zero || cond == NonZero || cond == Signed ||
             cond == NotSigned);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(rhs, scratch);
  as_and_(scratch, lhs, scratch);
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_b(base, label);
}

void MacroAssembler::branchTestPtr(Condition cond, const Address& lhs,
                                   Imm32 rhs, Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  if (is_uintN(rhs.value, 16)) {
    as_andi_rc(scratch, scratch, rhs.value);
  } else {
    Register scratch2 = temps.Acquire();
    move32(rhs, scratch2);
    as_and_(scratch, scratch, scratch2);
  }
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_b(base, label);
}

void MacroAssembler::branchTest64(Condition cond, Register64 lhs,
                                  Register64 rhs, Register temp, Label* success,
                                  Label* fail) {
  MOZ_ASSERT(cond == Zero || cond == NonZero || cond == Signed ||
             cond == NotSigned);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  as_and_(scratch, lhs.reg, rhs.reg);
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  if (fail) {
    ma_b(base, success);
    jump(fail);
  } else {
    ma_b(base, success);
  }
}

void MacroAssembler::branchTest64(Condition cond, Register64 lhs, Imm64 rhs,
                                  Label* success, Label* fail) {
  MOZ_ASSERT(cond == Zero || cond == NonZero || cond == Signed ||
             cond == NotSigned);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord(uint64_t(rhs.value)), scratch);
  as_and_(scratch, lhs.reg, scratch);
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  if (fail) {
    ma_b(base, success);
    jump(fail);
  } else {
    ma_b(base, success);
  }
}

// ===============================================================
// Value-type branch functions

void MacroAssembler::branchTestUndefined(Condition cond, Register tag,
                                         Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_UNDEFINED), cond);
  ma_b(c, label);
}

void MacroAssembler::branchTestUndefined(Condition cond,
                                         const ValueOperand& value,
                                         Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestTag(cond, scratch, ImmTag(JSVAL_TAG_UNDEFINED), label);
}

void MacroAssembler::branchTestUndefined(Condition cond, const Address& address,
                                         Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_UNDEFINED), label);
}

void MacroAssembler::branchTestUndefined(Condition cond,
                                         const BaseIndex& address,
                                         Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_UNDEFINED), label);
}

void MacroAssembler::branchTestInt32(Condition cond, Register tag,
                                     Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_INT32), cond);
  ma_b(c, label);
}

void MacroAssembler::branchTestInt32(Condition cond, const ValueOperand& value,
                                     Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestTag(cond, scratch, ImmTag(JSVAL_TAG_INT32), label);
}

void MacroAssembler::branchTestInt32(Condition cond, const Address& address,
                                     Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_INT32), label);
}

void MacroAssembler::branchTestInt32(Condition cond, const BaseIndex& address,
                                     Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_INT32), label);
}

void MacroAssembler::branchTestInt32Truthy(bool b, const ValueOperand& value,
                                           Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  unboxInt32(value, scratch);
  as_cmpwi(scratch, 0);
  ma_b(b ? NotEqual : Equal, label);
}

void MacroAssembler::branchTestDouble(Condition cond, Register tag,
                                      Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition actual = (cond == Equal) ? BelowOrEqual : Above;
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_MAX_DOUBLE), actual);
  ma_b(c, label);
}

void MacroAssembler::branchTestDouble(Condition cond, const ValueOperand& value,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestDouble(cond, scratch, label);
}

void MacroAssembler::branchTestDouble(Condition cond, const Address& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestDouble(cond, tag, label);
}

void MacroAssembler::branchTestDouble(Condition cond, const BaseIndex& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestDouble(cond, tag, label);
}

void MacroAssembler::branchTestDoubleTruthy(bool b, FloatRegister value,
                                            Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  xs_li(scratch, 0);
  as_mtvsrd(ScratchDoubleReg, scratch);
  as_fcmpu(value, ScratchDoubleReg);
  DoubleCondition cond = b ? DoubleNotEqual : DoubleEqualOrUnordered;
  ma_b(cond, label);
}

void MacroAssembler::branchTestNumber(Condition cond, Register tag,
                                      Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition actual = (cond == Equal) ? BelowOrEqual : Above;
  Condition c = ma_cmp(tag, Imm32(JS::detail::ValueUpperInclNumberTag), actual);
  ma_b(c, label);
}

void MacroAssembler::branchTestNumber(Condition cond, const ValueOperand& value,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestNumber(cond, scratch, label);
}

void MacroAssembler::branchTestBoolean(Condition cond, Register tag,
                                       Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_BOOLEAN), cond);
  ma_b(c, label);
}

void MacroAssembler::branchTestBoolean(Condition cond,
                                       const ValueOperand& value,
                                       Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestTag(cond, scratch, ImmTag(JSVAL_TAG_BOOLEAN), label);
}

void MacroAssembler::branchTestBoolean(Condition cond, const Address& address,
                                       Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_BOOLEAN), label);
}

void MacroAssembler::branchTestBoolean(Condition cond, const BaseIndex& address,
                                       Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_BOOLEAN), label);
}

void MacroAssembler::branchTestBooleanTruthy(bool b, const ValueOperand& value,
                                             Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  unboxBoolean(value, scratch);
  as_cmpwi(scratch, 0);
  ma_b(b ? NotEqual : Equal, label);
}

void MacroAssembler::branchTestString(Condition cond, Register tag,
                                      Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_STRING), cond);
  ma_b(c, label);
}

void MacroAssembler::branchTestString(Condition cond, const ValueOperand& value,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestTag(cond, scratch, ImmTag(JSVAL_TAG_STRING), label);
}

void MacroAssembler::branchTestString(Condition cond, const Address& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_STRING), label);
}

void MacroAssembler::branchTestString(Condition cond, const BaseIndex& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_STRING), label);
}

void MacroAssembler::branchTestStringTruthy(bool b, const ValueOperand& value,
                                            Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  unboxString(value, scratch);
  load32(Address(scratch, JSString::offsetOfLength()), scratch);
  as_cmpwi(scratch, 0);
  ma_b(b ? NotEqual : Equal, label);
}

void MacroAssembler::branchTestSymbol(Condition cond, Register tag,
                                      Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_SYMBOL), cond);
  ma_b(c, label);
}

void MacroAssembler::branchTestSymbol(Condition cond, const ValueOperand& value,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestTag(cond, scratch, ImmTag(JSVAL_TAG_SYMBOL), label);
}

void MacroAssembler::branchTestSymbol(Condition cond, const BaseIndex& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_SYMBOL), label);
}

void MacroAssembler::branchTestSymbol(Condition cond, const Address& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_SYMBOL), label);
}

void MacroAssembler::branchTestBigInt(Condition cond, Register tag,
                                      Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_BIGINT), cond);
  ma_b(c, label);
}

void MacroAssembler::branchTestBigInt(Condition cond, const ValueOperand& value,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestTag(cond, scratch, ImmTag(JSVAL_TAG_BIGINT), label);
}

void MacroAssembler::branchTestBigInt(Condition cond, const Address& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_BIGINT), label);
}

void MacroAssembler::branchTestBigInt(Condition cond, const BaseIndex& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_BIGINT), label);
}

void MacroAssembler::branchTestBigIntTruthy(bool b, const ValueOperand& value,
                                            Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  unboxBigInt(value, scratch);
  load32(Address(scratch, BigInt::offsetOfDigitLength()), scratch);
  as_cmpwi(scratch, 0);
  ma_b(b ? NotEqual : Equal, label);
}

void MacroAssembler::branchTestNull(Condition cond, Register tag,
                                    Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_NULL), cond);
  ma_b(c, label);
}

void MacroAssembler::branchTestNull(Condition cond, const ValueOperand& value,
                                    Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestTag(cond, scratch, ImmTag(JSVAL_TAG_NULL), label);
}

void MacroAssembler::branchTestNull(Condition cond, const Address& address,
                                    Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_NULL), label);
}

void MacroAssembler::branchTestNull(Condition cond, const BaseIndex& address,
                                    Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_NULL), label);
}

void MacroAssembler::branchTestObject(Condition cond, Register tag,
                                      Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_OBJECT), cond);
  ma_b(c, label);
}

void MacroAssembler::branchTestObject(Condition cond, const ValueOperand& value,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestTag(cond, scratch, ImmTag(JSVAL_TAG_OBJECT), label);
}

void MacroAssembler::branchTestObject(Condition cond, const Address& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_OBJECT), label);
}

void MacroAssembler::branchTestObject(Condition cond, const BaseIndex& address,
                                      Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_OBJECT), label);
}

void MacroAssembler::branchTestPrimitive(Condition cond,
                                         const ValueOperand& value,
                                         Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestPrimitive(cond, scratch, label);
}

void MacroAssembler::branchTestGCThing(Condition cond, const Address& address,
                                       Label* label) {
  branchTestGCThingImpl(cond, address, label);
}

void MacroAssembler::branchTestGCThing(Condition cond, const BaseIndex& address,
                                       Label* label) {
  branchTestGCThingImpl(cond, address, label);
}

void MacroAssembler::branchTestGCThing(Condition cond,
                                       const ValueOperand& address,
                                       Label* label) {
  branchTestGCThingImpl(cond, address, label);
}

template <typename T>
void MacroAssembler::branchTestGCThingImpl(Condition cond, const T& address,
                                           Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  Condition actual = (cond == Equal) ? AboveOrEqual : Below;
  Condition c =
      ma_cmp(tag, Imm32(JS::detail::ValueLowerInclGCThingTag), actual);
  ma_b(c, label);
}

void MacroAssembler::branchTestPrimitive(Condition cond, Register tag,
                                         Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition actual = (cond == Equal) ? Below : AboveOrEqual;
  Condition c =
      ma_cmp(tag, Imm32(JS::detail::ValueUpperExclPrimitiveTag), actual);
  ma_b(c, label);
}

void MacroAssembler::branchTestMagic(Condition cond, Register tag,
                                     Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_MAGIC), cond);
  ma_b(c, label);
}

void MacroAssembler::branchTestMagic(Condition cond, const Address& address,
                                     Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_MAGIC), label);
}

void MacroAssembler::branchTestMagic(Condition cond, const BaseIndex& address,
                                     Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(address, scratch);
  branchTestTag(cond, tag, ImmTag(JSVAL_TAG_MAGIC), label);
}

void MacroAssembler::branchTestMagic(Condition cond, const ValueOperand& value,
                                     Label* label) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(value, scratch);
  branchTestTag(cond, scratch, ImmTag(JSVAL_TAG_MAGIC), label);
}

void MacroAssembler::branchTestMagic(Condition cond, const Address& valaddr,
                                     JSWhyMagic why, Label* label) {
  uint64_t magic = MagicValue(why).asRawBits();
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(valaddr, scratch);
  Condition c = ma_cmp(scratch, ImmWord(magic), cond);
  ma_b(c, label);
}

template <typename T>
void MacroAssembler::branchTestValue(Condition cond, const T& lhs,
                                     const ValueOperand& rhs, Label* label) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs.valueReg(), cond);
  ma_b(c, label);
}

// ===============================================================
// Test-set functions

template <typename T>
void MacroAssembler::testNumberSet(Condition cond, const T& src,
                                   Register dest) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(src, scratch);
  Condition actual = (cond == Equal) ? BelowOrEqual : Above;
  Condition c = ma_cmp(tag, Imm32(JS::detail::ValueUpperInclNumberTag), actual);
  ma_cmp_set(dest, c);
}

template <typename T>
void MacroAssembler::testBooleanSet(Condition cond, const T& src,
                                    Register dest) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(src, scratch);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_BOOLEAN), cond);
  ma_cmp_set(dest, c);
}

template <typename T>
void MacroAssembler::testStringSet(Condition cond, const T& src,
                                   Register dest) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(src, scratch);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_STRING), cond);
  ma_cmp_set(dest, c);
}

template <typename T>
void MacroAssembler::testSymbolSet(Condition cond, const T& src,
                                   Register dest) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(src, scratch);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_SYMBOL), cond);
  ma_cmp_set(dest, c);
}

template <typename T>
void MacroAssembler::testBigIntSet(Condition cond, const T& src,
                                   Register dest) {
  MOZ_ASSERT(cond == Equal || cond == NotEqual);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  Register tag = extractTag(src, scratch);
  Condition c = ma_cmp(tag, ImmTag(JSVAL_TAG_BIGINT), cond);
  ma_cmp_set(dest, c);
}

// ===============================================================
// Computed address / conditional move / conditional load

void MacroAssembler::branchToComputedAddress(const BaseIndex& addr) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(addr, scratch);
  branch(scratch);
}

void MacroAssembler::cmp32Move32(Condition cond, Register lhs, Imm32 rhs,
                                 Register src, Register dest) {
  Condition c = ma_cmp(lhs, rhs, cond, true);
  ma_cmp_move(dest, src, c);
}

void MacroAssembler::cmp32Move32(Condition cond, Register lhs, Register rhs,
                                 Register src, Register dest) {
  Condition c = ma_cmp(lhs, rhs, cond, true);
  ma_cmp_move(dest, src, c);
}

void MacroAssembler::cmp32Move32(Condition cond, Register lhs,
                                 const Address& rhs, Register src,
                                 Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(rhs, scratch);
  Condition c = ma_cmp(lhs, scratch, cond, true);
  ma_cmp_move(dest, src, c);
}

void MacroAssembler::cmp32MovePtr(Condition cond, Register lhs, Imm32 rhs,
                                  Register src, Register dest) {
  Condition c = ma_cmp(lhs, rhs, cond, true);
  ma_cmp_move(dest, src, c);
}

void MacroAssembler::cmpPtrMovePtr(Condition cond, Register lhs, Imm32 rhs,
                                   Register src, Register dest) {
  Condition c = ma_cmp(lhs, ImmWord(int64_t(rhs.value)), cond);
  ma_cmp_move(dest, src, c);
}

void MacroAssembler::cmpPtrMovePtr(Condition cond, Register lhs, Register rhs,
                                   Register src, Register dest) {
  Condition c = ma_cmp(lhs, rhs, cond);
  ma_cmp_move(dest, src, c);
}

void MacroAssembler::cmpPtrMovePtr(Condition cond, Register lhs,
                                   const Address& rhs, Register src,
                                   Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(rhs, scratch);
  Condition c = ma_cmp(lhs, scratch, cond);
  ma_cmp_move(dest, src, c);
}

void MacroAssembler::cmp32Load32(Condition cond, Register lhs,
                                 const Address& rhs, const Address& src,
                                 Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(rhs, scratch);
  Condition c = ma_cmp(lhs, scratch, cond, true);
  // Conditional load: load into scratch, then isel.
  load32(src, scratch);
  ma_cmp_move(dest, scratch, c);
}

void MacroAssembler::cmp32Load32(Condition cond, Register lhs, Register rhs,
                                 const Address& src, Register dest) {
  Condition c = ma_cmp(lhs, rhs, cond, true);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(src, scratch);
  ma_cmp_move(dest, scratch, c);
}

void MacroAssembler::cmp32Load32(Condition cond, Register lhs, Imm32 rhs,
                                 const Address& src, Register dest) {
  Condition c = ma_cmp(lhs, rhs, cond, true);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(src, scratch);
  ma_cmp_move(dest, scratch, c);
}

void MacroAssembler::cmp32LoadPtr(Condition cond, const Address& lhs, Imm32 rhs,
                                  const Address& src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(lhs, scratch);
  Condition c = ma_cmp(scratch, rhs, cond, true);
  loadPtr(src, scratch);
  ma_cmp_move(dest, scratch, c);
}

void MacroAssembler::test32LoadPtr(Condition cond, const Address& addr,
                                   Imm32 mask, const Address& src,
                                   Register dest) {
  MOZ_ASSERT(cond == Zero || cond == NonZero);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(addr, scratch);
  if (is_uintN(mask.value, 16)) {
    as_andi_rc(scratch, scratch, mask.value);
  } else {
    // Use a nested scope so scratch2 is released before loadPtr below.
    UseScratchRegisterScope temps2(asMasm());
    Register scratch2 = temps2.Acquire();
    move32(mask, scratch2);
    as_and_(scratch, scratch, scratch2);
  }
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  loadPtr(src, scratch);
  ma_cmp_move(dest, scratch, base);
}

void MacroAssembler::test32MovePtr(Condition cond, Register operand, Imm32 mask,
                                   Register src, Register dest) {
  MOZ_ASSERT(cond == Zero || cond == NonZero);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  if (is_uintN(mask.value, 16)) {
    as_andi_rc(scratch, operand, mask.value);
  } else {
    move32(mask, scratch);
    as_and_(scratch, operand, scratch);
  }
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_cmp_move(dest, src, base);
}

void MacroAssembler::test32MovePtr(Condition cond, const Address& addr,
                                   Imm32 mask, Register src, Register dest) {
  MOZ_ASSERT(cond == Zero || cond == NonZero);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(addr, scratch);
  if (is_uintN(mask.value, 16)) {
    as_andi_rc(scratch, scratch, mask.value);
  } else {
    Register scratch2 = temps.Acquire();
    move32(mask, scratch2);
    as_and_(scratch, scratch, scratch2);
  }
  as_cmpdi(scratch, 0);
  Condition base = static_cast<Condition>(cond & ~Assembler::ConditionZero);
  ma_cmp_move(dest, src, base);
}

// ===============================================================
// Spectre mitigations

void MacroAssembler::spectreMovePtr(Condition cond, Register src,
                                    Register dest) {
  // Assumes compare already issued.
  Condition base = static_cast<Condition>(
      cond & ~(Assembler::ConditionUnsigned | Assembler::ConditionZero));
  ma_cmp_move(dest, src, base);
}

void MacroAssembler::spectreZeroRegister(Condition cond, Register scratch,
                                         Register dest) {
  // Assumes compare already issued. Zero dest if condition is true.
  Condition origBase = static_cast<Condition>(
      cond & ~(Assembler::ConditionUnsigned | Assembler::ConditionZero));
  // If original condition is true, we want dest=0.
  // isel: if condition true, select zero; else keep dest.
  xs_li(scratch, 0);
  ma_cmp_move(dest, scratch, origBase);
}

void MacroAssembler::spectreBoundsCheck32(Register index, Register length,
                                          Register maybeScratch,
                                          Label* failure) {
  Condition c = ma_cmp(index, length, Below, true);
  if (failure) {
    ma_b(InvertCondition(c), failure);
  }
  if (maybeScratch != InvalidReg) {
    xs_li(maybeScratch, 0);
    ma_cmp_move(index, maybeScratch, InvertCondition(c));
  }
}

void MacroAssembler::spectreBoundsCheck32(Register index, const Address& length,
                                          Register maybeScratch,
                                          Label* failure) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(length, scratch);
  spectreBoundsCheck32(index, scratch, maybeScratch, failure);
}

void MacroAssembler::spectreBoundsCheckPtr(Register index, Register length,
                                           Register maybeScratch,
                                           Label* failure) {
  Condition c = ma_cmp(index, length, Below);
  if (failure) {
    ma_b(InvertCondition(c), failure);
  }
  if (maybeScratch != InvalidReg) {
    xs_li(maybeScratch, 0);
    ma_cmp_move(index, maybeScratch, InvertCondition(c));
  }
}

void MacroAssembler::spectreBoundsCheckPtr(Register index,
                                           const Address& length,
                                           Register maybeScratch,
                                           Label* failure) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  loadPtr(length, scratch);
  spectreBoundsCheckPtr(index, scratch, maybeScratch, failure);
}

// ===============================================================
// Memory access primitives

FaultingCodeOffset MacroAssembler::storeFloat32(FloatRegister src,
                                                const Address& addr) {
  MOZ_ASSERT(addr.base != r0);
  if (is_intN(addr.offset, 16)) {
    return FaultingCodeOffset(as_stfs(src, addr.base, addr.offset).getOffset());
  }
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord(addr.offset), scratch);
  return FaultingCodeOffset(as_stfsx(src, addr.base, scratch).getOffset());
}

FaultingCodeOffset MacroAssembler::storeFloat32(FloatRegister src,
                                                const BaseIndex& addr) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  computeEffectiveAddress(addr, scratch);
  return FaultingCodeOffset(as_stfs(src, scratch, 0).getOffset());
}

FaultingCodeOffset MacroAssembler::storeDouble(FloatRegister src,
                                               const Address& addr) {
  MOZ_ASSERT(addr.base != r0);
  if (is_intN(addr.offset, 16)) {
    return FaultingCodeOffset(as_stfd(src, addr.base, addr.offset).getOffset());
  }
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord(addr.offset), scratch);
  return FaultingCodeOffset(as_stfdx(src, addr.base, scratch).getOffset());
}

FaultingCodeOffset MacroAssembler::storeDouble(FloatRegister src,
                                               const BaseIndex& addr) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  computeEffectiveAddress(addr, scratch);
  return FaultingCodeOffset(as_stfd(src, scratch, 0).getOffset());
}

FaultingCodeOffset MacroAssembler::storeFloat16(FloatRegister src,
                                                const Address& dest, Register) {
  MOZ_CRASH("PPC64: float16 not supported");
}

FaultingCodeOffset MacroAssembler::storeFloat16(FloatRegister src,
                                                const BaseIndex& dest,
                                                Register) {
  MOZ_CRASH("PPC64: float16 not supported");
}

void MacroAssembler::memoryBarrier(MemoryBarrier barrier) {
  if (barrier.isNone()) {
    return;
  }
  if (barrier.hasStoreLoad() || barrier.hasSync()) {
    as_sync();
  } else {
    as_lwsync();
  }
}

// ===============================================================
// Clamping functions

void MacroAssembler::clampIntToUint8(Register reg) {
  // Clamp to [0, 255].
  Label done;
  as_cmpwi(reg, 255);
  ma_b(LessThanOrEqual, &done);
  move32(Imm32(255), reg);
  bind(&done);
  Label positive;
  as_cmpwi(reg, 0);
  ma_b(GreaterThanOrEqual, &positive);
  move32(Imm32(0), reg);
  bind(&positive);
}

// ===============================================================
// Unboxing

void MacroAssembler::fallibleUnboxPtr(const ValueOperand& src, Register dest,
                                      JSValueType type, Label* fail) {
  MOZ_ASSERT(type == JSVAL_TYPE_OBJECT || type == JSVAL_TYPE_STRING ||
             type == JSVAL_TYPE_SYMBOL || type == JSVAL_TYPE_BIGINT);
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  splitTag(src, scratch);
  Condition c = ma_cmp(scratch, ImmTag(JSVAL_TYPE_TO_TAG(type)), NotEqual);
  ma_b(c, fail);
  unboxNonDouble(src, dest, type);
}

void MacroAssembler::fallibleUnboxPtr(const Address& src, Register dest,
                                      JSValueType type, Label* fail) {
  loadValue(src, ValueOperand(dest));
  fallibleUnboxPtr(ValueOperand(dest), dest, type, fail);
}

void MacroAssembler::fallibleUnboxPtr(const BaseIndex& src, Register dest,
                                      JSValueType type, Label* fail) {
  loadValue(src, ValueOperand(dest));
  fallibleUnboxPtr(ValueOperand(dest), dest, type, fail);
}

void MacroAssembler::wasmAddSubI128HI64(Register lhsLo, Register lhsHi,
                                        Register rhsLo, Register rhsHi,
                                        Register output, bool isAdd) {
  MOZ_RELEASE_ASSERT(output != lhsLo && output != lhsHi && output != rhsLo &&
                     output != rhsHi);
  if (isAdd) {
    // addc sets CA (carry), adde uses it.
    as_addc(output, lhsLo, rhsLo);  // output = lhsLo + rhsLo, CA = carry
    as_adde(output, lhsHi, rhsHi);  // output = lhsHi + rhsHi + CA
  } else {
    // subfc: rd = rb - ra, sets CA (borrow complement).
    // subfe: rd = rb + ~ra + CA.
    as_subfc(output, rhsLo, lhsLo);  // output = lhsLo - rhsLo, CA = ~borrow
    as_subfe(output, rhsHi, lhsHi);  // output = lhsHi - rhsHi - borrow
  }
}

void MacroAssembler::wasmMulI64WideHI64(Register lhs, Register rhs,
                                        Register output, bool isSigned) {
  if (isSigned) {
    as_mulhd(output, lhs, rhs);
  } else {
    as_mulhdu(output, lhs, rhs);
  }
}

//}}} check_macroassembler_style

void MacroAssemblerPPC64Compat::incrementInt32Value(const Address& addr) {
  asMasm().add32(Imm32(1), addr);
}

void MacroAssemblerPPC64Compat::retn(Imm32 n) {
  // Load return address from [SP,0] first, then adjust SP, then return.
  // Must load RA before adjusting SP (like loong64), since the RA is at
  // the current top of stack, not at SP+n.
  UseScratchRegisterScope temps(*this);
  Register scratch = temps.Acquire();
  as_ld(scratch, StackPointer, 0);
  if (n.value != 0) {
    asMasm().addPtr(Imm32(n.value), StackPointer);
  }
  xs_mtlr(scratch);
  as_blr();
}

// ===============================================================
// Template specializations (outside check_macroassembler_style)

template <>
inline void MacroAssembler::cmpPtrSet(Assembler::Condition cond, Address lhs,
                                      ImmPtr rhs, Register dest) {
  UseScratchRegisterScope temps(*this);
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Assembler::Condition c = ma_cmp(scratch, rhs, cond);
  ma_cmp_set(dest, c);
}

template <>
inline void MacroAssembler::cmpPtrSet(Assembler::Condition cond, Register lhs,
                                      Address rhs, Register dest) {
  UseScratchRegisterScope temps(*this);
  Register scratch = temps.Acquire();
  loadPtr(rhs, scratch);
  Assembler::Condition c = ma_cmp(lhs, scratch, cond);
  ma_cmp_set(dest, c);
}

template <>
inline void MacroAssembler::cmpPtrSet(Assembler::Condition cond, Address lhs,
                                      Register rhs, Register dest) {
  UseScratchRegisterScope temps(*this);
  Register scratch = temps.Acquire();
  loadPtr(lhs, scratch);
  Assembler::Condition c = ma_cmp(scratch, rhs, cond);
  ma_cmp_set(dest, c);
}

template <>
inline void MacroAssembler::cmp32Set(Assembler::Condition cond, Register lhs,
                                     Address rhs, Register dest) {
  UseScratchRegisterScope temps(*this);
  Register scratch = temps.Acquire();
  load32(rhs, scratch);
  Assembler::Condition c = ma_cmp(lhs, scratch, cond, true);
  ma_cmp_set(dest, c);
}

template <>
inline void MacroAssembler::cmp32Set(Assembler::Condition cond, Address lhs,
                                     Register rhs, Register dest) {
  UseScratchRegisterScope temps(*this);
  Register scratch = temps.Acquire();
  load32(lhs, scratch);
  Assembler::Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_cmp_set(dest, c);
}

template <>
inline void MacroAssembler::cmp32Set(Assembler::Condition cond, Address lhs,
                                     Imm32 rhs, Register dest) {
  UseScratchRegisterScope temps(*this);
  Register scratch = temps.Acquire();
  load32(lhs, scratch);
  Assembler::Condition c = ma_cmp(scratch, rhs, cond, true);
  ma_cmp_set(dest, c);
}

//{{{ check_macroassembler_style
// ===============================================================
// SIMD load/store (128-bit)

FaultingCodeOffset MacroAssembler::loadUnalignedSimd128(const Address& src,
                                                        FloatRegister dest) {
  UseScratchRegisterScope temps(asMasm());
  if (HasPOWER9()) {
    // POWER9: lxvx (X-form, indexed) loads 128 bits in correct LE order.
    Register scratch = temps.Acquire();
    if (src.offset == 0) {
      // RA=0 means "use 0 as base" in indexed forms, so use r0 encoding.
      return FaultingCodeOffset(
          as_lxvx(dest, r0, src.base).getOffset());
    }
    movePtr(ImmWord(src.offset), scratch);
    return FaultingCodeOffset(
        as_lxvx(dest, src.base, scratch).getOffset());
  }
  // POWER8: lxvd2x loads with doubleword swap on LE. Fix with xxpermdi.
  Register scratch = temps.Acquire();
  FaultingCodeOffset fco;
  if (src.offset == 0) {
    fco = FaultingCodeOffset(
        as_lxvd2x(dest, r0, src.base).getOffset());
  } else {
    movePtr(ImmWord(src.offset), scratch);
    fco = FaultingCodeOffset(
        as_lxvd2x(dest, src.base, scratch).getOffset());
  }
  as_xxpermdi(dest, dest, dest, 2);
  return fco;
}

FaultingCodeOffset MacroAssembler::loadUnalignedSimd128(const BaseIndex& src,
                                                        FloatRegister dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  computeScaledAddress(src, scratch);
  if (src.offset != 0) {
    Register scratch2 = temps.Acquire();
    movePtr(ImmWord(src.offset), scratch2);
    as_add(scratch, scratch, scratch2);
  }
  if (HasPOWER9()) {
    return FaultingCodeOffset(
        as_lxvx(dest, r0, scratch).getOffset());
  }
  FaultingCodeOffset fco(as_lxvd2x(dest, r0, scratch).getOffset());
  as_xxpermdi(dest, dest, dest, 2);
  return fco;
}

FaultingCodeOffset MacroAssembler::storeUnalignedSimd128(
    FloatRegister src, const Address& dest) {
  UseScratchRegisterScope temps(asMasm());
  if (HasPOWER9()) {
    Register scratch = temps.Acquire();
    if (dest.offset == 0) {
      return FaultingCodeOffset(
          as_stxvx(src, r0, dest.base).getOffset());
    }
    movePtr(ImmWord(dest.offset), scratch);
    return FaultingCodeOffset(
        as_stxvx(src, dest.base, scratch).getOffset());
  }
  // POWER8: stxvd2x stores with doubleword swap on LE.
  // Swap before store, then swap back to restore the register.
  ScratchSimd128Scope scratch128(*this);
  as_xxpermdi(scratch128, src, src, 2);
  Register scratch = temps.Acquire();
  FaultingCodeOffset fco;
  if (dest.offset == 0) {
    fco = FaultingCodeOffset(
        as_stxvd2x(scratch128, r0, dest.base).getOffset());
  } else {
    movePtr(ImmWord(dest.offset), scratch);
    fco = FaultingCodeOffset(
        as_stxvd2x(scratch128, dest.base, scratch).getOffset());
  }
  return fco;
}

FaultingCodeOffset MacroAssembler::storeUnalignedSimd128(
    FloatRegister src, const BaseIndex& dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  computeScaledAddress(dest, scratch);
  if (dest.offset != 0) {
    Register scratch2 = temps.Acquire();
    movePtr(ImmWord(dest.offset), scratch2);
    as_add(scratch, scratch, scratch2);
  }
  if (HasPOWER9()) {
    return FaultingCodeOffset(
        as_stxvx(src, r0, scratch).getOffset());
  }
  ScratchSimd128Scope scratch128(*this);
  as_xxpermdi(scratch128, src, src, 2);
  return FaultingCodeOffset(
      as_stxvd2x(scratch128, r0, scratch).getOffset());
}

// ===============================================================
// SIMD operations

// VMX instructions can only operate on VR0-31 (VSR32-63), but our
// FloatRegisters are FPR0-31 (VSR0-31). This helper copies operands
// from FPR space to temporary VR registers, executes a VMX binary op,
// and copies the result back.
// We use VR0 (VSR32) and VR1 (VSR33) as temps — both are volatile.
typedef void (*VmxBinaryFn)(Assembler&, uint8_t, uint8_t, uint8_t);

static void EmitVmxBinary(MacroAssembler& masm, VmxBinaryFn vmxOp,
                          FloatRegister lhs, FloatRegister rhs,
                          FloatRegister dest) {
  // Copy FPR operands to VR space (VSR32, VSR33).
  const uint8_t VR0 = 32;
  const uint8_t VR1 = 33;
  masm.as_xxlor_vsr(VR0, lhs.encoding(), lhs.encoding());
  masm.as_xxlor_vsr(VR1, rhs.encoding(), rhs.encoding());
  // Execute VMX operation on VR0, VR1 → VR0.
  vmxOp(static_cast<Assembler&>(masm), 0, 0, 1);
  // Copy result back from VR0 to dest FPR.
  masm.as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

// Macro for defining VMX binary wrappers.
#define VMX_BINARY_WRAPPER(vmxInst)                            \
  [](Assembler& a, uint8_t vrt, uint8_t vra, uint8_t vrb) {   \
    a.as_##vmxInst(vrt, vra, vrb);                             \
  }

// Inline emit of `vmxOp(VR0, lhsVR, rhsVR)` followed by an xxlnor on
// VR0 in place, then stage out to dest. Used by the negated branches
// of EmitVmxCompare to fold the bitwiseNot into VR space before the
// final stage-out, saving one instruction per call vs the
// EmitVmxBinary + bitwiseNotSimd128(dest, dest) pattern (which would
// stage VR0 → dest, then run xxlnor on dest).
template <typename VmxBinaryFnT>
static void EmitVmxBinaryNot(MacroAssembler& masm, VmxBinaryFnT vmxOp,
                             FloatRegister lhs, FloatRegister rhs,
                             FloatRegister dest) {
  const uint8_t VR0 = 32;
  const uint8_t VR1 = 33;
  masm.as_xxlor_vsr(VR0, lhs.encoding(), lhs.encoding());
  masm.as_xxlor_vsr(VR1, rhs.encoding(), rhs.encoding());
  vmxOp(static_cast<Assembler&>(masm), 0, 0, 1);
  masm.as_xxlnor_vsr(VR0, VR0, VR0);
  masm.as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

// Integer SIMD compare helper. VMX compare instructions produce all-ones
// for true, all-zeros for false per element.
// Available VMX compares: vcmpequ* (eq), vcmpgts* (signed gt), vcmpgtu* (unsigned gt).
// Other conditions derived by swapping operands or complementing.
template <typename EqFn, typename GtsFn, typename GtuFn>
static void EmitVmxCompare(MacroAssembler& masm, Assembler::Condition cond,
                           FloatRegister lhs, FloatRegister rhs,
                           FloatRegister dest,
                           EqFn eqFn, GtsFn gtsFn, GtuFn gtuFn) {
  switch (cond) {
    case Assembler::Equal:
      EmitVmxBinary(masm, eqFn, lhs, rhs, dest);
      break;
    case Assembler::NotEqual:
      EmitVmxBinaryNot(masm, eqFn, lhs, rhs, dest);
      break;
    case Assembler::GreaterThan:
      EmitVmxBinary(masm, gtsFn, lhs, rhs, dest);
      break;
    case Assembler::GreaterThanOrEqual:
      // !(rhs > lhs)
      EmitVmxBinaryNot(masm, gtsFn, rhs, lhs, dest);
      break;
    case Assembler::LessThan:
      // rhs > lhs (swap)
      EmitVmxBinary(masm, gtsFn, rhs, lhs, dest);
      break;
    case Assembler::LessThanOrEqual:
      // !(lhs > rhs)
      EmitVmxBinaryNot(masm, gtsFn, lhs, rhs, dest);
      break;
    case Assembler::Above:
      EmitVmxBinary(masm, gtuFn, lhs, rhs, dest);
      break;
    case Assembler::AboveOrEqual:
      EmitVmxBinaryNot(masm, gtuFn, rhs, lhs, dest);
      break;
    case Assembler::Below:
      EmitVmxBinary(masm, gtuFn, rhs, lhs, dest);
      break;
    case Assembler::BelowOrEqual:
      EmitVmxBinaryNot(masm, gtuFn, lhs, rhs, dest);
      break;
    default:
      MOZ_CRASH("Unexpected SIMD integer condition");
  }
}


// Ternary VMX wrapper (for VA-form instructions like vmladduhm).
// Uses VR0-VR2 (VSR32-34) as temps.
typedef void (*VmxTernaryFn)(Assembler&, uint8_t, uint8_t, uint8_t, uint8_t);

static void EmitVmxTernary(MacroAssembler& masm, VmxTernaryFn vmxOp,
                           FloatRegister a, FloatRegister b,
                           FloatRegister c, FloatRegister dest) {
  const uint8_t VR0 = 32, VR1 = 33, VR2 = 34;
  masm.as_xxlor_vsr(VR0, a.encoding(), a.encoding());
  masm.as_xxlor_vsr(VR1, b.encoding(), b.encoding());
  masm.as_xxlor_vsr(VR2, c.encoding(), c.encoding());
  vmxOp(static_cast<Assembler&>(masm), 0, 0, 1, 2);
  masm.as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

// Unary VMX wrapper: copies input to VR0, runs op(VR0, VR0), copies back.
typedef void (*VmxUnaryFn)(Assembler&, uint8_t, uint8_t);

static void EmitVmxUnary(MacroAssembler& masm, VmxUnaryFn vmxOp,
                         FloatRegister src, FloatRegister dest) {
  const uint8_t VR0 = 32;
  masm.as_xxlor_vsr(VR0, src.encoding(), src.encoding());
  vmxOp(static_cast<Assembler&>(masm), 0, 0);
  masm.as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

// Helper: create a zero SIMD register using xxlxor.
static void ZeroSimd128(MacroAssembler& masm, FloatRegister dest) {
  masm.as_xxlxor(dest, dest, dest);
}

void MacroAssembler::moveSimd128(FloatRegister src, FloatRegister dest) {
  if (src != dest) {
    as_xxlor(dest, src, src);
  }
}

void MacroAssembler::loadConstantSimd128(const SimdConstant& v,
                                         FloatRegister dest) {
  // Load 128-bit constant from inline constant pool.
  // Clobbers SecondScratchReg (r12).
  loadFromPoolSimd128(dest, v);
}

// PPC64 LE lane mapping:
// Wasm lane K = memory byte K = register byte (15-K).
// mfvsrd extracts register bits[0:63] = BE dword 0 = Wasm lanes 8-15 (bytes).
// For VMX byte ops, BE byte index = 15 - wasm_lane.
// For VMX halfword ops, BE halfword index = 7 - wasm_halfword.
// For VSX word ops (xxspltw), BE word index = 3 - wasm_word.
// For doubleword ops, BE dword index = 1 - wasm_dword.

void MacroAssembler::splatX16(Register src, FloatRegister dest) {
  // Replicate low byte to all 32 bits, then splatX4.
  // Uses 1 GPR temp + clobbers src. Callers must not need src after.
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  as_rldicl(tmp, src, 0, 56);       // tmp = src & 0xFF
  x_slwi(src, tmp, 8);              // src = byte << 8
  as_or_(tmp, tmp, src);            // tmp = byte | (byte << 8)
  x_slwi(src, tmp, 16);             // src = hword << 16
  as_or_(tmp, tmp, src);            // tmp = byte|byte|byte|byte
  splatX4(tmp, dest);
}

void MacroAssembler::splatX8(Register src, FloatRegister dest) {
  // Replicate low 16 bits of src to all halfwords. Uses 1 GPR temp.
  // CRITICAL: must mask src to 16 bits before OR — negative i32 values
  // have upper bits set which corrupts the halfword splat.
  // Verified empirically: without masking, shr_u16x8(-15) gives wrong results.
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  as_rldicl(tmp, src, 0, 48);       // tmp = src & 0xFFFF (clean)
  x_slwi(src, tmp, 16);             // src = (src & 0xFFFF) << 16 (clobbers src)
  as_or_(tmp, tmp, src);            // tmp = hw | (hw << 16) = replicated word
  splatX4(tmp, dest);
}

void MacroAssembler::splatX4(Register src, FloatRegister dest) {
  if (HasPOWER9()) {
    as_mtvsrws(dest, src);
  } else {
    as_mtvsrd(dest, src);
    as_xxspltw(dest, dest, 1);
  }
}

void MacroAssembler::splatX4(FloatRegister src, FloatRegister dest) {
  // src holds a float in scalar position (register bits[0:31] as SP, or
  // bits[0:63] as DP). The float32 value is in register word element 0 (BE)
  // after xscvdpspn, which is BE word 0 = xxspltw UIM=0.
  // But typically src is a double-precision FPR holding a float value.
  // We need to convert to single and place in word 0, then splat.
  as_xscvdpspn(dest, src);
  as_xxspltw(dest, dest, 0);
}

void MacroAssembler::splatX2(FloatRegister src, FloatRegister dest) {
  // Splat scalar double to both doubleword lanes.
  // Scalar value is in register bits[0:63] (BE dword 0).
  // xxpermdi dm=0: dest = [src.dw0, src.dw0]
  as_xxpermdi(dest, src, src, 0);
}


// Helpers: splat Imm32 into SIMD register at various element widths.
// VMX shift instructions read the shift count from EACH element independently,
// so the count must be replicated to every byte/halfword/word as appropriate.
static void SplatImm8(MacroAssembler& masm, Imm32 imm, FloatRegister dest) {
  uint8_t val = uint8_t(imm.value);
  if (HasPOWER9()) {
    // Single instruction; avoids the inline-pool 3-insn dance below.
    masm.as_xxspltib(dest, val);
    return;
  }
  // POWER8: build splatted constant at compile time to avoid GPR scratch.
  int8_t bytes[16];
  for (int i = 0; i < 16; i++) bytes[i] = val;
  masm.loadConstantSimd128(SimdConstant::CreateX16(bytes), dest);
}

static void SplatImm16(MacroAssembler& masm, Imm32 imm, FloatRegister dest) {
  uint16_t val = uint16_t(imm.value);
  int16_t halfs[8];
  for (int i = 0; i < 8; i++) halfs[i] = val;
  masm.loadConstantSimd128(SimdConstant::CreateX8(halfs), dest);
}

static void SplatImm32(MacroAssembler& masm, Imm32 imm, FloatRegister dest) {
  int32_t val = imm.value;
  int32_t words[4] = {val, val, val, val};
  masm.loadConstantSimd128(SimdConstant::CreateX4(words), dest);
}

// ===============================================================
// Extract lane

static void ExtractLaneToGPR(MacroAssembler& masm, uint32_t lane,
                              FloatRegister src, Register dest,
                              unsigned laneWidthBytes,
                              unsigned laneWidthBits) {
  // Extract Wasm lane from vector register to GPR.
  // Wasm lane K → register byte offset (15 - K*laneWidthBytes).
  //
  // Strategy: use mfvsrd to get one 64-bit half of the register, then shift
  // and mask to isolate the lane.
  //
  // mfvsrd gets register bits[0:63] (BE dword 0) = Wasm lanes in the high
  // half of the register (high-numbered lanes in LE memory order).
  // For an N-bit lane at Wasm index L:
  //   If L is in the high dword (L >= 8/laneWidthBytes):
  //     use mfvsrd; lane is at GPR bit offset laneWidthBits*(L - 8/laneWidthBytes) from LSB
  //   Else (L in low dword):
  //     swap dwords, then mfvsrd; lane is at GPR bit offset laneWidthBits*L from LSB

  unsigned lanesPerDword = 8 / laneWidthBytes;

  if (lane >= lanesPerDword) {
    masm.as_mfvsrd(dest, src);
    unsigned shift = laneWidthBits * (lane - lanesPerDword);
    if (shift) {
      masm.x_srdi(dest, dest, shift);
    }
  } else {
    if (HasPOWER9()) {
      masm.as_mfvsrld(dest, src);
    } else {
      // POWER8: swap dwords to get dw1 into scalar position.
      // Avoid ScratchSimd128Scope — callers may already hold it.
      // Use xxpermdi directly on ScratchSimd128Reg (f0, non-allocatable).
      masm.as_xxpermdi(ScratchSimd128Reg, src, src, 2);
      masm.as_mfvsrd(dest, ScratchSimd128Reg);
    }
    unsigned shift = laneWidthBits * lane;
    if (shift) {
      masm.x_srdi(dest, dest, shift);
    }
  }
}

void MacroAssembler::unsignedExtractLaneInt8x16(uint32_t lane,
                                                FloatRegister src,
                                                Register dest) {
  MOZ_ASSERT(lane < 16);
  ExtractLaneToGPR(*this, lane, src, dest, 1, 8);
  as_rldicl(dest, dest, 0, 56);
}

void MacroAssembler::unsignedExtractLaneInt16x8(uint32_t lane,
                                                FloatRegister src,
                                                Register dest) {
  MOZ_ASSERT(lane < 8);
  ExtractLaneToGPR(*this, lane, src, dest, 2, 16);
  as_rldicl(dest, dest, 0, 48);
}

void MacroAssembler::extractLaneFloat32x4(uint32_t lane, FloatRegister src,
                                          FloatRegister dest) {
  MOZ_ASSERT(lane < 4);
  // BE word index = 3 - lane. xxextractuw extracts a word by BE byte offset.
  // BE byte offset of BE word W = W*4. So offset = (3-lane)*4.
  // xxextractuw puts the extracted word into bits[32:63] of dest (the low
  // word of the scalar doubleword), then xscvspdpn converts SP→DP.
  // xxspltw replicates a word into all 4 positions. The scalar SP value
  // is then at bits[0:31] where xscvspdpn expects it.
  as_xxspltw(dest, src, 3 - lane);
  as_xscvspdpn(dest, dest);
}

void MacroAssembler::extractLaneFloat64x2(uint32_t lane, FloatRegister src,
                                          FloatRegister dest) {
  MOZ_ASSERT(lane < 2);
  if (lane == 0) {
    // Lane 0 = LE low dword = BE dword 1. Need to swap to scalar position.
    as_xxpermdi(dest, src, src, 2);
  } else {
    // Lane 1 = LE high dword = BE dword 0 = scalar position.
    if (src != dest) {
      as_xxlor(dest, src, src);
    }
  }
}

// ===============================================================
// Replace lane

void MacroAssembler::replaceLaneInt8x16(unsigned lane, Register rhs,
                                        FloatRegister lhsDest) {
  MOZ_ASSERT(lane < 16);
  {
    // Extract dword, use rldimi to insert byte, write back.
    // Only needs 1 GPR scratch.
    UseScratchRegisterScope temps(asMasm());
    ScratchSimd128Scope scratch128(*this);
    Register tmp = temps.Acquire();
    unsigned dword = lane / 8;
    unsigned byteInDword = lane % 8;
    if (dword == 1) {
      as_mfvsrd(tmp, lhsDest);
    } else {
      as_xxpermdi(scratch128, lhsDest, lhsDest, 2);
      as_mfvsrd(tmp, scratch128);
    }
    // rldimi RT,RS,SH,MB: insert rotated RS bits into RT at positions MB..63-SH.
    // Insert rhs byte at bit offset 8*byteInDword from LSB:
    //   SH = 8*byteInDword, MB = 56 - 8*byteInDword
    as_rldimi(tmp, rhs, 8 * byteInDword, 56 - 8 * byteInDword);
    as_mtvsrd(scratch128, tmp);
    // mtvsrd writes scratch128.dw0 from `tmp` and leaves scratch128.dw1
    // undefined. Both xxpermdi forms below select scratch128.dw0 only:
    //   DM=0b01 → [scratch.dw0, lhsDest.dw1]
    //   DM=0b00 → [lhsDest.dw0, scratch.dw0]
    // So the undefined dw1 is never read. INVARIANT: any future change
    // to either DM literal MUST first zero scratch128.dw1 via xxlxor or
    // adopt a different staging scheme; otherwise reads of dw1 produce
    // POWER9-zero / POWER8-undefined garbage in the output.
    if (dword == 1) {
      as_xxpermdi(lhsDest, scratch128, lhsDest, 1);
    } else {
      as_xxpermdi(lhsDest, lhsDest, scratch128, 0);
    }
  }
}

void MacroAssembler::replaceLaneInt16x8(unsigned lane, Register rhs,
                                        FloatRegister lhsDest) {
  MOZ_ASSERT(lane < 8);
  {
    // Extract dword, rldimi to insert halfword, write back. Same dw1-undef
    // invariant as replaceLaneInt8x16 above.
    UseScratchRegisterScope temps(asMasm());
    ScratchSimd128Scope scratch128(*this);
    Register tmp = temps.Acquire();
    unsigned dword = lane / 4;
    unsigned hwInDword = lane % 4;
    if (dword == 1) {
      as_mfvsrd(tmp, lhsDest);
    } else {
      as_xxpermdi(scratch128, lhsDest, lhsDest, 2);
      as_mfvsrd(tmp, scratch128);
    }
    as_rldimi(tmp, rhs, 16 * hwInDword, 48 - 16 * hwInDword);
    as_mtvsrd(scratch128, tmp);
    if (dword == 1) {
      as_xxpermdi(lhsDest, scratch128, lhsDest, 1);
    } else {
      as_xxpermdi(lhsDest, lhsDest, scratch128, 0);
    }
  }
}

void MacroAssembler::replaceLaneInt32x4(unsigned lane, Register rhs,
                                        FloatRegister lhsDest) {
  MOZ_ASSERT(lane < 4);
  if (HasPOWER9()) {
    // POWER9: xxinsertw inserts word from bits[32:63] of XB at BE byte
    // offset UIM in XT. mtvsrd puts GPR into bits[0:63]; low 32 bits
    // land at bits[32:63]. BE byte offset of Wasm word lane = (3-lane)*4.
    ScratchSimd128Scope scratch(*this);
    as_mtvsrd(scratch, rhs);
    as_xxinsertw(lhsDest, scratch, (3 - lane) * 4);
    return;
  }
  // POWER8: extract dword, rldimi to insert word, write back.
  // Modeled on replaceLaneInt16x8 below.
  UseScratchRegisterScope temps(asMasm());
  ScratchSimd128Scope scratch128(*this);
  Register tmp = temps.Acquire();
  unsigned dword = lane / 2;        // 0 = lanes 0,1; 1 = lanes 2,3.
  unsigned wordInDword = lane % 2;  // 0 = low LE word; 1 = high LE word.
  if (dword == 1) {
    as_mfvsrd(tmp, lhsDest);
  } else {
    as_xxpermdi(scratch128, lhsDest, lhsDest, 2);
    as_mfvsrd(tmp, scratch128);
  }
  as_rldimi(tmp, rhs, 32 * wordInDword, 32 - 32 * wordInDword);
  as_mtvsrd(scratch128, tmp);
  if (dword == 1) {
    as_xxpermdi(lhsDest, scratch128, lhsDest, 1);
  } else {
    as_xxpermdi(lhsDest, lhsDest, scratch128, 0);
  }
}

void MacroAssembler::replaceLaneFloat32x4(unsigned lane, FloatRegister rhs,
                                          FloatRegister lhsDest) {
  MOZ_ASSERT(lane < 4);
  if (HasPOWER9()) {
    ScratchSimd128Scope scratch(*this);
    as_xscvdpspn(scratch, rhs);
    as_xxinsertw(lhsDest, scratch, (3 - lane) * 4);
    return;
  }
  // POWER8: convert double rhs to single (lands in BE bits 0..31 of FPR),
  // extract bits to a GPR, then route through the integer insert path.
  UseScratchRegisterScope temps(asMasm());
  Register rhsBits = temps.Acquire();
  {
    ScratchSimd128Scope scratch(*this);
    as_xscvdpspn(scratch, rhs);
    as_mfvsrd(rhsBits, scratch);   // single is in high 32 bits of GPR
    x_srdi(rhsBits, rhsBits, 32);  // single → low 32 bits
  }
  // Inline the int-insert sequence (can't call replaceLaneInt32x4 from
  // here because we're already inside a UseScratchRegisterScope and
  // need to acquire a separate tmp).
  ScratchSimd128Scope scratch128(*this);
  Register tmp = temps.Acquire();
  unsigned dword = lane / 2;
  unsigned wordInDword = lane % 2;
  if (dword == 1) {
    as_mfvsrd(tmp, lhsDest);
  } else {
    as_xxpermdi(scratch128, lhsDest, lhsDest, 2);
    as_mfvsrd(tmp, scratch128);
  }
  as_rldimi(tmp, rhsBits, 32 * wordInDword, 32 - 32 * wordInDword);
  as_mtvsrd(scratch128, tmp);
  if (dword == 1) {
    as_xxpermdi(lhsDest, scratch128, lhsDest, 1);
  } else {
    as_xxpermdi(lhsDest, lhsDest, scratch128, 0);
  }
}

void MacroAssembler::replaceLaneFloat64x2(unsigned lane, FloatRegister rhs,
                                          FloatRegister lhsDest) {
  MOZ_ASSERT(lane < 2);
  // xxpermdi to place the scalar double into the correct lane.
  if (lane == 0) {
    // Replace LE low dword (= dw1). Keep lhsDest dw0 (lane 1).
    // rhs scalar is in dw0. dm=0b00: [lhsDest.dw0, rhs.dw0]
    as_xxpermdi(lhsDest, lhsDest, rhs, 0);
  } else {
    // Replace LE high dword (= dw0). Keep lhsDest dw1 (lane 0).
    // rhs scalar is in dw0. dm=0b01: [rhs.dw0, lhsDest.dw1]
    as_xxpermdi(lhsDest, rhs, lhsDest, 1);
  }
}

void MacroAssembler::shuffleInt8x16(const uint8_t lanes[16], FloatRegister rhs,
                                    FloatRegister lhsDest) {
  shuffleInt8x16(lanes, lhsDest, rhs, lhsDest);
}

void MacroAssembler::shuffleInt8x16(const uint8_t lanes[16], FloatRegister lhs,
                                    FloatRegister rhs, FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  // PPC64 vperm uses BE byte indices: VRA[0]=MSB, VRA[15]=LSB, VRB[16..31].
  // Convert Wasm LE lane indices to vperm control: lhs lane N = BE index
  // (15-N), rhs lane N = BE index (31-N) = (47 - (N+16)).
  int8_t ctrl[16];
  for (unsigned i = 0; i < 16; i++) {
    uint8_t src = lanes[i];
    if (src < 16) {
      ctrl[i] = 15 - src;
    } else {
      ctrl[i] = 47 - src;
    }
  }
  loadConstantSimd128(SimdConstant::CreateX16(ctrl), scratch);
  const uint8_t VR0 = 32, VR1 = 33, VR2 = 34;
  as_xxlor_vsr(VR0, lhs.encoding(), lhs.encoding());
  as_xxlor_vsr(VR1, rhs.encoding(), rhs.encoding());
  as_xxlor_vsr(VR2, scratch.encoding(), scratch.encoding());
  as_vperm(0, 0, 1, 2);
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::blendInt16x8(const uint16_t lanes[8], FloatRegister lhs,
                                  FloatRegister rhs, FloatRegister dest) {
  // Build a byte mask from the halfword lane selectors, then xxsel.
  int8_t mask[16];
  for (int i = 0; i < 8; i++) {
    int8_t val = lanes[i] ? -1 : 0;
    mask[i * 2] = val;
    mask[i * 2 + 1] = val;
  }
  ScratchSimd128Scope scratch(*this);
  loadConstantSimd128(SimdConstant::CreateX16(mask), scratch);
  // xxsel: XC=0→XA, XC=1→XB. mask=0→lhs, mask=-1→rhs.
  as_xxsel(dest, lhs, rhs, scratch);
}

void MacroAssembler::laneSelectSimd128(FloatRegister mask, FloatRegister lhs,
                                       FloatRegister rhs, FloatRegister dest) {
  // xxsel: XC=0→XA, XC=1→XB → XT = (XA & ~XC) | (XB & XC)
  // laneSelect: dest = (lhs & mask) | (rhs & ~mask)
  // Need XA=rhs, XB=lhs, XC=mask.
  as_xxsel(dest, rhs, lhs, mask);
}

void MacroAssembler::interleaveHighInt8x16(FloatRegister lhs, FloatRegister rhs,
                                           FloatRegister dest) {
  // On LE, vmrghb(rhs, lhs) gives Wasm interleave_high.
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmrghb), rhs, lhs, dest);
}

void MacroAssembler::interleaveHighInt16x8(FloatRegister lhs, FloatRegister rhs,
                                           FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmrghh), rhs, lhs, dest);
}

void MacroAssembler::interleaveHighInt32x4(FloatRegister lhs, FloatRegister rhs,
                                           FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmrghw), rhs, lhs, dest);
}

void MacroAssembler::interleaveHighInt64x2(FloatRegister lhs, FloatRegister rhs,
                                           FloatRegister dest) {
  // xxpermdi DM=0: [XA.dw0, XB.dw0] = merge high dwords.
  // On LE: dw0 = high Wasm lane (lane 1).
  as_xxpermdi(dest, rhs, lhs, 0);
}

void MacroAssembler::interleaveLowInt8x16(FloatRegister lhs, FloatRegister rhs,
                                          FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmrglb), rhs, lhs, dest);
}

void MacroAssembler::interleaveLowInt16x8(FloatRegister lhs, FloatRegister rhs,
                                          FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmrglh), rhs, lhs, dest);
}

void MacroAssembler::interleaveLowInt32x4(FloatRegister lhs, FloatRegister rhs,
                                          FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmrglw), rhs, lhs, dest);
}

void MacroAssembler::interleaveLowInt64x2(FloatRegister lhs, FloatRegister rhs,
                                          FloatRegister dest) {
  // xxpermdi DM=3: [XA.dw1, XB.dw1] = merge low dwords.
  as_xxpermdi(dest, rhs, lhs, 3);
}

void MacroAssembler::concatAndRightShiftSimd128(FloatRegister lhs,
                                                FloatRegister rhs,
                                                FloatRegister dest,
                                                uint32_t shift) {
  // vsldoi concatenates VRA||VRB and extracts 16 bytes starting at byte SH.
  // concatAndRightShift(lhs, rhs, shift) = (rhs || lhs) >> (shift*8)
  // = vsldoi(lhs, rhs, 16 - shift)... but this is tricky with endianness.
  // On LE, vsldoi with SH=N gives bytes [N..N+15] of the BE concatenation.
  // For Wasm semantics: result[i] = i < (16-shift) ? rhs[i+shift] : lhs[i+shift-16]
  // This maps to vsldoi(rhs, lhs, shift) on LE.
  MOZ_ASSERT(shift < 16);
  if (shift == 0) {
    moveSimd128(rhs, dest);
    return;
  }
  // vsldoi VRT,VRA,VRB,SH: result[i] = (VRA||VRB)[SH+i]
  // VRA = high part = lhs, VRB = low part = rhs
  //
  // Stage lhs/rhs into VMX scratch v0/v1 (= VSR32/33) via xxlor_vsr,
  // then run vsldoi on those VMX register numbers.
  //
  // CAUTION: `vr1` is constructed as `FloatRegister(FloatRegisters::f1,
  // Simd128)` because we need a FloatRegister whose `.encoding()`
  // returns 1 — not because we want to address scalar `f1`. as_vsldoi
  // takes FloatRegister params and uses .encoding() raw, so encoding=1
  // ends up in the VRB field of the VMX vsldoi, addressing VMX v1
  // (= VSR33), which is exactly the staging register we just wrote
  // above. The encoding-space overlap is the trick. (vr0 is
  // ScratchSimd128Reg = f0, encoding 0, addressing VMX v0 = VSR32 the
  // same way.) Do NOT change vr1 to a different name — touching scalar
  // f1 would be allocator-visible and wrong.
  FloatRegister vr0 = ScratchSimd128Reg;
  FloatRegister vr1(FloatRegisters::f1, FloatRegisters::Simd128);
  as_xxlor_vsr(32, lhs.encoding(), lhs.encoding());
  as_xxlor_vsr(33, rhs.encoding(), rhs.encoding());
  as_vsldoi(vr0, vr0, vr1, shift);
  as_xxlor_vsr(dest.encoding(), 32, 32);
}

void MacroAssembler::leftShiftSimd128(Imm32 count, FloatRegister src,
                                      FloatRegister dest) {
  MOZ_ASSERT(count.value < 16);
  if (count.value == 0) {
    moveSimd128(src, dest);
    return;
  }
  // vslo shifts left by bytes (count in bits 121-124 of VRB, i.e. byte 15 bits 1-4).
  // vsl shifts left by bits (count in bits 125-127 of VRB, i.e. byte 15 bits 5-7).
  // For byte shift: splatX4(count*8, scratch), then vslo.
  ScratchSimd128Scope scratch(*this);
  SplatImm32(*this, Imm32(count.value * 8), scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vslo), src, scratch, dest);
}

void MacroAssembler::rightShiftSimd128(Imm32 count, FloatRegister src,
                                       FloatRegister dest) {
  MOZ_ASSERT(count.value < 16);
  if (count.value == 0) {
    moveSimd128(src, dest);
    return;
  }
  ScratchSimd128Scope scratch(*this);
  SplatImm32(*this, Imm32(count.value * 8), scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsro), src, scratch, dest);
}

void MacroAssembler::zeroExtend8x16To16x8(FloatRegister src, FloatRegister dest) {
  // Unsigned widen low: interleave low bytes with zero bytes.
  // On LE, vmrglb(zero, src) interleaves the low 8 bytes of src with zeros.
  const uint8_t VR0 = 32, VR1 = 33;
  as_xxlor_vsr(VR0, src.encoding(), src.encoding());
  as_xxlxor(dest, dest, dest);  // dest = zero
  as_xxlor_vsr(VR1, dest.encoding(), dest.encoding());
  as_vmrglb(0, 1, 0);  // VR0 = merge_low(zero, src) = zero-extended
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::zeroExtend8x16To32x4(FloatRegister src, FloatRegister dest) {
  zeroExtend8x16To16x8(src, dest);
  zeroExtend16x8To32x4(dest, dest);
}

void MacroAssembler::zeroExtend8x16To64x2(FloatRegister src, FloatRegister dest) {
  zeroExtend8x16To32x4(src, dest);
  zeroExtend32x4To64x2(dest, dest);
}

void MacroAssembler::zeroExtend16x8To32x4(FloatRegister src, FloatRegister dest) {
  // Unsigned widen low: interleave low halfwords with zero halfwords.
  const uint8_t VR0 = 32, VR1 = 33;
  as_xxlor_vsr(VR0, src.encoding(), src.encoding());
  as_xxlxor(dest, dest, dest);
  as_xxlor_vsr(VR1, dest.encoding(), dest.encoding());
  as_vmrglh(0, 1, 0);
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::zeroExtend16x8To64x2(FloatRegister src, FloatRegister dest) {
  zeroExtend16x8To32x4(src, dest);
  zeroExtend32x4To64x2(dest, dest);
}

void MacroAssembler::zeroExtend32x4To64x2(FloatRegister src, FloatRegister dest) {
  // Unsigned widen low: interleave low words with zero words.
  const uint8_t VR0 = 32, VR1 = 33;
  as_xxlor_vsr(VR0, src.encoding(), src.encoding());
  as_xxlxor(dest, dest, dest);
  as_xxlor_vsr(VR1, dest.encoding(), dest.encoding());
  as_vmrglw(0, 1, 0);
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::reverseInt16x8(FloatRegister src, FloatRegister dest) {
  const uint8_t lanes[] = {14, 15, 12, 13, 10, 11, 8, 9, 6, 7, 4, 5, 2, 3, 0, 1};
  shuffleInt8x16(lanes, src, src, dest);
}

void MacroAssembler::reverseInt32x4(FloatRegister src, FloatRegister dest) {
  const uint8_t lanes[] = {12, 13, 14, 15, 8, 9, 10, 11, 4, 5, 6, 7, 0, 1, 2, 3};
  shuffleInt8x16(lanes, src, src, dest);
}

void MacroAssembler::reverseInt64x2(FloatRegister src, FloatRegister dest) {
  as_xxpermdi(dest, src, src, 2);
}

void MacroAssembler::swizzleInt8x16Relaxed(FloatRegister lhs, FloatRegister rhs,
                                           FloatRegister dest) {
  swizzleInt8x16(lhs, rhs, dest);
}

void MacroAssembler::extMulLowInt8x16(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  // Widen both, then multiply. Can't use ScratchSimd128Reg for the widened
  // rhs because mulInt16x8 zeros f0 internally (for vmladduhm's addend).
  // Save widened rhs to VR2 (VSR34) instead.
  //
  // Order matters: widen rhs (into scratch) before widening lhs into dest,
  // because dest may alias rhs and writing dest would clobber rhs.
  const uint8_t VR2 = 34;
  widenLowInt8x16(rhs, ScratchSimd128Reg);
  as_xxlor_vsr(VR2, ScratchSimd128Reg.encoding(), ScratchSimd128Reg.encoding());
  widenLowInt8x16(lhs, dest);
  // mulInt16x8 will zero f0, then use EmitVmxTernary.
  // But we need rhs in VR1 for the multiply. Let's inline the mul instead.
  // vmladduhm VRT,VRA,VRB,VRC = VRA*VRB + VRC. With VRC=0, it's just VRA*VRB.
  // VR0 = dest (widened lhs)
  // VR2 = widened rhs (saved above)
  as_xxlor_vsr(32, dest.encoding(), dest.encoding());  // VR0 = widened lhs
  ZeroSimd128(*this, ScratchSimd128Reg);                // f0 = zero
  as_xxlor_vsr(33, ScratchSimd128Reg.encoding(), ScratchSimd128Reg.encoding()); // VR1 = zero
  as_vmladduhm(0, 0, 2, 1);                             // VR0 = VR0 * VR2 + VR1(zero)
  as_xxlor_vsr(dest.encoding(), 32, 32);                // dest = VR0
}

void MacroAssembler::extMulHighInt8x16(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  const uint8_t VR2 = 34;
  widenHighInt8x16(rhs, ScratchSimd128Reg);
  as_xxlor_vsr(VR2, ScratchSimd128Reg.encoding(), ScratchSimd128Reg.encoding());
  widenHighInt8x16(lhs, dest);
  as_xxlor_vsr(32, dest.encoding(), dest.encoding());
  ZeroSimd128(*this, ScratchSimd128Reg);
  as_xxlor_vsr(33, ScratchSimd128Reg.encoding(), ScratchSimd128Reg.encoding());
  as_vmladduhm(0, 0, 2, 1);
  as_xxlor_vsr(dest.encoding(), 32, 32);
}

void MacroAssembler::unsignedExtMulLowInt8x16(FloatRegister lhs,
                                              FloatRegister rhs,
                                              FloatRegister dest) {
  // Unsigned widen low bytes of lhs and rhs, then multiply.
  // VR0=zero, VR1=lhs, VR2=rhs, VR3=widened_lhs, VR4=widened_rhs.
  const uint8_t VR0 = 32, VR1 = 33, VR2 = 34;
  as_xxlxor(ScratchSimd128Reg, ScratchSimd128Reg, ScratchSimd128Reg);
  as_xxlor_vsr(VR0, ScratchSimd128Reg.encoding(),
               ScratchSimd128Reg.encoding());
  as_xxlor_vsr(VR1, lhs.encoding(), lhs.encoding());
  as_xxlor_vsr(VR2, rhs.encoding(), rhs.encoding());
  as_vmrglb(3, 0, 1);           // VR3 = unsigned widen low lhs
  as_vmrglb(4, 0, 2);           // VR4 = unsigned widen low rhs
  as_vmladduhm(0, 3, 4, 0);     // VR0 = VR3*VR4 + VR0(zero)
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::unsignedExtMulHighInt8x16(FloatRegister lhs,
                                               FloatRegister rhs,
                                               FloatRegister dest) {
  const uint8_t VR0 = 32, VR1 = 33, VR2 = 34;
  as_xxlxor(ScratchSimd128Reg, ScratchSimd128Reg, ScratchSimd128Reg);
  as_xxlor_vsr(VR0, ScratchSimd128Reg.encoding(),
               ScratchSimd128Reg.encoding());
  as_xxlor_vsr(VR1, lhs.encoding(), lhs.encoding());
  as_xxlor_vsr(VR2, rhs.encoding(), rhs.encoding());
  as_vmrghb(3, 0, 1);           // VR3 = unsigned widen high lhs
  as_vmrghb(4, 0, 2);           // VR4 = unsigned widen high rhs
  as_vmladduhm(0, 3, 4, 0);     // VR0 = VR3*VR4 + VR0(zero)
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::extMulLowInt16x8(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  // Widen rhs into scratch first. Writing dest (potentially == rhs) before
  // reading rhs would corrupt the widened-rhs input.
  ScratchSimd128Scope scratch(*this);
  widenLowInt16x8(rhs, scratch);
  widenLowInt16x8(lhs, dest);
  mulInt32x4(dest, scratch, dest);
}

void MacroAssembler::extMulHighInt16x8(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  widenHighInt16x8(rhs, scratch);
  widenHighInt16x8(lhs, dest);
  mulInt32x4(dest, scratch, dest);
}

void MacroAssembler::unsignedExtMulLowInt16x8(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  // Unsigned widen via vmrglh(zero, src) — zero-extends low 4 halfwords to i32.
  // VMX vmrglh takes VR numbers 0-31 (not VSR 32-63).
  // VR0=VSR32, VR1=VSR33.
  //
  // Order: widen rhs into scratch first; writing dest (potentially == rhs)
  // before reading rhs would corrupt rhs.
  ZeroSimd128(*this, ScratchSimd128Reg);
  as_xxlor_vsr(32, ScratchSimd128Reg.encoding(), ScratchSimd128Reg.encoding()); // VR0=zero
  as_xxlor_vsr(33, rhs.encoding(), rhs.encoding());  // VR1=rhs
  as_vmrglh(1, 0, 1);   // VR1 = unsigned widen low rhs
  as_xxlor_vsr(ScratchSimd128Reg.encoding(), 33, 33); // scratch = widened rhs
  as_xxlor_vsr(33, lhs.encoding(), lhs.encoding());  // VR1=lhs
  as_vmrglh(1, 0, 1);   // VR1 = unsigned widen low lhs
  as_xxlor_vsr(dest.encoding(), 33, 33);  // dest = widened lhs
  mulInt32x4(dest, ScratchSimd128Reg, dest);
}

void MacroAssembler::unsignedExtMulHighInt16x8(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  ZeroSimd128(*this, ScratchSimd128Reg);
  as_xxlor_vsr(32, ScratchSimd128Reg.encoding(), ScratchSimd128Reg.encoding());
  as_xxlor_vsr(33, rhs.encoding(), rhs.encoding());
  as_vmrghh(1, 0, 1);
  as_xxlor_vsr(ScratchSimd128Reg.encoding(), 33, 33);
  as_xxlor_vsr(33, lhs.encoding(), lhs.encoding());
  as_vmrghh(1, 0, 1);
  as_xxlor_vsr(dest.encoding(), 33, 33);
  mulInt32x4(dest, ScratchSimd128Reg, dest);
}

// ExtMul{Low,High}Int32x4 use native VMX vmul{e,o}{u,s}w (ISA 2.07,
// POWER8+). Empirical layout on PPC64 LE (verified with raw asm):
//   vmulouw(a, b) → [lane0_prod, lane2_prod] at [bytes 0-7, bytes 8-15]
//   vmuleuw(a, b) → [lane1_prod, lane3_prod] at [bytes 0-7, bytes 8-15]
// (vmulosw/vmulesw for signed — identical layout.)
//
// For i64x2.extmul_low_i32x4: result lane 0 at bytes 0-7, lane 1 at
// bytes 8-15 — take vmulouw[0-7] and vmuleuw[0-7] (both DW1 in BE terms).
// For High: take vmulouw[8-15] and vmuleuw[8-15] (both DW0).
//
// Shared VR staging: copy lhs→VR0, rhs→VR1 once, run both VMX products
// (vmulosw→VR2, vmulesw→VR0), then combine with xxpermdi_vsr directly
// into the dest FPR. 5 instructions total vs 9 with two EmitVmxBinary
// round-trips. dest==lhs and dest==rhs aliasing are safe because lhs/rhs
// are captured into VR0/VR1 before the first VMX op, and dest is only
// written by the final xxpermdi.

static void EmitExtMulInt32x4(MacroAssembler& masm, FloatRegister lhs,
                              FloatRegister rhs, FloatRegister dest,
                              void (*mulOdd)(Assembler&, uint8_t, uint8_t,
                                             uint8_t),
                              void (*mulEven)(Assembler&, uint8_t, uint8_t,
                                              uint8_t),
                              uint8_t dm) {
  // VR0 (VSR32) and VR1 (VSR33) hold the staged lhs/rhs.
  // VR2 (VSR34) and VR0 hold the two partial products.
  masm.as_xxlor_vsr(32, lhs.encoding(), lhs.encoding());
  masm.as_xxlor_vsr(33, rhs.encoding(), rhs.encoding());
  mulOdd(static_cast<Assembler&>(masm), 2, 0, 1);   // VR2 = odd-word products
  mulEven(static_cast<Assembler&>(masm), 0, 0, 1);  // VR0 = even-word products
  masm.as_xxpermdi_vsr(dest.encoding(), 32, 34, dm);
}

void MacroAssembler::extMulLowInt32x4(FloatRegister lhs, FloatRegister rhs,
                                      FloatRegister dest) {
  EmitExtMulInt32x4(*this, lhs, rhs, dest,
                    [](Assembler& a, uint8_t t, uint8_t x, uint8_t y) {
                      a.as_vmulosw(t, x, y);
                    },
                    [](Assembler& a, uint8_t t, uint8_t x, uint8_t y) {
                      a.as_vmulesw(t, x, y);
                    },
                    3);
}

void MacroAssembler::extMulHighInt32x4(FloatRegister lhs, FloatRegister rhs,
                                       FloatRegister dest) {
  EmitExtMulInt32x4(*this, lhs, rhs, dest,
                    [](Assembler& a, uint8_t t, uint8_t x, uint8_t y) {
                      a.as_vmulosw(t, x, y);
                    },
                    [](Assembler& a, uint8_t t, uint8_t x, uint8_t y) {
                      a.as_vmulesw(t, x, y);
                    },
                    0);
}

void MacroAssembler::unsignedExtMulLowInt32x4(FloatRegister lhs,
                                              FloatRegister rhs,
                                              FloatRegister dest) {
  EmitExtMulInt32x4(*this, lhs, rhs, dest,
                    [](Assembler& a, uint8_t t, uint8_t x, uint8_t y) {
                      a.as_vmulouw(t, x, y);
                    },
                    [](Assembler& a, uint8_t t, uint8_t x, uint8_t y) {
                      a.as_vmuleuw(t, x, y);
                    },
                    3);
}

void MacroAssembler::unsignedExtMulHighInt32x4(FloatRegister lhs,
                                               FloatRegister rhs,
                                               FloatRegister dest) {
  EmitExtMulInt32x4(*this, lhs, rhs, dest,
                    [](Assembler& a, uint8_t t, uint8_t x, uint8_t y) {
                      a.as_vmulouw(t, x, y);
                    },
                    [](Assembler& a, uint8_t t, uint8_t x, uint8_t y) {
                      a.as_vmuleuw(t, x, y);
                    },
                    0);
}

void MacroAssembler::q15MulrSatInt16x8(FloatRegister lhs, FloatRegister rhs,
                                       FloatRegister dest) {
  // Q15 multiply-round-saturate: vmhraddshs(a, b, zero) computes
  // saturate((a[i]*b[i] + 0x4000) >> 15) for each halfword.
  ScratchSimd128Scope scratch(*this);
  ZeroSimd128(*this, scratch);
  EmitVmxTernary(*this,
      [](Assembler& a, uint8_t vrt, uint8_t vra, uint8_t vrb, uint8_t vrc) {
        a.as_vmhraddshs(vrt, vra, vrb, vrc);
      }, lhs, rhs, scratch, dest);
}

// neg = 0 - src. Materialize the zero directly in VR space via
// xxlxor_vsr instead of going through ZeroSimd128 + an extra
// xxlor_vsr stage-in: 4 insns instead of 5 (the previous
// EmitVmxBinary path paid xxlxor scratch, xxlor VR0=scratch,
// xxlor VR1=src, vsubXm, xxlor dest=VR0). vneg{b,h} doesn't
// exist in any POWER ISA.
#define DEF_NEG_INTNxM_VSUB(helper, vmxOp)                            \
  void MacroAssembler::helper(FloatRegister src, FloatRegister dest) {\
    as_xxlxor_vsr(32, 32, 32);                                        \
    as_xxlor_vsr(33, src.encoding(), src.encoding());                 \
    vmxOp(0, 0, 1);                                                   \
    as_xxlor_vsr(dest.encoding(), 32, 32);                            \
  }

DEF_NEG_INTNxM_VSUB(negInt8x16, as_vsububm)
DEF_NEG_INTNxM_VSUB(negInt16x8, as_vsubuhm)

void MacroAssembler::negInt32x4(FloatRegister src, FloatRegister dest) {
  if (HasPOWER9()) {
    EmitVmxUnary(*this,
        [](Assembler& a, uint8_t vrt, uint8_t vrb) { a.as_vnegw(vrt, vrb); },
        src, dest);
    return;
  }
  // POWER8 fallback: same inline VR-staged pattern as the no-vneg widths.
  as_xxlxor_vsr(32, 32, 32);
  as_xxlor_vsr(33, src.encoding(), src.encoding());
  as_vsubuwm(0, 0, 1);
  as_xxlor_vsr(dest.encoding(), 32, 32);
}

void MacroAssembler::negInt64x2(FloatRegister src, FloatRegister dest) {
  if (HasPOWER9()) {
    EmitVmxUnary(*this,
        [](Assembler& a, uint8_t vrt, uint8_t vrb) { a.as_vnegd(vrt, vrb); },
        src, dest);
    return;
  }
  // POWER8 fallback: same inline VR-staged pattern.
  as_xxlxor_vsr(32, 32, 32);
  as_xxlor_vsr(33, src.encoding(), src.encoding());
  as_vsubudm(0, 0, 1);
  as_xxlor_vsr(dest.encoding(), 32, 32);
}
#undef DEF_NEG_INTNxM_VSUB

void MacroAssembler::unsignedAddSatInt8x16(FloatRegister lhs, FloatRegister rhs,
                                           FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vaddubs), lhs, rhs, dest);
}

void MacroAssembler::unsignedAddSatInt16x8(FloatRegister lhs, FloatRegister rhs,
                                           FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vadduhs), lhs, rhs, dest);
}

void MacroAssembler::unsignedSubSatInt8x16(FloatRegister lhs, FloatRegister rhs,
                                           FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsububs), lhs, rhs, dest);
}

void MacroAssembler::unsignedSubSatInt16x8(FloatRegister lhs, FloatRegister rhs,
                                           FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsubuhs), lhs, rhs, dest);
}

void MacroAssembler::unsignedMinInt8x16(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vminub), lhs, rhs, dest);
}

void MacroAssembler::unsignedMinInt16x8(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vminuh), lhs, rhs, dest);
}

void MacroAssembler::unsignedMinInt32x4(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vminuw), lhs, rhs, dest);
}

void MacroAssembler::unsignedMaxInt8x16(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmaxub), lhs, rhs, dest);
}

void MacroAssembler::unsignedMaxInt16x8(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmaxuh), lhs, rhs, dest);
}

void MacroAssembler::unsignedMaxInt32x4(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmaxuw), lhs, rhs, dest);
}

void MacroAssembler::unsignedAverageInt8x16(FloatRegister lhs,
                                            FloatRegister rhs,
                                            FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vavgub), lhs, rhs, dest);
}

void MacroAssembler::unsignedAverageInt16x8(FloatRegister lhs,
                                            FloatRegister rhs,
                                            FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vavguh), lhs, rhs, dest);
}

// abs(x) = max(x, -x) signed, per lane. Implemented with shared VR staging
// so that the pair of VMX ops pays only one enter/exit copy instead of two.
// No vabs{b,h,w,d} exists in any ISA. vneg{w,d} exists only on POWER9.

void MacroAssembler::absInt8x16(FloatRegister src, FloatRegister dest) {
  ScratchSimd128Scope zero(*this);
  as_xxlxor(zero, zero, zero);                               // f0 = 0
  as_xxlor_vsr(32, src.encoding(), src.encoding());          // VR0 = src
  as_xxlor_vsr(33, zero.encoding(), zero.encoding());        // VR1 = 0
  as_vsububm(1, 1, 0);                                       // VR1 = -src
  as_vmaxsb(0, 0, 1);                                        // VR0 = max(src, -src)
  as_xxlor_vsr(dest.encoding(), 32, 32);                     // dest = VR0
}

void MacroAssembler::absInt16x8(FloatRegister src, FloatRegister dest) {
  ScratchSimd128Scope zero(*this);
  as_xxlxor(zero, zero, zero);
  as_xxlor_vsr(32, src.encoding(), src.encoding());
  as_xxlor_vsr(33, zero.encoding(), zero.encoding());
  as_vsubuhm(1, 1, 0);
  as_vmaxsh(0, 0, 1);
  as_xxlor_vsr(dest.encoding(), 32, 32);
}

void MacroAssembler::absInt32x4(FloatRegister src, FloatRegister dest) {
  if (HasPOWER9()) {
    // 4 instructions on P9 via vnegw.
    as_xxlor_vsr(32, src.encoding(), src.encoding());         // VR0 = src
    as_vnegw(1, 0);                                           // VR1 = -src
    as_vmaxsw(0, 0, 1);                                       // VR0 = abs
    as_xxlor_vsr(dest.encoding(), 32, 32);
    return;
  }
  ScratchSimd128Scope zero(*this);
  as_xxlxor(zero, zero, zero);
  as_xxlor_vsr(32, src.encoding(), src.encoding());
  as_xxlor_vsr(33, zero.encoding(), zero.encoding());
  as_vsubuwm(1, 1, 0);
  as_vmaxsw(0, 0, 1);
  as_xxlor_vsr(dest.encoding(), 32, 32);
}

void MacroAssembler::absInt64x2(FloatRegister src, FloatRegister dest) {
  if (HasPOWER9()) {
    // 4 instructions on P9 via vnegd + vmaxsd.
    as_xxlor_vsr(32, src.encoding(), src.encoding());         // VR0 = src
    as_vnegd(1, 0);                                           // VR1 = -src
    as_vmaxsd(0, 0, 1);                                       // VR0 = abs
    as_xxlor_vsr(dest.encoding(), 32, 32);
    return;
  }
  // POWER8: no vnegd. Use vsubudm(zero, src) + vmaxsd.
  ScratchSimd128Scope zero(*this);
  as_xxlxor(zero, zero, zero);
  as_xxlor_vsr(32, src.encoding(), src.encoding());
  as_xxlor_vsr(33, zero.encoding(), zero.encoding());
  as_vsubudm(1, 1, 0);
  as_vmaxsd(0, 0, 1);
  as_xxlor_vsr(dest.encoding(), 32, 32);
}

void MacroAssembler::leftShiftInt8x16(Imm32 count, FloatRegister src,
                                            FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm8(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vslb), src, scratch, dest);
}

void MacroAssembler::leftShiftInt16x8(Imm32 count, FloatRegister src,
                                            FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm16(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vslh), src, scratch, dest);
}

void MacroAssembler::leftShiftInt32x4(Imm32 count, FloatRegister src,
                                            FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm32(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vslw), src, scratch, dest);
}

void MacroAssembler::leftShiftInt64x2(Imm32 count, FloatRegister src,
                                            FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm32(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsld), src, scratch, dest);
}

void MacroAssembler::rightShiftInt8x16(Imm32 count, FloatRegister src,
                                             FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm8(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrab), src, scratch, dest);
}

void MacroAssembler::unsignedRightShiftInt8x16(Imm32 count, FloatRegister src,
                                                     FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm8(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrb), src, scratch, dest);
}

void MacroAssembler::rightShiftInt16x8(Imm32 count, FloatRegister src,
                                             FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm16(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrah), src, scratch, dest);
}

void MacroAssembler::unsignedRightShiftInt16x8(Imm32 count, FloatRegister src,
                                                     FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm16(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrh), src, scratch, dest);
}

void MacroAssembler::rightShiftInt32x4(Imm32 count, FloatRegister src,
                                             FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm32(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsraw), src, scratch, dest);
}

void MacroAssembler::unsignedRightShiftInt32x4(Imm32 count, FloatRegister src,
                                                     FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm32(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrw), src, scratch, dest);
}

void MacroAssembler::rightShiftInt64x2(Imm32 count, FloatRegister src,
                                             FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm32(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrad), src, scratch, dest);
}

void MacroAssembler::unsignedRightShiftInt64x2(Imm32 count, FloatRegister src,
                                                     FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  SplatImm32(*this, count, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrd), src, scratch, dest);
}

void MacroAssembler::bitwiseAndSimd128(FloatRegister rhs,
                                       FloatRegister lhsDest) {
  as_xxland(lhsDest, lhsDest, rhs);
}

void MacroAssembler::bitwiseAndSimd128(FloatRegister lhs, FloatRegister rhs,
                                       FloatRegister dest) {
  as_xxland(dest, lhs, rhs);
}

void MacroAssembler::bitwiseOrSimd128(FloatRegister rhs,
                                      FloatRegister lhsDest) {
  as_xxlor(lhsDest, lhsDest, rhs);
}

void MacroAssembler::bitwiseOrSimd128(FloatRegister lhs, FloatRegister rhs,
                                      FloatRegister dest) {
  as_xxlor(dest, lhs, rhs);
}

void MacroAssembler::bitwiseXorSimd128(FloatRegister rhs,
                                       FloatRegister lhsDest) {
  as_xxlxor(lhsDest, lhsDest, rhs);
}

void MacroAssembler::bitwiseXorSimd128(FloatRegister lhs, FloatRegister rhs,
                                       FloatRegister dest) {
  as_xxlxor(dest, lhs, rhs);
}

void MacroAssembler::bitwiseNotSimd128(FloatRegister src, FloatRegister dest) {
  as_xxlnor(dest, src, src);
}

void MacroAssembler::bitwiseNotAndSimd128(FloatRegister rhs,
                                          FloatRegister lhsDest) {
  // notand(lhs, rhs) = ~lhs & rhs = xxlandc(rhs, lhs)
  as_xxlandc(lhsDest, rhs, lhsDest);
}

void MacroAssembler::anyTrueSimd128(FloatRegister src, Register dest) {
  // Extract both doublewords and OR them.
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  as_mfvsrd(dest, src);
  if (HasPOWER9()) {
    as_mfvsrld(tmp, src);
  } else {
    ScratchSimd128Scope scratch(*this);
    as_xxpermdi(scratch, src, src, 2);
    as_mfvsrd(tmp, scratch);
  }
  as_or_(dest, dest, tmp);
  // dest = (any byte nonzero) ? 1 : 0
  as_subfic(tmp, dest, 0);     // tmp = -dest, sets CA if dest != 0
  as_subfe(dest, dest, dest);  // dest = -CA = -1 if dest != 0, 0 if dest == 0
  as_neg(dest, dest);          // dest = 1 if nonzero, 0 if zero
}

// vcmpequX. against zero sets CR6: LT = all input lanes were zero,
// EQ = no input lane was zero. The latter is exactly "all-true".
// mfocrf places CR6 at bits 24-27 of the low 32-bit half (LT=24, EQ=26).
// rlwinm rd,rd,27,31,31 extracts bit 26 (CR6.EQ) right-justified.
template <typename VmxCmpRcFn>
static void EmitAllTrueInt(MacroAssembler& masm, FloatRegister src,
                           Register dest, VmxCmpRcFn vmxCmpRc) {
  ScratchSimd128Scope scratch(masm);
  ZeroSimd128(masm, scratch);
  const uint8_t VR0 = 32;
  const uint8_t VR1 = 33;
  masm.as_xxlor_vsr(VR0, src.encoding(), src.encoding());
  masm.as_xxlor_vsr(VR1, scratch.encoding(), scratch.encoding());
  vmxCmpRc(static_cast<Assembler&>(masm), 0, 0, 1);
  masm.as_mfocrf(dest, cr6);
  masm.as_rlwinm(dest, dest, 27, 31, 31);
}

void MacroAssembler::allTrueInt8x16(FloatRegister src, Register dest) {
  EmitAllTrueInt(*this, src, dest,
      [](Assembler& a, uint8_t t, uint8_t r, uint8_t b) {
        a.as_vcmpequb_rc(t, r, b);
      });
}

void MacroAssembler::allTrueInt16x8(FloatRegister src, Register dest) {
  EmitAllTrueInt(*this, src, dest,
      [](Assembler& a, uint8_t t, uint8_t r, uint8_t b) {
        a.as_vcmpequh_rc(t, r, b);
      });
}

void MacroAssembler::allTrueInt32x4(FloatRegister src, Register dest) {
  EmitAllTrueInt(*this, src, dest,
      [](Assembler& a, uint8_t t, uint8_t r, uint8_t b) {
        a.as_vcmpequw_rc(t, r, b);
      });
}

void MacroAssembler::allTrueInt64x2(FloatRegister src, Register dest) {
  EmitAllTrueInt(*this, src, dest,
      [](Assembler& a, uint8_t t, uint8_t r, uint8_t b) {
        a.as_vcmpequd_rc(t, r, b);
      });
}

void MacroAssembler::compareInt8x16(Assembler::Condition cond,
                                    FloatRegister rhs,
                                    FloatRegister lhsDest) {
  compareInt8x16(cond, lhsDest, rhs, lhsDest);
}

void MacroAssembler::compareInt8x16(Assembler::Condition cond,
                                    FloatRegister lhs, FloatRegister rhs,
                                    FloatRegister dest) {
  if (cond == Assembler::NotEqual && HasPOWER9()) {
    EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vcmpneb), lhs, rhs, dest);
    return;
  }
  EmitVmxCompare(*this, cond, lhs, rhs, dest,
      VMX_BINARY_WRAPPER(vcmpequb),
      VMX_BINARY_WRAPPER(vcmpgtsb),
      VMX_BINARY_WRAPPER(vcmpgtub));
}

void MacroAssembler::compareInt16x8(Assembler::Condition cond,
                                    FloatRegister rhs,
                                    FloatRegister lhsDest) {
  compareInt16x8(cond, lhsDest, rhs, lhsDest);
}

void MacroAssembler::compareInt16x8(Assembler::Condition cond,
                                    FloatRegister lhs, FloatRegister rhs,
                                    FloatRegister dest) {
  if (cond == Assembler::NotEqual && HasPOWER9()) {
    EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vcmpneh), lhs, rhs, dest);
    return;
  }
  EmitVmxCompare(*this, cond, lhs, rhs, dest,
      VMX_BINARY_WRAPPER(vcmpequh),
      VMX_BINARY_WRAPPER(vcmpgtsh),
      VMX_BINARY_WRAPPER(vcmpgtuh));
}

void MacroAssembler::compareInt32x4(Assembler::Condition cond,
                                    FloatRegister rhs,
                                    FloatRegister lhsDest) {
  compareInt32x4(cond, lhsDest, rhs, lhsDest);
}

void MacroAssembler::compareInt32x4(Assembler::Condition cond,
                                    FloatRegister lhs, FloatRegister rhs,
                                    FloatRegister dest) {
  if (cond == Assembler::NotEqual && HasPOWER9()) {
    EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vcmpnew), lhs, rhs, dest);
    return;
  }
  EmitVmxCompare(*this, cond, lhs, rhs, dest,
      VMX_BINARY_WRAPPER(vcmpequw),
      VMX_BINARY_WRAPPER(vcmpgtsw),
      VMX_BINARY_WRAPPER(vcmpgtuw));
}

void MacroAssembler::compareFloat32x4(Assembler::Condition cond,
                                      FloatRegister rhs,
                                      FloatRegister lhsDest) {
  compareFloat32x4(cond, lhsDest, rhs, lhsDest);
}

void MacroAssembler::compareFloat32x4(Assembler::Condition cond,
                                      FloatRegister lhs, FloatRegister rhs,
                                      FloatRegister dest) {
  switch (cond) {
    case Assembler::Equal:
      as_xvcmpeqsp(dest, lhs, rhs);
      break;
    case Assembler::NotEqual:
      as_xvcmpeqsp(dest, lhs, rhs);
      bitwiseNotSimd128(dest, dest);
      break;
    case Assembler::GreaterThan:
      as_xvcmpgtsp(dest, lhs, rhs);
      break;
    case Assembler::GreaterThanOrEqual:
      as_xvcmpgesp(dest, lhs, rhs);
      break;
    case Assembler::LessThan:
      as_xvcmpgtsp(dest, rhs, lhs);
      break;
    case Assembler::LessThanOrEqual:
      as_xvcmpgesp(dest, rhs, lhs);
      break;
    default:
      MOZ_CRASH("Unexpected SIMD float condition");
  }
}

void MacroAssembler::compareFloat64x2(Assembler::Condition cond,
                                      FloatRegister rhs,
                                      FloatRegister lhsDest) {
  compareFloat64x2(cond, lhsDest, rhs, lhsDest);
}

void MacroAssembler::compareFloat64x2(Assembler::Condition cond,
                                      FloatRegister lhs, FloatRegister rhs,
                                      FloatRegister dest) {
  switch (cond) {
    case Assembler::Equal:
      as_xvcmpeqdp(dest, lhs, rhs);
      break;
    case Assembler::NotEqual:
      as_xvcmpeqdp(dest, lhs, rhs);
      bitwiseNotSimd128(dest, dest);
      break;
    case Assembler::GreaterThan:
      as_xvcmpgtdp(dest, lhs, rhs);
      break;
    case Assembler::GreaterThanOrEqual:
      as_xvcmpgedp(dest, lhs, rhs);
      break;
    case Assembler::LessThan:
      as_xvcmpgtdp(dest, rhs, lhs);
      break;
    case Assembler::LessThanOrEqual:
      as_xvcmpgedp(dest, rhs, lhs);
      break;
    default:
      MOZ_CRASH("Unexpected SIMD float condition");
  }
}

void MacroAssembler::negFloat32x4(FloatRegister src, FloatRegister dest) {
  as_xvnegsp(dest, src);
}

void MacroAssembler::negFloat64x2(FloatRegister src, FloatRegister dest) {
  as_xvnegdp(dest, src);
}

void MacroAssembler::absFloat32x4(FloatRegister src, FloatRegister dest) {
  as_xvabssp(dest, src);
}

void MacroAssembler::absFloat64x2(FloatRegister src, FloatRegister dest) {
  as_xvabsdp(dest, src);
}

void MacroAssembler::extAddPairwiseInt8x16(FloatRegister src,
                                             FloatRegister dest) {
  // result[k] = src[2k] + src[2k+1] for k=0..7 (i8 pairs → i16)
  // Multiply by splat(1) via vmulesb/vmulosb, then add.
  // Use VR space to avoid dest==src aliasing.
  const uint8_t VR0 = 32, VR1 = 33, VR2 = 34, VR3 = 35;
  ScratchSimd128Scope scratch(*this);
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  movePtr(ImmWord(0x01), tmp);
  splatX16(tmp, scratch);
  as_xxlor_vsr(VR2, src.encoding(), src.encoding());
  as_xxlor_vsr(VR3, scratch.encoding(), scratch.encoding());
  as_vmulesb(0, 2, 3);
  as_xxlor_vsr(VR1, VR0, VR0);
  as_vmulosb(0, 2, 3);
  as_vadduhm(0, 1, 0);
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::unsignedExtAddPairwiseInt8x16(FloatRegister src,
                                            FloatRegister dest) {
  // result[k] = u8_src[2k] + u8_src[2k+1] for k=0..7 → u16 results.
  // Multiply by splat(1) using unsigned multiply even/odd.
  const uint8_t VR0 = 32, VR1 = 33, VR2 = 34, VR3 = 35;
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  movePtr(ImmWord(0x01), tmp);
  ScratchSimd128Scope scratch(*this);
  splatX16(tmp, scratch);
  as_xxlor_vsr(VR2, src.encoding(), src.encoding());
  as_xxlor_vsr(VR3, scratch.encoding(), scratch.encoding());
  as_vmuleub(0, 2, 3);
  as_xxlor_vsr(VR1, VR0, VR0);  // VR1 = even products
  as_vmuloub(0, 2, 3);           // VR0 = odd products
  as_vadduhm(0, 1, 0);           // VR0 = sum
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::extAddPairwiseInt16x8(FloatRegister src,
                                             FloatRegister dest) {
  // result[k] = src[2k] + src[2k+1] for k=0..3 (i16 pairs → i32)
  // Multiply by splat(1) via vmulesh/vmulosh, then add.
  // Use VR space to avoid dest==src aliasing.
  const uint8_t VR0 = 32, VR1 = 33, VR2 = 34, VR3 = 35;
  ScratchSimd128Scope scratch(*this);
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  movePtr(ImmWord(0x01), tmp);
  splatX8(tmp, scratch);
  as_xxlor_vsr(VR2, src.encoding(), src.encoding());
  as_xxlor_vsr(VR3, scratch.encoding(), scratch.encoding());
  as_vmulesh(0, 2, 3);
  as_xxlor_vsr(VR1, VR0, VR0);
  as_vmulosh(0, 2, 3);
  as_vadduwm(0, 1, 0);
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::unsignedExtAddPairwiseInt16x8(FloatRegister src,
                                            FloatRegister dest) {
  // result[k] = u16_src[2k] + u16_src[2k+1] for k=0..3 → u32 results.
  const uint8_t VR0 = 32, VR1 = 33, VR2 = 34, VR3 = 35;
  ScratchSimd128Scope scratch(*this);
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  movePtr(ImmWord(0x01), tmp);
  splatX8(tmp, scratch);
  as_xxlor_vsr(VR2, src.encoding(), src.encoding());
  as_xxlor_vsr(VR3, scratch.encoding(), scratch.encoding());
  as_vmuleuh(0, 2, 3);
  as_xxlor_vsr(VR1, VR0, VR0);
  as_vmulouh(0, 2, 3);
  as_vadduwm(0, 1, 0);
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::sqrtFloat32x4(FloatRegister src, FloatRegister dest) {
  as_xvsqrtsp(dest, src);
}

void MacroAssembler::sqrtFloat64x2(FloatRegister src, FloatRegister dest) {
  as_xvsqrtdp(dest, src);
}

void MacroAssembler::convertInt32x4ToFloat32x4(FloatRegister src, FloatRegister dest) {
  as_xvcvsxwsp(dest, src);
}

void MacroAssembler::unsignedConvertInt32x4ToFloat32x4(FloatRegister src,
                                                             FloatRegister dest) {
  as_xvcvuxwsp(dest, src);
}

void MacroAssembler::convertInt32x4ToFloat64x2(FloatRegister src,
                                                FloatRegister dest) {
  // Extract low 2 i32 lanes, convert to f64, merge.
  // Save src to VR2 in case dest == src (writing dest clobbers src).
  const uint8_t VR2 = 34;
  as_xxlor_vsr(VR2, src.encoding(), src.encoding());
  UseScratchRegisterScope temps(asMasm());
  ScratchSimd128Scope scratch(*this);
  Register tmp = temps.Acquire();
  extractLaneInt32x4(0, src, tmp);
  as_extsw(tmp, tmp);
  as_mtvsrd(dest, tmp);
  as_fcfid(dest, dest);
  // Re-extract lane 1 from saved copy
  as_xxlor_vsr(scratch.encoding(), VR2, VR2);
  extractLaneInt32x4(1, scratch, tmp);
  as_extsw(tmp, tmp);
  as_mtvsrd(scratch, tmp);
  as_fcfid(scratch, scratch);
  as_xxpermdi(dest, scratch, dest, 0);
}

void MacroAssembler::unsignedConvertInt32x4ToFloat64x2(FloatRegister src,
                                                        FloatRegister dest) {
  const uint8_t VR2 = 34;
  as_xxlor_vsr(VR2, src.encoding(), src.encoding());
  UseScratchRegisterScope temps(asMasm());
  ScratchSimd128Scope scratch(*this);
  Register tmp = temps.Acquire();
  extractLaneInt32x4(0, src, tmp);
  as_rldicl(tmp, tmp, 0, 32);
  as_mtvsrd(dest, tmp);
  as_fcfidu(dest, dest);
  as_xxlor_vsr(scratch.encoding(), VR2, VR2);
  extractLaneInt32x4(1, scratch, tmp);
  as_rldicl(tmp, tmp, 0, 32);
  as_mtvsrd(scratch, tmp);
  as_fcfidu(scratch, scratch);
  as_xxpermdi(dest, scratch, dest, 0);
}

void MacroAssembler::truncSatFloat32x4ToInt32x4(FloatRegister src, FloatRegister dest) {
  // xvcvspsxws gives INT32_MIN for NaN, but Wasm requires 0.
  ScratchSimd128Scope scratch(*this);
  as_xvcmpeqsp(scratch, src, src);  // ~0 for non-NaN, 0 for NaN
  as_xvcvspsxws(dest, src);
  as_xxland(dest, dest, scratch);   // zero NaN lanes
}

void MacroAssembler::truncSatFloat64x2ToInt32x4(FloatRegister src, FloatRegister dest,
                                         FloatRegister temp) {
  // Convert 2 f64 lanes to 2 i32 lanes (saturating truncation), zero lanes 2-3.
  // fctiwz: f64→i32, truncate toward zero, saturate at INT32_MIN/MAX.
  // NaN → INT32_MIN on PPC, but Wasm requires NaN → 0.
  // Save src to VR2 in case dest==src (ZeroSimd128 would clobber src).
  UseScratchRegisterScope temps(asMasm());
  ScratchSimd128Scope scratch(*this);
  Register tmp = temps.Acquire();
  as_xxlor_vsr(34, src.encoding(), src.encoding());  // VR2 = src
  ZeroSimd128(*this, dest);
  // Use VR2 as input source for both lanes.
  // Lane 0: extract from VR2
  as_xxlor_vsr(scratch.encoding(), 34, 34);
  extractLaneFloat64x2(0, scratch, scratch);
  as_fcmpu(scratch, scratch);
  as_fctiwz(scratch, scratch);
  as_mfvsrd(tmp, scratch);
  Label notNaN0;
  ma_b(DoubleOrdered, &notNaN0);
  xs_li(tmp, 0);
  bind(&notNaN0);
  replaceLaneInt32x4(0, tmp, dest);
  // Lane 1: extract from VR2
  as_xxlor_vsr(scratch.encoding(), 34, 34);
  extractLaneFloat64x2(1, scratch, scratch);
  as_fcmpu(scratch, scratch);
  as_fctiwz(scratch, scratch);
  as_mfvsrd(tmp, scratch);
  Label notNaN1;
  ma_b(DoubleOrdered, &notNaN1);
  xs_li(tmp, 0);
  bind(&notNaN1);
  replaceLaneInt32x4(1, tmp, dest);
}

void MacroAssembler::unsignedTruncSatFloat64x2ToInt32x4(FloatRegister src,
                                                         FloatRegister dest,
                                                         FloatRegister temp) {
  // fctiduz: f64→u64 with truncation. Saturates at 0/UINT64_MAX.
  // But Wasm wants u32 saturation: values > UINT32_MAX → 0xFFFFFFFF.
  // NaN → 0 (fctiduz gives 0 for NaN on PPC, verified empirically).
  // Save src to VR2 in case dest==src.
  UseScratchRegisterScope temps(asMasm());
  ScratchSimd128Scope scratch(*this);
  Register tmp = temps.Acquire();
  as_xxlor_vsr(34, src.encoding(), src.encoding());
  ZeroSimd128(*this, dest);
  // Lane 0
  as_xxlor_vsr(scratch.encoding(), 34, 34);
  extractLaneFloat64x2(0, scratch, scratch);
  as_fctiduz(scratch, scratch);
  as_mfvsrd(tmp, scratch);
  // Saturate to u32: if tmp > 0xFFFFFFFF, set to 0xFFFFFFFF.
  {
    Label noClamp;
    x_srdi(tmp, tmp, 32);        // tmp = upper 32 bits
    as_cmpldi(tmp, 0);           // if upper == 0, fits in u32
    // Reload tmp from FPR for the fits-in-u32 case
    as_mfvsrd(tmp, scratch);
    ma_b(Assembler::Equal, &noClamp);
    xs_li(tmp, -1);              // 0xFFFFFFFF...
    bind(&noClamp);
  }
  replaceLaneInt32x4(0, tmp, dest);
  // Lane 1
  as_xxlor_vsr(scratch.encoding(), 34, 34);
  extractLaneFloat64x2(1, scratch, scratch);
  as_fctiduz(scratch, scratch);
  as_mfvsrd(tmp, scratch);
  // Saturate to u32: if tmp > 0xFFFFFFFF, set to 0xFFFFFFFF.
  {
    Label noClamp;
    x_srdi(tmp, tmp, 32);
    as_cmpldi(tmp, 0);
    as_mfvsrd(tmp, scratch);
    ma_b(Assembler::Equal, &noClamp);
    xs_li(tmp, -1);
    bind(&noClamp);
  }
  replaceLaneInt32x4(1, tmp, dest);
}

void MacroAssembler::truncFloat32x4ToInt32x4Relaxed(FloatRegister src,
                                                          FloatRegister dest) {
  truncSatFloat32x4ToInt32x4(src, dest);
}

void MacroAssembler::unsignedTruncFloat32x4ToInt32x4Relaxed(FloatRegister src,
                                                                  FloatRegister dest) {
  unsignedTruncSatFloat32x4ToInt32x4(src, dest);
}

void MacroAssembler::truncFloat64x2ToInt32x4Relaxed(FloatRegister src,
                                                    FloatRegister dest) {
  truncSatFloat64x2ToInt32x4(src, dest, ScratchSimd128Reg);
}

void MacroAssembler::unsignedTruncFloat64x2ToInt32x4Relaxed(FloatRegister src,
                                                            FloatRegister dest) {
  unsignedTruncSatFloat64x2ToInt32x4(src, dest, ScratchSimd128Reg);
}

void MacroAssembler::convertFloat64x2ToFloat32x4(FloatRegister src,
                                                  FloatRegister dest) {
  // Convert 2 f64 lanes to 2 f32 lanes in the low half, zero the high half.
  // Save src to VR2 in case dest == src.
  const uint8_t VR2 = 34;
  as_xxlor_vsr(VR2, src.encoding(), src.encoding());
  if (HasPOWER9()) {
    ScratchSimd128Scope scratch(*this);
    ZeroSimd128(*this, dest);
    // Extract and convert each lane using the saved copy.
    as_xxlor_vsr(scratch.encoding(), VR2, VR2);
    extractLaneFloat64x2(0, scratch, scratch);
    as_xscvdpsp(scratch, scratch);
    as_xxinsertw(dest, scratch, 12);
    as_xxlor_vsr(scratch.encoding(), VR2, VR2);
    extractLaneFloat64x2(1, scratch, scratch);
    as_xscvdpsp(scratch, scratch);
    as_xxinsertw(dest, scratch, 8);
    return;
  }
  // POWER8: extract each lane, convert to single, combine via GPR, place
  // both in the low 64 bits of dest with the high 64 bits zeroed.
  // xscvdpsp lands the single at BE bits 0..31 of the destination FPR
  // (= the high 32 bits of the GPR after mfvsrd of BE dw0).
  UseScratchRegisterScope temps(asMasm());
  ScratchSimd128Scope scratch(*this);
  Register gprLo = temps.Acquire();
  Register gprHi = temps.Acquire();

  // Lane 0 (LE dw0 = BE dw1): swap halves so it lands in BE dw0 for xscvdpsp.
  as_xxlor_vsr(scratch.encoding(), VR2, VR2);
  as_xxpermdi(scratch, scratch, scratch, 2);
  as_xscvdpsp(scratch, scratch);
  as_mfvsrd(gprLo, scratch);
  x_srdi(gprLo, gprLo, 32);  // single → low 32 bits

  // Lane 1 (LE dw1 = BE dw0): already in BE dw0.
  as_xxlor_vsr(scratch.encoding(), VR2, VR2);
  as_xscvdpsp(scratch, scratch);
  as_mfvsrd(gprHi, scratch);
  as_rldicr(gprHi, gprHi, 0, 31);  // clear low 32 bits, keep high 32

  as_or_(gprLo, gprLo, gprHi);  // gprLo = (lane1_single << 32) | lane0_single

  // Place at LE dw0 (BE dw1) with BE dw0 = 0.
  ZeroSimd128(*this, dest);
  as_mtvsrd(scratch, gprLo);                // scratch BE dw0 = combined, dw1 undef
  as_xxpermdi(dest, dest, scratch, 0);      // dest BE dw0 = 0, BE dw1 = combined
}

void MacroAssembler::convertFloat32x4ToFloat64x2(FloatRegister src,
                                                  FloatRegister dest) {
  // Promote low 2 f32 lanes to 2 f64 lanes.
  // Use xscvspdp (with NaN quieting) instead of xscvspdpn.
  // Wasm spec requires signaling NaN → arithmetic (quiet) NaN.
  // Save src in case dest == src.
  const uint8_t VR2 = 34;
  as_xxlor_vsr(VR2, src.encoding(), src.encoding());
  ScratchSimd128Scope scratch(*this);
  // Lane 0: BE word 3 = LE word 0
  as_xxspltw(scratch, src, 3);
  as_xscvspdp(scratch, scratch);
  // Lane 1: BE word 2 = LE word 1 (use saved src)
  as_xxlor_vsr(dest.encoding(), VR2, VR2);
  as_xxspltw(dest, dest, 2);
  as_xscvspdp(dest, dest);
  // Merge: xxpermdi(dest, lane1_dw0, lane0_dw0, 0) in BE = [lane0, lane1] in LE
  as_xxpermdi(dest, dest, scratch, 0);
}

void MacroAssembler::unsignedNarrowInt16x8(FloatRegister lhs, FloatRegister rhs,
                                    FloatRegister dest) {
  // On LE, VMX pack swaps operand order vs Wasm convention.
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vpkshus), rhs, lhs, dest);
}

void MacroAssembler::unsignedNarrowInt32x4(FloatRegister lhs, FloatRegister rhs,
                                    FloatRegister dest) {
  // On LE, VMX pack swaps operand order vs Wasm convention.
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vpkswus), rhs, lhs, dest);
}

void MacroAssembler::widenLowInt8x16(FloatRegister src, FloatRegister dest) {
  // On PPC64 LE, raw vupklsb unpacks the LOW Wasm lanes (not vupkhsb).
  // GCC vec_unpackh maps to vupklsb on LE (swapped from BE naming).
  // Verified empirically: raw vupklsb([1..8,-1..-8]) = [1,2,3,4,5,6,7,8].
  EmitVmxUnary(*this,
      [](Assembler& a, uint8_t vrt, uint8_t vrb) { a.as_vupklsb(vrt, vrb); },
      src, dest);
}

void MacroAssembler::widenHighInt8x16(FloatRegister src, FloatRegister dest) {
  // On PPC64 LE, raw vupkhsb unpacks the HIGH Wasm lanes.
  EmitVmxUnary(*this,
      [](Assembler& a, uint8_t vrt, uint8_t vrb) { a.as_vupkhsb(vrt, vrb); },
      src, dest);
}

void MacroAssembler::unsignedWidenLowInt8x16(FloatRegister src, FloatRegister dest) {
  zeroExtend8x16To16x8(src, dest);
}

void MacroAssembler::unsignedWidenHighInt8x16(FloatRegister src, FloatRegister dest) {
  // Unsigned widen high: interleave high bytes with zero bytes.
  const uint8_t VR0 = 32, VR1 = 33;
  as_xxlor_vsr(VR0, src.encoding(), src.encoding());
  as_xxlxor(dest, dest, dest);
  as_xxlor_vsr(VR1, dest.encoding(), dest.encoding());
  as_vmrghb(0, 1, 0);
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::widenLowInt16x8(FloatRegister src, FloatRegister dest) {
  // On PPC64 LE, raw vupklsh unpacks LOW Wasm lanes (GCC swaps h/l on LE).
  EmitVmxUnary(*this,
      [](Assembler& a, uint8_t vrt, uint8_t vrb) { a.as_vupklsh(vrt, vrb); },
      src, dest);
}

void MacroAssembler::widenHighInt16x8(FloatRegister src, FloatRegister dest) {
  EmitVmxUnary(*this,
      [](Assembler& a, uint8_t vrt, uint8_t vrb) { a.as_vupkhsh(vrt, vrb); },
      src, dest);
}

void MacroAssembler::unsignedWidenLowInt16x8(FloatRegister src, FloatRegister dest) {
  zeroExtend16x8To32x4(src, dest);
}

void MacroAssembler::unsignedWidenHighInt16x8(FloatRegister src, FloatRegister dest) {
  const uint8_t VR0 = 32, VR1 = 33;
  as_xxlor_vsr(VR0, src.encoding(), src.encoding());
  as_xxlxor(dest, dest, dest);
  as_xxlor_vsr(VR1, dest.encoding(), dest.encoding());
  as_vmrghh(0, 1, 0);
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::widenLowInt32x4(FloatRegister src, FloatRegister dest) {
  // On PPC64 LE, raw vupklsw unpacks LOW Wasm lanes.
  EmitVmxUnary(*this,
      [](Assembler& a, uint8_t vrt, uint8_t vrb) { a.as_vupklsw(vrt, vrb); },
      src, dest);
}

void MacroAssembler::unsignedWidenLowInt32x4(FloatRegister src, FloatRegister dest) {
  zeroExtend32x4To64x2(src, dest);
}

void MacroAssembler::widenHighInt32x4(FloatRegister src, FloatRegister dest) {
  EmitVmxUnary(*this,
      [](Assembler& a, uint8_t vrt, uint8_t vrb) { a.as_vupkhsw(vrt, vrb); },
      src, dest);
}

void MacroAssembler::unsignedWidenHighInt32x4(FloatRegister src, FloatRegister dest) {
  const uint8_t VR0 = 32, VR1 = 33;
  as_xxlor_vsr(VR0, src.encoding(), src.encoding());
  as_xxlxor(dest, dest, dest);
  as_xxlor_vsr(VR1, dest.encoding(), dest.encoding());
  as_vmrghw(0, 1, 0);
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}

void MacroAssembler::pseudoMinFloat32x4(FloatRegister rhsOrRhsDest,
                                 FloatRegister lhsOrLhsDest) {
  // pmin: result[i] = rhs[i] < lhs[i] ? rhs[i] : lhs[i]
  // xvcmpgtsp(mask, lhs, rhs) → 1 where lhs > rhs (i.e., rhs < lhs)
  // xxsel: mask=1 → XB=rhs. mask=0 → XA=lhs.
  // Result goes to lhsOrLhsDest (second param).
  ScratchSimd128Scope scratch(*this);
  as_xvcmpgtsp(scratch, lhsOrLhsDest, rhsOrRhsDest);
  as_xxsel(lhsOrLhsDest, lhsOrLhsDest, rhsOrRhsDest, scratch);
}

void MacroAssembler::pseudoMinFloat32x4(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  // pmin(lhs, rhs) = rhs < lhs ? rhs : lhs
  // Inline to handle dest aliasing with either operand.
  ScratchSimd128Scope scratch(*this);
  as_xvcmpgtsp(scratch, lhs, rhs);
  // mask=1 where lhs > rhs. XC=1 → select XB=rhs. XC=0 → select XA=lhs.
  as_xxsel(dest, lhs, rhs, scratch);
}

void MacroAssembler::pseudoMinFloat64x2(FloatRegister rhsOrRhsDest,
                                 FloatRegister lhsOrLhsDest) {
  ScratchSimd128Scope scratch(*this);
  as_xvcmpgtdp(scratch, lhsOrLhsDest, rhsOrRhsDest);
  as_xxsel(lhsOrLhsDest, lhsOrLhsDest, rhsOrRhsDest, scratch);
}

void MacroAssembler::pseudoMinFloat64x2(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  as_xvcmpgtdp(scratch, lhs, rhs);
  as_xxsel(dest, lhs, rhs, scratch);
}

void MacroAssembler::pseudoMaxFloat32x4(FloatRegister rhsOrRhsDest,
                                 FloatRegister lhsOrLhsDest) {
  ScratchSimd128Scope scratch(*this);
  as_xvcmpgtsp(scratch, rhsOrRhsDest, lhsOrLhsDest);
  as_xxsel(lhsOrLhsDest, lhsOrLhsDest, rhsOrRhsDest, scratch);
}

void MacroAssembler::pseudoMaxFloat32x4(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  // pmax(lhs, rhs) = lhs < rhs ? rhs : lhs
  ScratchSimd128Scope scratch(*this);
  as_xvcmpgtsp(scratch, rhs, lhs);
  // mask=1 where rhs > lhs (lhs < rhs). XC=1 → select XB=rhs. XC=0 → select XA=lhs.
  as_xxsel(dest, lhs, rhs, scratch);
}

void MacroAssembler::pseudoMaxFloat64x2(FloatRegister rhsOrRhsDest,
                                 FloatRegister lhsOrLhsDest) {
  ScratchSimd128Scope scratch(*this);
  as_xvcmpgtdp(scratch, rhsOrRhsDest, lhsOrLhsDest);
  as_xxsel(lhsOrLhsDest, lhsOrLhsDest, rhsOrRhsDest, scratch);
}

void MacroAssembler::pseudoMaxFloat64x2(FloatRegister lhs, FloatRegister rhs,
                                 FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  as_xvcmpgtdp(scratch, rhs, lhs);
  as_xxsel(dest, lhs, rhs, scratch);
}

void MacroAssembler::dotInt8x16Int7x16(FloatRegister lhs, FloatRegister rhs,
                                       FloatRegister dest) {
  // result[k] = lhs[2k]*rhs[2k] + lhs[2k+1]*rhs[2k+1] for k=0..7
  // vmulesb/vmulosb give even/odd byte products as i16; sum = adjacent
  // pairs. Keep both products in VR space and add inline rather than
  // round-tripping each through dest + a scratch128 + addInt16x8
  // (which would re-stage everything via VR0/VR1). Saves 4 insns vs the
  // previous 10-insn version.
  //
  // Stage operands into VR2/VR3 once; the writes are read-only after,
  // so dest-aliasing of lhs or rhs is naturally handled.
  as_xxlor_vsr(34, lhs.encoding(), lhs.encoding());  // VR2 = lhs
  as_xxlor_vsr(35, rhs.encoding(), rhs.encoding());  // VR3 = rhs
  as_vmulesb(0, 2, 3);                                // VR0 = even products (i16)
  as_vmulosb(1, 2, 3);                                // VR1 = odd products (i16)
  as_vadduhm(0, 0, 1);                                // VR0 = pairwise sums (i16x8)
  as_xxlor_vsr(dest.encoding(), 32, 32);              // dest = VR0
}

void MacroAssembler::ceilFloat32x4(FloatRegister src, FloatRegister dest) {
  as_xvrspip(dest, src);
}

void MacroAssembler::ceilFloat64x2(FloatRegister src, FloatRegister dest) {
  as_xvrdpip(dest, src);
}

void MacroAssembler::floorFloat32x4(FloatRegister src, FloatRegister dest) {
  as_xvrspim(dest, src);
}

void MacroAssembler::floorFloat64x2(FloatRegister src, FloatRegister dest) {
  as_xvrdpim(dest, src);
}

void MacroAssembler::truncFloat32x4(FloatRegister src, FloatRegister dest) {
  as_xvrspiz(dest, src);
}

void MacroAssembler::truncFloat64x2(FloatRegister src, FloatRegister dest) {
  as_xvrdpiz(dest, src);
}

void MacroAssembler::nearestFloat32x4(FloatRegister src, FloatRegister dest) {
  as_xvrspic(dest, src);
}

void MacroAssembler::nearestFloat64x2(FloatRegister src, FloatRegister dest) {
  as_xvrdpic(dest, src);
}

void MacroAssembler::fnmaFloat32x4(FloatRegister src1, FloatRegister src2,
                                   FloatRegister srcDest) {
  as_xvnmsubasp(srcDest, src1, src2);
}

void MacroAssembler::fnmaFloat64x2(FloatRegister src1, FloatRegister src2,
                                   FloatRegister srcDest) {
  as_xvnmsubadp(srcDest, src1, src2);
}

void MacroAssembler::minFloat32x4Relaxed(FloatRegister src,
                                           FloatRegister srcDest) {
  as_xvminsp(srcDest, srcDest, src);
}

void MacroAssembler::minFloat32x4Relaxed(FloatRegister lhs, FloatRegister rhs,
                                         FloatRegister dest) {
  as_xvminsp(dest, lhs, rhs);
}

void MacroAssembler::maxFloat32x4Relaxed(FloatRegister src,
                                           FloatRegister srcDest) {
  as_xvmaxsp(srcDest, srcDest, src);
}

void MacroAssembler::maxFloat32x4Relaxed(FloatRegister lhs, FloatRegister rhs,
                                         FloatRegister dest) {
  as_xvmaxsp(dest, lhs, rhs);
}

void MacroAssembler::minFloat64x2Relaxed(FloatRegister src,
                                           FloatRegister srcDest) {
  as_xvmindp(srcDest, srcDest, src);
}

void MacroAssembler::minFloat64x2Relaxed(FloatRegister lhs, FloatRegister rhs,
                                         FloatRegister dest) {
  as_xvmindp(dest, lhs, rhs);
}

void MacroAssembler::maxFloat64x2Relaxed(FloatRegister src,
                                           FloatRegister srcDest) {
  as_xvmaxdp(srcDest, srcDest, src);
}

void MacroAssembler::maxFloat64x2Relaxed(FloatRegister lhs, FloatRegister rhs,
                                         FloatRegister dest) {
  as_xvmaxdp(dest, lhs, rhs);
}

void MacroAssembler::q15MulrInt16x8Relaxed(FloatRegister lhs,
                                             FloatRegister rhs,
                                             FloatRegister dest) {
  q15MulrSatInt16x8(lhs, rhs, dest);
}




// x86_shared SIMD overloads with temp registers — PPC64 stubs
void MacroAssembler::popcntInt8x16(FloatRegister src, FloatRegister dest,
                                    FloatRegister temp) {
  popcntInt8x16(src, dest);
}

void MacroAssembler::unsignedTruncSatFloat32x4ToInt32x4(FloatRegister src,
                                                              FloatRegister dest,
                                                              FloatRegister temp) {
  as_xvcvspuxws(dest, src);
}

void MacroAssembler::dotInt8x16Int7x16ThenAdd(FloatRegister lhs,
                                               FloatRegister rhs,
                                               FloatRegister dest,
                                               FloatRegister temp) {
  // dot_then_add(lhs, rhs, dest) using temp as scratch.
  // Use VR space to avoid f0 clobbering chains.
  as_xxlor_vsr(34, lhs.encoding(), lhs.encoding());
  as_xxlor_vsr(35, rhs.encoding(), rhs.encoding());
  as_vmulesb(4, 2, 3);  // VR4 = even byte products
  as_vmulosb(5, 2, 3);  // VR5 = odd byte products
  as_vadduhm(2, 4, 5);  // VR2 = i16 dot
  // Pairwise i16→i32: multiply by splat(1) hw
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  movePtr(ImmWord(1), tmp);
  splatX8(tmp, ScratchSimd128Reg);
  as_xxlor_vsr(35, ScratchSimd128Reg.encoding(), ScratchSimd128Reg.encoding());
  as_vmulesh(4, 2, 3);
  as_vmulosh(5, 2, 3);
  as_vadduwm(2, 4, 5);  // VR2 = i32 pairwise sums
  // Add to dest
  as_xxlor_vsr(ScratchSimd128Reg.encoding(), 34, 34);
  addInt32x4(dest, ScratchSimd128Reg, dest);
}

// Additional SIMD stubs (arm64-only and x86/x64 patterns)

void MacroAssembler::blendInt8x16(const uint8_t lanes[16], FloatRegister lhs,
                                  FloatRegister rhs, FloatRegister dest) {
  int8_t mask[16];
  for (int i = 0; i < 16; i++) {
    mask[i] = lanes[i] ? -1 : 0;
  }
  ScratchSimd128Scope scratch(*this);
  loadConstantSimd128(SimdConstant::CreateX16(mask), scratch);
  as_xxsel(dest, lhs, rhs, scratch);
}

void MacroAssembler::permuteInt16x8(const uint16_t lanes[8], FloatRegister src,
                                    FloatRegister dest) {
  uint8_t shuffleLanes[16];
  for (unsigned i = 0; i < 8; i++) {
    shuffleLanes[i*2] = lanes[i] * 2;
    shuffleLanes[i*2+1] = lanes[i] * 2 + 1;
  }
  shuffleInt8x16(shuffleLanes, src, src, dest);
}

void MacroAssembler::rotateRightSimd128(FloatRegister src, FloatRegister dest,
                                        uint32_t shift) {
  MOZ_ASSERT(shift < 16);
  if (shift == 0) {
    moveSimd128(src, dest);
    return;
  }
  // vsldoi VRT,VRA,VRB,SH: concatenate VRA||VRB, take bytes [SH..SH+15].
  // Rotate right by N = vsldoi(src, src, 16-N).
  FloatRegister vr0 = ScratchSimd128Reg;
  as_xxlor_vsr(32, src.encoding(), src.encoding());
  as_vsldoi(vr0, vr0, vr0, 16 - shift);
  as_xxlor_vsr(dest.encoding(), 32, 32);
}

void MacroAssembler::mulInt64x2(FloatRegister lhs, FloatRegister rhs,
                                FloatRegister dest, FloatRegister temp1,
                                FloatRegister temp2) {
  // i64x2.mul: no single VMX instruction. Use GPR scalar multiply.
  // Save lhs and rhs to VR space (VSR32-33) to avoid aliasing issues.
  // dest, temp1, temp2 may all alias lhs/rhs.
  UseScratchRegisterScope temps(asMasm());
  Register a = temps.Acquire();
  Register b = temps.Acquire();
  as_xxlor_vsr(32, lhs.encoding(), lhs.encoding());
  as_xxlor_vsr(33, rhs.encoding(), rhs.encoding());
  // Lane 0: extract from VR space via mfvsrd (reads dw0 = lane 1)
  // For lane 0 (dw1), need xxpermdi swap first.
  // Actually, use extractLane which handles this correctly.
  // But extractLane may clobber ScratchSimd128Reg.
  // Safest: extract directly from VR copies.
  // mfvsrd gets dw0 = lane 1. For lane 0, need mfvsrld or swap+mfvsrd.
  if (HasPOWER9()) {
    as_mfvsrld(a, lhs);
    as_mfvsrld(b, rhs);
  } else {
    ScratchSimd128Scope scratch(*this);
    as_xxpermdi(scratch, lhs, lhs, 2);
    as_mfvsrd(a, scratch);
    as_xxpermdi(scratch, rhs, rhs, 2);
    as_mfvsrd(b, scratch);
  }
  as_mulld(a, a, b);
  as_mtvsrd(dest, a);
  // Lane 1: mfvsrd gets dw0 = lane 1. Restore from VR space.
  as_xxlor_vsr(temp1.encoding(), 32, 32);
  as_mfvsrd(a, temp1);
  as_xxlor_vsr(temp1.encoding(), 33, 33);
  as_mfvsrd(b, temp1);
  as_mulld(a, a, b);
  as_mtvsrd(temp1, a);
  as_xxpermdi(dest, temp1, dest, 0);
}

void MacroAssembler::bitwiseAndNotSimd128(FloatRegister lhs, FloatRegister rhs,
                                          FloatRegister dest) {
  // andnot(lhs, rhs) = lhs & ~rhs = xxlandc(lhs, rhs)
  as_xxlandc(dest, lhs, rhs);
}

void MacroAssembler::bitwiseSelectSimd128(FloatRegister onTrue,
                                          FloatRegister onFalse,
                                          FloatRegister maskDest) {
  // result = (onTrue & mask) | (onFalse & ~mask)
  // xxsel: XC=0→XA, XC=1→XB → XT = (XA & ~XC) | (XB & XC)
  // Need XA=onFalse, XB=onTrue, XC=mask.
  as_xxsel(maskDest, onFalse, onTrue, maskDest);
}

void MacroAssembler::popcntInt8x16(FloatRegister src, FloatRegister dest) {
  EmitVmxUnary(*this,
      [](Assembler& a, uint8_t vrt, uint8_t vrb) { a.as_vpopcntb(vrt, vrb); },
      src, dest);
}

void MacroAssembler::bitmaskInt8x16(FloatRegister src, Register dest,
                                    FloatRegister temp) {
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  xs_li(dest, 0);
  for (unsigned i = 0; i < 16; i++) {
    unsignedExtractLaneInt8x16(i, src, tmp);
    x_srdi(tmp, tmp, 7);
    if (i > 0) {
      x_sldi(tmp, tmp, i);
    }
    as_or_(dest, dest, tmp);
  }
}

void MacroAssembler::bitmaskInt16x8(FloatRegister src, Register dest,
                                    FloatRegister temp) {
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  xs_li(dest, 0);
  for (unsigned i = 0; i < 8; i++) {
    unsignedExtractLaneInt16x8(i, src, tmp);
    x_srdi(tmp, tmp, 15);
    if (i > 0) {
      x_sldi(tmp, tmp, i);
    }
    as_or_(dest, dest, tmp);
  }
}

void MacroAssembler::bitmaskInt32x4(FloatRegister src, Register dest,
                                    FloatRegister temp) {
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  xs_li(dest, 0);
  for (unsigned i = 0; i < 4; i++) {
    extractLaneInt32x4(i, src, tmp);
    // extractLaneInt32x4 may leave stale upper 32 bits.
    as_rldicl(tmp, tmp, 0, 32);
    x_srdi(tmp, tmp, 31);
    if (i > 0) {
      x_sldi(tmp, tmp, i);
    }
    as_or_(dest, dest, tmp);
  }
}

void MacroAssembler::bitmaskInt64x2(FloatRegister src, Register dest,
                             FloatRegister temp) {
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  as_mfvsrd(dest, src);  // BE dw0 = LE dw1 sign bit
  x_srdi(dest, dest, 63);
  if (HasPOWER9()) {
    as_mfvsrld(tmp, src);
  } else {
    as_xxpermdi(temp, src, src, 2);
    as_mfvsrd(tmp, temp);
  }
  x_srdi(tmp, tmp, 63);
  // dest bit 1 = LE lane 1 sign, tmp bit 0 = LE lane 0 sign
  x_sldi(dest, dest, 1);
  as_or_(dest, dest, tmp);
}

void MacroAssembler::compareInt64x2(Assembler::Condition cond,
                                    FloatRegister rhs,
                                    FloatRegister lhsDest) {
  compareInt64x2(cond, lhsDest, rhs, lhsDest);
}

void MacroAssembler::compareInt64x2(Assembler::Condition cond,
                                    FloatRegister lhs, FloatRegister rhs,
                                    FloatRegister dest) {
  EmitVmxCompare(*this, cond, lhs, rhs, dest,
      VMX_BINARY_WRAPPER(vcmpequd),
      VMX_BINARY_WRAPPER(vcmpgtsd),
      VMX_BINARY_WRAPPER(vcmpgtud));
}

void MacroAssembler::minFloat32x4(FloatRegister rhs, FloatRegister lhsDest) {
  minFloat32x4(lhsDest, rhs, lhsDest);
}

void MacroAssembler::minFloat32x4(FloatRegister lhs, FloatRegister rhs,
                           FloatRegister dest) {
  as_xvminsp(dest, lhs, rhs);
}

void MacroAssembler::minFloat32x4(FloatRegister lhs, FloatRegister rhs,
                           FloatRegister dest, FloatRegister temp1,
                           FloatRegister temp2) {
  // Wasm min with NaN propagation.
  // Detect NaN in either operand (not via add which falsely flags inf+(-inf)).
  // Compute mask and add BEFORE min (min may clobber lhs via dest aliasing).
  as_xvcmpeqsp(temp1, lhs, lhs);
  as_xvcmpeqsp(temp2, rhs, rhs);
  as_xxland(temp1, temp1, temp2);
  as_xvaddsp(temp2, lhs, rhs);
  as_xvminsp(dest, lhs, rhs);
  as_xxsel(dest, temp2, dest, temp1);
}

void MacroAssembler::minFloat64x2(FloatRegister rhs, FloatRegister lhsDest) {
  minFloat64x2(lhsDest, rhs, lhsDest);
}

void MacroAssembler::minFloat64x2(FloatRegister lhs, FloatRegister rhs,
                           FloatRegister dest) {
  as_xvmindp(dest, lhs, rhs);
}

void MacroAssembler::minFloat64x2(FloatRegister lhs, FloatRegister rhs,
                           FloatRegister dest, FloatRegister temp1,
                           FloatRegister temp2) {
  // NaN mask and add must be computed BEFORE min (which may clobber lhs via dest).
  as_xvcmpeqdp(temp1, lhs, lhs);
  as_xvcmpeqdp(temp2, rhs, rhs);
  as_xxland(temp1, temp1, temp2);   // temp1 = ~0 when both non-NaN
  as_xvadddp(temp2, lhs, rhs);     // temp2 = add (NaN source)
  as_xvmindp(dest, lhs, rhs);      // dest = min (may clobber lhs)
  as_xxsel(dest, temp2, dest, temp1);
}

void MacroAssembler::maxFloat32x4(FloatRegister rhs, FloatRegister lhsDest) {
  maxFloat32x4(lhsDest, rhs, lhsDest);
}

void MacroAssembler::maxFloat32x4(FloatRegister lhs, FloatRegister rhs,
                           FloatRegister dest) {
  as_xvmaxsp(dest, lhs, rhs);
}

void MacroAssembler::maxFloat32x4(FloatRegister lhs, FloatRegister rhs,
                           FloatRegister dest, FloatRegister temp1,
                           FloatRegister temp2) {
  // Wasm max with NaN propagation, using temp registers.
  as_xvcmpeqsp(temp1, lhs, lhs);
  as_xvcmpeqsp(temp2, rhs, rhs);
  as_xxland(temp1, temp1, temp2);
  as_xvaddsp(temp2, lhs, rhs);
  as_xvmaxsp(dest, lhs, rhs);
  as_xxsel(dest, temp2, dest, temp1);
}

void MacroAssembler::maxFloat64x2(FloatRegister rhs, FloatRegister lhsDest) {
  maxFloat64x2(lhsDest, rhs, lhsDest);
}

void MacroAssembler::maxFloat64x2(FloatRegister lhs, FloatRegister rhs,
                           FloatRegister dest) {
  as_xvmaxdp(dest, lhs, rhs);
}

void MacroAssembler::maxFloat64x2(FloatRegister lhs, FloatRegister rhs,
                           FloatRegister dest, FloatRegister temp1,
                           FloatRegister temp2) {
  as_xvcmpeqdp(temp1, lhs, lhs);
  as_xvcmpeqdp(temp2, rhs, rhs);
  as_xxland(temp1, temp1, temp2);
  as_xvadddp(temp2, lhs, rhs);
  as_xvmaxdp(dest, lhs, rhs);
  as_xxsel(dest, temp2, dest, temp1);
}

void MacroAssembler::unsignedTruncSatFloat32x4ToInt32x4(FloatRegister src,
                                                              FloatRegister dest) {
  as_xvcvspuxws(dest, src);
}


void MacroAssembler::extractLaneInt64x2(uint32_t lane, FloatRegister src,
                                        Register64 dest) {
  MOZ_ASSERT(lane < 2);
  if (lane == 1) {
    // Lane 1 = BE dword 0 = register bits[0:63].
    as_mfvsrd(dest.reg, src);
  } else {
    // Lane 0 = BE dword 1.
    if (HasPOWER9()) {
      as_mfvsrld(dest.reg, src);
    } else {
      ScratchSimd128Scope scratch(*this);
      as_xxpermdi(scratch, src, src, 2);
      as_mfvsrd(dest.reg, scratch);
    }
  }
}

void MacroAssembler::replaceLaneInt64x2(unsigned lane, Register64 rhs,
                                        FloatRegister lhsDest) {
  MOZ_ASSERT(lane < 2);
  ScratchSimd128Scope scratch(*this);
  as_mtvsrd(scratch, rhs.reg);
  if (lane == 0) {
    // Replace dw1 (LE low = lane 0). Keep dw0 (lane 1).
    // dm=0b00: [lhsDest.dw0, scratch.dw0]
    as_xxpermdi(lhsDest, lhsDest, scratch, 0);
  } else {
    // Replace dw0 (LE high = lane 1). Keep dw1 (lane 0).
    // dm=0b01: [scratch.dw0, lhsDest.dw1]
    as_xxpermdi(lhsDest, scratch, lhsDest, 1);
  }
}


// x86_shared 3-arg overloads — linker stubs

void MacroAssembler::addFloat32x4(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  as_xvaddsp(dest, lhs, rhs);
}

void MacroAssembler::addFloat64x2(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  as_xvadddp(dest, lhs, rhs);
}

void MacroAssembler::addInt16x8(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vadduhm), lhs, rhs, dest);
}

void MacroAssembler::addInt8x16(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vaddubm), lhs, rhs, dest);
}

void MacroAssembler::divFloat32x4(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  as_xvdivsp(dest, lhs, rhs);
}

void MacroAssembler::dotInt8x16Int7x16ThenAdd(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  // dot_then_add(lhs, rhs, dest) = pairwise_widen_sum(i16x8.dot(lhs, rhs)) + dest.
  // Compute dot → VR2, then pairwise add → VR3, then add to dest.
  // Using VR space to avoid f0 clobbering chains.
  // Step 1: i16x8 dot product via vmulesb+vmulosb
  as_xxlor_vsr(34, lhs.encoding(), lhs.encoding());  // VR2 = lhs
  as_xxlor_vsr(35, rhs.encoding(), rhs.encoding());  // VR3 = rhs
  as_vmulesb(4, 2, 3);  // VR4 = even products (i16)
  as_vmulosb(5, 2, 3);  // VR5 = odd products (i16)
  // VR2 = dot = even + odd
  as_vadduhm(2, 4, 5);
  // Step 2: pairwise add i16→i32 via vmulesh+vmulosh with splat(1)
  // Build splat_hw(1) in VR3
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  movePtr(ImmWord(1), tmp);
  splatX8(tmp, ScratchSimd128Reg);
  as_xxlor_vsr(35, ScratchSimd128Reg.encoding(), ScratchSimd128Reg.encoding());
  // VR4 = even hw products, VR5 = odd hw products
  as_vmulesh(4, 2, 3);
  as_vmulosh(5, 2, 3);
  // VR2 = pairwise sum
  as_vadduwm(2, 4, 5);
  // Step 3: add to dest
  as_xxlor_vsr(ScratchSimd128Reg.encoding(), 34, 34);
  addInt32x4(dest, ScratchSimd128Reg, dest);
}

void MacroAssembler::extractLaneInt16x8(uint32_t lane, FloatRegister src,
                                        Register dest) {
  MOZ_ASSERT(lane < 8);
  ExtractLaneToGPR(*this, lane, src, dest, 2, 16);
  as_extsh(dest, dest);
}

void MacroAssembler::extractLaneInt32x4(uint32_t lane, FloatRegister src,
                                        Register dest) {
  MOZ_ASSERT(lane < 4);
  ExtractLaneToGPR(*this, lane, src, dest, 4, 32);
}

void MacroAssembler::extractLaneInt8x16(uint32_t lane, FloatRegister src,
                                        Register dest) {
  MOZ_ASSERT(lane < 16);
  ExtractLaneToGPR(*this, lane, src, dest, 1, 8);
  as_extsb(dest, dest);
}

void MacroAssembler::maxInt16x8(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmaxsh), lhs, rhs, dest);
}

void MacroAssembler::maxInt32x4(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmaxsw), lhs, rhs, dest);
}

void MacroAssembler::maxInt8x16(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmaxsb), lhs, rhs, dest);
}

void MacroAssembler::minInt8x16(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vminsb), lhs, rhs, dest);
}

void MacroAssembler::mulInt32x4(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmuluwm), lhs, rhs, dest);
}

void MacroAssembler::narrowInt16x8(FloatRegister lhs, FloatRegister rhs,
                                   FloatRegister dest) {
  // On LE, VMX pack swaps operand order vs Wasm convention.
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vpkshss), rhs, lhs, dest);
}

void MacroAssembler::splatX2(Register64 src, FloatRegister dest) {
  if (HasPOWER9()) {
    as_mtvsrdd(dest, src.reg, src.reg);
  } else {
    as_mtvsrd(dest, src.reg);
    as_xxpermdi(dest, dest, dest, 0);
  }
}

void MacroAssembler::subInt32x4(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsubuwm), lhs, rhs, dest);
}

void MacroAssembler::swizzleInt8x16(FloatRegister lhs, FloatRegister rhs,
                                    FloatRegister dest) {
  // Wasm i8x16.swizzle: result[i] = (rhs[i] < 16) ? lhs[rhs[i]] : 0.
  // PPC64 LE: ctrl = vsububs(splat(31), rhs) → max(0, 31-rhs).
  //   valid (rhs 0-15): ctrl=31-rhs (16-31) → vperm selects VRB[15-rhs] = Wasm lane rhs
  //   OOB (rhs 16-31): ctrl=31-rhs (0-15) → vperm selects VRA[x] = zero
  //   OOB (rhs ≥ 32): ctrl=0 → vperm selects VRA[0] = zero
  // Verified empirically with C test on PPC64 LE hardware.
  ScratchSimd128Scope scratch(*this);
  UseScratchRegisterScope temps(asMasm());
  Register tmp = temps.Acquire();
  movePtr(ImmWord(0x1F1F1F1F), tmp);
  splatX4(tmp, scratch);
  as_xxlor_vsr(32, rhs.encoding(), rhs.encoding());   // VR0=rhs
  as_xxlor_vsr(33, scratch.encoding(), scratch.encoding()); // VR1=splat(31)
  as_vsububs(2, 1, 0);                                // VR2=ctrl=max(0,31-rhs)
  ZeroSimd128(*this, scratch);
  as_xxlor_vsr(32, scratch.encoding(), scratch.encoding()); // VR0=zero
  as_xxlor_vsr(33, lhs.encoding(), lhs.encoding());   // VR1=data
  as_vperm(0, 0, 1, 2);                               // VR0=vperm(zero, data, ctrl)
  as_xxlor_vsr(dest.encoding(), 32, 32);               // dest=result
}
// More x86_shared 3-arg SIMD stubs

void MacroAssembler::addInt32x4(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vadduwm), lhs, rhs, dest);
}

void MacroAssembler::addInt64x2(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vaddudm), lhs, rhs, dest);
}

void MacroAssembler::addSatInt16x8(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vaddshs), lhs, rhs, dest);
}

void MacroAssembler::addSatInt8x16(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vaddsbs), lhs, rhs, dest);
}

void MacroAssembler::divFloat64x2(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  as_xvdivdp(dest, lhs, rhs);
}

void MacroAssembler::minInt16x8(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vminsh), lhs, rhs, dest);
}

void MacroAssembler::minInt32x4(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vminsw), lhs, rhs, dest);
}

void MacroAssembler::mulFloat32x4(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  as_xvmulsp(dest, lhs, rhs);
}

void MacroAssembler::mulFloat64x2(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  as_xvmuldp(dest, lhs, rhs);
}

void MacroAssembler::mulInt16x8(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  ZeroSimd128(*this, scratch);
  EmitVmxTernary(*this,
      [](Assembler& a, uint8_t vrt, uint8_t vra, uint8_t vrb, uint8_t vrc) {
        a.as_vmladduhm(vrt, vra, vrb, vrc);
      }, lhs, rhs, scratch, dest);
}

void MacroAssembler::narrowInt32x4(FloatRegister lhs, FloatRegister rhs,
                                   FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vpkswss), rhs, lhs, dest);
}

void MacroAssembler::subFloat32x4(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  as_xvsubsp(dest, lhs, rhs);
}

void MacroAssembler::subFloat64x2(FloatRegister lhs, FloatRegister rhs,
                                        FloatRegister dest) {
  as_xvsubdp(dest, lhs, rhs);
}

void MacroAssembler::subInt16x8(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsubuhm), lhs, rhs, dest);
}

void MacroAssembler::subInt64x2(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsubudm), lhs, rhs, dest);
}

void MacroAssembler::subInt8x16(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsububm), lhs, rhs, dest);
}

void MacroAssembler::subSatInt16x8(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsubshs), lhs, rhs, dest);
}

void MacroAssembler::subSatInt8x16(FloatRegister lhs, FloatRegister rhs, FloatRegister dest) {
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsubsbs), lhs, rhs, dest);
}

void MacroAssembler::widenDotInt16x8(FloatRegister lhs, FloatRegister rhs,
                                     FloatRegister dest) {
  // i32x4.dot_i16x8_s: result[k] = lhs[2k]*rhs[2k] + lhs[2k+1]*rhs[2k+1]
  // vmulesh gives even-indexed (BE) i16 products as i32.
  // vmulosh gives odd-indexed (BE) i16 products as i32.
  // Adding gives the dot product of adjacent pairs.
  // Save operands to VR2/VR3 to handle dest==lhs or dest==rhs aliasing.
  const uint8_t VR0 = 32, VR1 = 33, VR2 = 34, VR3 = 35;
  as_xxlor_vsr(VR2, lhs.encoding(), lhs.encoding());
  as_xxlor_vsr(VR3, rhs.encoding(), rhs.encoding());
  as_vmulesh(0, 2, 3);
  as_xxlor_vsr(VR1, VR0, VR0);  // VR1 = vmulesh result
  as_vmulosh(0, 2, 3);           // VR0 = vmulosh result
  as_vadduwm(0, 1, 0);           // VR0 = VR1 + VR0
  as_xxlor_vsr(dest.encoding(), VR0, VR0);
}



// Shift and FMA stubs

// splatX16 / splatX8 clobber their `src` GPR (they reuse it as a temp).
// The shared helper contract preserves `rhs` (matches ARM64's `Dup`),
// so the 8-bit and 16-bit shift helpers must copy `rhs` into a scratch
// before calling splat. The UseScratchRegisterScope pool has 2 GPRs
// (r11, r12); this caller takes one and splat takes the other — fits.
// 32-bit and 64-bit shifts call splatX4 which does NOT clobber its
// `src`, so they don't need the copy.
#define DEF_VAR_SHIFT_NARROW(helper, splatFn, vmxOp)                       \
  void MacroAssembler::helper(FloatRegister lhs, Register rhs,             \
                              FloatRegister dest) {                        \
    ScratchSimd128Scope scratch(*this);                                    \
    UseScratchRegisterScope temps(asMasm());                               \
    Register rhsCopy = temps.Acquire();                                    \
    xs_mr(rhsCopy, rhs);                                                   \
    splatFn(rhsCopy, scratch);                                             \
    EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vmxOp), lhs, scratch, dest);   \
  }

DEF_VAR_SHIFT_NARROW(leftShiftInt8x16,          splatX16, vslb)
DEF_VAR_SHIFT_NARROW(rightShiftInt8x16,         splatX16, vsrab)
DEF_VAR_SHIFT_NARROW(unsignedRightShiftInt8x16, splatX16, vsrb)
DEF_VAR_SHIFT_NARROW(leftShiftInt16x8,          splatX8,  vslh)
DEF_VAR_SHIFT_NARROW(rightShiftInt16x8,         splatX8,  vsrah)
DEF_VAR_SHIFT_NARROW(unsignedRightShiftInt16x8, splatX8,  vsrh)
#undef DEF_VAR_SHIFT_NARROW

// 32-bit and 64-bit shifts: splatX4 does not clobber its src GPR, so
// pass `rhs` directly. Output FPR uses ScratchSimd128Scope for splat
// staging.
void MacroAssembler::leftShiftInt32x4(FloatRegister lhs, Register rhs,
                                            FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  splatX4(rhs, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vslw), lhs, scratch, dest);
}

void MacroAssembler::leftShiftInt64x2(FloatRegister lhs, Register rhs,
                                            FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  splatX4(rhs, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsld), lhs, scratch, dest);
}

void MacroAssembler::rightShiftInt32x4(FloatRegister lhs, Register rhs,
                                             FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  splatX4(rhs, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsraw), lhs, scratch, dest);
}

void MacroAssembler::rightShiftInt64x2(FloatRegister lhs, Register rhs,
                                             FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  splatX4(rhs, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrad), lhs, scratch, dest);
}

void MacroAssembler::unsignedRightShiftInt32x4(FloatRegister lhs, Register rhs,
                                                     FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  splatX4(rhs, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrw), lhs, scratch, dest);
}

void MacroAssembler::unsignedRightShiftInt64x2(FloatRegister lhs, Register rhs,
                                                     FloatRegister dest) {
  ScratchSimd128Scope scratch(*this);
  splatX4(rhs, scratch);
  EmitVmxBinary(*this, VMX_BINARY_WRAPPER(vsrd), lhs, scratch, dest);
}

void MacroAssembler::fmaFloat32x4(FloatRegister src1, FloatRegister src2,
                                  FloatRegister srcDest) {
  as_xvmaddasp(srcDest, src1, src2);
}

void MacroAssembler::fmaFloat64x2(FloatRegister src1, FloatRegister src2,
                                  FloatRegister srcDest) {
  as_xvmaddadp(srcDest, src1, src2);
}

//}}} check_macroassembler_style

}  // namespace jit
}  // namespace js

#endif /* jit_ppc64_MacroAssembler_ppc64_inl_h */
