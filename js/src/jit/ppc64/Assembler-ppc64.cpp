/* -*- Mode: C++; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 * vim: set ts=8 sts=2 et sw=2 tw=80:
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "jit/ppc64/Assembler-ppc64.h"

#include "jit/AutoWritableJitCode.h"

namespace js {
namespace jit {

ABIArgGenerator::ABIArgGenerator()
    : stackOffset_(0), usedGPRs_(0), usedFPRs_(0), current_() {}

ABIArg ABIArgGenerator::next(MIRType argType) {
  // ELFv2 ABI: 8 GPRs (r3-r10), 13 FPRs (f1-f13).
  // Integer and FP register indices are tracked independently.
  switch (argType) {
    case MIRType::Int32:
    case MIRType::Int64:
    case MIRType::Pointer:
    case MIRType::RefOrNull:
    case MIRType::StackResults:
      if (usedGPRs_ < NumIntArgRegs) {
        current_ = ABIArg(Register::FromCode(r3.code() + usedGPRs_));
        usedGPRs_++;
        break;
      }
      current_ = ABIArg(stackOffset_);
      stackOffset_ += sizeof(uint64_t);
      break;
    case MIRType::Float32:
    case MIRType::Double:
      if (usedFPRs_ < NumFloatArgRegs) {
        current_ = ABIArg(FloatRegister::FromCode(f1.code() + usedFPRs_));
        usedFPRs_++;
        break;
      }
      current_ = ABIArg(stackOffset_);
      stackOffset_ += sizeof(uint64_t);
      break;
    default:
      MOZ_CRASH("Unexpected argument type");
  }
  return current_;
}

}  // namespace jit
}  // namespace js
