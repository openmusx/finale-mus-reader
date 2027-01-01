// Copyright (c) 2026 Robert G. Patterson
// SPDX-License-Identifier: MIT

#include "class_test_support.h"

#include <map>
#include <set>

namespace finale_mus_reader_tests {
namespace {

using namespace classes;
using PlaybackData = musx::dom::others::PlaybackDataOptions;

constexpr std::uint16_t playbackDataTestClass = 0x00be;

struct PlaybackDataImport
{
    musx::dom::DocumentPtr document;
    musx::dom::MusxInstance<PlaybackData> options;
    ImportReport report;

    [[nodiscard]] const auto& fields() const
    {
        return report.fields.at(finale_mus_reader::instanceKey<PlaybackData>(musx::dom::SCORE_PARTID, PlaybackData::DocumentCmper));
    }
};

PlaybackDataImport importPlaybackData(const finale_mus_reader::container::ParsedContainer& parsed)
{
    auto session = musx::factory::DocumentFactory::begin();
    PlaybackDataImport result{session.getDocument(), {}, ImportReport(parsed.formatEpoch)};
    const auto index = LegacyRecordIndex::build(parsed);
    SourceProfile profile(parsed.formatEpoch);
    profile.byteOrder = parsed.byteOrder;
    finale_mus_reader::PendingReferences pending;
    musx::factory::ConstructionContext construction;
    const finale_mus_reader::ImportContext context{index, profile, noSource, result.document, result.document, result.report, pending, construction};
    finale_mus_reader::others::importPlaybackDataOptions(context);
    result.options = result.document->getOthers()->get<PlaybackData>(musx::dom::SCORE_PARTID, PlaybackData::DocumentCmper);
    REQUIRE(result.options);
    return result;
}

// The same words as two fixed rows and as one class record.
using PlaybackDataWords = std::array<std::int16_t, 12>;

std::vector<finale_mus_reader::container::ParsedContainer> playbackDataContainers(const PlaybackDataWords& words, ByteOrder byteOrder)
{
    SyntheticRow first{0, "pd", {}};
    SyntheticRow second{0, "pd", {}};
    std::copy_n(words.begin(), 6, first.words.begin());
    std::copy_n(words.begin() + 6, 6, second.words.begin());
    return {
        makeContainer({first, second}, FormatEpoch::CodaBanner, byteOrder),
        makeContainer({first, second}, FormatEpoch::UncompressedLegacy, byteOrder),
        makeContainer({first, second}, FormatEpoch::DclLegacy, byteOrder),
        makeClassContainer(playbackDataTestClass, {words.begin(), words.end()}, byteOrder, 0),
    };
}

PlaybackDataWords playbackDataFlagWords(std::uint16_t flags)
{
    PlaybackDataWords result{};
    result[5] = static_cast<std::int16_t>(flags);
    return result;
}

const std::map<std::string, std::pair<bool PlaybackData::*, std::uint16_t>> playbackDataTestFlags{
    {"noteDurations", {&PlaybackData::noteDurations, std::uint16_t(0x0001)}},
    {"keyVelocities", {&PlaybackData::keyVelocities, std::uint16_t(0x0002)}},
    {"sendPatchesBeforePlay", {&PlaybackData::sendPatchesBeforePlay, std::uint16_t(0x0010)}},
    {"tempoChanges", {&PlaybackData::tempoChanges, std::uint16_t(0x0020)}},
    {"midiExpressions", {&PlaybackData::midiExpressions, std::uint16_t(0x0080)}},
    {"scrollingPlayback", {&PlaybackData::scrollingPlayback, std::uint16_t(0x0400)}},
    {"resetRepeats", {&PlaybackData::resetRepeats, std::uint16_t(0x0800)}},
    {"sendMidiSyncContinuousData", {&PlaybackData::sendMidiSyncContinuousData, std::uint16_t(0x1000)}},
    {"sendMidiSyncPatchChanges", {&PlaybackData::sendMidiSyncPatchChanges, std::uint16_t(0x2000)}},
};

const std::set<std::string> playbackDataOtherMembers{"expressionState", "timeFormat", "syncMode", "movieStartTimeInMovie", "movieStartTimeInDoc"};

void checkPlaybackDataFlags(const PlaybackData& options, std::uint16_t flags)
{
    for (const auto& [name, flag] : playbackDataTestFlags) {
        INFO(name);
        CHECK(options.*flag.first == ((flags & flag.second) != 0));
    }
}

TEST_CASE("Playback data options recover every stored field in every encoding", "[class][playback]")
{
    for (const auto byteOrder : {ByteOrder::BigEndian, ByteOrder::LittleEndian}) {
        const bool big = byteOrder == ByteOrder::BigEndian;
        const auto high = [&](std::int16_t first, std::int16_t second) { return big ? first : second; };
        // Words 0 to 2, the low bits of word 4, and the last two words belong to no member of this class.
        const PlaybackDataWords words{
            7, 7, 7, 2, 0x1f, static_cast<std::int16_t>(0xb0a3), high(1, 2), high(2, 1), high(-1, -2), high(-2, -1), 99, 98};
        for (const auto& parsed : playbackDataContainers(words, byteOrder)) {
            INFO("epoch " << int(parsed.formatEpoch) << (big ? " big-endian" : " little-endian"));
            const auto result = importPlaybackData(parsed);
            CHECK(result.options->expressionState == PlaybackData::ExpressionState::UseBuffer);
            CHECK(result.options->timeFormat == PlaybackData::TimeFormat::Smpte);
            CHECK(result.options->syncMode == PlaybackData::SyncMode::ExternalMtc);
            CHECK(result.options->movieStartTimeInMovie == 65538);
            CHECK(result.options->movieStartTimeInDoc == -2);
            checkPlaybackDataFlags(*result.options, 0xb0a3);
            CHECK(result.report.diagnostics.empty());

            REQUIRE(result.fields().size() == playbackDataTestFlags.size() + playbackDataOtherMembers.size());
            for (const auto& [member, info] : result.fields()) {
                INFO(member);
                CHECK((playbackDataTestFlags.contains(member) || playbackDataOtherMembers.contains(member)));
                CHECK(info.origin == ValueOrigin::LegacyMus);
            }
            CHECK(result.fields().at("syncMode").rawValue == 2);
        }
    }
}

TEST_CASE("Playback data flags and modes are independent", "[class][playback]")
{
    for (const auto& [name, flag] : playbackDataTestFlags) {
        INFO(name);
        // Outside the Coda-banner era no flag implies another.
        for (const auto& parsed : playbackDataContainers(playbackDataFlagWords(flag.second), ByteOrder::BigEndian)) {
            if (parsed.formatEpoch != FormatEpoch::CodaBanner) {
                checkPlaybackDataFlags(*importPlaybackData(parsed).options, flag.second);
            }
        }
    }
    constexpr std::array modes{PlaybackData::SyncMode::Internal, PlaybackData::SyncMode::ExternalMidiClock, PlaybackData::SyncMode::ExternalMtc,
        PlaybackData::SyncMode::ExternalTap};
    constexpr std::array states{PlaybackData::ExpressionState::Chase, PlaybackData::ExpressionState::New, PlaybackData::ExpressionState::UseBuffer};
    for (std::size_t code = 0; code < modes.size(); ++code) {
        auto words = playbackDataFlagWords(static_cast<std::uint16_t>(code << 14U));
        words[3] = static_cast<std::int16_t>(code);
        const auto result = importPlaybackData(makeClassContainer(playbackDataTestClass, {words.begin(), words.end()}, ByteOrder::LittleEndian, 0));
        CHECK(result.options->syncMode == modes[code]);
        checkPlaybackDataFlags(*result.options, 0);
        const bool known = code < states.size();
        CHECK(result.options->expressionState == (known ? states[code] : PlaybackData::ExpressionState::Chase));
        CHECK(result.fields().at("expressionState").origin == (known ? ValueOrigin::LegacyMus : ValueOrigin::Unmapped));
        CHECK(result.fields().at("expressionState").rawValue == static_cast<std::int64_t>(code));
        CHECK(result.report.diagnostics.size() == (known ? 0 : 1));
    }
}

TEST_CASE("Playback data options without a record use the settings then in effect", "[class][playback]")
{
    for (const auto epoch : {FormatEpoch::CodaBanner, FormatEpoch::UncompressedLegacy, FormatEpoch::DclLegacy, FormatEpoch::ZlibLegacy}) {
        INFO("epoch " << int(epoch));
        const auto result =
            importPlaybackData(epoch == FormatEpoch::ZlibLegacy ? makeClassContainer(std::uint16_t(0x0001), {0}, ByteOrder::LittleEndian)
                                                                : makeContainer({{1, "zz", {}}}, epoch));
        checkPlaybackDataFlags(*result.options, 0x0cb3);
        CHECK(result.options->syncMode == PlaybackData::SyncMode::Internal);
        CHECK(result.options->expressionState == PlaybackData::ExpressionState::Chase);
        CHECK(result.options->timeFormat == PlaybackData::TimeFormat::Real);
        REQUIRE(result.fields().size() == playbackDataTestFlags.size() + playbackDataOtherMembers.size());
        for (const auto& [member, info] : result.fields()) {
            INFO(member);
            CHECK(info.origin == ValueOrigin::LegacyBehavior);
        }
    }
}

TEST_CASE("Playback data options without a second incidence have no movie times", "[class][playback]")
{
    for (const auto& parsed : {makeContainer({{0, "pd", {0, 0, 0, 1, 0, 0x0800}}}),
             makeClassContainer(playbackDataTestClass, {0, 0, 0, 1, 0, 0x0800}, ByteOrder::LittleEndian, 0)}) {
        const auto result = importPlaybackData(parsed);
        checkPlaybackDataFlags(*result.options, 0x0800);
        CHECK(result.options->expressionState == PlaybackData::ExpressionState::New);
        CHECK(result.fields().at("resetRepeats").origin == ValueOrigin::LegacyMus);
        for (const auto* member : {"movieStartTimeInMovie", "movieStartTimeInDoc"}) {
            INFO(member);
            CHECK(result.fields().at(member).origin == ValueOrigin::LegacyBehavior);
            CHECK(result.fields().at(member).rawValue == 0);
        }
    }
}

TEST_CASE("Coda-banner note durations imply key velocities", "[class][playback]")
{
    const auto import = [](std::uint16_t flags, FormatEpoch epoch) {
        return importPlaybackData(makeContainer({{0, "pd", {0, 0, 0, 0, 0, static_cast<std::int16_t>(flags)}}}, epoch));
    };
    const auto implied = import(0x0001, FormatEpoch::CodaBanner);
    CHECK(implied.options->noteDurations);
    CHECK(implied.options->keyVelocities);
    CHECK(implied.fields().at("keyVelocities").origin == ValueOrigin::LegacyMusAdjusted);
    CHECK(implied.fields().at("keyVelocities").rawValue == 0);

    const auto velocitiesOnly = import(0x0002, FormatEpoch::CodaBanner);
    CHECK_FALSE(velocitiesOnly.options->noteDurations);
    CHECK(velocitiesOnly.options->keyVelocities);
    CHECK(velocitiesOnly.fields().at("keyVelocities").origin == ValueOrigin::LegacyMus);
    CHECK_FALSE(import(0x0001, FormatEpoch::UncompressedLegacy).options->keyVelocities);
}

TEST_CASE("Coda-banner playback data belongs to the document only", "[class][playback]")
{
    for (const auto epoch : {FormatEpoch::CodaBanner, FormatEpoch::UncompressedLegacy}) {
        const auto result = importPlaybackData(makeContainer({{0, "pd", {0, 0, 0, 0, 0, 0x0800}}, {3, "pd", {}}}, epoch));
        const auto all = result.document->getOthers()->getArray<PlaybackData>(musx::dom::SCORE_PARTID);
        CHECK(all.size() == (epoch == FormatEpoch::CodaBanner ? 1 : 2));
        checkPlaybackDataFlags(*result.options, 0x0800);
    }
}

TEST_CASE("Playback data options are recovered from every era", "[class][playback]")
{
    using State = PlaybackData::ExpressionState;
    for (const auto& [path, flags, stored] : {
             std::tuple{"evidence/F100/F100-baseline.mus", 0x0cb3, false},
             std::tuple{"evidence/F263/F263-11bars-8va-3to8.mus", 0x0800, true},
             std::tuple{"evidence/F300/F300-baseline.mus", 0x08a3, true},
             std::tuple{"evidence/F98/F98-altnotation-full.mus", 0x08b3, true},
             std::tuple{"evidence/F2002/F2002-fileinfo-text.mus", 0x0810, true},
             std::tuple{"evidence/F2003/F2003-baseline.mus", 0x0cb3, false},
             std::tuple{"evidence/F2003/F2003-beam-16-64brkonly.mus", 0x0cb3, true},
             std::tuple{"evidence/F2007/F2007-lyric-hyphens.mus", 0x0cb3, true},
             std::tuple{"evidence/F2012/F2012-mirrorfromFin14.mus", 0x0cb3, true},
         }) {
        INFO(path);
        const auto result = readFixture(path);
        const auto options = result.document->getOthers()->get<PlaybackData>(musx::dom::SCORE_PARTID, PlaybackData::DocumentCmper);
        REQUIRE(options);
        checkPlaybackDataFlags(*options, static_cast<std::uint16_t>(flags));
        CHECK(options->expressionState == State::Chase);
        CHECK(options->syncMode == PlaybackData::SyncMode::Internal);
        CHECK(options->movieStartTimeInMovie == 0);
        CHECK(options->movieStartTimeInDoc == 0);
        const auto key = finale_mus_reader::instanceKey<PlaybackData>(musx::dom::SCORE_PARTID, PlaybackData::DocumentCmper);
        CHECK(result.report.fields.at(key).at("resetRepeats").origin == (stored ? ValueOrigin::LegacyMus : ValueOrigin::LegacyBehavior));
    }
}

TEST_CASE("A zero frame rate survives the document's playback data options", "[class][playback]")
{
    using Playback = musx::dom::options::PlaybackOptions;
    for (const auto* path : {"evidence/F100/F100-baseline.mus", "evidence/F263/F263-11bars-8va-3to8.mus"}) {
        INFO(path);
        const auto options = readFixture(path).document->getOptions()->get<Playback>();
        REQUIRE(options);
        CHECK(options->smpteTimeType == Playback::SmpteTimeType::Fps24);
        CHECK(options->smpteStartTime == 0);
    }
}

} // namespace
} // namespace finale_mus_reader_tests
