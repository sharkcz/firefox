/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "jit/ppc64/CodeGenerator-ppc64.h"

#include "jit/CodeGenerator.h"
#include "jit/MIR-wasm.h"
#include "jit/MIR.h"
#include "jit/MIRGraph.h"

#include "jit/shared/CodeGenerator-shared-inl.h"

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

void CodeGeneratorPPC64::bailoutCmp32(Assembler::Condition c, Register lhs,
                                      Register rhs, LSnapshot* snapshot) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::bailoutCmpPtr(Assembler::Condition c, Register lhs,
                                       ImmWord rhs, LSnapshot* snapshot) {
  MOZ_CRASH("PPC64 CodeGenerator stub");
}

void CodeGeneratorPPC64::bailoutTest32(Assembler::Condition c, Register lhs,
                                       Imm32 rhs, LSnapshot* snapshot) {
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

}  // namespace jit
}  // namespace js
