// Copyright (c) 2026 Robert G. Patterson
// SPDX-License-Identifier: MIT

#pragma once

#include <string_view>

#include "records/legacy_record_index.h"

namespace finale_mus_reader {

/// @brief The fixed-row tag of the record shared by the playback options and the playback data options.
inline constexpr std::string_view playDefsTag = "pd";

/// @brief The class id of the same record in zlib files.
inline constexpr records::LegacyTag zlibPlayDefsClass = 0x00be;

} // namespace finale_mus_reader
