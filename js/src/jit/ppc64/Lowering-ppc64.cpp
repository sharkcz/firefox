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

namespace js {
namespace jit {

LTableSwitch* LIRGeneratorPPC64::newLTableSwitch(const LAllocation& in,
                                                 const LDefinition& inputCopy,
                                                 MTableSwitch* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

LTableSwitchV* LIRGeneratorPPC64::newLTableSwitchV(MTableSwitch* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerForShift(LInstructionHelper<1, 2, 0>* ins,
                                      MDefinition* mir, MDefinition* lhs,
                                      MDefinition* rhs) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerForShiftInt64(
    LInstructionHelper<INT64_PIECES, INT64_PIECES + 1, 0>* ins,
    MDefinition* mir, MDefinition* lhs, MDefinition* rhs) {
  MOZ_CRASH("PPC64 Lowering stub");
}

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

void LIRGeneratorPPC64::lowerAtomicLoad64(MLoadUnboxedScalar* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

void LIRGeneratorPPC64::lowerAtomicStore64(MStoreUnboxedScalar* ins) {
  MOZ_CRASH("PPC64 Lowering stub");
}

}  // namespace jit
}  // namespace js
