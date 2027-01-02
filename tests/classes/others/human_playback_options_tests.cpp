// Copyright (c) 2026 Robert G. Patterson
// SPDX-License-Identifier: MIT

#include "class_test_support.h"

namespace finale_mus_reader_tests {
namespace {

using namespace classes;
using HumanPlayback = musx::dom::others::HumanPlaybackOptions;

constexpr std::uint16_t humanPlaybackTestClass = 0x009e;
constexpr SourceVersion humanPlaybackFinale2006{.major = 11, .devStatus = 4};
constexpr std::size_t humanPlaybackMemberCount = 31;

using HumanPlaybackWords = std::array<std::int16_t, 18>;

struct HumanPlaybackImport
{
    musx::dom::DocumentPtr document;
    musx::dom::MusxInstance<HumanPlayback> options;
    ImportReport report;

    [[nodiscard]] const auto& fields() const
    {
        return report.fields.at(finale_mus_reader::instanceKey<HumanPlayback>(musx::dom::SCORE_PARTID, HumanPlayback::DocumentCmper));
    }
};

HumanPlaybackImport importHumanPlayback(
    const finale_mus_reader::container::ParsedContainer& parsed, std::optional<SourceVersion> version = humanPlaybackFinale2006)
{
    auto session = musx::factory::DocumentFactory::begin();
    HumanPlaybackImport result{session.getDocument(), {}, ImportReport(parsed.formatEpoch)};
    const auto index = LegacyRecordIndex::build(parsed);
    SourceProfile profile(parsed.formatEpoch);
    profile.byteOrder = parsed.byteOrder;
    profile.version = version;
    finale_mus_reader::PendingReferences pending;
    musx::factory::ConstructionContext construction;
    const finale_mus_reader::ImportContext context{index, profile, noSource, result.document, result.document, result.report, pending, construction};
    finale_mus_reader::others::importHumanPlaybackOptions(context);
    result.options = result.document->getOthers()->get<HumanPlayback>(musx::dom::SCORE_PARTID, HumanPlayback::DocumentCmper);
    return result;
}

finale_mus_reader::container::ParsedContainer humanPlaybackRows(
    const HumanPlaybackWords& words, FormatEpoch epoch = FormatEpoch::DclLegacy, ByteOrder byteOrder = ByteOrder::BigEndian)
{
    std::vector<SyntheticRow> rows(3, SyntheticRow{1, "hp", {}});
    for (std::size_t slot = 0; slot < words.size(); ++slot) {
        rows[slot / 6].words[slot % 6] = words[slot];
    }
    return makeContainer(rows, epoch, byteOrder);
}

finale_mus_reader::container::ParsedContainer humanPlaybackClassRecord(const HumanPlaybackWords& words, ByteOrder byteOrder = ByteOrder::LittleEndian)
{
    return makeClassContainer(humanPlaybackTestClass, {words.begin(), words.end()}, byteOrder, HumanPlayback::DocumentCmper);
}

struct HumanPlaybackTestFlag
{
    const char* member;
    bool HumanPlayback::* value;
    std::size_t slot;
    std::uint16_t mask;
};

const std::vector<HumanPlaybackTestFlag> humanPlaybackTestFlags{
    {"pedalMarkings", &HumanPlayback::pedalMarkings, 0, 0x0004},
    {"interpretSlurs", &HumanPlayback::interpretSlurs, 0, 0x0008},
    {"interpretHairpins", &HumanPlayback::interpretHairpins, 0, 0x0010},
    {"interpretGlissandiAndBends", &HumanPlayback::interpretGlissandiAndBends, 0, 0x0020},
    {"interpretAccRallTexts", &HumanPlayback::interpretAccRallTexts, 0, 0x0040},
    {"interpretFermatas", &HumanPlayback::interpretFermatas, 0, 0x0080},
    {"interpretFinalBars", &HumanPlayback::interpretFinalBars, 0, 0x0200},
    {"interpretOrnaments", &HumanPlayback::interpretOrnaments, 0, 0x8000},
    {"emphasizeShortSyncops", &HumanPlayback::emphasizeShortSyncops, 1, 0x0001},
    {"automaticPedaling", &HumanPlayback::automaticPedaling, 1, 0x0002},
    {"automaticPanning", &HumanPlayback::automaticPanning, 1, 0x0004},
    {"stringHarmonics", &HumanPlayback::stringHarmonics, 1, 0x0008},
    {"adjustDottedEighth", &HumanPlayback::adjustDottedEighth, 1, 0x0010},
    {"adjustLonger", &HumanPlayback::adjustLonger, 1, 0x0020},
    {"baroqueStyle", &HumanPlayback::baroqueStyle, 1, 0x0040},
    {"automaticEspressivo", &HumanPlayback::automaticEspressivo, 1, 0x0080},
    {"detectAccompaniment", &HumanPlayback::detectAccompaniment, 1, 0x0100},
    {"adjustChordBalance", &HumanPlayback::adjustChordBalance, 1, 0x0200},
    {"softenBasses", &HumanPlayback::softenBasses, 1, 0x0400},
    {"autoDetectSolo", &HumanPlayback::autoDetectSolo, 1, 0x0800},
    {"vienneseWaltzFeel", &HumanPlayback::vienneseWaltzFeel, 1, 0x1000},
    {"interpretCadences", &HumanPlayback::interpretCadences, 1, 0x2000},
    {"strumChords", &HumanPlayback::strumChords, 1, 0x4000},
    {"exactDrumRolls", &HumanPlayback::exactDrumRolls, 1, 0x8000},
};

void checkHumanPlaybackOff(const HumanPlaybackImport& result)
{
    REQUIRE(result.options);
    CHECK(result.options->selectedPreset == HumanPlayback::Preset::None);
    for (const auto& flag : humanPlaybackTestFlags) {
        INFO(flag.member);
        CHECK_FALSE((*result.options).*flag.value);
    }
    for (const auto value : {result.options->rhythmicFeel, result.options->rhythmicAccents, result.options->rubato, result.options->reverb,
             result.options->swing, result.options->mood}) {
        CHECK(value == 0);
    }
    REQUIRE(result.fields().size() == humanPlaybackMemberCount);
    for (const auto& [member, info] : result.fields()) {
        INFO(member);
        CHECK(info.origin == ValueOrigin::LegacyBehavior);
    }
}

TEST_CASE("Human Playback options recover every stored field in both encodings and byte orders", "[class][playback]")
{
    // The trailing words belong to no member.
    const HumanPlaybackWords words{
        static_cast<std::int16_t>(0x82fc), static_cast<std::int16_t>(0xffff), -10, 20, -30, 40, 9, 60, -70, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    for (const auto byteOrder : {ByteOrder::BigEndian, ByteOrder::LittleEndian}) {
        for (const auto& parsed : {humanPlaybackRows(words, FormatEpoch::DclLegacy, byteOrder), humanPlaybackClassRecord(words, byteOrder)}) {
            const auto result = importHumanPlayback(parsed);
            REQUIRE(result.options);
            CHECK(result.options->selectedPreset == HumanPlayback::Preset::Custom);
            CHECK(result.options->rhythmicFeel == -10);
            CHECK(result.options->rhythmicAccents == 20);
            CHECK(result.options->rubato == -30);
            CHECK(result.options->reverb == 40);
            CHECK(result.options->swing == 60);
            CHECK(result.options->mood == -70);
            for (const auto& flag : humanPlaybackTestFlags) {
                INFO(flag.member);
                CHECK((*result.options).*flag.value);
            }
            REQUIRE(result.fields().size() == humanPlaybackMemberCount);
            for (const auto& [member, info] : result.fields()) {
                INFO(member);
                CHECK(info.origin == ValueOrigin::LegacyMus);
            }
            CHECK(result.fields().at("selectedPreset").rawValue == 9);
            CHECK(result.report.diagnostics.empty());
        }
    }
}

TEST_CASE("Human Playback flags are independent", "[class][playback]")
{
    for (const auto& set : humanPlaybackTestFlags) {
        HumanPlaybackWords words{};
        words[set.slot] = static_cast<std::int16_t>(set.mask);
        words[6] = 1;
        const auto result = importHumanPlayback(humanPlaybackClassRecord(words));
        REQUIRE(result.options);
        for (const auto& flag : humanPlaybackTestFlags) {
            INFO("set " << set.member << ", checked " << flag.member);
            CHECK((*result.options).*flag.value == (&flag == &set));
        }
    }
}

TEST_CASE("Human Playback presets are stored from one", "[class][playback]")
{
    using Preset = HumanPlayback::Preset;
    constexpr std::array presets{Preset::None, Preset::Classical, Preset::Romantic, Preset::Baroque, Preset::Jazz, Preset::Rock, Preset::Blues,
        Preset::TwentyFirstCentury, Preset::Custom, Preset::LightWaltz, Preset::VienneseWaltz, Preset::Latin, Preset::Samba, Preset::Funk,
        Preset::Ballad, Preset::Reggae, Preset::Pop, Preset::Standard, Preset::MarchingBand};
    for (std::size_t code = 0; code <= presets.size() + 1; ++code) {
        INFO("code " << code);
        HumanPlaybackWords words{};
        words[6] = static_cast<std::int16_t>(code);
        const auto result = importHumanPlayback(humanPlaybackClassRecord(words));
        REQUIRE(result.options);
        const bool known = code >= 1 && code <= presets.size();
        CHECK(result.options->selectedPreset == (known ? presets[code - 1] : Preset::None));
        CHECK(result.fields().at("selectedPreset").origin == (known ? ValueOrigin::LegacyMus : ValueOrigin::Unmapped));
        CHECK(result.fields().at("selectedPreset").rawValue == static_cast<std::int64_t>(code));
        CHECK(result.report.diagnostics.size() == (known ? 0 : 1));
    }
}

TEST_CASE("Human Playback is off in documents older than its final record", "[class][playback]")
{
    HumanPlaybackWords words{};
    words.fill(4);
    for (const auto epoch : {FormatEpoch::CodaBanner, FormatEpoch::UncompressedLegacy}) {
        checkHumanPlaybackOff(importHumanPlayback(humanPlaybackRows(words, epoch), std::nullopt));
    }
    checkHumanPlaybackOff(importHumanPlayback(humanPlaybackRows(words), SourceVersion{.major = 9, .devStatus = 2, .build = 21}));
    checkHumanPlaybackOff(importHumanPlayback(makeContainer({{1, "zz", {}}}), std::nullopt));

    const auto later = importHumanPlayback(humanPlaybackRows(words), SourceVersion{.major = 9, .devStatus = 2, .build = 22});
    REQUIRE(later.options);
    CHECK(later.options->selectedPreset == HumanPlayback::Preset::Baroque);
    CHECK(later.options->mood == 4);
}

TEST_CASE("Later documents without a Human Playback record have no object", "[class][playback]")
{
    for (const auto& parsed :
        {makeContainer({{1, "zz", {}}}, FormatEpoch::DclLegacy), makeClassContainer(std::uint16_t(0x0001), {0}, ByteOrder::LittleEndian)}) {
        const auto result = importHumanPlayback(parsed);
        CHECK_FALSE(result.options);
        CHECK(result.report.fields.empty());
    }
}

TEST_CASE("Only the document's own Human Playback record is recovered", "[class][playback]")
{
    HumanPlaybackWords words{};
    words[6] = 2;
    HumanPlaybackWords unrelated{};
    unrelated.fill(0x7fff);
    const auto rows = [](const HumanPlaybackWords& values, std::uint16_t cmper) {
        std::vector<SyntheticRow> result(3, SyntheticRow{cmper, "hp", {}});
        for (std::size_t slot = 0; slot < values.size(); ++slot) {
            result[slot / 6].words[slot % 6] = values[slot];
        }
        return result;
    };
    auto both = rows(words, HumanPlayback::DocumentCmper);
    const auto stray = rows(unrelated, 2);
    both.insert(both.end(), stray.begin(), stray.end());

    const auto result = importHumanPlayback(makeContainer(both, FormatEpoch::DclLegacy, ByteOrder::BigEndian));
    REQUIRE(result.options);
    CHECK(result.options->selectedPreset == HumanPlayback::Preset::Classical);
    CHECK(result.document->getOthers()->getArray<HumanPlayback>(musx::dom::SCORE_PARTID).size() == 1);
    CHECK(result.report.diagnostics.empty());

    const auto strayOnly = importHumanPlayback(makeContainer(stray, FormatEpoch::DclLegacy, ByteOrder::BigEndian));
    CHECK(strayOnly.document->getOthers()->getArray<HumanPlayback>(musx::dom::SCORE_PARTID).empty());
}

TEST_CASE("Short Human Playback records leave their missing settings off", "[class][playback]")
{
    const auto result = importHumanPlayback(makeContainer({{1, "hp", {0x0008, 0, 5, 0, 0, 0}}}, FormatEpoch::DclLegacy));
    REQUIRE(result.options);
    CHECK(result.options->interpretSlurs);
    CHECK(result.options->rhythmicFeel == 5);
    CHECK(result.options->selectedPreset == HumanPlayback::Preset::None);
    CHECK(result.fields().at("rhythmicFeel").origin == ValueOrigin::LegacyMus);
    for (const auto* member : {"selectedPreset", "swing", "mood"}) {
        INFO(member);
        CHECK(result.fields().at(member).origin == ValueOrigin::LegacyBehavior);
    }
    CHECK(result.report.diagnostics.empty());
}

TEST_CASE("Human Playback options are recovered from every era", "[class][playback]")
{
    using Preset = HumanPlayback::Preset;
    for (const auto& [path, preset, origin] : {
             std::tuple{"evidence/F100/F100-baseline.mus", std::optional(Preset::None), ValueOrigin::LegacyBehavior},
             std::tuple{"evidence/F2003/F2003-baseline.mus", std::optional(Preset::None), ValueOrigin::LegacyBehavior},
             std::tuple{"evidence/F2004/F2004-baseline.mus", std::optional<Preset>{}, ValueOrigin::Unmapped},
             std::tuple{"evidence/F2006/F2006-embedded-tif.mus", std::optional(Preset::Standard), ValueOrigin::LegacyMus},
             std::tuple{"evidence/F2007/F2007-lyric-hyphens.mus", std::optional<Preset>{}, ValueOrigin::Unmapped},
             std::tuple{"evidence/F2012/F2012-mirrorfromFin14.mus", std::optional(Preset::Standard), ValueOrigin::LegacyMus},
             std::tuple{"evidence/F2012/F2012-F372-activelayer-only.mus", std::optional(Preset::None), ValueOrigin::LegacyMus},
         }) {
        INFO(path);
        const auto result = readFixture(path);
        const auto options = result.document->getOthers()->get<HumanPlayback>(musx::dom::SCORE_PARTID, HumanPlayback::DocumentCmper);
        REQUIRE(bool(options) == preset.has_value());
        if (options) {
            CHECK(options->selectedPreset == *preset);
            const auto key = finale_mus_reader::instanceKey<HumanPlayback>(musx::dom::SCORE_PARTID, HumanPlayback::DocumentCmper);
            CHECK(result.report.fields.at(key).at("selectedPreset").origin == origin);
        }
    }
}

} // namespace
} // namespace finale_mus_reader_tests
