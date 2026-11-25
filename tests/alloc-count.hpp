// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Live heap blocks of the test program (operator new minus operator delete), see alloc-count.cpp.
#pragma once

namespace alloc_count {
long long live();  // blocks allocated with operator new and not yet deleted
long long total(); // blocks allocated since the program started
} // namespace alloc_count
