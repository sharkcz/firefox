/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "jit/ppc64/Assembler-ppc64.h"

#include "mozilla/DebugOnly.h"

#include "jit/AutoWritableJitCode.h"
#include "jit/FlushICache.h"

using mozilla::DebugOnly;

using namespace js;
using namespace js::jit;

// ELFv2 ABI: 8 GPRs (r3-r10), 13 FPRs (f1-f13).
// FP arguments also consume a GPR slot per ELFv2 convention.
ABIArg ABIArgGenerator::next(MIRType type) {
  switch (type) {
    case MIRType::Int32:
    case MIRType::Int64:
    case MIRType::Pointer:
    case MIRType::RefOrNull:
    case MIRType::WasmAnyRef:
    case MIRType::WasmArrayData:
    case MIRType::StackResults: {
      if (intRegIndex_ == NumIntArgRegs) {
        current_ = ABIArg(stackOffset_);
        stackOffset_ += sizeof(uintptr_t);
        break;
      }
      current_ = ABIArg(Register::FromCode(Registers::r3 + intRegIndex_));
      intRegIndex_++;
      break;
    }
    case MIRType::Float32:
    case MIRType::Double: {
      if (floatRegIndex_ == NumFloatArgRegs) {
        current_ = ABIArg(stackOffset_);
        stackOffset_ += sizeof(double);
        break;
      }
      current_ = ABIArg(FloatRegister(
          FloatRegisters::Encoding(FloatRegisters::f1 + floatRegIndex_),
          type == MIRType::Double ? FloatRegisters::Double
                                  : FloatRegisters::Single));
      floatRegIndex_++;
      // ELFv2 ABI: each FP arg also consumes a GPR slot.
      intRegIndex_++;
      break;
    }
    default:
      MOZ_CRASH("Unexpected argument type");
  }
  return current_;
}

// Condition inversion tables.
Assembler::Condition Assembler::InvertCondition(Condition cond) {
  switch (cond) {
    case Equal:
      return NotEqual;
    case NotEqual:
      return Equal;
    case LessThan:
      return GreaterThanOrEqual;
    case LessThanOrEqual:
      return GreaterThan;
    case GreaterThan:
      return LessThanOrEqual;
    case GreaterThanOrEqual:
      return LessThan;
    case Above:
      return BelowOrEqual;
    case AboveOrEqual:
      return Below;
    case Below:
      return AboveOrEqual;
    case BelowOrEqual:
      return Above;
    case Zero:
      return NonZero;
    case NonZero:
      return Zero;
    case Signed:
      return NotSigned;
    case NotSigned:
      return Signed;
    case SOBit:
      return NSOBit;
    case NSOBit:
      return SOBit;
    default:
      MOZ_CRASH("unexpected condition");
  }
}

Assembler::DoubleCondition Assembler::InvertCondition(DoubleCondition cond) {
  switch (cond) {
    case DoubleOrdered:
      return DoubleUnordered;
    case DoubleEqual:
      return DoubleNotEqualOrUnordered;
    case DoubleNotEqual:
      return DoubleEqualOrUnordered;
    case DoubleGreaterThan:
      return DoubleLessThanOrEqualOrUnordered;
    case DoubleGreaterThanOrEqual:
      return DoubleLessThanOrUnordered;
    case DoubleLessThan:
      return DoubleGreaterThanOrEqualOrUnordered;
    case DoubleLessThanOrEqual:
      return DoubleGreaterThanOrUnordered;
    case DoubleUnordered:
      return DoubleOrdered;
    case DoubleEqualOrUnordered:
      return DoubleNotEqual;
    case DoubleNotEqualOrUnordered:
      return DoubleEqual;
    case DoubleGreaterThanOrUnordered:
      return DoubleLessThanOrEqual;
    case DoubleGreaterThanOrEqualOrUnordered:
      return DoubleLessThan;
    case DoubleLessThanOrUnordered:
      return DoubleGreaterThanOrEqual;
    case DoubleLessThanOrEqualOrUnordered:
      return DoubleGreaterThan;
    default:
      MOZ_CRASH("unexpected condition");
  }
}

// InstImm helper.
uint8_t InstImm::traptag() {
  uint8_t r = ((data & 0x001f0000) >> 16);
  MOZ_ASSERT(isOpcode(PPC_tw));
  MOZ_ASSERT(r == ((data & 0x0000f800) >> 11));
  return r & 0xfe;
}

// Buffer management.
bool Assembler::oom() const {
  return AssemblerShared::oom() || m_buffer.oom() || jumpRelocations_.oom() ||
         dataRelocations_.oom();
}

void Assembler::finish() {
  MOZ_ASSERT(!isFinished);
  isFinished = true;
}

bool Assembler::appendRawCode(const uint8_t* code, size_t numBytes) {
  return m_buffer.appendRawCode(code, numBytes);
}

bool Assembler::reserve(size_t size) {
  // Fixed-size chunk buffer; no point in reserving now vs. on-demand.
  return !oom();
}

bool Assembler::swapBuffer(wasm::Bytes& bytes) {
  MOZ_ASSERT(bytes.empty());
  if (!bytes.resize(bytesNeeded())) {
    return false;
  }
  m_buffer.executableCopy(bytes.begin());
  return true;
}

void Assembler::copyJumpRelocationTable(uint8_t* dest) {
  if (jumpRelocations_.length()) {
    memcpy(dest, jumpRelocations_.buffer(), jumpRelocations_.length());
  }
}

void Assembler::copyDataRelocationTable(uint8_t* dest) {
  if (dataRelocations_.length()) {
    memcpy(dest, dataRelocations_.buffer(), dataRelocations_.length());
  }
}

void Assembler::executableCopy(void* buffer) {
  MOZ_ASSERT(isFinished);
  m_buffer.executableCopy(buffer);
}

void Assembler::executableCopy(uint8_t* buffer) {
  MOZ_ASSERT(isFinished);
  m_buffer.executableCopy(buffer);
}

size_t Assembler::size() const { return m_buffer.size(); }

size_t Assembler::jumpRelocationTableBytes() const {
  return jumpRelocations_.length();
}

size_t Assembler::dataRelocationTableBytes() const {
  return dataRelocations_.length();
}

size_t Assembler::bytesNeeded() const {
  return size() + jumpRelocationTableBytes() + dataRelocationTableBytes();
}

// Write an instruction into the buffer or to an external destination.
BufferOffset Assembler::writeInst(uint32_t x, uint32_t* dest) {
  MOZ_ASSERT(hasCreator());
  if (dest == nullptr) {
    return m_buffer.putInt(x);
  }

  WriteInstStatic(x, dest);
  return BufferOffset();
}

void Assembler::WriteInstStatic(uint32_t x, uint32_t* dest) {
  MOZ_ASSERT(dest != nullptr);
  *dest = x;
}

// Alignment.
BufferOffset Assembler::haltingAlign(int alignment) {
  BufferOffset ret;
  MOZ_ASSERT(m_buffer.isAligned(4));
  if (alignment == 8) {
    if (!m_buffer.isAligned(alignment)) {
      BufferOffset tmp = xs_trap();
      if (!ret.assigned()) {
        ret = tmp;
      }
    }
  } else {
    MOZ_ASSERT((alignment & (alignment - 1)) == 0);
    while (size() & (alignment - 1)) {
      BufferOffset tmp = xs_trap();
      if (!ret.assigned()) {
        ret = tmp;
      }
    }
  }
  return ret;
}

BufferOffset Assembler::nopAlign(int alignment) {
  BufferOffset ret;
  MOZ_ASSERT(m_buffer.isAligned(4));
  if (alignment == 8) {
    if (!m_buffer.isAligned(alignment)) {
      BufferOffset tmp = as_nop();
      if (!ret.assigned()) {
        ret = tmp;
      }
    }
  } else {
    MOZ_ASSERT((alignment & (alignment - 1)) == 0);
    while (size() & (alignment - 1)) {
      BufferOffset tmp = as_nop();
      if (!ret.assigned()) {
        ret = tmp;
      }
    }
  }
  return ret;
}

// Primitive instructions.
BufferOffset Assembler::as_nop() {
  spew("nop");
  return writeInst(PPC_nop);
}

BufferOffset Assembler::as_eieio() {
  spew("eieio");
  return writeInst(PPC_eieio);
}

BufferOffset Assembler::as_lwsync() {
  spew("lwsync");
  return writeInst(PPC_lwsync);
}

BufferOffset Assembler::as_sync() {
  spew("sync");
  return writeInst(PPC_sync);
}

// Branch and jump instructions.
BufferOffset Assembler::as_b(JOffImm26 off, BranchAddressType bat, LinkBit lb) {
  return as_b(off.encode(), bat, lb);
}

BufferOffset Assembler::as_b(int32_t off, BranchAddressType bat, LinkBit lb) {
  spew("b%s%s\t%x", bat == AbsoluteBranch ? "a" : "", lb ? "l" : "", off);
  MOZ_ASSERT(!(off & 0x03));
  return writeInst(PPC_b | ((uint32_t)off & 0x3fffffc) | bat | lb);
}

BufferOffset Assembler::as_blr(LinkBit lb) {
  spew("blr%s", lb ? "l" : "");
  return writeInst(PPC_blr | lb);
}

BufferOffset Assembler::as_bctr(LinkBit lb) {
  spew("bctr%s", lb ? "l" : "");
  return writeInst(PPC_bctr | lb);
}

// Conditional branches.
BufferOffset Assembler::as_bc(BOffImm16 off, Condition cond, CRegisterID cr,
                              LikelyBit lkb, LinkBit lb) {
  return as_bc(off.encode(), cond, cr, lkb, lb);
}

BufferOffset Assembler::as_bc(int16_t off, Condition cond, CRegisterID cr,
                              LikelyBit lkb, LinkBit lb) {
  return as_bc(off, computeConditionCode(cond, cr), lkb, lb);
}

BufferOffset Assembler::as_bc(BOffImm16 off, DoubleCondition cond,
                              CRegisterID cr, LikelyBit lkb, LinkBit lb) {
  return as_bc(off.encode(), cond, cr, lkb, lb);
}

BufferOffset Assembler::as_bc(int16_t off, DoubleCondition cond, CRegisterID cr,
                              LikelyBit lkb, LinkBit lb) {
  return as_bc(off, computeConditionCode(cond, cr), lkb, lb);
}

BufferOffset Assembler::as_bcctr(Condition cond, CRegisterID cr, LikelyBit lkb,
                                 LinkBit lb) {
  return as_bcctr(computeConditionCode(cond, cr), lkb, lb);
}

BufferOffset Assembler::as_bcctr(DoubleCondition cond, CRegisterID cr,
                                 LikelyBit lkb, LinkBit lb) {
  return as_bcctr(computeConditionCode(cond, cr), lkb, lb);
}

// Condition code computation: turn DoubleCondition + CR into BO|BI.
// May emit CR logic instructions for synthetic conditions involving FU bit.
uint16_t Assembler::computeConditionCode(DoubleCondition op, CRegisterID cr) {
  const uint8_t condBit = crBit(cr, op);
  const uint8_t fuBit = crBit(cr, DoubleUnordered);
  uint32_t newop = (uint32_t)op & 255;

  if (op & DoubleConditionUnordered) {
    if ((op & BranchOptionMask) == BranchOnClear) {
      as_crorc(condBit, fuBit, condBit);
      newop |= BranchOnSet;
    } else {
      if (condBit != fuBit) {
        as_cror(condBit, fuBit, condBit);
      }
    }
  } else {
    if ((op & BranchOptionMask) == BranchOnClear) {
      if (condBit != fuBit) {
        as_cror(condBit, fuBit, condBit);
      }
    } else {
      if (condBit != fuBit) {
        as_crandc(condBit, condBit, fuBit);
      }
    }
  }

  return (newop + ((uint8_t)cr << 6));
}

// Condition code computation: turn Condition + CR into BO|BI.
// May emit mcrxrx for XER-mediated conditions.
uint16_t Assembler::computeConditionCode(Condition op, CRegisterID cr) {
  uint32_t newop = (uint32_t)op & 255;

  if (op & ConditionOnlyXER) {
    MOZ_ASSERT(op == Overflow);
    as_mcrxrx(cr);
    newop = (uint32_t)GreaterThan;
  }

  return (newop + ((uint8_t)cr << 6));
}

// Given BO|BI in a 16-bit quantity, split into bit fields for instruction.
static uint32_t makeOpMask(uint16_t op) {
  MOZ_ASSERT(!(op & 0xfc00));
  return ((op & 0x0f) << 21) | ((op & 0xfff0) << 12);
}

BufferOffset Assembler::as_bc(int16_t off, uint16_t op, LikelyBit lkb,
                              LinkBit lb) {
  spew("bc%s%s\tBO_BI=0x%04x,%d", lb ? "l" : "", lkb ? "+" : "", op, off);
  MOZ_ASSERT(!(off & 0x03));
  return writeInst(Instruction(PPC_bc | makeOpMask(op) | lkb << 21 |
                               ((uint16_t)off & 0xfffc) | lb)
                       .encode());
}

BufferOffset Assembler::as_bcctr(uint16_t op, LikelyBit lkb, LinkBit lb) {
  spew("bcctr%s%s", lb ? "l" : "", lkb ? "+" : "");
  return writeInst(PPC_bcctr | makeOpMask(op) | lkb << 21 | lb);
}

// SPR operations.
BufferOffset Assembler::as_mtspr(SPRegisterID spr, Register ra) {
  spew("mtspr\t%d,%3s", spr, ra.name());
  return writeInst(PPC_mtspr | ra.code() << 21 | PPC_SPR(spr) << 11);
}

BufferOffset Assembler::as_mfspr(Register rd, SPRegisterID spr) {
  spew("mfspr\t%3s,%d", rd.name(), spr);
  return writeInst(PPC_mfspr | rd.code() << 21 | PPC_SPR(spr) << 11);
}

// CR operations.
#define DEF_CRCR(op)                                                 \
  BufferOffset Assembler::as_##op(uint8_t t, uint8_t a, uint8_t b) { \
    spew(#op "\t%d,%d,%d", t, a, b);                                 \
    return writeInst(PPC_##op | t << 21 | a << 16 | b << 11);        \
  }
DEF_CRCR(crand)
DEF_CRCR(crandc)
DEF_CRCR(cror)
DEF_CRCR(crorc)
DEF_CRCR(crxor)
#undef DEF_CRCR

BufferOffset Assembler::as_mtcrf(uint32_t mask, Register rs) {
  spew("mtcrf\t%d,%3s", mask, rs.name());
  return writeInst(PPC_mtcrf | rs.code() << 21 | mask << 12);
}

BufferOffset Assembler::as_mfcr(Register rd) {
  spew("mfcr\t%3s", rd.name());
  return writeInst(PPC_mfcr | rd.code() << 21);
}

BufferOffset Assembler::as_mfocrf(Register rd, CRegisterID crfs) {
  spew("mfocrf\t%3s,cr%d", rd.name(), crfs);
  return writeInst(PPC_mfocrf | rd.code() << 21 | crfs << 12);
}

BufferOffset Assembler::as_mcrxrx(CRegisterID cr) {
  spew("mcrxrx\tcr%d", cr);
  return writeInst(PPC_mcrxrx | cr << 23);
}

// GPR neg.
BufferOffset Assembler::as_neg(Register rd, Register rs) {
  spew("neg\t%3s,%3s", rd.name(), rs.name());
  return writeInst(InstReg(PPC_neg, rd, rs, r0).encode());
}

BufferOffset Assembler::as_nego(Register rd, Register rs) {
  spew("nego\t%3s,%3s", rd.name(), rs.name());
  return writeInst(InstReg(PPC_nego, rd, rs, r0).encode());
}

// Compare instructions.
BufferOffset Assembler::as_cmpd(CRegisterID cr, Register ra, Register rb) {
  spew("cmpd\tcr%d,%3s,%3s", cr, ra.name(), rb.name());
  return writeInst(PPC_cmpd | cr << 23 | ra.code() << 16 | rb.code() << 11);
}

BufferOffset Assembler::as_cmpdi(CRegisterID cr, Register ra, int16_t im) {
  spew("cmpdi\tcr%d,%3s,%d", cr, ra.name(), im);
  return writeInst(PPC_cmpdi | cr << 23 | ra.code() << 16 |
                   ((uint16_t)im & 0xffff));
}

BufferOffset Assembler::as_cmpld(CRegisterID cr, Register ra, Register rb) {
  spew("cmpld\tcr%d,%3s,%3s", cr, ra.name(), rb.name());
  return writeInst(PPC_cmpld | cr << 23 | ra.code() << 16 | rb.code() << 11);
}

BufferOffset Assembler::as_cmpldi(CRegisterID cr, Register ra, int16_t im) {
  spew("cmpldi\tcr%d,%3s,%d", cr, ra.name(), im);
  return writeInst(PPC_cmpldi | cr << 23 | ra.code() << 16 |
                   ((uint16_t)im & 0xffff));
}

BufferOffset Assembler::as_cmpw(CRegisterID cr, Register ra, Register rb) {
  spew("cmpw\tcr%d,%3s,%3s", cr, ra.name(), rb.name());
  return writeInst(PPC_cmpw | cr << 23 | ra.code() << 16 | rb.code() << 11);
}

BufferOffset Assembler::as_cmpwi(CRegisterID cr, Register ra, int16_t im) {
  spew("cmpwi\tcr%d,%3s,%d", cr, ra.name(), im);
  return writeInst(PPC_cmpwi | cr << 23 | ra.code() << 16 |
                   ((uint16_t)im & 0xffff));
}

BufferOffset Assembler::as_cmplw(CRegisterID cr, Register ra, Register rb) {
  spew("cmplw\tcr%d,%3s,%3s", cr, ra.name(), rb.name());
  return writeInst(PPC_cmplw | cr << 23 | ra.code() << 16 | rb.code() << 11);
}

BufferOffset Assembler::as_cmplwi(CRegisterID cr, Register ra, int16_t im) {
  spew("cmplwi\tcr%d,%3s,%d", cr, ra.name(), im);
  return writeInst(PPC_cmplwi | cr << 23 | ra.code() << 16 |
                   ((uint16_t)im & 0xffff));
}

// Compare instructions (cr0 implicit).
BufferOffset Assembler::as_cmpd(Register ra, Register rb) {
  spew("cmpd\t%3s,%3s", ra.name(), rb.name());
  return writeInst(PPC_cmpd | ra.code() << 16 | rb.code() << 11);
}

BufferOffset Assembler::as_cmpdi(Register ra, int16_t im) {
  spew("cmpdi\t%3s,%d", ra.name(), im);
  return writeInst(PPC_cmpdi | ra.code() << 16 | ((uint16_t)im & 0xffff));
}

BufferOffset Assembler::as_cmpld(Register ra, Register rb) {
  spew("cmpld\t%3s,%3s", ra.name(), rb.name());
  return writeInst(PPC_cmpld | ra.code() << 16 | rb.code() << 11);
}

BufferOffset Assembler::as_cmpldi(Register ra, int16_t im) {
  spew("cmpldi\t%3s,%d", ra.name(), im);
  return writeInst(PPC_cmpldi | ra.code() << 16 | ((uint16_t)im & 0xffff));
}

BufferOffset Assembler::as_cmpw(Register ra, Register rb) {
  spew("cmpw\t%3s,%3s", ra.name(), rb.name());
  return writeInst(PPC_cmpw | ra.code() << 16 | rb.code() << 11);
}

BufferOffset Assembler::as_cmpwi(Register ra, int16_t im) {
  spew("cmpwi\t%3s,%d", ra.name(), im);
  return writeInst(PPC_cmpwi | ra.code() << 16 | ((uint16_t)im & 0xffff));
}

BufferOffset Assembler::as_cmplw(Register ra, Register rb) {
  spew("cmplw\t%3s,%3s", ra.name(), rb.name());
  return writeInst(PPC_cmplw | ra.code() << 16 | rb.code() << 11);
}

BufferOffset Assembler::as_cmplwi(Register ra, int16_t im) {
  spew("cmplwi\t%3s,%d", ra.name(), im);
  return writeInst(PPC_cmplwi | ra.code() << 16 | ((uint16_t)im & 0xffff));
}

// FP encoding helpers.
static uint32_t AForm(uint32_t op, FloatRegister frt, FloatRegister fra,
                      FloatRegister frb, FloatRegister frc, bool rc) {
  return (op | (frt.encoding() << 21) | (fra.encoding() << 16) |
          (frb.encoding() << 11) | (frc.encoding() << 6) | rc);
}

static uint32_t XForm(uint32_t op, FloatRegister frt, FloatRegister fra,
                      FloatRegister frb, bool rc) {
  return (op | (frt.encoding() << 21) | (fra.encoding() << 16) |
          (frb.encoding() << 11) | rc);
}

static uint32_t XForm(uint32_t op, FloatRegister frt, Register ra, Register rb,
                      bool rc) {
  return (op | (frt.encoding() << 21) | (ra.code() << 16) | (rb.code() << 11) |
          rc);
}

static uint32_t DForm(uint32_t op, FloatRegister frt, Register ra,
                      int16_t imm) {
  return (op | (frt.encoding() << 21) | (ra.code() << 16) |
          ((uint16_t)imm & 0xffff));
}
