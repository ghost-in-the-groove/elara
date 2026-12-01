// SPDX-License-Identifier: AGPL-3.0-or-later
// Internal: runs independent jobs (parts, tracks) on several threads.
#pragma once

#include <ghostnote/core/parallel.hpp>

namespace ghostnote::io::detail {

using core::forEachIndex;
using core::threadsFor;

} // namespace ghostnote::io::detail
