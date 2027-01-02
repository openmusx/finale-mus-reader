// Copyright (c) 2026 Robert G. Patterson
// SPDX-License-Identifier: MIT

#include "import/others.h"
#include "import/shared/play_defs_records.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "musx/musx.h"

namespace finale_mus_reader {
namespace others {
namespace {

using PlaybackDataTarget = musx::dom::others::PlaybackDataOptions;

// Word positions. Words 0, 1, and the low four bits of word 4 hold the SMPTE settings of
// options::PlaybackOptions. Words past the second movie time are unused and may hold leftover data.
constexpr std::size_t playbackDataExpressionSlot = 3;
constexpr std::size_t playbackDataTimeFormatSlot = 4;
constexpr std::size_t playbackDataFlagSlot = 5;
constexpr std::size_t playbackDataMovieTimeSlot = 6;
constexpr std::size_t playbackDataDocTimeSlot = 8;

constexpr std::uint16_t playbackDataSmpteFormatMask = 0x0010;
constexpr std::uint16_t playbackDataDurationsMask = 0x0001;
constexpr std::uint16_t playbackDataVelocitiesMask = 0x0002;
constexpr unsigned playbackDataSyncShift = 14;

// The flag word in effect for a document that stores no record.
constexpr std::uint16_t playbackDataAbsentFlags = 0x0cb3;

struct PlaybackDataFlag
{
    const char* member;
    bool PlaybackDataTarget::* value;
    std::uint16_t mask;
};

constexpr std::array playbackDataFlags{
    PlaybackDataFlag{"noteDurations", &PlaybackDataTarget::noteDurations, playbackDataDurationsMask},
    PlaybackDataFlag{"keyVelocities", &PlaybackDataTarget::keyVelocities, playbackDataVelocitiesMask},
    PlaybackDataFlag{"sendPatchesBeforePlay", &PlaybackDataTarget::sendPatchesBeforePlay, 0x0010},
    PlaybackDataFlag{"tempoChanges", &PlaybackDataTarget::tempoChanges, 0x0020},
    PlaybackDataFlag{"midiExpressions", &PlaybackDataTarget::midiExpressions, 0x0080},
    PlaybackDataFlag{"scrollingPlayback", &PlaybackDataTarget::scrollingPlayback, 0x0400},
    PlaybackDataFlag{"resetRepeats", &PlaybackDataTarget::resetRepeats, 0x0800},
    PlaybackDataFlag{"sendMidiSyncContinuousData", &PlaybackDataTarget::sendMidiSyncContinuousData, 0x1000},
    PlaybackDataFlag{"sendMidiSyncPatchChanges", &PlaybackDataTarget::sendMidiSyncPatchChanges, 0x2000},
};

constexpr std::array playbackDataExpressionStates{
    PlaybackDataTarget::ExpressionState::Chase,
    PlaybackDataTarget::ExpressionState::New,
    PlaybackDataTarget::ExpressionState::UseBuffer,
};

// SyncMode::None has no stored form.
constexpr std::array playbackDataSyncModes{
    PlaybackDataTarget::SyncMode::Internal,
    PlaybackDataTarget::SyncMode::ExternalMidiClock,
    PlaybackDataTarget::SyncMode::ExternalMtc,
    PlaybackDataTarget::SyncMode::ExternalTap,
};

/// @brief Fills and adds one target.
/// @param rows The stored rows, or none for a document without the record.
void importPlaybackDataRecord(const ImportContext& context, const RecordFamilySource& source, std::span<const records::LegacyRow> rows,
    std::shared_ptr<PlaybackDataTarget> target)
{
    const auto payload = collectRecordPayload(source, rows);
    const auto byteOrder = context.profile.byteOrder;
    const auto word = [&](std::size_t slot) -> std::uint16_t {
        return slot * 2 + 2 <= payload.size() ? payloadWord(payload, slot * 2, byteOrder) : std::uint16_t{};
    };
    // **Believed** to follow the container's word order, like the SMPTE start time in the same record.
    const auto longAt = [&](std::size_t slot) -> std::int32_t {
        return slot * 2 + 4 <= payload.size() ? payloadLong(payload, slot * 2, byteOrder, nativeLongWordOrder(byteOrder)) : 0;
    };

    const auto expression = word(playbackDataExpressionSlot);
    const bool expressionKnown = expression < playbackDataExpressionStates.size();
    if (expressionKnown) {
        target->expressionState = playbackDataExpressionStates[expression];
    } else {
        context.report.diagnostics.push_back(
            {musx::util::Logger::LogLevel::Warning, "Playback data options have an unknown expression state " + std::to_string(expression) + "."});
    }
    const bool smpteFormat = (word(playbackDataTimeFormatSlot) & playbackDataSmpteFormatMask) != 0;
    target->timeFormat = smpteFormat ? PlaybackDataTarget::TimeFormat::Smpte : PlaybackDataTarget::TimeFormat::Real;

    const auto flags = rows.empty() ? playbackDataAbsentFlags : word(playbackDataFlagSlot);
    for (const auto& flag : playbackDataFlags) {
        (*target).*flag.value = (flags & flag.mask) != 0;
    }
    // In the Coda-banner era, captured durations are never played without captured velocities.
    const bool velocitiesImplied = context.profile.epoch == FormatEpoch::CodaBanner && target->noteDurations && !target->keyVelocities;
    if (velocitiesImplied) {
        target->keyVelocities = true;
    }
    const auto syncCode = static_cast<std::size_t>(flags >> playbackDataSyncShift);
    target->syncMode = playbackDataSyncModes[syncCode];
    target->movieStartTimeInMovie = longAt(playbackDataMovieTimeSlot);
    target->movieStartTimeInDoc = longAt(playbackDataDocTimeSlot);

    withReporting(context.report, [&]<typename Reporting>(Reporting& reporting) {
        using Origin = typename Reporting::Origin;
        const auto key = reporting.template instanceKey<PlaybackDataTarget>(target->getSourcePartId(), target->getCmper());
        const auto reportField = [&](const char* member, std::size_t slot, std::size_t words, std::int64_t raw, Origin origin = Origin::LegacyMus) {
            if (origin == Origin::Unmapped) {
                reportFallbackField(reporting, key, member, origin, raw);
            } else if ((slot + words) * 2 > payload.size()) {
                reportFallbackField(reporting, key, member, Origin::LegacyBehavior, raw);
            } else {
                reportLegacyField(reporting, key, source, source.rowOfWord(rows, slot), member, source.byteOffsetInRow(slot * 2), raw, origin);
            }
        };
        reportField("expressionState", playbackDataExpressionSlot, 1, expression, expressionKnown ? Origin::LegacyMus : Origin::Unmapped);
        reportField("timeFormat", playbackDataTimeFormatSlot, 1, smpteFormat);
        for (const auto& flag : playbackDataFlags) {
            const bool adjusted = velocitiesImplied && flag.mask == playbackDataVelocitiesMask;
            reportField(flag.member, playbackDataFlagSlot, 1, (flags & flag.mask) != 0, adjusted ? Origin::LegacyMusAdjusted : Origin::LegacyMus);
        }
        reportField("syncMode", playbackDataFlagSlot, 1, static_cast<std::int64_t>(syncCode));
        reportField("movieStartTimeInMovie", playbackDataMovieTimeSlot, 2, target->movieStartTimeInMovie);
        reportField("movieStartTimeInDoc", playbackDataDocTimeSlot, 2, target->movieStartTimeInDoc);
        reporting.report().setInstanceOrigin(key, rows.empty() ? Origin::LegacyBehavior : Origin::LegacyMus);
    });
    context.document->getOthers()->add(PlaybackDataTarget::XmlNodeName, std::move(target));
}

} // namespace

void importPlaybackDataOptions(const ImportContext& context)
{
    const auto source = selectRecordFamilySource(
        context, context.index.getOthers(), context.index.getClassOthers(), records::packTag(playDefsTag), zlibPlayDefsClass);
    if (!source) {
        return;
    }
    for (const auto& [partId, cmper] : recordKeys(*source)) {
        // The Coda-banner era uses only the document's own record.
        if (context.profile.epoch == FormatEpoch::CodaBanner && cmper != PlaybackDataTarget::DocumentCmper) {
            continue;
        }
        const auto rows = source->pool->getArray(source->identity, cmper, 0, partId);
        if (auto target = createOthersRecordTarget<PlaybackDataTarget>(context.document, *source, rows.front(), cmper)) {
            importPlaybackDataRecord(context, *source, rows, std::move(target));
        }
    }
    if (!context.document->getOthers()->get<PlaybackDataTarget>(musx::dom::SCORE_PARTID, PlaybackDataTarget::DocumentCmper)) {
        importPlaybackDataRecord(context, *source, {},
            std::make_shared<PlaybackDataTarget>(
                context.document, musx::dom::SCORE_PARTID, musx::dom::EnigmaBase::ShareMode::All, PlaybackDataTarget::DocumentCmper));
    }
}

} // namespace others
} // namespace finale_mus_reader
