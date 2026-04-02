/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "jit/ppc64/CodeGenerator-ppc64.h"

#include "mozilla/MathAlgorithms.h"

#include <bit>

#include "builtin/Number.h"
#include "jit/CodeGenerator.h"
#include "jit/InlineScriptTree.h"
#include "jit/JitRuntime.h"
#include "jit/MIR-wasm.h"
#include "jit/MIR.h"
#include "jit/MIRGraph.h"
#include "vm/JSContext.h"
#include "vm/Realm.h"
#include "vm/Shape.h"

#include "jit/shared/CodeGenerator-shared-inl.h"
#include "vm/JSScript-inl.h"

using namespace js;
using namespace js::jit;

using JS::GenericNaN;

namespace js {
namespace jit {

CodeGeneratorPPC64::CodeGeneratorPPC64(MIRGenerator* gen, LIRGraph* graph,
                                       MacroAssembler* masm,
                                       const wasm::CodeMetadata* codeMeta)
    : CodeGeneratorShared(gen, graph, masm, codeMeta) {}

Operand CodeGeneratorPPC64::ToOperand(const LAllocation& a) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

Operand CodeGeneratorPPC64::ToOperand(const LAllocation* a) {
  return ToOperand(*a);
}

MoveOperand CodeGeneratorPPC64::toMoveOperand(LAllocation a) const {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::bailoutIfFalseBool(Register lhs, LSnapshot* snapshot) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::bailoutFrom(Label* label, LSnapshot* snapshot) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::bailout(LSnapshot* snapshot) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

bool CodeGeneratorPPC64::generateOutOfLineCode() {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::branchToBlock(MBasicBlock* block) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::emitTableSwitchDispatch(MTableSwitch* mir,
                                                 Register index,
                                                 Register base) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::generateInvalidateEpilogue() {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::visitOutOfLineTableSwitch(OutOfLineTableSwitch* ool) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::visitOutOfLineWasmTruncateCheck(
    OutOfLineWasmTruncateCheck* ool) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::emitBigIntPtrDiv(LBigIntPtrDiv* ins, Register dividend,
                                          Register divisor, Register output) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::emitBigIntPtrMod(LBigIntPtrMod* ins, Register dividend,
                                          Register divisor, Register output) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

// ===============================================================
// CodeGenerator::visit* stubs

void CodeGenerator::visitBox(LBox* box) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitUnbox(LUnbox* unbox) { MOZ_CRASH("PPC64: NYI"); }

void CodeGenerator::visitAddI(LAddI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitAddIntPtr(LAddIntPtr* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitAddI64(LAddI64* lir) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitSubI(LSubI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitSubIntPtr(LSubIntPtr* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitSubI64(LSubI64* lir) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitMulI(LMulI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitMulIntPtr(LMulIntPtr* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitMulI64(LMulI64* lir) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitDivI(LDivI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitDivPowTwoI(LDivPowTwoI* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitModI(LModI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitModPowTwoI(LModPowTwoI* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitModMaskI(LModMaskI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitNegI(LNegI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitNegI64(LNegI64* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitUDivOrMod(LUDivOrMod* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitDivOrModI64(LDivOrModI64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitUDivOrModI64(LUDivOrModI64* lir) {
  MOZ_CRASH("PPC64: NYI");
}

void CodeGenerator::visitBitNotI(LBitNotI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitBitNotI64(LBitNotI64* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitBitOpI(LBitOpI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitBitOpI64(LBitOpI64* lir) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitShiftI(LShiftI* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitShiftIntPtr(LShiftIntPtr* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitShiftI64(LShiftI64* lir) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitUrshD(LUrshD* ins) { MOZ_CRASH("PPC64: NYI"); }

void CodeGenerator::visitMathD(LMathD* math) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitMathF(LMathF* math) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitMinMaxD(LMinMaxD* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitMinMaxF(LMinMaxF* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitNegD(LNegD* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitNegF(LNegF* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitPowHalfD(LPowHalfD* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitNotD(LNotD* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitNotF(LNotF* ins) { MOZ_CRASH("PPC64: NYI"); }

void CodeGenerator::visitCompareD(LCompareD* comp) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitCompareF(LCompareF* comp) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitCompareDAndBranch(LCompareDAndBranch* comp) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitCompareFAndBranch(LCompareFAndBranch* comp) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitTestDAndBranch(LTestDAndBranch* test) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitTestFAndBranch(LTestFAndBranch* test) {
  MOZ_CRASH("PPC64: NYI");
}

void CodeGenerator::visitTruncateDToInt32(LTruncateDToInt32* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitTruncateFToInt32(LTruncateFToInt32* ins) {
  MOZ_CRASH("PPC64: NYI");
}

void CodeGenerator::visitExtendInt32ToInt64(LExtendInt32ToInt64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWrapInt64ToInt32(LWrapInt64ToInt32* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitSignExtendInt64(LSignExtendInt64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmExtendU32Index(LWasmExtendU32Index* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmWrapU32Index(LWasmWrapU32Index* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmTruncateToInt32(LWasmTruncateToInt32* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmTruncateToInt64(LWasmTruncateToInt64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitInt64ToFloatingPoint(LInt64ToFloatingPoint* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmUint32ToDouble(LWasmUint32ToDouble* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmUint32ToFloat32(LWasmUint32ToFloat32* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmBuiltinTruncateDToInt32(
    LWasmBuiltinTruncateDToInt32* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmBuiltinTruncateFToInt32(
    LWasmBuiltinTruncateFToInt32* lir) {
  MOZ_CRASH("PPC64: NYI");
}

void CodeGenerator::visitWasmLoad(LWasmLoad* lir) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitWasmStore(LWasmStore* lir) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitWasmLoadI64(LWasmLoadI64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmStoreI64(LWasmStoreI64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAsmJSLoadHeap(LAsmJSLoadHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAsmJSStoreHeap(LAsmJSStoreHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmStackArg(LWasmStackArg* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmStackArgI64(LWasmStackArgI64* ins) {
  MOZ_CRASH("PPC64: NYI");
}

void CodeGenerator::visitWasmSelect(LWasmSelect* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmSelectI64(LWasmSelectI64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmCompareAndSelect(LWasmCompareAndSelect* ins) {
  MOZ_CRASH("PPC64: NYI");
}

void CodeGenerator::visitWasmAddOffset(LWasmAddOffset* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmAddOffset64(LWasmAddOffset64* lir) {
  MOZ_CRASH("PPC64: NYI");
}

void CodeGenerator::visitEffectiveAddress2(LEffectiveAddress2* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitEffectiveAddress3(LEffectiveAddress3* ins) {
  MOZ_CRASH("PPC64: NYI");
}

void CodeGenerator::visitWasmMulI64WideHI64(LWasmMulI64WideHI64* ins) {
  MOZ_CRASH("PPC64: NYI");
}

// Typed Array Atomics
void CodeGenerator::visitCompareExchangeTypedArrayElement(
    LCompareExchangeTypedArrayElement* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAtomicExchangeTypedArrayElement(
    LAtomicExchangeTypedArrayElement* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAtomicTypedArrayElementBinop(
    LAtomicTypedArrayElementBinop* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAtomicTypedArrayElementBinopForEffect(
    LAtomicTypedArrayElementBinopForEffect* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitCompareExchangeTypedArrayElement64(
    LCompareExchangeTypedArrayElement64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAtomicExchangeTypedArrayElement64(
    LAtomicExchangeTypedArrayElement64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAtomicTypedArrayElementBinop64(
    LAtomicTypedArrayElementBinop64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAtomicTypedArrayElementBinopForEffect64(
    LAtomicTypedArrayElementBinopForEffect64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAtomicLoad64(LAtomicLoad64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitAtomicStore64(LAtomicStore64* lir) {
  MOZ_CRASH("PPC64: NYI");
}

// Wasm Atomics
void CodeGenerator::visitWasmCompareExchangeHeap(
    LWasmCompareExchangeHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmAtomicExchangeHeap(LWasmAtomicExchangeHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmAtomicBinopHeap(LWasmAtomicBinopHeap* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmAtomicBinopHeapForEffect(
    LWasmAtomicBinopHeapForEffect* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmCompareExchangeI64(LWasmCompareExchangeI64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmAtomicExchangeI64(LWasmAtomicExchangeI64* lir) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmAtomicBinopI64(LWasmAtomicBinopI64* lir) {
  MOZ_CRASH("PPC64: NYI");
}

// SIMD (all stubs)
void CodeGenerator::visitSimd128(LSimd128* ins) { MOZ_CRASH("PPC64: NYI"); }
void CodeGenerator::visitWasmTernarySimd128(LWasmTernarySimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmBinarySimd128(LWasmBinarySimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmBinarySimd128WithConstant(
    LWasmBinarySimd128WithConstant* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmVariableShiftSimd128(
    LWasmVariableShiftSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmConstantShiftSimd128(
    LWasmConstantShiftSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmSignReplicationSimd128(
    LWasmSignReplicationSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmShuffleSimd128(LWasmShuffleSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmPermuteSimd128(LWasmPermuteSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmReplaceLaneSimd128(LWasmReplaceLaneSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmReplaceInt64LaneSimd128(
    LWasmReplaceInt64LaneSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmScalarToSimd128(LWasmScalarToSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmInt64ToSimd128(LWasmInt64ToSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmUnarySimd128(LWasmUnarySimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmReduceSimd128(LWasmReduceSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmReduceAndBranchSimd128(
    LWasmReduceAndBranchSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmReduceSimd128ToInt64(
    LWasmReduceSimd128ToInt64* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmLoadLaneSimd128(LWasmLoadLaneSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}
void CodeGenerator::visitWasmStoreLaneSimd128(LWasmStoreLaneSimd128* ins) {
  MOZ_CRASH("PPC64: NYI");
}

}  // namespace jit
}  // namespace js
