// Copyright (c) 2026 Robert G. Patterson
// SPDX-License-Identifier: MIT

#include "import/others.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include "musx/musx.h"

namespace finale_mus_reader {
namespace others {
namespace {

using HumanPlaybackTarget = musx::dom::others::HumanPlaybackOptions;

constexpr records::LegacyTag humanPlaybackTag = records::packTag("hp");
constexpr records::LegacyTag humanPlaybackClass = 0x009e;

// Human Playback is off in a document older than this, whatever record it stores.
constexpr VersionBound humanPlaybackFirstVersion{9, 0, 0, 2, 22};

constexpr std::size_t humanPlaybackPresetSlot = 6;
// The stored preset is one-based, in the order of the musxdom enumeration.
constexpr std::uint16_t humanPlaybackFirstPreset = 1;
constexpr std::uint16_t humanPlaybackLastPreset = static_cast<std::uint16_t>(HumanPlaybackTarget::Preset::MarchingBand) + humanPlaybackFirstPreset;

struct HumanPlaybackFlag
{
    const char* member;
    bool HumanPlaybackTarget::* value;
    std::size_t slot;
    unsigned bit;
};

constexpr std::array humanPlaybackFlags{
    HumanPlaybackFlag{"pedalMarkings", &HumanPlaybackTarget::pedalMarkings, 0, 2},
    HumanPlaybackFlag{"interpretSlurs", &HumanPlaybackTarget::interpretSlurs, 0, 3},
    HumanPlaybackFlag{"interpretHairpins", &HumanPlaybackTarget::interpretHairpins, 0, 4},
    HumanPlaybackFlag{"interpretGlissandiAndBends", &HumanPlaybackTarget::interpretGlissandiAndBends, 0, 5},
    HumanPlaybackFlag{"interpretAccRallTexts", &HumanPlaybackTarget::interpretAccRallTexts, 0, 6},
    HumanPlaybackFlag{"interpretFermatas", &HumanPlaybackTarget::interpretFermatas, 0, 7},
    HumanPlaybackFlag{"interpretFinalBars", &HumanPlaybackTarget::interpretFinalBars, 0, 9},
    HumanPlaybackFlag{"interpretOrnaments", &HumanPlaybackTarget::interpretOrnaments, 0, 15},
    HumanPlaybackFlag{"emphasizeShortSyncops", &HumanPlaybackTarget::emphasizeShortSyncops, 1, 0},
    HumanPlaybackFlag{"automaticPedaling", &HumanPlaybackTarget::automaticPedaling, 1, 1},
    HumanPlaybackFlag{"automaticPanning", &HumanPlaybackTarget::automaticPanning, 1, 2},
    HumanPlaybackFlag{"stringHarmonics", &HumanPlaybackTarget::stringHarmonics, 1, 3},
    HumanPlaybackFlag{"adjustDottedEighth", &HumanPlaybackTarget::adjustDottedEighth, 1, 4},
    HumanPlaybackFlag{"adjustLonger", &HumanPlaybackTarget::adjustLonger, 1, 5},
    HumanPlaybackFlag{"baroqueStyle", &HumanPlaybackTarget::baroqueStyle, 1, 6},
    HumanPlaybackFlag{"automaticEspressivo", &HumanPlaybackTarget::automaticEspressivo, 1, 7},
    HumanPlaybackFlag{"detectAccompaniment", &HumanPlaybackTarget::detectAccompaniment, 1, 8},
    HumanPlaybackFlag{"adjustChordBalance", &HumanPlaybackTarget::adjustChordBalance, 1, 9},
    HumanPlaybackFlag{"softenBasses", &HumanPlaybackTarget::softenBasses, 1, 10},
    HumanPlaybackFlag{"autoDetectSolo", &HumanPlaybackTarget::autoDetectSolo, 1, 11},
    HumanPlaybackFlag{"vienneseWaltzFeel", &HumanPlaybackTarget::vienneseWaltzFeel, 1, 12},
    HumanPlaybackFlag{"interpretCadences", &HumanPlaybackTarget::interpretCadences, 1, 13},
    HumanPlaybackFlag{"strumChords", &HumanPlaybackTarget::strumChords, 1, 14},
    HumanPlaybackFlag{"exactDrumRolls", &HumanPlaybackTarget::exactDrumRolls, 1, 15},
};

struct HumanPlaybackLevel
{
    const char* member;
    int HumanPlaybackTarget::* value;
    std::size_t slot;
};

constexpr std::array humanPlaybackLevels{
    HumanPlaybackLevel{"rhythmicFeel", &HumanPlaybackTarget::rhythmicFeel, 2},
    HumanPlaybackLevel{"rhythmicAccents", &HumanPlaybackTarget::rhythmicAccents, 3},
    HumanPlaybackLevel{"rubato", &HumanPlaybackTarget::rubato, 4},
    HumanPlaybackLevel{"reverb", &HumanPlaybackTarget::reverb, 5},
    HumanPlaybackLevel{"swing", &HumanPlaybackTarget::swing, 7},
    HumanPlaybackLevel{"mood", &HumanPlaybackTarget::mood, 8},
};

/// @brief Fills and adds one target.
/// @param rows The stored rows, or none to supply a document with Human Playback off.
void importHumanPlaybackRecord(const ImportContext& context, const RecordFamilySource& source, std::span<const records::LegacyRow> rows,
    std::shared_ptr<HumanPlaybackTarget> target)
{
    const auto payload = collectRecordPayload(source, rows);
    const auto stored = [&](std::size_t slot) { return slot * 2 + 2 <= payload.size(); };
    const auto word = [&](std::size_t slot) -> std::uint16_t {
        return stored(slot) ? payloadWord(payload, slot * 2, context.profile.byteOrder) : std::uint16_t{};
    };

    for (const auto& flag : humanPlaybackFlags) {
        (*target).*flag.value = ((word(flag.slot) >> flag.bit) & 1U) != 0;
    }
    for (const auto& level : humanPlaybackLevels) {
        (*target).*level.value = static_cast<std::int16_t>(word(level.slot));
    }
    const auto preset = stored(humanPlaybackPresetSlot) ? word(humanPlaybackPresetSlot) : humanPlaybackFirstPreset;
    const bool presetKnown = preset >= humanPlaybackFirstPreset && preset <= humanPlaybackLastPreset;
    if (presetKnown) {
        target->selectedPreset = static_cast<HumanPlaybackTarget::Preset>(preset - humanPlaybackFirstPreset);
    } else {
        context.report.diagnostics.push_back(
            {musx::util::Logger::LogLevel::Warning, "Human Playback options have an unknown preset " + std::to_string(preset) + "."});
    }

    withReporting(context.report, [&]<typename Reporting>(Reporting& reporting) {
        using Origin = typename Reporting::Origin;
        const auto key = reporting.template instanceKey<HumanPlaybackTarget>(target->getSourcePartId(), target->getCmper());
        const auto reportField = [&](const char* member, std::size_t slot, std::int64_t raw) {
            if (stored(slot)) {
                reportLegacyField(reporting, key, source, source.rowOfWord(rows, slot), member, source.byteOffsetInRow(slot * 2), raw);
            } else {
                reportFallbackField(reporting, key, member, Origin::LegacyBehavior, raw);
            }
        };
        for (const auto& flag : humanPlaybackFlags) {
            reportField(flag.member, flag.slot, (*target).*flag.value);
        }
        for (const auto& level : humanPlaybackLevels) {
            reportField(level.member, level.slot, (*target).*level.value);
        }
        if (presetKnown) {
            reportField("selectedPreset", humanPlaybackPresetSlot, preset);
        } else {
            reportFallbackField(reporting, key, "selectedPreset", Origin::Unmapped, preset);
        }
        reporting.report().setInstanceOrigin(key, rows.empty() ? Origin::LegacyBehavior : Origin::LegacyMus);
    });
    context.document->getOthers()->add(HumanPlaybackTarget::XmlNodeName, std::move(target));
}

} // namespace

void importHumanPlaybackOptions(const ImportContext& context)
{
    const auto source =
        selectRecordFamilySource(context, context.index.getOthers(), context.index.getClassOthers(), humanPlaybackTag, humanPlaybackClass);
    if (!source) {
        return;
    }
    if (sourcePredatesVersion(context.profile, FormatEpoch::DclLegacy, humanPlaybackFirstVersion)) {
        importHumanPlaybackRecord(context, *source, {},
            std::make_shared<HumanPlaybackTarget>(
                context.document, musx::dom::SCORE_PARTID, musx::dom::EnigmaBase::ShareMode::All, HumanPlaybackTarget::DocumentCmper));
        return;
    }
    // A later document without the record has no Human Playback options object.
    for (const auto& [partId, cmper] : recordKeys(*source)) {
        // Records under any other comparator hold unrelated data.
        if (cmper != HumanPlaybackTarget::DocumentCmper) {
            continue;
        }
        const auto rows = source->pool->getArray(source->identity, cmper, 0, partId);
        if (auto target = createOthersRecordTarget<HumanPlaybackTarget>(context.document, *source, rows.front(), cmper)) {
            importHumanPlaybackRecord(context, *source, rows, std::move(target));
        }
    }
}

} // namespace others
} // namespace finale_mus_reader
