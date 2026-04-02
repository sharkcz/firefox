/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef jit_ppc64_SharedICHelpers_ppc64_h
#define jit_ppc64_SharedICHelpers_ppc64_h

#include "jit/BaselineIC.h"
#include "jit/JitFrames.h"
#include "jit/MacroAssembler.h"
#include "jit/SharedICRegisters.h"

namespace js {
namespace jit {

// Distance from sp to the top Value inside an IC stub (no return address on
// the stack on PPC64).
static const size_t ICStackValueOffset = 0;

struct BaselineStubFrame {
  uintptr_t savedFrame;
  uintptr_t savedStub;
  uintptr_t returnAddress;
  uintptr_t descriptor;
};

inline void EmitRestoreTailCallReg(MacroAssembler& masm) {
  // No-op; LR is always the return address on PPC64.
}

inline void EmitRepushTailCallReg(MacroAssembler& masm) {
  // No-op; LR is always the return address on PPC64.
}

inline void EmitCallIC(MacroAssembler& masm, CodeOffset* callOffset) {
  MOZ_CRASH("PPC64 SharedICHelpers stub");
}

inline void EmitReturnFromIC(MacroAssembler& masm) {
  MOZ_CRASH("PPC64 SharedICHelpers stub");
}

inline void EmitBaselineLeaveStubFrame(MacroAssembler& masm) {
  MOZ_CRASH("PPC64 SharedICHelpers stub");
}

template <typename AddrType>
inline void EmitPreBarrier(MacroAssembler& masm, const AddrType& addr,
                           MIRType type) {
  MOZ_CRASH("PPC64 SharedICHelpers stub");
}

inline void EmitStubGuardFailure(MacroAssembler& masm) {
  MOZ_CRASH("PPC64 SharedICHelpers stub");
}

}  // namespace jit
}  // namespace js

#endif /* jit_ppc64_SharedICHelpers_ppc64_h */
