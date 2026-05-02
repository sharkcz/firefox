/*
 * Copyright 2026 Google Inc.
 *
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

#include "src/core/SkOpts.h"

#if !defined(SK_ENABLE_OPTIMIZE_SIZE)

namespace SkOpts {
    // POWER8/VSX baseline tier. Stub today; native VSX kernels land later.
    void Init_vsx() {}
}  // namespace SkOpts

#endif // SK_ENABLE_OPTIMIZE_SIZE
