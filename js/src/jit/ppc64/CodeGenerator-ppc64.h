/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef jit_ppc64_CodeGenerator_ppc64_h
#define jit_ppc64_CodeGenerator_ppc64_h

#include "jit/ppc64/Assembler-ppc64.h"
#include "jit/shared/CodeGenerator-shared.h"

namespace js {
namespace jit {

class CodeGeneratorPPC64;
class OutOfLineTableSwitch;

using OutOfLineWasmTruncateCheck =
    OutOfLineWasmTruncateCheckBase<CodeGeneratorPPC64>;

class CodeGeneratorPPC64 : public CodeGeneratorShared {
  friend class MoveResolverPPC64;

 protected:
  CodeGeneratorPPC64(MIRGenerator* gen, LIRGraph* graph, MacroAssembler* masm,
                     const wasm::CodeMetadata* codeMeta);

  NonAssertingLabel deoptLabel_;

  Operand ToOperand(const LAllocation& a);
  Operand ToOperand(const LAllocation* a);
  MoveOperand toMoveOperand(LAllocation a) const;

  void bailoutCmp32(Assembler::Condition c, Register lhs, Register rhs,
                    LSnapshot* snapshot);
  void bailoutCmpPtr(Assembler::Condition c, Register lhs, ImmWord rhs,
                     LSnapshot* snapshot);
  void bailoutTest32(Assembler::Condition c, Register lhs, Imm32 rhs,
                     LSnapshot* snapshot);
  void bailoutIfFalseBool(Register lhs, LSnapshot* snapshot);
  void bailoutFrom(Label* label, LSnapshot* snapshot);
  void bailout(LSnapshot* snapshot);

 protected:
  bool generateOutOfLineCode();
  void branchToBlock(MBasicBlock* block);

  void emitTableSwitchDispatch(MTableSwitch* mir, Register index,
                               Register base);

  void generateInvalidateEpilogue();

 public:
  void visitOutOfLineTableSwitch(OutOfLineTableSwitch* ool);
  void visitOutOfLineWasmTruncateCheck(OutOfLineWasmTruncateCheck* ool);
};

typedef CodeGeneratorPPC64 CodeGeneratorSpecific;

}  // namespace jit
}  // namespace js

#endif /* jit_ppc64_CodeGenerator_ppc64_h */
