// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/core/version.hpp>

namespace ghostnote::core {

std::string_view version() noexcept {
    return GHOSTNOTE_VERSION_STRING;
}

} // namespace ghostnote::core
