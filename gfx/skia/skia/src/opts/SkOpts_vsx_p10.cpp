/*
 * Copyright 2026 Google Inc.
 *
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

#include "src/core/SkOpts.h"

#if !defined(SK_ENABLE_OPTIMIZE_SIZE)

namespace SkOpts {
    // POWER10/VSX 3.1 (ISA 3.1) tier. Stub today; native kernels land later.
    void Init_vsx_p10() {}
}  // namespace SkOpts

#endif // SK_ENABLE_OPTIMIZE_SIZE
