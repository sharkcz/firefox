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
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move64(Imm64 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::moveDoubleToGPR64(FloatRegister src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::moveGPR64ToDouble(Register64 src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::moveLowDoubleToGPR(FloatRegister src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move64To32(Register64 src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move32To64ZeroExtend(Register src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move8To64SignExtend(Register src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move16To64SignExtend(Register src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move32To64SignExtend(Register src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::moveFloat32ToGPR(FloatRegister src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::moveGPRToFloat32(Register src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::moveFloat16ToGPR(FloatRegister src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::moveGPRToFloat16(Register src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move8ZeroExtend(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move8SignExtend(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move16SignExtend(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move8SignExtendToPtr(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move16SignExtendToPtr(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move32SignExtendToPtr(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::move32ZeroExtendToPtr(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Load instructions

void MacroAssembler::load32SignExtendToPtr(const Address& src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::loadAbiReturnAddress(Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Logical instructions

void MacroAssembler::not32(Register reg) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::notPtr(Register reg) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::andPtr(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::andPtr(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::andPtr(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::and64(Imm64 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::and64(Register64 src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::and32(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::and32(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::and32(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::and32(Imm32 imm, const Address& dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::and32(const Address& src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::or64(Imm64 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::or32(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::or32(Imm32 imm, Register dest) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::or32(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::or32(Imm32 imm, const Address& dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xor64(Imm64 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::orPtr(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::orPtr(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::orPtr(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::or64(Register64 src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xor64(Register64 src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xorPtr(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xorPtr(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xorPtr(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xor32(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xor32(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xor32(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xor32(Imm32 imm, const Address& dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::xor32(const Address& src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Swap instructions

void MacroAssembler::byteSwap16SignExtend(Register reg) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::byteSwap16ZeroExtend(Register reg) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::byteSwap32(Register reg) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::byteSwap64(Register64 reg64) { MOZ_CRASH("PPC64: NYI"); }

// ===============================================================
// Arithmetic functions

void MacroAssembler::addPtr(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::addPtr(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::addPtr(ImmWord imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::add64(Register64 src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::add64(Imm32 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::add64(Imm64 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::add32(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::add32(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::add32(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::add32(Imm32 imm, const Address& dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::add32(const Address& src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::addPtr(Imm32 imm, const Address& dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::addPtr(const Address& src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::addDouble(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::addFloat32(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

CodeOffset MacroAssembler::sub32FromStackPtrWithPatch(Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::patchSub32FromStackPtr(CodeOffset offset, Imm32 imm) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::subPtr(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::subPtr(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::sub64(Register64 src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::sub64(Imm64 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::sub32(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::sub32(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::sub32(const Address& src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::subPtr(Register src, const Address& dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::subPtr(const Address& addr, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::subDouble(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::subFloat32(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mul64(const Register64& rhs, const Register64& srcDest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mul64(Imm64 imm, const Register64& dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mul64(Imm64 imm, const Register64& dest,
                           const Register temp) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mul64(const Register64& src, const Register64& dest,
                           const Register temp) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mulPtr(Register rhs, Register srcDest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mulPtr(ImmWord rhs, Register srcDest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mulBy3(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mul32(Register rhs, Register srcDest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mul32(Imm32 imm, Register srcDest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mulHighUnsigned32(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mulFloat32(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mulDouble(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::mulDoublePtr(ImmPtr imm, Register temp,
                                  FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::inc64(AbsoluteAddress dest) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::divFloat32(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::divDouble(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::neg64(Register64 reg) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::negPtr(Register reg) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::neg32(Register reg) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::negateDouble(FloatRegister reg) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::negateFloat(FloatRegister reg) { MOZ_CRASH("PPC64: NYI"); }

void MacroAssembler::abs32(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::absFloat32(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::absDouble(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::sqrtFloat32(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::sqrtDouble(FloatRegister src, FloatRegister dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::min32(Register lhs, Register rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::min32(Register lhs, Imm32 rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::max32(Register lhs, Register rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::max32(Register lhs, Imm32 rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::minPtr(Register lhs, Register rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::minPtr(Register lhs, ImmWord rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::maxPtr(Register lhs, Register rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::maxPtr(Register lhs, ImmWord rhs, Register dest) {
  MOZ_CRASH("PPC64: NYI");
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
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::lshift32(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::lshift32(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flexibleLshift32(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::lshift64(Register shift, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::lshift64(Imm32 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::lshiftPtr(Register shift, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::lshiftPtr(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::lshiftPtr(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flexibleLshiftPtr(Register shift, Register srcDest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift32(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift32(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift32(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flexibleRshift32(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift32Arithmetic(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift32Arithmetic(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift32Arithmetic(Imm32 imm, Register src,
                                        Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flexibleRshift32Arithmetic(Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift64(Register shift, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift64(Imm32 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift64Arithmetic(Imm32 imm, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshift64Arithmetic(Register shift, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshiftPtr(Register shift, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshiftPtr(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshiftPtr(Imm32 imm, Register src, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flexibleRshiftPtr(Register shift, Register srcDest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshiftPtrArithmetic(Imm32 imm, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshiftPtrArithmetic(Imm32 imm, Register src,
                                         Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rshiftPtrArithmetic(Register shift, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::flexibleRshiftPtrArithmetic(Register shift,
                                                 Register srcDest) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Rotation functions

void MacroAssembler::rotateLeft(Register count, Register input, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rotateLeft(Imm32 count, Register input, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rotateLeft64(Register count, Register64 src,
                                  Register64 dest, Register temp) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rotateLeft64(Imm32 count, Register64 src, Register64 dest,
                                  Register temp) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rotateRight(Register count, Register input,
                                 Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rotateRight(Imm32 count, Register input, Register dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rotateRight64(Register count, Register64 src,
                                   Register64 dest, Register temp) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::rotateRight64(Imm32 count, Register64 src, Register64 dest,
                                   Register temp) {
  MOZ_CRASH("PPC64: NYI");
}

// ===============================================================
// Bit counting functions

void MacroAssembler::clz64(Register64 src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::ctz64(Register64 src, Register64 dest) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::popcnt64(Register64 input, Register64 output,
                              Register tmp) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::clz32(Register src, Register dest, bool knownNotZero) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::ctz32(Register src, Register dest, bool knownNotZero) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::popcnt32(Register input, Register output, Register tmp) {
  MOZ_CRASH("PPC64: NYI");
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
  MOZ_CRASH("PPC64: NYI");
}

FaultingCodeOffset MacroAssembler::storeFloat32(FloatRegister src,
                                                const BaseIndex& addr) {
  MOZ_CRASH("PPC64: NYI");
}

FaultingCodeOffset MacroAssembler::storeDouble(FloatRegister src,
                                               const Address& addr) {
  MOZ_CRASH("PPC64: NYI");
}

FaultingCodeOffset MacroAssembler::storeDouble(FloatRegister src,
                                               const BaseIndex& addr) {
  MOZ_CRASH("PPC64: NYI");
}

FaultingCodeOffset MacroAssembler::storeFloat16(FloatRegister src,
                                                const Address& dest, Register) {
  MOZ_CRASH("PPC64: NYI");
}

FaultingCodeOffset MacroAssembler::storeFloat16(FloatRegister src,
                                                const BaseIndex& dest,
                                                Register) {
  MOZ_CRASH("PPC64: NYI");
}

void MacroAssembler::memoryBarrier(MemoryBarrier barrier) {
  MOZ_CRASH("PPC64: NYI");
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
