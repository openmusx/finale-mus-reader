// Copyright (c) 2026 Robert G. Patterson
// SPDX-License-Identifier: MIT

#include "import/options.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string_view>

#include "musx/musx.h"

namespace finale_mus_reader {
namespace options {
namespace {

using PlaybackTarget = musx::dom::options::PlaybackOptions;

constexpr std::uint16_t playbackBeatSelector = 13;
constexpr std::uint16_t playbackFeelSelector = 36;
constexpr std::uint16_t playbackRegionSelector = 37;
constexpr std::uint16_t playbackTempoSelector = 39;
constexpr std::uint16_t playbackRegionOffsetSelector = 47;
constexpr std::uint16_t playbackClickSelector = 48;
constexpr std::uint16_t playbackVelocityCmper = 10;
constexpr std::uint16_t playbackFigureCmper = 11;
constexpr std::size_t codaVelocityIncidence = 46;
constexpr std::size_t codaVelocitySlot = 4;
constexpr std::string_view playDefsTag = "pd";
constexpr records::LegacyTag zlibPlayDefsClass = 0x00be;

constexpr const char* playbackReportPrefix = "options.playbackOptions";

// A stored zero marks an unset value.
std::optional<std::int64_t> playbackZeroAs(std::int64_t value, std::int64_t unset)
{
    return value == 0 ? std::optional(unset) : std::nullopt;
}

std::optional<std::int64_t> adjustPlaybackBeat(std::int64_t value, const records::LegacyRecordIndex&, const SourceProfile&)
{
    return playbackZeroAs(value, static_cast<std::int64_t>(musx::dom::NoteType::Quarter));
}

std::optional<std::int64_t> adjustPlaybackTempo(std::int64_t value, const records::LegacyRecordIndex&, const SourceProfile&)
{
    return playbackZeroAs(value, 96);
}

std::optional<std::int64_t> adjustPlaybackPass(std::int64_t value, const records::LegacyRecordIndex&, const SourceProfile& profile)
{
    // Believed: from this version on, a zero pass is an ordinary stored value.
    return sourcePredatesVersion(profile, FormatEpoch::ZlibLegacy, VersionBound{12, 0, 0, 2, 68}) ? playbackZeroAs(value, 1) : std::nullopt;
}

/// @brief Whether the region's end is its last measure rather than the measure that follows it.
/// @details The region then spans whole measures, and the offset and pass words are not read. The
/// boundary is believed to fall at this version within the DCL epoch; no record states which form
/// is used.
bool storesInclusivePlaybackEnd(const SourceProfile& profile)
{
    return sourcePredatesVersion(profile, FormatEpoch::DclLegacy, VersionBound{11, 0, 0, 2, 13});
}

bool storesPlaybackRegionOffsets(const SourceProfile& profile)
{
    return !storesInclusivePlaybackEnd(profile);
}

bool playbackSourceIsBigEndian(const SourceProfile& profile)
{
    return nativeLongWordOrder(profile.byteOrder) == LongWordOrder::HighFirst;
}

bool playbackSourceIsLittleEndian(const SourceProfile& profile)
{
    return !playbackSourceIsBigEndian(profile);
}

PlaybackTarget::StartMode playbackStartMode(std::int64_t value)
{
    // The counter mode is not recovered from these records; its value reads as the default mode.
    return value == static_cast<std::int64_t>(PlaybackTarget::StartMode::LeftMost) ? PlaybackTarget::StartMode::LeftMost
                                                                                   : PlaybackTarget::StartMode::AlwaysAt;
}

PlaybackTarget::SmpteTimeType playbackSmpteTimeType(std::int64_t value)
{
    return value <= static_cast<std::int64_t>(PlaybackTarget::SmpteTimeType::Fps2997Drop) ? static_cast<PlaybackTarget::SmpteTimeType>(value)
                                                                                          : PlaybackTarget::SmpteTimeType::Unknown;
}

// A MIDI byte occupies the low half of its word.
#define PLAYBACK_MIDI_BYTE(incidence, slot, member) \
    MUS_NUMERIC_FIELD(                              \
        PlaybackTarget, playbackClickSelector, incidence, slot, ValueWidth::Word, LongWordOrder::HighFirst, (BitRange{0, 8}), nullptr, member)

#define PLAYBACK_WORD_AS(selector, incidence, slot, member, ...) \
    MUS_NUMERIC_FIELD_AS_IF(                                     \
        PlaybackTarget, selector, incidence, slot, ValueWidth::Word, LongWordOrder::HighFirst, BitRange{}, nullptr, nullptr, member, __VA_ARGS__)

// Every epoch stores the tempo in the same word.
const FieldMapping playbackTempoFields[] = {
    withSourceAdjustment(MUS_NUMERIC_WORD(PlaybackTarget, playbackTempoSelector, 0, 3, beatsPerMinute), &adjustPlaybackTempo),
};

// The Coda-banner epoch keeps font tuples in the swing and region words and an unrelated value in
// the beat word, so it uses none of these fields.
const FieldMapping playbackSettingFields[] = {
    withSourceAdjustment(MUS_NUMERIC_WORD(PlaybackTarget, playbackBeatSelector, 0, 1, edusPerBeat), &adjustPlaybackBeat),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackFeelSelector, 0, 0, swingValue),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackRegionSelector, 0, 0, startMeas),
    PLAYBACK_WORD_AS(playbackRegionSelector, 0, 1, startMode, playbackStartMode(value)),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackRegionSelector, 0, 2, endMeas),
    // Incidences 0 through 3: MIDI-data clicks for ordinary beats, then for downbeats.
    PLAYBACK_MIDI_BYTE(0, 0, hyperclickBeatData->clickOn->status),
    PLAYBACK_MIDI_BYTE(0, 1, hyperclickBeatData->clickOn->data0),
    PLAYBACK_MIDI_BYTE(0, 2, hyperclickBeatData->clickOn->data1),
    PLAYBACK_MIDI_BYTE(0, 3, hyperclickBeatData->clickOff->status),
    PLAYBACK_MIDI_BYTE(0, 4, hyperclickBeatData->clickOff->data0),
    PLAYBACK_MIDI_BYTE(0, 5, hyperclickBeatData->clickOff->data1),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 1, 0, hyperclickBeatData->virtualChannel),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 1, 1, hyperclickBeatData->clickDuration),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 1, 2, sendClickOff),
    PLAYBACK_MIDI_BYTE(2, 0, hyperclickBarData->clickOn->status),
    PLAYBACK_MIDI_BYTE(2, 1, hyperclickBarData->clickOn->data0),
    PLAYBACK_MIDI_BYTE(2, 2, hyperclickBarData->clickOn->data1),
    PLAYBACK_MIDI_BYTE(2, 3, hyperclickBarData->clickOff->status),
    PLAYBACK_MIDI_BYTE(2, 4, hyperclickBarData->clickOff->data0),
    PLAYBACK_MIDI_BYTE(2, 5, hyperclickBarData->clickOff->data1),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 3, 0, hyperclickBarData->virtualChannel),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 3, 1, hyperclickBarData->clickDuration),
    PLAYBACK_WORD_AS(playbackClickSelector, 3, 2, hyperclickDataType,
        value == 1 ? PlaybackTarget::HyperclickDataType::MidiData : PlaybackTarget::HyperclickDataType::MidiNote),
    // Incidences 4 and 5: MIDI-note clicks, which have neither a status byte nor an off message.
    PLAYBACK_MIDI_BYTE(4, 0, hyperclickBeatNote->clickOn->data0),
    PLAYBACK_MIDI_BYTE(4, 1, hyperclickBeatNote->clickOn->data1),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 4, 2, hyperclickBeatNote->clickDuration),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 4, 3, hyperclickBeatNote->virtualChannel),
    PLAYBACK_MIDI_BYTE(5, 0, hyperclickBarNote->clickOn->data0),
    PLAYBACK_MIDI_BYTE(5, 1, hyperclickBarNote->clickOn->data1),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 5, 2, hyperclickBarNote->clickDuration),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 5, 3, hyperclickBarNote->virtualChannel),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 6, 0, countOffBars),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 6, 1, countOffWhenRecording),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 6, 2, countOffWhenPlaying),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 6, 3, clickWhenRecording),
    MUS_NUMERIC_WORD(PlaybackTarget, playbackClickSelector, 6, 4, clickWhenPlaying),
    PLAYBACK_WORD_AS(
        playbackClickSelector, 6, 5, clickSourceType, value == 1 ? PlaybackTarget::ClickSourceType::Internal : PlaybackTarget::ClickSourceType::Midi),
};

#undef PLAYBACK_WORD_AS
#undef PLAYBACK_MIDI_BYTE

// One stored velocity supplies both members. Selector 36 word 5 also resembles a velocity, but
// its value can differ from this one and is not used.
const FieldMapping playbackVelocityFields[] = {
    MUS_WORD(PlaybackTarget, figureTag, playbackVelocityCmper, 0, 0, baseVelocity),
    MUS_WORD(PlaybackTarget, figureTag, playbackVelocityCmper, 0, 0, playVelocity),
};

// The Coda-banner epoch keeps the same value in a longer family that its oldest files end early.
bool storesCodaPlaybackVelocity(const records::LegacyRecordIndex& index, const SourceProfile&)
{
    return storesCodaFileInfoIncidence(index, codaVelocityIncidence);
}

const FieldMapping codaPlaybackVelocityFields[] = {
    MUS_WORD(PlaybackTarget, codaFileInfoTag, GLOBALS_CMPER, codaVelocityIncidence, codaVelocitySlot, baseVelocity),
    MUS_WORD(PlaybackTarget, codaFileInfoTag, GLOBALS_CMPER, codaVelocityIncidence, codaVelocitySlot, playVelocity),
};

const MappingTable codaPlaybackVelocityTable{.reportPrefix = playbackReportPrefix,
    .epochs = EpochMask::CodaBanner,
    .applies = &storesCodaPlaybackVelocity,
    .targetKind = TargetKind::OptionsSingleton,
    .enumerateTargets = &enumerateOptionsTarget<PlaybackTarget>,
    .fields = codaPlaybackVelocityFields,
    .fieldCount = std::size(codaPlaybackVelocityFields)};

const FieldMapping playbackRegionOffsetFields[] = {
    MUS_NUMERIC_FIELD(PlaybackTarget, playbackRegionOffsetSelector, 0, 0, ValueWidth::Long, LongWordOrder::HighFirst, BitRange{}, nullptr, startEdu),
    MUS_NUMERIC_FIELD(PlaybackTarget, playbackRegionOffsetSelector, 0, 2, ValueWidth::Long, LongWordOrder::HighFirst, BitRange{}, nullptr, endEdu),
    withSourceAdjustment(MUS_NUMERIC_WORD(PlaybackTarget, playbackRegionOffsetSelector, 0, 4, startPass), &adjustPlaybackPass),
    withSourceAdjustment(MUS_NUMERIC_WORD(PlaybackTarget, playbackRegionOffsetSelector, 0, 5, endPass), &adjustPlaybackPass),
};

// Believed: unlike the numeric globals, the play-definitions record keeps its long in the
// container's own word order.
const FieldMapping playbackNamedFields[] = {
    MUS_WORD(PlaybackTarget, figureTag, playbackFigureCmper, 0, 3, doPlaybackRepeats),
    MUS_FIELD(
        PlaybackTarget, playDefsTag, 0, 0, 0, ValueWidth::Long, LongWordOrder::HighFirst, BitRange{}, &playbackSourceIsBigEndian, smpteStartTime),
    MUS_FIELD(
        PlaybackTarget, playDefsTag, 0, 0, 0, ValueWidth::Long, LongWordOrder::LowFirst, BitRange{}, &playbackSourceIsLittleEndian, smpteStartTime),
    MUS_BITS_AS(PlaybackTarget, playDefsTag, 0, 0, 4, 0, 4, smpteTimeType, playbackSmpteTimeType(value)),
};

records::LegacyTag playbackClassId(records::LegacyTag fixedTag)
{
    if (fixedTag == records::packTag(figureTag)) {
        return zlibFigureClass;
    }
    if (fixedTag == records::packTag(playDefsTag)) {
        return zlibPlayDefsClass;
    }
    return numericGlobalClass(static_cast<std::uint16_t>(((fixedTag >> 8U) - '0') * 10 + (fixedTag & 0xffU) - '0'));
}

/// @brief Restates fixed-row fields as class-record fields.
/// @details A class record is the same family with its incidences joined into one payload, so
/// every class location follows from the fixed-row one.
template <std::size_t Size>
std::array<FieldMapping, Size> asClassFields(const FieldMapping (&fields)[Size])
{
    std::array<FieldMapping, Size> result{};
    for (std::size_t at = 0; at < Size; ++at) {
        auto& field = result[at] = fields[at];
        auto& source = field.source;
        source.identity = playbackClassId(source.identity);
        source.wordSlot = classWordOffset(static_cast<std::uint32_t>(source.incidence * records::otherWordCount + source.wordSlot));
        source.incidence = 0;
    }
    return result;
}

/// @brief A fixed-row table and the zlib table derived from it.
template <std::size_t Size>
struct PlaybackTables
{
    PlaybackTables(const FieldMapping (&fields)[Size], EpochMask fixedEpochs, SourceGate gate = nullptr)
        : classFields(asClassFields(fields)),
          fixed{.reportPrefix = playbackReportPrefix,
              .epochs = fixedEpochs,
              .sourceApplies = gate,
              .targetKind = TargetKind::OptionsSingleton,
              .enumerateTargets = &enumerateOptionsTarget<PlaybackTarget>,
              .fields = fields,
              .fieldCount = Size},
          zlib{.reportPrefix = playbackReportPrefix,
              .epochs = EpochMask::Zlib,
              .encoding = RecordEncoding::ClassRecord,
              .targetKind = TargetKind::OptionsSingleton,
              .enumerateTargets = &enumerateOptionsTarget<PlaybackTarget>,
              .fields = classFields.data(),
              .fieldCount = Size}
    {}
    PlaybackTables(const PlaybackTables&) = delete;
    PlaybackTables& operator=(const PlaybackTables&) = delete;

    std::array<FieldMapping, Size> classFields;
    MappingTable fixed;
    MappingTable zlib;
};

constexpr EpochMask allFixedEpochs = EpochMask::CodaBanner | EpochMask::FixedRow;

bool hasPlayDefs(const ImportContext& context)
{
    return context.profile.epoch == FormatEpoch::ZlibLegacy ? context.index.getClassOthers().get(zlibPlayDefsClass, 0, 0, 0) != nullptr
                                                            : context.index.getOthers().get(records::packTag(playDefsTag), 0, 0, 0) != nullptr;
}

/// @brief Converts the recovered region bounds to the form musxdom documents.
/// @details musxdom ends the region at an offset into @ref PlaybackTarget::endMeas, or at the end of
/// the piece when that is @ref musx::dom::MUSX_MAX_MEASCMPER.
void normalizePlaybackRegion(const ImportContext& context)
{
    const auto pooled = context.document->getOptions()->get<PlaybackTarget>();
    if (!pooled) {
        return;
    }
    auto& target = *std::const_pointer_cast<PlaybackTarget>(pooled);
    const auto adjust = [&context](auto& member, auto value, [[maybe_unused]] const char* name) {
        if (member == value) {
            return;
        }
        member = value;
        withReporting(context.report, [&]<typename Reporting>(Reporting& reporting) {
            if (auto* info = reporting.report().findField(reporting.template instanceKey<PlaybackTarget>(), name)) {
                info->origin = Reporting::Origin::LegacyMusAdjusted;
            }
        });
    };

    const auto measureCount = context.document->getOthers()->getArray<musx::dom::others::Measure>(musx::dom::SCORE_PARTID).size();
    const auto pastLastMeasure = [measureCount](musx::dom::MeasCmper measure) {
        return measureCount > 0 && measure > 0 && static_cast<std::size_t>(measure) > measureCount;
    };
    const bool inclusiveEnd = storesInclusivePlaybackEnd(context.profile);

    if (target.startMeas == 0 || (inclusiveEnd && pastLastMeasure(target.startMeas))) {
        adjust(target.startMeas, musx::dom::MeasCmper{1}, "startMeas");
    }

    auto endMeas = target.endMeas;
    if (inclusiveEnd && endMeas != 0 && endMeas != musx::dom::MUSX_MAX_MEASCMPER) {
        ++endMeas;
    }
    if (endMeas == 0 || pastLastMeasure(endMeas)) {
        endMeas = musx::dom::MUSX_MAX_MEASCMPER;
    }
    adjust(target.endMeas, endMeas, "endMeas");
    if (endMeas == musx::dom::MUSX_MAX_MEASCMPER) {
        adjust(target.endEdu, musx::dom::Edu{}, "endEdu");
    }
}

} // namespace

void importPlaybackOptions(const ImportContext& context)
{
    static const PlaybackTables tempo(playbackTempoFields, allFixedEpochs);
    static const PlaybackTables settings(playbackSettingFields, EpochMask::FixedRow);
    static const PlaybackTables velocity(playbackVelocityFields, EpochMask::FixedRow);
    static const PlaybackTables regionOffsets(playbackRegionOffsetFields, EpochMask::FixedRow, &storesPlaybackRegionOffsets);
    static const PlaybackTables named(playbackNamedFields, allFixedEpochs);
    applyMappingTables({&tempo.fixed, &settings.fixed, &velocity.fixed, &codaPlaybackVelocityTable, &regionOffsets.fixed, &named.fixed, &tempo.zlib,
                           &settings.zlib, &velocity.zlib, &regionOffsets.zlib, &named.zlib},
        context.index, context.profile, context.document, context.report);

    const auto pooled = context.document->getOptions()->get<PlaybackTarget>();
    if (!pooled) {
        return;
    }
    if (context.profile.epoch == FormatEpoch::CodaBanner && !storesCodaPlaybackVelocity(context.index, context.profile)) {
        // A Coda-banner source whose family ends before the velocity has none.
        auto& target = *std::const_pointer_cast<PlaybackTarget>(pooled);
        target.baseVelocity = 0;
        target.playVelocity = 0;
        withReporting(context.report, [&]<typename Reporting>(Reporting& reporting) {
            reporting.template behaviorField<PlaybackTarget>("baseVelocity", 0);
            reporting.template behaviorField<PlaybackTarget>("playVelocity", 0);
        });
    }
    if (!hasPlayDefs(context)) {
        // A source without the record uses the zero frame rate, which the baseline does not.
        std::const_pointer_cast<PlaybackTarget>(pooled)->smpteTimeType = PlaybackTarget::SmpteTimeType::Fps24;
        withReporting(
            context.report, [&]<typename Reporting>(Reporting& reporting) { reporting.template behaviorField<PlaybackTarget>("smpteTimeType", 0); });
    }
    if (context.profile.epoch != FormatEpoch::CodaBanner && readGlobalWords(context.index, context.profile, playbackRegionSelector).present) {
        // Measures decide whether a stored bound lies inside the document.
        context.pending.defer(DeferredStage::NormalizeStoredValues, [&context] { normalizePlaybackRegion(context); });
    }
}

} // namespace options
} // namespace finale_mus_reader
