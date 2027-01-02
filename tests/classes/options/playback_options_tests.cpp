// Copyright (c) 2026 Robert G. Patterson
// SPDX-License-Identifier: MIT

#include "class_test_support.h"

#include <set>

namespace finale_mus_reader_tests {
namespace {

using namespace classes;
using Playback = musx::dom::options::PlaybackOptions;
using finale_mus_reader::numericGlobalClass;
using musx::dom::MUSX_MAX_MEASCMPER;

constexpr std::uint16_t playbackFigureClass = 0x008d;
constexpr std::uint16_t playbackPlayDefsClass = 0x00be;

// Every seeded value differs from both the pinned baseline and the stored test values.
std::shared_ptr<Playback::Hyperclick> makePlaybackClick(const std::shared_ptr<Playback>& owner, bool hasOff, int seed)
{
    const auto makeMessage = [&](int first) {
        auto message = std::make_shared<Playback::MidiMessage>(owner);
        message->status = hasOff ? first : 0;
        message->data0 = first + 1;
        message->data1 = first + 2;
        return message;
    };
    auto click = std::make_shared<Playback::Hyperclick>(owner);
    click->clickOn = makeMessage(seed);
    if (hasOff) {
        click->clickOff = makeMessage(seed + 3);
    }
    click->virtualChannel = seed + 6;
    click->clickDuration = seed + 7;
    return click;
}

musx::dom::DocumentPtr makePlaybackDocument(int measureCount)
{
    auto session = musx::factory::DocumentFactory::begin();
    const auto document = session.getDocument();
    auto options = std::make_shared<Playback>(document);
    options->endMeas = 901;
    options->edusPerBeat = 902;
    options->swingValue = 903;
    options->baseVelocity = 904;
    options->startMeas = 905;
    options->startMode = Playback::StartMode::UseCounter;
    options->startEdu = 906;
    options->endEdu = 907;
    options->startPass = 908;
    options->endPass = 909;
    options->beatsPerMinute = 910;
    options->hyperclickBeatData = makePlaybackClick(options, true, 200);
    options->hyperclickBarData = makePlaybackClick(options, true, 210);
    options->hyperclickBeatNote = makePlaybackClick(options, false, 220);
    options->hyperclickBarNote = makePlaybackClick(options, false, 230);
    options->sendClickOff = true;
    options->countOffBars = 911;
    options->playVelocity = 912;
    options->doPlaybackRepeats = true;
    options->smpteTimeType = Playback::SmpteTimeType::Fps30;
    options->smpteStartTime = 913;
    document->getOptions()->add(Playback::XmlNodeName, options);
    for (int measure = 1; measure <= measureCount; ++measure) {
        document->getOthers()->add(
            musx::dom::others::Measure::XmlNodeName, std::make_shared<musx::dom::others::Measure>(document, musx::dom::SCORE_PARTID,
                                                         musx::dom::EnigmaBase::ShareMode::All, static_cast<musx::dom::Cmper>(measure)));
    }
    return std::move(session).finish();
}

struct PlaybackImport
{
    musx::dom::DocumentPtr document;
    musx::dom::MusxInstance<Playback> options;
    ImportReport report;

    [[nodiscard]] ValueOrigin origin(const std::string& member) const { return field(report, "options.playbackOptions." + member).origin; }
    [[nodiscard]] std::int64_t raw(const std::string& member) const { return field(report, "options.playbackOptions." + member).rawValue; }
};

PlaybackImport importPlayback(
    const finale_mus_reader::container::ParsedContainer& parsed, std::optional<SourceVersion> version, int measureCount = 50)
{
    SourceProfile profile(parsed.formatEpoch);
    profile.version = version;
    profile.byteOrder = parsed.byteOrder;
    PlaybackImport result{makePlaybackDocument(measureCount), {}, ImportReport(parsed.formatEpoch)};
    const auto index = LegacyRecordIndex::build(parsed);
    finale_mus_reader::PendingReferences pending;
    musx::factory::ConstructionContext construction;
    const finale_mus_reader::ImportContext context{index, profile, noSource, result.document, result.document, result.report, pending, construction};
    finale_mus_reader::options::importPlaybackOptions(context);
    for (const auto& stage : pending.steps) {
        for (const auto& step : stage) {
            step();
        }
    }
    result.options = result.document->getOptions()->get<Playback>();
    return result;
}

// The long in "pd" follows the container's word order; the longs in "47" are always high word first.
std::vector<SyntheticRow> playbackRows(ByteOrder byteOrder)
{
    const bool big = byteOrder == ByteOrder::BigEndian;
    return {
        {GLOBALS_CMPER, "13", {4, 1536, 75, -8, 0, 1}},
        {GLOBALS_CMPER, "36", {33, 0, 0, 1, 1, 99}},
        {GLOBALS_CMPER, "37", {5, 1, 20, 12, 12, 12}},
        {GLOBALS_CMPER, "39", {36, 0, 100, 132, 0, 0}},
        {GLOBALS_CMPER, "47", {0, 512, 1, 2, 2, 3}},
        {GLOBALS_CMPER, "48", {0x91, 40, 101, 0x81, 41, 7}},
        {GLOBALS_CMPER, "48", {3, 111, 0, 0, 0, 0}},
        {GLOBALS_CMPER, "48", {0x92, 42, 102, 0x82, 43, 8}},
        {GLOBALS_CMPER, "48", {4, 222, 1, 0, 0, 0}},
        {GLOBALS_CMPER, "48", {44, 103, 333, 5, 0, 0}},
        {GLOBALS_CMPER, "48", {45, 104, 444, 6, 0, 0}},
        {GLOBALS_CMPER, "48", {3, 0, 1, 0, 1, 1}},
        {10, "FI", {80, 0, 0, 1, 0, 0}},
        {11, "FI", {36, 118, 12, 0, 118, 0}},
        {0, "pd", {static_cast<std::int16_t>(big ? 1 : 2), static_cast<std::int16_t>(big ? 2 : 1), 0, 0, 0x15, 2048}},
    };
}

std::vector<SyntheticClassRow> playbackClassRows(const std::vector<SyntheticRow>& rows)
{
    std::vector<SyntheticClassRow> result;
    for (const auto& row : rows) {
        const std::string tag(row.tag);
        const auto classId = tag == "FI"   ? playbackFigureClass
                             : tag == "pd" ? playbackPlayDefsClass
                                           : numericGlobalClass(static_cast<std::uint16_t>(std::stoi(tag)));
        if (result.empty() || result.back().classId != classId || result.back().cmper != row.cmper) {
            result.emplace_back(classId, std::vector<std::int16_t>{}, row.cmper);
        }
        result.back().words.insert(result.back().words.end(), row.words.begin(), row.words.end());
    }
    return result;
}

void setPlaybackWord(std::vector<SyntheticRow>& rows, std::string_view tag, std::size_t slot, std::int16_t value)
{
    const auto row = std::find_if(rows.begin(), rows.end(), [&](const SyntheticRow& candidate) { return candidate.tag == tag; });
    REQUIRE(row != rows.end());
    row->words[slot] = value;
}

void checkRecoveredPlayback(const PlaybackImport& result)
{
    const auto& options = *result.options;
    CHECK(options.edusPerBeat == 1536);
    CHECK(options.swingValue == 33);
    CHECK(options.baseVelocity == 80);
    CHECK(options.playVelocity == 80);
    CHECK(options.startMeas == 5);
    CHECK(options.startMode == Playback::StartMode::LeftMost);
    CHECK(options.endMeas == 20);
    CHECK(options.beatsPerMinute == 132);
    CHECK(options.startEdu == 512);
    CHECK(options.endEdu == 65538);
    CHECK(options.startPass == 2);
    CHECK(options.endPass == 3);
    CHECK_FALSE(options.sendClickOff);
    CHECK(options.hyperclickDataType == Playback::HyperclickDataType::MidiData);
    CHECK(options.countOffBars == 3);
    CHECK_FALSE(options.countOffWhenRecording);
    CHECK(options.countOffWhenPlaying);
    CHECK_FALSE(options.clickWhenRecording);
    CHECK(options.clickWhenPlaying);
    CHECK(options.clickSourceType == Playback::ClickSourceType::Internal);
    CHECK_FALSE(options.doPlaybackRepeats);
    CHECK(options.smpteStartTime == 65538);
    CHECK(options.smpteTimeType == Playback::SmpteTimeType::Fps2997Drop);

    const auto checkMessage = [](const Playback::MidiMessage& message, int status, int data0, int data1) {
        CHECK(message.status == status);
        CHECK(message.data0 == data0);
        CHECK(message.data1 == data1);
    };
    const auto checkClick = [](const Playback::Hyperclick& click, int channel, int duration) {
        CHECK(click.virtualChannel == channel);
        CHECK(click.clickDuration == duration);
    };
    checkMessage(*options.hyperclickBeatData->clickOn, 0x91, 40, 101);
    checkMessage(*options.hyperclickBeatData->clickOff, 0x81, 41, 7);
    checkClick(*options.hyperclickBeatData, 3, 111);
    checkMessage(*options.hyperclickBarData->clickOn, 0x92, 42, 102);
    checkMessage(*options.hyperclickBarData->clickOff, 0x82, 43, 8);
    checkClick(*options.hyperclickBarData, 4, 222);
    checkMessage(*options.hyperclickBeatNote->clickOn, 0, 44, 103);
    checkClick(*options.hyperclickBeatNote, 5, 333);
    checkMessage(*options.hyperclickBarNote->clickOn, 0, 45, 104);
    checkClick(*options.hyperclickBarNote, 6, 444);
    CHECK_FALSE(options.hyperclickBeatNote->clickOff);
    CHECK_FALSE(options.hyperclickBarNote->clickOff);
}

// Every persisted leaf. A MIDI-note click has no status and no off message, so neither is listed.
const std::set<std::string> playbackManifest{"endMeas", "edusPerBeat", "swingValue", "baseVelocity", "startMeas", "startMode", "startEdu", "endEdu",
    "startPass", "endPass", "beatsPerMinute", "hyperclickBeatData.clickOn.status", "hyperclickBeatData.clickOn.data0",
    "hyperclickBeatData.clickOn.data1", "hyperclickBeatData.clickOff.status", "hyperclickBeatData.clickOff.data0",
    "hyperclickBeatData.clickOff.data1", "hyperclickBeatData.virtualChannel", "hyperclickBeatData.clickDuration", "sendClickOff",
    "hyperclickBarData.clickOn.status", "hyperclickBarData.clickOn.data0", "hyperclickBarData.clickOn.data1", "hyperclickBarData.clickOff.status",
    "hyperclickBarData.clickOff.data0", "hyperclickBarData.clickOff.data1", "hyperclickBarData.virtualChannel", "hyperclickBarData.clickDuration",
    "hyperclickDataType", "hyperclickBeatNote.clickOn.data0", "hyperclickBeatNote.clickOn.data1", "hyperclickBeatNote.virtualChannel",
    "hyperclickBeatNote.clickDuration", "hyperclickBarNote.clickOn.data0", "hyperclickBarNote.clickOn.data1", "hyperclickBarNote.virtualChannel",
    "hyperclickBarNote.clickDuration", "countOffBars", "countOffWhenRecording", "countOffWhenPlaying", "clickWhenRecording", "clickWhenPlaying",
    "clickSourceType", "playVelocity", "doPlaybackRepeats", "smpteTimeType", "smpteStartTime"};

void checkPlaybackManifest(const PlaybackImport& result)
{
    CHECK(reportedFieldCount(result.report) == playbackManifest.size());
    for (const auto& member : playbackManifest) {
        INFO(member);
        CHECK_NOTHROW(result.origin(member));
    }
}

constexpr SourceVersion playbackFinale2006{.major = 11, .devStatus = 4};

TEST_CASE("Playback options recover every stored field in both encodings and byte orders", "[class]")
{
    for (const auto byteOrder : {ByteOrder::BigEndian, ByteOrder::LittleEndian}) {
        INFO((byteOrder == ByteOrder::BigEndian ? "big-endian" : "little-endian"));
        const auto rows = playbackRows(byteOrder);
        for (const auto& result : {importPlayback(makeContainer(rows, FormatEpoch::DclLegacy, byteOrder), playbackFinale2006),
                 importPlayback(makeClassContainer(playbackClassRows(rows), byteOrder), SourceVersion{.major = 16})}) {
            checkRecoveredPlayback(result);
            checkPlaybackManifest(result);
            for (const auto& member : playbackManifest) {
                INFO(member);
                CHECK(result.origin(member) == ValueOrigin::LegacyMus);
            }
        }
    }
}

TEST_CASE("Playback regions before the Finale 2006 form end with an inclusive measure", "[class]")
{
    const auto rows = playbackRows(ByteOrder::BigEndian);
    const auto check = [](const PlaybackImport& result) {
        CHECK(result.options->startMeas == 5);
        CHECK(result.options->endMeas == 21);
        CHECK(result.origin("endMeas") == ValueOrigin::LegacyMusAdjusted);
        CHECK(result.raw("endMeas") == 20);
        for (const auto* member : {"startEdu", "endEdu", "startPass", "endPass"}) {
            INFO(member);
            CHECK(result.origin(member) == ValueOrigin::Finale27Default);
        }
        CHECK(result.options->startEdu == 906);
        CHECK(result.options->endPass == 909);
    };
    check(importPlayback(makeContainer(rows), SourceVersion{.major = 3, .minor = 7}));
    check(importPlayback(makeContainer(rows), std::nullopt));
    check(importPlayback(makeContainer(rows, FormatEpoch::DclLegacy), SourceVersion{.major = 10}));
    check(importPlayback(makeContainer(rows, FormatEpoch::DclLegacy), SourceVersion{.major = 11, .devStatus = 2, .build = 12}));

    const auto later = importPlayback(makeContainer(rows, FormatEpoch::DclLegacy), SourceVersion{.major = 11, .devStatus = 2, .build = 13});
    CHECK(later.options->endMeas == 20);
    CHECK(later.options->endEdu == 65538);
}

TEST_CASE("Playback regions keep stored ends past the last measure", "[class]")
{
    const auto importRegion = [](std::int16_t start, std::int16_t end, const SourceVersion& version, int measureCount) {
        auto rows = playbackRows(ByteOrder::BigEndian);
        setPlaybackWord(rows, "37", 0, start);
        setPlaybackWord(rows, "37", 2, end);
        return importPlayback(makeContainer(rows, FormatEpoch::DclLegacy), version, measureCount);
    };
    const SourceVersion early{.major = 9};

    for (const auto& version : {early, playbackFinale2006}) {
        for (const std::int16_t end : {std::int16_t{0}, MUSX_MAX_MEASCMPER}) {
            INFO("version " << int(version.major) << " end " << end);
            const auto result = importRegion(1, end, version, 50);
            CHECK(result.options->endMeas == MUSX_MAX_MEASCMPER);
            CHECK(result.options->endEdu == 0);
            CHECK(result.raw("endMeas") == end);
        }
        const auto unset = importRegion(0, 20, version, 50);
        CHECK(unset.options->startMeas == 1);
        CHECK(unset.origin("startMeas") == ValueOrigin::LegacyMusAdjusted);
    }
    // The last measure is inclusive in the early form and exclusive in the later one.
    CHECK(importRegion(1, 50, early, 50).options->endMeas == 51);
    CHECK(importRegion(1, 50, playbackFinale2006, 50).options->endMeas == 50);
    CHECK(importRegion(60, 20, early, 50).options->startMeas == 1);
    CHECK(importRegion(60, 20, playbackFinale2006, 50).options->startMeas == 60);
    CHECK(importRegion(1, 70, early, 50).options->endMeas == 71);
    const auto past = importRegion(1, 70, playbackFinale2006, 50);
    CHECK(past.options->endMeas == 70);
    CHECK(past.options->endEdu != 0);
    CHECK(past.origin("endMeas") == ValueOrigin::LegacyMus);
    CHECK(past.origin("endEdu") == ValueOrigin::LegacyMus);
}

TEST_CASE("Playback options expand unset values and unusable codes", "[class]")
{
    auto rows = playbackRows(ByteOrder::BigEndian);
    setPlaybackWord(rows, "13", 1, 0);
    setPlaybackWord(rows, "FI", 0, 0);
    setPlaybackWord(rows, "37", 1, 2);
    setPlaybackWord(rows, "39", 3, 0);
    setPlaybackWord(rows, "47", 4, 0);
    setPlaybackWord(rows, "47", 5, 0);
    setPlaybackWord(rows, "pd", 4, 0x0f);
    const auto result = importPlayback(makeContainer(rows, FormatEpoch::DclLegacy), playbackFinale2006);
    CHECK(result.options->edusPerBeat == 1024);
    // Zero is an ordinary velocity.
    CHECK(result.options->baseVelocity == 0);
    CHECK(result.options->playVelocity == 0);
    CHECK(result.origin("baseVelocity") == ValueOrigin::LegacyMus);
    CHECK(result.options->startMode == Playback::StartMode::AlwaysAt);
    CHECK(result.options->beatsPerMinute == 96);
    CHECK(result.options->startPass == 1);
    CHECK(result.options->endPass == 1);
    CHECK(result.options->smpteTimeType == Playback::SmpteTimeType::Unknown);
    for (const auto* member : {"edusPerBeat", "beatsPerMinute", "startPass", "endPass"}) {
        INFO(member);
        CHECK(result.origin(member) == ValueOrigin::LegacyMusAdjusted);
        CHECK(result.raw(member) == 0);
    }

    const auto container = makeClassContainer(playbackClassRows(rows), ByteOrder::BigEndian);
    CHECK(importPlayback(container, SourceVersion{.major = 12, .devStatus = 2, .build = 67}).options->startPass == 1);
    CHECK(importPlayback(container, SourceVersion{.major = 12, .devStatus = 2, .build = 68}).options->startPass == 0);
}

TEST_CASE("Playback velocity does not come from the flag-origin word", "[class]")
{
    auto rows = playbackRows(ByteOrder::BigEndian);
    std::erase_if(rows, [](const SyntheticRow& row) { return std::string_view(row.tag) == "FI"; });
    const auto result = importPlayback(makeContainer(rows), SourceVersion{.major = 3, .minor = 7});
    CHECK(result.options->baseVelocity == 904);
    CHECK(result.options->playVelocity == 912);
    CHECK(result.origin("baseVelocity") == ValueOrigin::Finale27Default);
    CHECK(result.options->swingValue == 33);
}

TEST_CASE("Coda-banner playback velocity depends on the length of its family", "[class]")
{
    for (const auto byteOrder : {ByteOrder::BigEndian, ByteOrder::LittleEndian}) {
        for (const std::size_t count : {std::size_t{41}, std::size_t{46}, std::size_t{47}, std::size_t{62}}) {
            INFO("incidences " << count);
            std::vector<SyntheticRow> rows(count, SyntheticRow{GLOBALS_CMPER, "fi", {1, 2, 3, 4, 5, 6}});
            const bool stored = count > 46;
            if (stored) {
                rows[46].words[4] = 77;
            }
            const auto result = importPlayback(makeContainer(rows, FormatEpoch::CodaBanner, byteOrder), std::nullopt);
            for (const auto* member : {"baseVelocity", "playVelocity"}) {
                CHECK(result.origin(member) == (stored ? ValueOrigin::LegacyMus : ValueOrigin::LegacyBehavior));
            }
            CHECK(result.options->baseVelocity == (stored ? 77 : 0));
            CHECK(result.options->playVelocity == (stored ? 77 : 0));
        }
    }
}

TEST_CASE("Coda-banner playback velocity ignores leftover rows", "[class]")
{
    for (const auto byteOrder : {ByteOrder::BigEndian, ByteOrder::LittleEndian}) {
        std::vector<SyntheticRow> rows(41, SyntheticRow{GLOBALS_CMPER, "fi", {}});
        rows.push_back({1, "ZZ", {}});
        rows.insert(rows.end(), 24, SyntheticRow{GLOBALS_CMPER, "fi", {77, 77, 77, 77, 77, 77}});
        const auto result = importPlayback(makeContainer(rows, FormatEpoch::CodaBanner, byteOrder), std::nullopt);
        for (const auto* member : {"baseVelocity", "playVelocity"}) {
            CHECK(result.origin(member) == ValueOrigin::LegacyBehavior);
        }
        CHECK(result.options->baseVelocity == 0);
        CHECK(result.options->playVelocity == 0);
    }
}

TEST_CASE("Coda-banner playback options use only the words that epoch shares", "[class]")
{
    for (const auto byteOrder : {ByteOrder::BigEndian, ByteOrder::LittleEndian}) {
        const auto result = importPlayback(makeContainer(playbackRows(byteOrder), FormatEpoch::CodaBanner, byteOrder), std::nullopt);
        CHECK(result.options->beatsPerMinute == 132);
        CHECK_FALSE(result.options->doPlaybackRepeats);
        CHECK(result.options->smpteStartTime == 65538);
        CHECK(result.options->smpteTimeType == Playback::SmpteTimeType::Fps2997Drop);
        checkPlaybackManifest(result);
        const std::set<std::string> stored{"beatsPerMinute", "doPlaybackRepeats", "smpteStartTime", "smpteTimeType"};
        for (const auto& member : playbackManifest) {
            INFO(member);
            const bool velocity = member == "baseVelocity" || member == "playVelocity";
            CHECK(result.origin(member)
                  == (stored.contains(member) ? ValueOrigin::LegacyMus
                      : velocity              ? ValueOrigin::LegacyBehavior
                                              : ValueOrigin::Finale27Default));
        }
        CHECK(result.options->endMeas == 901);
        CHECK(result.options->edusPerBeat == 902);
        CHECK(result.options->hyperclickBeatData->clickOn->data0 == 201);
    }
}

TEST_CASE("Absent playback records keep the seeded options except the frame rate", "[class]")
{
    for (const auto& parsed : {makeContainer({}, FormatEpoch::CodaBanner), makeContainer({}), makeContainer({}, FormatEpoch::DclLegacy),
             makeClassContainer(std::vector<SyntheticClassRow>{}, ByteOrder::LittleEndian)}) {
        const auto result = importPlayback(parsed, std::nullopt);
        checkPlaybackManifest(result);
        for (const auto& member : playbackManifest) {
            INFO(member);
            const bool velocity = member == "baseVelocity" || member == "playVelocity";
            const bool fixed = member == "smpteTimeType" || (velocity && parsed.formatEpoch == FormatEpoch::CodaBanner);
            CHECK(result.origin(member) == (fixed ? ValueOrigin::LegacyBehavior : ValueOrigin::Finale27Default));
        }
        CHECK(result.options->endMeas == 901);
        CHECK(result.options->smpteStartTime == 913);
        CHECK(result.options->smpteTimeType == Playback::SmpteTimeType::Fps24);
    }
}

TEST_CASE("Short playback records supply only the fields they hold", "[class]")
{
    auto rows = playbackClassRows(playbackRows(ByteOrder::LittleEndian));
    for (auto& row : rows) {
        if (row.classId == numericGlobalClass(48)) {
            row.words.resize(7);
        } else if (row.classId == playbackPlayDefsClass) {
            row.words.resize(1);
        }
    }
    const auto result = importPlayback(makeClassContainer(rows, ByteOrder::LittleEndian), SourceVersion{.major = 16});
    CHECK(result.options->hyperclickBeatData->virtualChannel == 3);
    CHECK(result.options->hyperclickBeatData->clickDuration == 207);
    CHECK(result.options->countOffBars == 911);
    CHECK(result.options->smpteStartTime == 913);
    CHECK(result.origin("smpteStartTime") == ValueOrigin::Finale27Default);
}

} // namespace
} // namespace finale_mus_reader_tests
