/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "jit/ppc64/MoveEmitter-ppc64.h"

#include "jit/MacroAssembler-inl.h"

using namespace js;
using namespace js::jit;

void MoveEmitterPPC64::breakCycle(const MoveOperand& from,
                                  const MoveOperand& to, MoveOp::Type type,
                                  uint32_t slotId) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

void MoveEmitterPPC64::completeCycle(const MoveOperand& from,
                                     const MoveOperand& to, MoveOp::Type type,
                                     uint32_t slotId) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

void MoveEmitterPPC64::emit(const MoveResolver& moves) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

Address MoveEmitterPPC64::cycleSlot(uint32_t slot, uint32_t subslot) const {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

int32_t MoveEmitterPPC64::getAdjustedOffset(const MoveOperand& operand) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

Address MoveEmitterPPC64::getAdjustedAddress(const MoveOperand& operand) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

void MoveEmitterPPC64::emitMove(const MoveOperand& from,
                                const MoveOperand& to) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

void MoveEmitterPPC64::emitInt32Move(const MoveOperand& from,
                                     const MoveOperand& to) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

void MoveEmitterPPC64::emitFloat32Move(const MoveOperand& from,
                                       const MoveOperand& to) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

void MoveEmitterPPC64::emitDoubleMove(const MoveOperand& from,
                                      const MoveOperand& to) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

void MoveEmitterPPC64::emit(const MoveOp& move) {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

void MoveEmitterPPC64::assertDone() { MOZ_ASSERT(inCycle_ == 0); }

Register MoveEmitterPPC64::tempReg() { MOZ_CRASH("PPC64 MoveEmitter stub"); }

FloatRegister MoveEmitterPPC64::tempFloatReg() {
  MOZ_CRASH("PPC64 MoveEmitter stub");
}

void MoveEmitterPPC64::finish() {
  assertDone();

  masm.freeStack(masm.framePushed() - pushedAtStart_);
}
