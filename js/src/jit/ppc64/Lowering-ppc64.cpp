/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "jit/ppc64/Lowering-ppc64.h"

#include "jit/Lowering.h"
#include "jit/MIR-wasm.h"
#include "jit/MIR.h"
#include "jit/ppc64/Assembler-ppc64.h"
#include "jit/shared/Lowering-shared-inl.h"

using namespace js;
using namespace js::jit;

namespace js {
namespace jit {

LTableSwitch* LIRGeneratorPPC64::newLTableSwitch(const LAllocation& in,
                                                 const LDefinition& inputCopy) {
  MOZ_CRASH("PPC64 Lowering stub");
}

LTableSwitchV* LIRGeneratorPPC64::newLTableSwitchV(const LBoxAllocation& in) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerForShift(LInstructionHelper<1, 2, 0>* ins,
                                      MDefinition* mir, MDefinition* lhs,
                                      MDefinition* rhs) {
  MOZ_CRASH("PPC64 Lowering stub");
}

template <class LInstr>
void LIRGeneratorPPC64::lowerForShiftInt64(LInstr* ins, MDefinition* mir,
                                           MDefinition* lhs, MDefinition* rhs) {
  MOZ_CRASH("PPC64 Lowering stub");
}

template void LIRGeneratorPPC64::lowerForShiftInt64(LShiftI64* ins,
                                                    MDefinition* mir,
                                                    MDefinition* lhs,
                                                    MDefinition* rhs);
template void LIRGeneratorPPC64::lowerForShiftInt64(LRotateI64* ins,
                                                    MDefinition* mir,
                                                    MDefinition* lhs,
                                                    MDefinition* rhs);

void LIRGeneratorPPC64::lowerForALU(LInstructionHelper<1, 1, 0>* ins,
                                    MDefinition* mir, MDefinition* input) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerForALU(LInstructionHelper<1, 2, 0>* ins,
                                    MDefinition* mir, MDefinition* lhs,
                                    MDefinition* rhs) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerForALUInt64(
    LInstructionHelper<INT64_PIECES, INT64_PIECES, 0>* ins, MDefinition* mir,
    MDefinition* input) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerForALUInt64(
    LInstructionHelper<INT64_PIECES, 2 * INT64_PIECES, 0>* ins,
    MDefinition* mir, MDefinition* lhs, MDefinition* rhs) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerForMulInt64(LMulI64* ins, MMul* mir,
                                         MDefinition* lhs, MDefinition* rhs) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerForFPU(LInstructionHelper<1, 1, 0>* ins,
                                    MDefinition* mir, MDefinition* input) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerForFPU(LInstructionHelper<1, 2, 0>* ins,
                                    MDefinition* mir, MDefinition* lhs,
                                    MDefinition* rhs) {
  MOZ_CRASH("PPC64 Lowering stub");
}

LBoxAllocation LIRGeneratorPPC64::useBoxFixed(MDefinition* mir, Register reg1,
                                              Register reg2, bool useAtStart) {
  MOZ_CRASH("PPC64 Lowering stub");
}

LAllocation LIRGeneratorPPC64::useByteOpRegister(MDefinition* mir) {
  return useRegister(mir);
}

LAllocation LIRGeneratorPPC64::useByteOpRegisterAtStart(MDefinition* mir) {
  return useRegisterAtStart(mir);
}

LAllocation LIRGeneratorPPC64::useByteOpRegisterOrNonDoubleConstant(
    MDefinition* mir) {
  return useRegisterOrNonDoubleConstant(mir);
}

LDefinition LIRGeneratorPPC64::tempByteOpRegister() { return temp(); }

LDefinition LIRGeneratorPPC64::tempToUnbox() { return temp(); }

void LIRGeneratorPPC64::lowerUntypedPhiInput(MPhi* phi, uint32_t inputPosition,
                                             LBlock* block, size_t lirIndex) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerInt64PhiInput(MPhi* phi, uint32_t inputPosition,
                                           LBlock* block, size_t lirIndex) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::defineInt64Phi(MPhi* phi, size_t lirIndex) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerMulI(MMul* mul, MDefinition* lhs,
                                  MDefinition* rhs) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerDivI(MDiv* div) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerDivI64(MDiv* div) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerModI(MMod* mod) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerModI64(MMod* mod) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerUDiv(MDiv* div) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerUDivI64(MDiv* div) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerUMod(MMod* mod) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerUModI64(MMod* mod) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerUrshD(MUrsh* mir) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerPowOfTwoI(MPow* mir) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerBigIntPtrDiv(MBigIntPtrDiv* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerBigIntPtrMod(MBigIntPtrMod* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerBigIntPtrLsh(MBigIntPtrLsh* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerBigIntPtrRsh(MBigIntPtrRsh* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerTruncateDToInt32(MTruncateToInt32* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerTruncateFToInt32(MTruncateToInt32* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerBuiltinInt64ToFloatingPoint(
    MBuiltinInt64ToFloatingPoint* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerWasmSelectI(MWasmSelect* select) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerWasmSelectI64(MWasmSelect* select) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerWasmBuiltinTruncateToInt32(
    MWasmBuiltinTruncateToInt32* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerWasmBuiltinTruncateToInt64(
    MWasmBuiltinTruncateToInt64* ins) {
  MOZ_CRASH("We don't use it for this architecture");
}

void LIRGeneratorPPC64::lowerWasmBuiltinDivI64(MWasmBuiltinDivI64* div) {
  MOZ_CRASH("We don't use runtime div for this architecture");
}

void LIRGeneratorPPC64::lowerWasmBuiltinModI64(MWasmBuiltinModI64* mod) {
  MOZ_CRASH("We don't use runtime mod for this architecture");
}

void LIRGeneratorPPC64::lowerAtomicLoad64(MLoadUnboxedScalar* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerAtomicStore64(MStoreUnboxedScalar* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

// ===============================================================
// LIRGenerator::visit* stubs

void LIRGenerator::visitBox(MBox* box) { MOZ_CRASH("PPC64: NYI"); }
void LIRGenerator::visitUnbox(MUnbox* unbox) { MOZ_CRASH("PPC64: NYI"); }
void LIRGenerator::visitCopySign(MCopySign* ins) { MOZ_CRASH("PPC64: NYI"); }
void LIRGenerator::visitExtendInt32ToInt64(MExtendInt32ToInt64* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitSignExtendInt64(MSignExtendInt64* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitInt64ToFloatingPoint(MInt64ToFloatingPoint* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitSubstr(MSubstr* ins) { MOZ_CRASH("PPC64: NYI"); }
void LIRGenerator::visitReturnImpl(MDefinition* opd, bool isGenerator) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitCompareExchangeTypedArrayElement(
    MCompareExchangeTypedArrayElement* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitAtomicExchangeTypedArrayElement(
    MAtomicExchangeTypedArrayElement* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitAtomicTypedArrayElementBinop(
    MAtomicTypedArrayElementBinop* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitAsmJSLoadHeap(MAsmJSLoadHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitAsmJSStoreHeap(MAsmJSStoreHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmLoad(MWasmLoad* ins) { MOZ_CRASH("PPC64: NYI"); }
void LIRGenerator::visitWasmStore(MWasmStore* ins) { MOZ_CRASH("PPC64: NYI"); }
void LIRGenerator::visitWasmTruncateToInt64(MWasmTruncateToInt64* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmUnsignedToDouble(MWasmUnsignedToDouble* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmUnsignedToFloat32(MWasmUnsignedToFloat32* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmCompareExchangeHeap(MWasmCompareExchangeHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmAtomicExchangeHeap(MWasmAtomicExchangeHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmAtomicBinopHeap(MWasmAtomicBinopHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}

// SIMD stubs
void LIRGenerator::visitWasmTernarySimd128(MWasmTernarySimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmBinarySimd128(MWasmBinarySimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmBinarySimd128WithConstant(
    MWasmBinarySimd128WithConstant* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmShiftSimd128(MWasmShiftSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmShuffleSimd128(MWasmShuffleSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmReplaceLaneSimd128(MWasmReplaceLaneSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmScalarToSimd128(MWasmScalarToSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmUnarySimd128(MWasmUnarySimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmReduceSimd128(MWasmReduceSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmLoadLaneSimd128(MWasmLoadLaneSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void LIRGenerator::visitWasmStoreLaneSimd128(MWasmStoreLaneSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}

// LIRGeneratorShared stubs
bool LIRGeneratorShared::canSpecializeWasmCompareAndSelect(
    MCompare::CompareType compTy, MIRType insTy) {
  return false;
}

void LIRGeneratorShared::lowerWasmCompareAndSelect(MWasmSelect* ins,
                                                   MDefinition* lhs,
                                                   MDefinition* rhs,
                                                   MCompare::CompareType compTy,
                                                   JSOp jsop) {
  MOZ_CRASH("PPC64: NYI");
}

// MIR helpers needed by the linker
#ifdef ENABLE_WASM_SIMD
bool MWasmTernarySimd128::specializeBitselectConstantMaskAsShuffle(
    int8_t shuffle[16]) {
  return false;
}
#endif

bool MWasmBinarySimd128::specializeForConstantRhs() { return false; }

}  // namespace jit
}  // namespace js
