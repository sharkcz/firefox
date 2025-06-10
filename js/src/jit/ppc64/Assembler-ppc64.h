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

// PPC64 instruction field positions.
// PPC uses big-endian bit numbering (bit 0 = MSB), but we store instructions
// in a uint32_t where bit 0 = LSB. The shifts below are in LSB-0 terms.
//
//   [0:5]  primary opcode   (OpcodeShift=26)
//   [6:10]  RT/RS/BF/TO     (RTShift=21, 5 bits)
//   [11:15] RA/BI           (RAShift=16, 5 bits)
//   [16:20] RB/SH           (RBShift=11, 5 bits)
//   [16:31] SI/UI/D         (Imm16Shift=0, 16 bits)
//   [21:25] subop bits      (varies)
//   [26:31] XO low bits     (varies)
//   [30]    Rc bit          (RcShift=0)

static const uint32_t OpcodeShift = 26;
static const uint32_t OpcodeBits = 6;

static const uint32_t RTShift = 21;
static const uint32_t RTBits = 5;
static const uint32_t RSShift = 21;
static const uint32_t RSBits = 5;
static const uint32_t RAShift = 16;
static const uint32_t RABits = 5;
static const uint32_t RBShift = 11;
static const uint32_t RBBits = 5;
static const uint32_t RCShift = 6;
static const uint32_t RCBits = 5;

static const uint32_t BOShift = 21;
static const uint32_t BOBits = 5;
static const uint32_t BIShift = 16;
static const uint32_t BIBits = 5;

static const uint32_t Imm16Shift = 0;
static const uint32_t Imm16Bits = 16;

static const uint32_t RcShift = 0;
static const uint32_t RcBit = 1;

static const uint32_t RTMask = ((1 << RTBits) - 1) << RTShift;
static const uint32_t RSMask = ((1 << RSBits) - 1) << RSShift;
static const uint32_t RAMask = ((1 << RABits) - 1) << RAShift;
static const uint32_t RBMask = ((1 << RBBits) - 1) << RBShift;
static const uint32_t Imm16Mask = (1 << Imm16Bits) - 1;
static const uint32_t RegMask = (1 << RTBits) - 1;

static inline uint32_t RT(Register r) { return (uint32_t)r.code() << RTShift; }
static inline uint32_t RT(FloatRegister r) {
  return (uint32_t)r.code() << RTShift;
}
static inline uint32_t RS(Register r) { return (uint32_t)r.code() << RSShift; }
static inline uint32_t RS(FloatRegister r) {
  return (uint32_t)r.code() << RSShift;
}
static inline uint32_t RA(Register r) { return (uint32_t)r.code() << RAShift; }
static inline uint32_t RA(FloatRegister r) {
  return (uint32_t)r.code() << RAShift;
}
static inline uint32_t RB(Register r) { return (uint32_t)r.code() << RBShift; }
static inline uint32_t RB(FloatRegister r) {
  return (uint32_t)r.code() << RBShift;
}

// SPR encoding: the SPR number is split across bits 11-15 and 16-20 in a
// swapped arrangement.  PPC_SPR(x) produces the value to OR into an
// mtspr/mfspr instruction at the RB+RA position (bits 11-20).
#define PPC_SPR(x) ((((int)(x) >> 5) & 0x1f) << 11 | ((int)(x) & 0x1f) << 16)

enum PPCOpcodes {
  PPC_add = 0x7C000214,
  PPC_addc = 0x7C000014,
  PPC_adde = 0x7C000114,
  PPC_addo = 0x7C000614,
  PPC_addi = 0x38000000,
  PPC_addic = 0x30000000,
  PPC_addis = 0x3C000000,
  PPC_addme = 0x7C0001D4,
  PPC_addze = 0x7C000194,
  PPC_and_ = 0x7C000038,
  PPC_andc = 0x7C000078,
  PPC_andi = 0x70000000,
  PPC_andis = 0x74000000,
  PPC_b = 0x48000000,
  PPC_bc = 0x40000000,
  PPC_bctr = 0x4E800420,
  PPC_bcctr = 0x4C000420,
  PPC_blr = 0x4E800020,
  PPC_cmpd = 0x7C200000,
  PPC_cmpdi = 0x2C200000,
  PPC_cmpld = 0x7C200040,
  PPC_cmpldi = 0x28200000,
  PPC_cmpw = 0x7C000000,
  PPC_cmpwi = 0x2C000000,
  PPC_cmplw = 0x7C000040,
  PPC_cmplwi = 0x28000000,
  PPC_cntlzd = 0x7C000074,
  PPC_cntlzw = 0x7C000034,
  PPC_cnttzd = 0x7C000474,
  PPC_cnttzw = 0x7C000434,
  PPC_crand = 0x4C000202,
  PPC_crandc = 0x4C000102,
  PPC_cror = 0x4C000382,
  PPC_crorc = 0x4C000342,
  PPC_crxor = 0x4C000182,
  PPC_divd = 0x7C0003D2,
  PPC_divdo = 0x7C0007D2,
  PPC_divdu = 0x7C000392,
  PPC_divduo = 0x7C000792,
  PPC_divw = 0x7C0003D6,
  PPC_divwo = 0x7C0007D6,
  PPC_divwu = 0x7C000396,
  PPC_divwuo = 0x7C000796,
  PPC_eieio = 0x7C0006AC,
  PPC_eqv = 0x7C000238,
  PPC_extsb = 0x7C000774,
  PPC_extsh = 0x7C000734,
  PPC_extsw = 0x7C0007B4,
  PPC_fabs = 0xFC000210,
  PPC_fadd = 0xFC00002A,
  PPC_fadds = 0xEC00002A,
  PPC_fcpsgn = 0xFC000010,
  PPC_fcfid = 0xFC00069C,
  PPC_fcfids = 0xEC00069C,
  PPC_fcfidu = 0xFC00079C,
  PPC_fcfidus = 0xEC00079C,
  PPC_fcmpo = 0xFC000040,
  PPC_fcmpu = 0xFC000000,
  PPC_fctid = 0xFC00065C,
  PPC_fctidu = 0xFC00075C,
  PPC_fctidz = 0xFC00065E,
  PPC_fctiduz = 0xFC00075E,
  PPC_fctiw = 0xFC00001C,
  PPC_fctiwu = 0xFC00011C,
  PPC_fctiwuz = 0xFC00011E,
  PPC_fctiwz = 0xFC00001E,
  PPC_fdiv = 0xFC000024,
  PPC_fdivs = 0xEC000024,
  PPC_fmr = 0xFC000090,
  PPC_fmrgew = 0xFC00078C,
  PPC_fmul = 0xFC000032,
  PPC_fmuls = 0xEC000032,
  PPC_fneg = 0xFC000050,
  PPC_frim = 0xFC0003D0,
  PPC_frin = 0xFC000310,
  PPC_frip = 0xFC000390,
  PPC_friz = 0xFC000350,
  PPC_frsp = 0xFC000018,
  PPC_fsel = 0xFC00002E,
  PPC_fsub = 0xFC000028,
  PPC_fsubs = 0xEC000028,
  PPC_fsqrt = 0xFC00002C,
  PPC_fsqrts = 0xEC00002C,
  PPC_frsqrte = 0xFC000034,
  PPC_fnmsub = 0xFC00003C,
  PPC_fmadd = 0xFC00003A,
  PPC_isel = 0x7C00001E,
  PPC_lbz = 0x88000000,
  PPC_lbzx = 0x7C0000AE,
  PPC_ld = 0xE8000000,
  PPC_ldarx = 0x7C0000A8,
  PPC_ldx = 0x7C00002A,
  PPC_lfd = 0xC8000000,
  PPC_lfdx = 0x7C0004AE,
  PPC_lfiwax = 0x7C0006AE,
  PPC_lfiwzx = 0x7C0006EE,
  PPC_lfs = 0xC0000000,
  PPC_lfsx = 0x7C00042E,
  PPC_lha = 0xA8000000,
  PPC_lhax = 0x7C0002AE,
  PPC_lhz = 0xA0000000,
  PPC_lhzx = 0x7C00022E,
  PPC_lhbrx = 0x7C00062C,
  PPC_lwa = 0xE8000002,
  PPC_lwarx = 0x7C000028,
  PPC_lwz = 0x80000000,
  PPC_lwzx = 0x7C00002E,
  PPC_lwbrx = 0x7C00042C,
  PPC_mcrxrx = 0x7C000480,
  PPC_mcrf = 0x4C000000,
  PPC_mcrfs = 0xFC000080,
  PPC_mfcr = 0x7C000026,
  PPC_mfocrf = 0x7C100120,
  PPC_mffs = 0xFC00048E,
  PPC_mfspr = 0x7C0002A6,
  PPC_mfvsrd = 0x7C000066,
  PPC_mtcrf = 0x7C000120,
  PPC_mtfsb0 = 0xFC00008C,
  PPC_mtfsb1 = 0xFC00004C,
  PPC_mtfsfi = 0xFC00010C,
  PPC_mtvsrd = 0x7C000166,
  PPC_mtvsrws = 0x7C000326,
  PPC_mtvsrwz = 0x7C0001E6,
  PPC_mtspr = 0x7C0003A6,
  PPC_mulhd = 0x7C000092,
  PPC_mulhdu = 0x7C000012,
  PPC_mulhw = 0x7C000096,
  PPC_mulhwu = 0x7C000016,
  PPC_mulli = 0x1C000000,
  PPC_mulld = 0x7C0001D2,
  PPC_mulldo = 0x7C0005D2,
  PPC_mullw = 0x7C0001D6,
  PPC_mullwo = 0x7C0005D6,
  PPC_nand = 0x7C0003B8,
  PPC_neg = 0x7C0000D0,
  PPC_nego = 0x7C0004D0,
  PPC_nor = 0x7C0000F8,
  PPC_or_ = 0x7C000378,
  PPC_ori = 0x60000000,
  PPC_oris = 0x64000000,
  PPC_popcntb = 0x7C0000F4,
  PPC_popcntd = 0x7C0003F4,
  PPC_popcntw = 0x7C0002F4,
  PPC_rldcl = 0x78000010,
  PPC_rldicl = 0x78000000,
  PPC_rldcr = 0x78000012,
  PPC_rldicr = 0x78000004,
  PPC_rldimi = 0x7800000C,
  PPC_rlwimi = 0x50000000,
  PPC_rlwinm = 0x54000000,
  PPC_rlwnm = 0x5C000000,
  PPC_sld = 0x7C000036,
  PPC_slw = 0x7C000030,
  PPC_srad = 0x7C000634,
  PPC_sradi = 0x7C000674,
  PPC_sraw = 0x7C000630,
  PPC_srawi = 0x7C000670,
  PPC_srd = 0x7C000436,
  PPC_srw = 0x7C000430,
  PPC_stb = 0x98000000,
  PPC_stbx = 0x7C0001AE,
  PPC_std = 0xF8000000,
  PPC_stdcx = 0x7C0001AD,
  PPC_stdu = 0xF8000001,
  PPC_stdux = 0x7C00016A,
  PPC_stdx = 0x7C00012A,
  PPC_stfd = 0xD8000000,
  PPC_stfdu = 0xDC000000,
  PPC_stfdx = 0x7C0005AE,
  PPC_stfiwx = 0x7C0007AE,
  PPC_stfs = 0xD0000000,
  PPC_stfsu = 0xD4000000,
  PPC_stfsx = 0x7C00052E,
  PPC_sth = 0xB0000000,
  PPC_sthx = 0x7C00032E,
  PPC_sthbrx = 0x7C00072C,
  PPC_stop = 0x4C0002E4,
  PPC_stw = 0x90000000,
  PPC_stwu = 0x94000000,
  PPC_stwux = 0x7C00016E,
  PPC_stwx = 0x7C00012E,
  PPC_stwbrx = 0x7C00052C,
  PPC_stwcx = 0x7C00012D,
  PPC_subf = 0x7C000050,
  PPC_subfc = 0x7C000010,
  PPC_subfe = 0x7C000110,
  PPC_subfic = 0x20000000,
  PPC_subfze = 0x7C000190,
  PPC_subfo = 0x7C000450,
  PPC_sync = 0x7C0004AC,
  PPC_trap = 0x7FE00008,
  PPC_tw = 0x7C000008,
  PPC_twi = 0x0C000000,
  PPC_xor_ = 0x7C000278,
  PPC_xori = 0x68000000,
  PPC_xoris = 0x6C000000,
  PPC_xscvdpsp = 0xF0000424,
  PPC_xscvdpspn = 0xF000042C,
  PPC_xscvspdp = 0xF0000524,
  PPC_xscvspdpn = 0xF000052C,
  PPC_xxbrd = 0xF017076C,

  // Simplified mnemonics.
  PPC_mr = PPC_or_,
  PPC_not = PPC_nor,
  PPC_nop = PPC_ori,
  PPC_lwsync = PPC_sync | (1 << 21),

  PPC_MAJOR_OPCODE_MASK = 0xFC000000
};

static const uint32_t NopInst = (uint32_t)PPC_nop;
static const uint32_t PPC_STANZA_LENGTH = 16;

class Instruction;
class InstReg;
class InstImm;
class BOffImm16;
class JOffImm26;

// PPC64 base instruction type: a single 32-bit word.
class Instruction {
 protected:
  uint32_t data;

 public:
  explicit Instruction(uint32_t data_) : data(data_) {}
  explicit Instruction(PPCOpcodes op) : data((uint32_t)op) {}

  uint32_t encode() const { return data; }

  void makeNop() { data = NopInst; }

  void setData(uint32_t data) { this->data = data; }

  const Instruction& operator=(const Instruction& src) {
    data = src.data;
    return *this;
  }

  uint32_t extractBit(uint32_t bit) const { return (encode() >> bit) & 1; }
  uint32_t extractBitField(uint32_t hi, uint32_t lo) const {
    return (encode() >> lo) & ((2 << (hi - lo)) - 1);
  }

  uint32_t extractOpcode() const { return data & PPC_MAJOR_OPCODE_MASK; }
  bool isOpcode(uint32_t op) const {
    return extractOpcode() == (op & PPC_MAJOR_OPCODE_MASK);
  }

  uint32_t extractRT() const {
    return extractBitField(RTShift + RTBits - 1, RTShift);
  }
  uint32_t extractRA() const {
    return extractBitField(RAShift + RABits - 1, RAShift);
  }
  uint32_t extractRB() const {
    return extractBitField(RBShift + RBBits - 1, RBShift);
  }
  uint32_t extractImm16() const { return data & Imm16Mask; }

  Instruction* next() { return this + 1; }

  const uint32_t* raw() const { return &data; }
  uint32_t size() const { return 4; }
};

static_assert(sizeof(Instruction) == 4);

class InstNOP : public Instruction {
 public:
  InstNOP() : Instruction(NopInst) {}
};

// Register-register-register instruction (X-form and XO-form).
class InstReg : public Instruction {
 public:
  explicit InstReg(PPCOpcodes op) : Instruction(op) {}
  InstReg(PPCOpcodes op, Register rt, Register ra, Register rb)
      : Instruction((uint32_t)op | RT(rt) | RA(ra) | RB(rb)) {}
  InstReg(PPCOpcodes op, FloatRegister frt, FloatRegister fra,
          FloatRegister frb)
      : Instruction((uint32_t)op | RT(frt) | RA(fra) | RB(frb)) {}

  void setRT(Register r) { data = (data & ~RTMask) | RT(r); }
  void setRA(Register r) { data = (data & ~RAMask) | RA(r); }
  void setRB(Register r) { data = (data & ~RBMask) | RB(r); }

  void setImm16(uint32_t imm) {
    data = (data & 0xFFFF0000) | (imm & Imm16Mask);
  }
  uint32_t extractImm16Value() const { return data & Imm16Mask; }
};

// Register-immediate instruction (D-form).
// Bits 21-25 hold RT (loads, addi) or RS (stores, ori). Both encode identically
// since RT and RS occupy the same field; the caller simply passes the right
// register.
class InstImm : public Instruction {
 public:
  explicit InstImm(PPCOpcodes op) : Instruction(op) {}
  InstImm(PPCOpcodes op, Register rt, Register ra, uint32_t imm16)
      : Instruction((uint32_t)op | RT(rt) | RA(ra) | (imm16 & Imm16Mask)) {}

  void setRT(Register r) { data = (data & ~RTMask) | RT(r); }
  void setRA(Register r) { data = (data & ~RAMask) | RA(r); }

  void setImm16(uint32_t imm) {
    data = (data & 0xFFFF0000) | (imm & Imm16Mask);
  }
  uint32_t extractImm16Value() const { return data & Imm16Mask; }
};

// A BOffImm16 is a 16-bit signed branch offset for conditional branches
// (bc-form instructions).  The offset is stored in bits 2..15 and is
// 4-byte aligned, giving a range of +/-32 KB.
class BOffImm16 {
  int32_t data;

 public:
  uint32_t encode() const {
    MOZ_ASSERT(!isInvalid());
    return static_cast<uint32_t>(data) & 0xFFFC;
  }
  int32_t decode() const {
    MOZ_ASSERT(!isInvalid());
    return data;
  }

  explicit BOffImm16(int offset) : data(offset) {
    MOZ_ASSERT((offset & 0x3) == 0);
    MOZ_ASSERT(IsInRange(offset));
  }
  static bool IsInRange(int offset) {
    return offset >= -32768 && offset <= 32764;
  }

  static const int32_t INVALID = 0x00020000;
  BOffImm16() : data(INVALID) {}

  bool isInvalid() const { return data == INVALID; }

  Instruction* getDest(Instruction* src) const;

  explicit BOffImm16(InstImm inst);
};

// A JOffImm26 is a 26-bit signed branch offset for unconditional branches
// (b/bl instructions).  Bits 2..25 encode the offset, 4-byte aligned,
// giving a range of +/-32 MB.
class JOffImm26 {
  int32_t data;

 public:
  uint32_t encode() const {
    MOZ_ASSERT(!isInvalid());
    return static_cast<uint32_t>(data) & 0x03FFFFFC;
  }
  int32_t decode() const {
    MOZ_ASSERT(!isInvalid());
    return data;
  }

  explicit JOffImm26(int offset) : data(offset) {
    MOZ_ASSERT((offset & 0x3) == 0);
    MOZ_ASSERT(IsInRange(offset));
  }
  static bool IsInRange(int offset) {
    return offset >= -33554432 && offset <= 33554428;
  }

  static const int32_t INVALID = 0x20000000;
  JOffImm26() : data(INVALID) {}

  bool isInvalid() const { return data == INVALID; }

  Instruction* getDest(Instruction* src) const;
};

// A 16-bit immediate value used in D-form instructions.
class Imm16 {
  int32_t value;

 public:
  Imm16();
  explicit Imm16(uint32_t imm) : value(imm) {}
  uint32_t encode() const { return static_cast<uint32_t>(value) & 0xffff; }
  int32_t decodeSigned() const { return value; }
  uint32_t decodeUnsigned() const { return value; }
  static bool IsInSignedRange(int32_t imm) {
    return imm >= INT16_MIN && imm <= INT16_MAX;
  }
  static bool IsInUnsignedRange(uint32_t imm) { return imm <= UINT16_MAX; }
  static Imm16 Lower(Imm32 imm) { return Imm16(imm.value & 0xffff); }
  static Imm16 Upper(Imm32 imm) { return Imm16((imm.value >> 16) & 0xffff); }
};

class Imm8 {
  uint8_t value;

 public:
  Imm8();
  explicit Imm8(uint32_t imm) : value(imm) {}
  uint32_t encode(uint32_t shift) const { return value << shift; }
  int32_t decodeSigned() const { return value; }
  uint32_t decodeUnsigned() const { return value; }
  static bool IsInSignedRange(int32_t imm) {
    return imm >= INT8_MIN && imm <= INT8_MAX;
  }
  static bool IsInUnsignedRange(uint32_t imm) { return imm <= UINT8_MAX; }
  static Imm8 Lower(Imm16 imm) { return Imm8(imm.decodeSigned() & 0xff); }
  static Imm8 Upper(Imm16 imm) {
    return Imm8((imm.decodeSigned() >> 8) & 0xff);
  }
};

class Operand {
 public:
  enum Tag { REG, FREG, MEM };

 private:
  Tag tag : 3;
  uint32_t reg : 5;
  int32_t offset;

 public:
  MOZ_IMPLICIT Operand(Register reg_) : tag(REG), reg(reg_.code()) {}

  explicit Operand(FloatRegister freg) : tag(FREG), reg(freg.code()) {}

  Operand(Register base, Imm32 off)
      : tag(MEM), reg(base.code()), offset(off.value) {}

  Operand(Register base, int32_t off)
      : tag(MEM), reg(base.code()), offset(off) {}

  explicit Operand(const Address& addr)
      : tag(MEM), reg(addr.base.code()), offset(addr.offset) {}

  Tag getTag() const { return tag; }

  Register toReg() const {
    MOZ_ASSERT(tag == REG);
    return Register::FromCode(reg);
  }

  FloatRegister toFReg() const {
    MOZ_ASSERT(tag == FREG);
    return FloatRegister::FromCode(reg);
  }

  void toAddr(Register* r, Imm32* dest) const {
    MOZ_ASSERT(tag == MEM);
    *r = Register::FromCode(reg);
    *dest = Imm32(offset);
  }
  Address toAddress() const {
    MOZ_ASSERT(tag == MEM);
    return Address(Register::FromCode(reg), offset);
  }
  int32_t disp() const {
    MOZ_ASSERT(tag == MEM);
    return offset;
  }

  int32_t base() const {
    MOZ_ASSERT(tag == MEM);
    return reg;
  }
  Register baseReg() const {
    MOZ_ASSERT(tag == MEM);
    return Register::FromCode(reg);
  }
};

typedef js::jit::AssemblerBuffer<Instruction> PPCBuffer;

class PPCBufferWithExecutableCopy : public PPCBuffer {
 public:
  void executableCopy(uint8_t* buffer) {
    if (this->oom()) {
      return;
    }
    memcpy(buffer, this->data(), this->size());
  }

  bool appendRawCode(const uint8_t* code, size_t numBytes) {
    if (this->oom()) {
      return false;
    }
    this->putBytes(numBytes, code);
    return !this->oom();
  }
};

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

// Whether an Imm32 fits in an unsigned 16-bit immediate.
#define PPC_IMM_OK_U(x) (MOZ_LIKELY(((x).value & 0xffff0000) == 0))

// Whether an Imm32 fits in a signed 16-bit immediate.
#define PPC_IMM_OK_S(x)                        \
  (MOZ_LIKELY(((x).value & 0xffff8000) == 0 || \
              ((x).value & 0xffff8000) == 0xffff8000))

// Whether the offset part of an Address fits in a signed 16-bit immediate.
#define PPC_OFFS_OK(x)                          \
  (MOZ_LIKELY(((x).offset & 0xffff8000) == 0 || \
              ((x).offset & 0xffff8000) == 0xffff8000))

// Same test but checking a bit ahead (for paired loads).
#define PPC_OFFS_INCR_OK(x, incr)                          \
  (MOZ_LIKELY((((x).offset + (incr)) & 0xffff8000) == 0 || \
              (((x).offset + (incr)) & 0xffff8000) == 0xffff8000))

#endif /* jit_ppc64_Assembler_ppc64_h */
