// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>

namespace ghostnote::audio {

/// The sample rate Ghostnote plays, renders and exports at unless told
/// otherwise: 48 kHz, what audio interfaces and video work at.
inline constexpr std::uint32_t kDefaultSampleRate = 48000;

} // namespace ghostnote::audio
