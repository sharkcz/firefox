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
  // Truncate to 32 bits (zero-extend in 64-bit register).
  as_rlwinm(dest, src.reg, 0, 0, 31);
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
  // mfvsrd gets 64 bits. Single float is in upper 32 bits of the FPR.
  // Shift right 32 to get the float bits into the low 32.
  as_mfvsrd(dest, src);
  x_srdi(dest, dest, 32);
}

void MacroAssembler::moveGPRToFloat32(Register src, FloatRegister dest) {
  // mtvsrwz puts word in bits 32:63 of VSR, but we want upper 32 for single.
  // Use mtvsrws which splats the word to both halves, making FPR single
  // correct.
  as_mtvsrws(dest, src);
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
  // Clear upper 32 bits.
  as_rldicl(reg, reg, 0, 32);
}

void MacroAssembler::notPtr(Register reg) { x_not(reg, reg); }

void MacroAssembler::andPtr(Register src, Register dest) {
  as_and_(dest, dest, src);
}

void MacroAssembler::andPtr(Imm32 imm, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord(uint32_t(imm.value)), scratch);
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
}

void MacroAssembler::or64(Imm64 imm, Register64 dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(ImmWord(imm.value), scratch);
  as_or_(dest.reg, dest.reg, scratch);
}

void MacroAssembler::or32(Register src, Register dest) {
  as_or_(dest, dest, src);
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
  if (hi == 0) {
    as_ori(dest, dest, lo);
  } else if (lo == 0) {
    as_oris(dest, dest, hi);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    movePtr(ImmWord(uimm), scratch);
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
  if (hi == 0) {
    as_xori(dest, dest, lo);
  } else if (lo == 0) {
    // No xoris that helps here; use scratch.
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    movePtr(ImmWord(uimm), scratch);
    as_xor_(dest, dest, scratch);
  } else {
    UseScratchRegisterScope temps(asMasm());
    Register scratch = temps.Acquire();
    movePtr(ImmWord(uimm), scratch);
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
  // Use addi to make stack space, stwbrx pairs, or synthesize.
  // PPC64 ISA 3.0+ has xxbrd.
  as_mtvsrd(ScratchDoubleReg, reg64.reg);
  as_xxbrd(ScratchDoubleReg, ScratchDoubleReg);
  as_mfvsrd(reg64.reg, ScratchDoubleReg);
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
}

void MacroAssembler::add32(Imm32 imm, Register src, Register dest) {
  if (src != dest) {
    xs_mr(dest, src);
  }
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
  // Emit 5-instruction load of 0 into dest; will be patched later.
  movePtr(ImmWord(0), dest);
  as_subf(dest, dest, StackPointer);
  return offset;
}

void MacroAssembler::patchSub32FromStackPtr(CodeOffset offset, Imm32 imm) {
  Instruction* inst = (Instruction*)editSrc(BufferOffset(offset.offset()));
  WriteLoad64Instructions(inst, InvalidReg, uint64_t(int64_t(imm.value)));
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
}

void MacroAssembler::sub32(const Address& src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  load32(src, scratch);
  as_subf(dest, scratch, dest);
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
}

void MacroAssembler::mulHighUnsigned32(Imm32 imm, Register src, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  MOZ_ASSERT(src != scratch);
  move32(imm, scratch);
  as_mulhwu(dest, src, scratch);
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
  // If lhs <= rhs, pick lhs; else pick rhs.
  as_isel(dest, lhs, rhs, 0, cr0);  // BI=0 => LT bit
  // But we want min: if lhs < rhs => lhs, else rhs. Use LT.
  // isel rt, ra, rb, BI: rt = (CR[BI]==1) ? ra : rb
  // CR0 LT set if lhs < rhs (signed). So isel dest, lhs, rhs, 0 gives
  // dest = (lhs<rhs) ? lhs : rhs = min.
}

void MacroAssembler::min32(Register lhs, Imm32 rhs, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  move32(rhs, scratch);
  min32(lhs, scratch, dest);
}

void MacroAssembler::max32(Register lhs, Register rhs, Register dest) {
  as_cmpw(lhs, rhs);
  // GT bit is CR0 bit 1. If lhs > rhs => lhs, else rhs.
  as_isel(dest, lhs, rhs, 1, cr0);
}

void MacroAssembler::max32(Register lhs, Imm32 rhs, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  move32(rhs, scratch);
  max32(lhs, scratch, dest);
}

void MacroAssembler::minPtr(Register lhs, Register rhs, Register dest) {
  as_cmpd(lhs, rhs);
  as_isel(dest, lhs, rhs, 0, cr0);
}

void MacroAssembler::minPtr(Register lhs, ImmWord rhs, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(rhs, scratch);
  minPtr(lhs, scratch, dest);
}

void MacroAssembler::maxPtr(Register lhs, Register rhs, Register dest) {
  as_cmpd(lhs, rhs);
  as_isel(dest, lhs, rhs, 1, cr0);
}

void MacroAssembler::maxPtr(Register lhs, ImmWord rhs, Register dest) {
  UseScratchRegisterScope temps(asMasm());
  Register scratch = temps.Acquire();
  movePtr(rhs, scratch);
  maxPtr(lhs, scratch, dest);
}

void MacroAssembler::minFloat32(FloatRegister other, FloatRegister srcDest,
                                bool handleNaN) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::minDouble(FloatRegister other, FloatRegister srcDest,
                               bool handleNaN) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::maxFloat32(FloatRegister other, FloatRegister srcDest,
                                bool handleNaN) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::maxDouble(FloatRegister other, FloatRegister srcDest,
                               bool handleNaN) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Shift functions

void MacroAssembler::lshift32(Register src, Register dest) {
  as_slw(dest, dest, src);
}

void MacroAssembler::lshift32(Imm32 imm, Register dest) {
  lshift32(imm, dest, dest);
}

void MacroAssembler::lshift32(Imm32 imm, Register src, Register dest) {
  x_slwi(dest, src, imm.value & 0x1f);
}

void MacroAssembler::flexibleLshift32(Register src, Register dest) {
  lshift32(src, dest);
}

void MacroAssembler::lshift64(Register shift, Register64 dest) {
  as_sld(dest.reg, dest.reg, shift);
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
  as_srw(dest, dest, src);
}

void MacroAssembler::rshift32(Imm32 imm, Register dest) {
  rshift32(imm, dest, dest);
}

void MacroAssembler::rshift32(Imm32 imm, Register src, Register dest) {
  x_srwi(dest, src, imm.value & 0x1f);
}

void MacroAssembler::flexibleRshift32(Register src, Register dest) {
  rshift32(src, dest);
}

void MacroAssembler::rshift32Arithmetic(Register src, Register dest) {
  as_sraw(dest, dest, src);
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
  as_srd(dest.reg, dest.reg, shift);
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
  as_srad(dest.reg, dest.reg, shift);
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
}

void MacroAssembler::rotateLeft(Imm32 count, Register input, Register dest) {
  as_rlwinm(dest, input, count.value & 31, 0, 31);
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
  as_cnttzd(dest.reg, src.reg);
}

void MacroAssembler::popcnt64(Register64 input, Register64 output,
                              Register tmp) {
  as_popcntd(output.reg, input.reg);
}

void MacroAssembler::clz32(Register src, Register dest, bool knownNotZero) {
  as_cntlzw(dest, src);
}

void MacroAssembler::ctz32(Register src, Register dest, bool knownNotZero) {
  as_cnttzw(dest, src);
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
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp16Set(Condition cond, Address lhs, Imm32 rhs,
                              Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T1, typename T2>
void MacroAssembler::cmp32Set(Condition cond, T1 lhs, T2 rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp64Set(Condition cond, Register64 lhs, Register64 rhs,
                              Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp64Set(Condition cond, Register64 lhs, Imm64 rhs,
                              Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp64Set(Condition cond, Address lhs, Register64 rhs,
                              Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp64Set(Condition cond, Address lhs, Imm64 rhs,
                              Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T1, typename T2>
void MacroAssembler::cmpPtrSet(Condition cond, T1 lhs, T2 rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Branch functions

void MacroAssembler::branch8(Condition cond, const Address& lhs, Imm32 rhs,
                             Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch8(Condition cond, const BaseIndex& lhs, Register rhs,
                             Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch16(Condition cond, const Address& lhs, Imm32 rhs,
                              Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch32(Condition cond, Register lhs, Register rhs,
                              Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch32(Condition cond, Register lhs, Imm32 imm,
                              Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch32(Condition cond, const Address& lhs, Register rhs,
                              Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch32(Condition cond, const Address& lhs, Imm32 rhs,
                              Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch32(Condition cond, const AbsoluteAddress& lhs,
                              Register rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch32(Condition cond, const AbsoluteAddress& lhs,
                              Imm32 rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch32(Condition cond, const BaseIndex& lhs, Imm32 rhs,
                              Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch32(Condition cond, wasm::SymbolicAddress addr,
                              Imm32 imm, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch64(Condition cond, Register64 lhs, Imm64 val,
                              Label* success, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch64(Condition cond, Register64 lhs, Register64 rhs,
                              Label* success, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch64(Condition cond, const Address& lhs, Imm64 val,
                              Label* success, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch64(Condition cond, const Address& lhs,
                              Register64 rhs, Label* success, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branch64(Condition cond, const Address& lhs,
                              const Address& rhs, Register scratch,
                              Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, Register rhs,
                               Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, Imm32 rhs,
                               Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, ImmPtr rhs,
                               Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, ImmGCPtr rhs,
                               Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, Register lhs, ImmWord rhs,
                               Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, const Address& lhs, Register rhs,
                               Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, const Address& lhs, ImmPtr rhs,
                               Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, const Address& lhs, ImmGCPtr rhs,
                               Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, const Address& lhs, ImmWord rhs,
                               Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, const AbsoluteAddress& lhs,
                               Register rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, const AbsoluteAddress& lhs,
                               ImmWord rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, wasm::SymbolicAddress lhs,
                               Register rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, const BaseIndex& lhs,
                               Register rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPtr(Condition cond, const BaseIndex& lhs,
                               ImmWord rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchPrivatePtr(Condition cond, const Address& lhs,
                                      Register rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchFloat(DoubleCondition cond, FloatRegister lhs,
                                 FloatRegister rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTruncateFloat32MaybeModUint32(FloatRegister src,
                                                         Register dest,
                                                         Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTruncateFloat32ToInt32(FloatRegister src,
                                                  Register dest, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchDouble(DoubleCondition cond, FloatRegister lhs,
                                  FloatRegister rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTruncateDoubleMaybeModUint32(FloatRegister src,
                                                        Register dest,
                                                        Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTruncateDoubleToInt32(FloatRegister src,
                                                 Register dest, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchInt64NotInPtrRange(Register64 src, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchUInt64NotInPtrRange(Register64 src, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::branchAdd32(Condition cond, T src, Register dest,
                                 Label* overflow) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::branchSub32(Condition cond, T src, Register dest,
                                 Label* overflow) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::branchMul32(Condition cond, T src, Register dest,
                                 Label* overflow) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::branchRshift32(Condition cond, T src, Register dest,
                                    Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchNeg32(Condition cond, Register reg, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::branchAddPtr(Condition cond, T src, Register dest,
                                  Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::branchSubPtr(Condition cond, T src, Register dest,
                                  Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchMulPtr(Condition cond, Register src, Register dest,
                                  Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchNegPtr(Condition cond, Register reg, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::decBranchPtr(Condition cond, Register lhs, Imm32 rhs,
                                  Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTest32(Condition cond, Register lhs, Register rhs,
                                  Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTest32(Condition cond, Register lhs, Imm32 rhs,
                                  Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTest32(Condition cond, const Address& lhs, Imm32 rhs,
                                  Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTest32(Condition cond, const AbsoluteAddress& lhs,
                                  Imm32 rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestPtr(Condition cond, Register lhs, Register rhs,
                                   Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestPtr(Condition cond, Register lhs, Imm32 rhs,
                                   Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestPtr(Condition cond, Register lhs, ImmWord rhs,
                                   Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestPtr(Condition cond, const Address& lhs,
                                   Imm32 rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTest64(Condition cond, Register64 lhs,
                                  Register64 rhs, Register temp, Label* success,
                                  Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTest64(Condition cond, Register64 lhs, Imm64 rhs,
                                  Label* success, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Value-type branch functions

void MacroAssembler::branchTestUndefined(Condition cond, Register tag,
                                         Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestUndefined(Condition cond,
                                         const ValueOperand& value,
                                         Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestUndefined(Condition cond, const Address& address,
                                         Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestUndefined(Condition cond,
                                         const BaseIndex& address,
                                         Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestInt32(Condition cond, Register tag,
                                     Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestInt32(Condition cond, const ValueOperand& value,
                                     Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestInt32(Condition cond, const Address& address,
                                     Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestInt32(Condition cond, const BaseIndex& address,
                                     Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestInt32Truthy(bool b, const ValueOperand& value,
                                           Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestDouble(Condition cond, Register tag,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestDouble(Condition cond, const ValueOperand& value,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestDouble(Condition cond, const Address& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestDouble(Condition cond, const BaseIndex& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestDoubleTruthy(bool b, FloatRegister value,
                                            Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestNumber(Condition cond, Register tag,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestNumber(Condition cond, const ValueOperand& value,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBoolean(Condition cond, Register tag,
                                       Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBoolean(Condition cond,
                                       const ValueOperand& value,
                                       Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBoolean(Condition cond, const Address& address,
                                       Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBoolean(Condition cond, const BaseIndex& address,
                                       Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBooleanTruthy(bool b, const ValueOperand& value,
                                             Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestString(Condition cond, Register tag,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestString(Condition cond, const ValueOperand& value,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestString(Condition cond, const Address& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestString(Condition cond, const BaseIndex& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestStringTruthy(bool b, const ValueOperand& value,
                                            Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestSymbol(Condition cond, Register tag,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestSymbol(Condition cond, const ValueOperand& value,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestSymbol(Condition cond, const BaseIndex& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestSymbol(Condition cond, const Address& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBigInt(Condition cond, Register tag,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBigInt(Condition cond, const ValueOperand& value,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBigInt(Condition cond, const Address& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBigInt(Condition cond, const BaseIndex& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestBigIntTruthy(bool b, const ValueOperand& value,
                                            Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestNull(Condition cond, Register tag,
                                    Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestNull(Condition cond, const ValueOperand& value,
                                    Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestNull(Condition cond, const Address& address,
                                    Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestNull(Condition cond, const BaseIndex& address,
                                    Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestObject(Condition cond, Register tag,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestObject(Condition cond, const ValueOperand& value,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestObject(Condition cond, const Address& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestObject(Condition cond, const BaseIndex& address,
                                      Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestPrimitive(Condition cond,
                                         const ValueOperand& value,
                                         Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestGCThing(Condition cond, const Address& address,
                                       Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestGCThing(Condition cond, const BaseIndex& address,
                                       Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestGCThing(Condition cond,
                                       const ValueOperand& address,
                                       Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::branchTestGCThingImpl(Condition cond, const T& address,
                                           Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestPrimitive(Condition cond, Register tag,
                                         Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestMagic(Condition cond, Register tag,
                                     Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestMagic(Condition cond, const Address& address,
                                     Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestMagic(Condition cond, const BaseIndex& address,
                                     Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestMagic(Condition cond, const ValueOperand& value,
                                     Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::branchTestMagic(Condition cond, const Address& valaddr,
                                     JSWhyMagic why, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::branchTestValue(Condition cond, const T& lhs,
                                     const ValueOperand& rhs, Label* label) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Test-set functions

template <typename T>
void MacroAssembler::testNumberSet(Condition cond, const T& src,
                                   Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::testBooleanSet(Condition cond, const T& src,
                                    Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::testStringSet(Condition cond, const T& src,
                                   Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::testSymbolSet(Condition cond, const T& src,
                                   Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <typename T>
void MacroAssembler::testBigIntSet(Condition cond, const T& src,
                                   Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Computed address / conditional move / conditional load

void MacroAssembler::branchToComputedAddress(const BaseIndex& addr) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp32Move32(Condition cond, Register lhs, Imm32 rhs,
                                 Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp32Move32(Condition cond, Register lhs, Register rhs,
                                 Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp32Move32(Condition cond, Register lhs,
                                 const Address& rhs, Register src,
                                 Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp32MovePtr(Condition cond, Register lhs, Imm32 rhs,
                                  Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmpPtrMovePtr(Condition cond, Register lhs, Imm32 rhs,
                                   Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmpPtrMovePtr(Condition cond, Register lhs, Register rhs,
                                   Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmpPtrMovePtr(Condition cond, Register lhs,
                                   const Address& rhs, Register src,
                                   Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp32Load32(Condition cond, Register lhs,
                                 const Address& rhs, const Address& src,
                                 Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp32Load32(Condition cond, Register lhs, Register rhs,
                                 const Address& src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp32Load32(Condition cond, Register lhs, Imm32 rhs,
                                 const Address& src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::cmp32LoadPtr(Condition cond, const Address& lhs, Imm32 rhs,
                                  const Address& src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::test32LoadPtr(Condition cond, const Address& addr,
                                   Imm32 mask, const Address& src,
                                   Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::test32MovePtr(Condition cond, Register operand, Imm32 mask,
                                   Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::test32MovePtr(Condition cond, const Address& addr,
                                   Imm32 mask, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Spectre mitigations

void MacroAssembler::spectreMovePtr(Condition cond, Register src,
                                    Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::spectreZeroRegister(Condition cond, Register scratch,
                                         Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::spectreBoundsCheck32(Register index, Register length,
                                          Register maybeScratch,
                                          Label* failure) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::spectreBoundsCheck32(Register index, const Address& length,
                                          Register maybeScratch,
                                          Label* failure) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::spectreBoundsCheckPtr(Register index, Register length,
                                           Register maybeScratch,
                                           Label* failure) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::spectreBoundsCheckPtr(Register index,
                                           const Address& length,
                                           Register maybeScratch,
                                           Label* failure) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Memory access primitives

FaultingCodeOffset MacroAssembler::storeFloat32(FloatRegister src,
                                                const Address& addr) {
  MOZ_ASSERT(addr.base != ScratchRegister);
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
  MOZ_ASSERT(addr.base != ScratchRegister);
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

void MacroAssembler::clampIntToUint8(Register reg) { MOZ_CRASH("PPC64: NYI"); }

// ===============================================================
// Unboxing

void MacroAssembler::fallibleUnboxPtr(const ValueOperand& src, Register dest,
                                      JSValueType type, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::fallibleUnboxPtr(const Address& src, Register dest,
                                      JSValueType type, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::fallibleUnboxPtr(const BaseIndex& src, Register dest,
                                      JSValueType type, Label* fail) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::wasmAddSubI128HI64(Register lhsLo, Register lhsHi,
                                        Register rhsLo, Register rhsHi,
                                        Register output, bool isAdd) {
  MOZ_CRASH("PPC64: NYI");
}

//}}} check_macroassembler_style

void MacroAssemblerPPC64Compat::incrementInt32Value(const Address& addr) {
  asMasm().add32(Imm32(1), addr);
}

void MacroAssemblerPPC64Compat::retn(Imm32 n) { MOZ_CRASH("PPC64: NYI"); }

// ===============================================================
// Template specializations (outside check_macroassembler_style)

template <>
inline void MacroAssembler::cmpPtrSet(Assembler::Condition cond, Address lhs,
                                      ImmPtr rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <>
inline void MacroAssembler::cmpPtrSet(Assembler::Condition cond, Register lhs,
                                      Address rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <>
inline void MacroAssembler::cmpPtrSet(Assembler::Condition cond, Address lhs,
                                      Register rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <>
inline void MacroAssembler::cmp32Set(Assembler::Condition cond, Register lhs,
                                     Address rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

template <>
inline void MacroAssembler::cmp32Set(Assembler::Condition cond, Address lhs,
                                     Register rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

}  // namespace jit
}  // namespace js

#endif /* jit_ppc64_MacroAssembler_ppc64_inl_h */
