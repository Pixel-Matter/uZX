#include <JuceHeader.h>

#include "TrackerModule.h"
#include "../../util/TestHelpers.h"

namespace MoTool::uZX {

class TrackerModuleTest : public juce::UnitTest {
public:
    TrackerModuleTest() : UnitTest("TrackerModule", "MoTool") {}

    void runTest() override {
        beginTest("Each format plays as zxtune's own register dump");
        for (const auto* name : {"Agent-X_-_Film_Music_002.stc", "13.pt2", "hypergy.pt3", ";-).pt3", "3-EYE.stp",
                                 "zx-sos.asc", "sol.psm"}) {
            const auto module = readTrackerModule(load(name));
            if (! expectSingleChip(module, name))
                continue;
            expectWithinAbsoluteError(module->chips[0].psg.getFrameRate(), 50.0, 1e-9, name);
            expectSameFrames(module->chips[0].psg.frames, readDebugAY(sample(name + String(".debugay"))), name);
        }

        beginTest("A module names its title, note table and rows");
        {
            using T = BuiltinTuningEnum;
            struct Expected {
                const char* file;
                const char* title;
                std::optional<T::Enum> table;  // none: a table uZX has no preset for
                std::vector<size_t> rowFrames;  // repeating from the first row
            };
            const Expected samples[] {
                {"Agent-X_-_Film_Music_002.stc", "Composed by AGENT-", T::CustomST, {5}},
                {"13.pt2", "", T::CustomPT_1_ST, {5}},
                {"hypergy.pt3", "hypergy #2", T::CustomPT_2_ASM, {5}},
                {"3-EYE.stp", "THRIRD EYE    MIC/MPS/96.", T::CustomST, {5}},
                {"zx-sos.asc", "ZX-SOS", std::nullopt, {5}},  // ASC's own "ASM" table
                {"sol.psm", "", std::nullopt, {6}},
                // speed commands B..2 and B..6 on alternate rows
                {"little+girl+with+big+yellow+bow.txt", "little girl with big yellow bow", T::CustomPT_2_ASM, {2, 6}},
            };
            for (const auto& expected : samples) {
                const auto module = readTrackerModule(load(expected.file));
                expect(module.has_value(), String(expected.file) + " reads as a module");
                if (! module)
                    continue;
                expectEquals(module->metadata["title"], String(expected.title), expected.file);
                expect(module->table.has_value() == expected.table.has_value(), String(expected.file) + ": table");
                if (module->table && expected.table)
                    expectEquals(String(module->table->getLabel().data()),
                                 String(BuiltinTuningType(*expected.table).getLabel().data()), expected.file);
                expectRows(module->rowStarts, expected.rowFrames, expected.file);
            }
        }

        beginTest("A module names its author, tracker and platform when it states them");
        {
            const auto module = readTrackerModule(load("hypergy.pt3"));
            expect(module.has_value());
            if (module) {
                expectEquals(module->metadata["artist"], String("karbo"));
                expectEquals(module->metadata["tracker"], String("ProTracker 3.5"));
                expectEquals(module->metadata["platform"], String("ZX Spectrum"));
            }
            if (const auto vortex = readTrackerModule(load(";-).pt3")))
                expectEquals(vortex->metadata["tracker"], String("Vortex Tracker II 1.0 module"), "no colon");
            if (const auto stc = readTrackerModule(load("Agent-X_-_Film_Music_002.stc")))
                expect(! stc->metadata.containsKey("artist"), "an STC has no author");
        }

        beginTest("A Turbo Sound pair plays both chips for the first module's length");
        {
            const auto first = load("hypergy.pt3");
            const auto second = load(";-).pt3");
            MemoryBlock pair(first);
            pair.append(second.getData(), second.getSize());
            pair.append(turboSoundFooter(first.getSize(), second.getSize()).getData(), 16);

            const auto module = readTrackerModule(pair);
            expect(module.has_value() && module->chips.size() == 2, "two chips");
            if (module && module->chips.size() == 2) {
                const auto alone = readTrackerModule(first);
                const auto& chips = module->chips;
                expectSameFrames(chips[0].psg.frames, alone->chips[0].psg.frames, "chip 1");
                const auto secondAlone = readTrackerModule(second)->chips[0].psg.frames;
                expectEquals((int) chips[1].psg.frames.size(), (int) chips[0].psg.frames.size(), "chip 2 follows chip 1");
                const auto overlap = (long) std::min(secondAlone.size(), chips[1].psg.frames.size());
                expectSameFrames({chips[1].psg.frames.begin(), chips[1].psg.frames.begin() + overlap}, secondAlone,
                                 "chip 2 until its own loop");
                expect(module->rowStarts == alone->rowStarts, "the first module's rows");
                expectEquals(module->metadata["title"], String("hypergy #2/:-)"), "both titles, as they differ");
                expect(module->table.has_value(), "both on PT #2: one table");
            }
        }

        beginTest("A Vortex Tracker text module per chip plays as Turbo Sound");
        {
            // zxtune's sample is a Turbo Sound tune: two modules, one after another, each with its own dump.
            const auto name = String("little+girl+with+big+yellow+bow.txt");
            const auto module = readTrackerModule(load(name));
            expectTurboSoundAsDumped(module, name);
            if (module) {
                expectWithinAbsoluteError(module->chips[0].psg.getFrameRate(), 50.0, 1e-9, "no IntFreq: 50 Hz");
                expect(! module->chips[0].clock.has_value(), "no ChipFreq");
                expectEquals(module->metadata["title"], String("little girl with big yellow bow"), "one title, as they are the same");
                expectEquals(module->metadata["artist"], String("karbofos [Drink Lover's] 2k6"),
                             "the second module's empty author adds nothing");
                // PlayOrder=0,1,0,13,L2,...: patterns of 64, 64, 64 and 62 rows come before the loop
                expect(module->rowStarts.size() > 254, "rows past the loop start");
                if (module->rowStarts.size() > 254) {
                    expectEquals((int) module->loopFrame.value_or(0), (int) module->rowStarts[254], "loops to its fifth position");
                    expect(module->patternStarts.size() > 4, "a pattern start for every position played");
                    const size_t firstRows[] = {0, 64, 128, 192, 254};
                    for (size_t k = 0; k < 5 && k < module->patternStarts.size(); ++k)
                        expectEquals((int) module->patternStarts[k], (int) module->rowStarts[firstRows[k]],
                                     "position " + String((int) k + 1) + " starts on its first row");
                }
            }
        }

        beginTest("Vortex Tracker 2.5's text modules play as earlier ones, at their clock and rate");
        {
            const auto name = String("little+girl+with+big+yellow+bow.txt");
            const auto text = asVortex25(load(name));
            const auto module = readTrackerModule(MemoryBlock(text.toRawUTF8(), text.getNumBytesAsUTF8()));
            expectTurboSoundAsDumped(module, "VT 2.5");
            if (module) {
                expectWithinAbsoluteError(module->chips[0].psg.getFrameRate(), 48.828, 1e-9, "IntFreq in mHz");
                expect(module->chips[0].clock == 1750000.0, "ChipFreq");
            }
        }

        beginTest("A Turbo Sound PT3 written for the Pentagon reads as two chips at 50 Hz: PT3 stores no rate");
        {
            // zxart.ee/tune/86846: n1k-o's Bad Apple!!, for a YM at 1.75 MHz and 48.828 Hz interrupts (Pentagon)
            MemoryBlock bytes;
            const auto file = TestHelpers::demoFile("nq - Bad Apple");
            expect(file.loadFileAsData(bytes), "missing demo tune");
            const auto module = readTrackerModule(bytes);
            expect(module.has_value() && module->chips.size() == 2, "two chips");
            if (module && module->chips.size() == 2) {
                expectWithinAbsoluteError(module->chips[0].psg.getFrameRate(), 50.0, 1e-9, "its rate is not in the file");
                expect(! module->chips[0].clock.has_value(), "nor the clock");
            }
        }

        beginTest("Other data is not a module");
        expect(! readTrackerModule({}).has_value());
        expect(! readTrackerModule(MemoryBlock("not a tracker module at all", 27)).has_value());
        const uint8 psg[] {'P', 'S', 'G', 0x1A, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0x07, 0x38};
        expect(! readTrackerModule(MemoryBlock(psg, sizeof(psg))).has_value(), "PSG files have their own reader");

        beginTest("Files of one tune: the first to state a fact states it for the tune, whatever the others state");
        {
            TrackerModule rows, looped, facts;
            rows.rowStarts = {0, 6};
            rows.metadata.set("title", "First");
            looped.rowStarts = {0, 3};
            looped.loopFrame = 12;
            looped.table = BuiltinTuningType(BuiltinTuningEnum::CustomPT_2_ASM);
            looped.metadata.set("title", "Second");
            looped.metadata.set("artist", "Someone");
            looped.chips.emplace_back();
            addFacts(facts, rows);
            addFacts(facts, looped);
            expect(facts.rowStarts == std::vector<size_t> {0, 6}, "the first file's rows");
            expect(facts.loopFrame == size_t {12}, "the loop of the second, the first to state one");
            expect(facts.table.has_value(), "the second's table");
            expectEquals(facts.metadata["title"], String("First"));
            expectEquals(facts.metadata["artist"], String("Someone"));
            expect(facts.chips.empty(), "facts only, not chips");
        }
    }

private:
    static File sample(const String& name) {
        return File(UZX_ZXTUNE_REGRESSION_DIR).getChildFile(name);
    }

    MemoryBlock load(const String& name) {
        MemoryBlock bytes;
        expect(sample(name).loadFileAsData(bytes), "missing sample " + name);
        return bytes;
    }

    /** zxtune's .debugay: a register header line, then a line per frame with each written register as
        two hex digits at its column and blanks elsewhere; "=" for a frame without writes. */
    static std::vector<PsgRegsFrame> readDebugAY(const File& file) {
        StringArray lines;
        file.readLines(lines);
        if (lines.size() > 0 && lines[lines.size() - 1].isEmpty())
            lines.remove(lines.size() - 1);

        std::vector<PsgRegsFrame> frames;
        for (int i = 1; i < lines.size(); ++i) {
            PsgRegsFrame frame {};
            for (size_t reg = 0; reg < frame.registers.size(); ++reg) {
                const auto hex = lines[i].substring((int) reg * 2, (int) reg * 2 + 2).trim();
                if (hex.length() == 2 && hex.containsOnly("0123456789ABCDEFabcdef")) {
                    frame.registers[reg] = (uint8) hex.getHexValue32();
                    frame.mask[reg] = true;
                }
            }
            frames.push_back(frame);
        }
        return frames;
    }

    /** zxtune's Vortex Tracker sample: two chips, each as zxtune dumps its module, the second for the
        first one's length. */
    void expectTurboSoundAsDumped(const std::optional<TrackerModule>& module, const String& what) {
        const auto name = String("little+girl+with+big+yellow+bow.txt");
        expect(module.has_value() && module->chips.size() == 2, what + ": two chips");
        if (! module || module->chips.size() != 2)
            return;
        expectSameFrames(module->chips[0].psg.frames, readDebugAY(sample(name + ".debugay")), what + ": chip 1");
        expectSameFrames(module->chips[1].psg.frames, readDebugAY(sample(name + "+51079.debugay")), what + ": chip 2");
        expectRows(module->rowStarts, {2, 6}, what);
    }

    /** A Vortex Tracker text module as version 2.5 and later save it: '.' for what a sample line
        turns off, where earlier versions wrote the lower case letter; two blank lines after the
        header; the chip clock (Hz) and interrupt rate (mHz) in it. */
    static String asVortex25(const MemoryBlock& module) {
        auto lines = StringArray::fromLines(module.toString());
        bool inSample = false;
        for (auto& line : lines) {
            if (line.startsWith("["))
                inSample = line.startsWith("[Sample");
            else if (inSample && line.length() > 3)
                line = line.substring(0, 3).replaceCharacters("tne", "...") + line.substring(3);
            else if (line.startsWith("Speed="))
                line << "\nChipFreq=1750000\nIntFreq=48828";
        }
        lines.insert(lines.indexOf(String()), String());
        return lines.joinIntoString("\n");
    }

    /** "PT3!", first module's size, "PT3!", second's size (16-bit little endian), "02TS". */
    static MemoryBlock turboSoundFooter(size_t firstSize, size_t secondSize) {
        MemoryOutputStream footer;
        footer.write("PT3!", 4);
        footer.writeShort((short) firstSize);
        footer.write("PT3!", 4);
        footer.writeShort((short) secondSize);
        footer.write("02TS", 4);
        return footer.getMemoryBlock();
    }

    bool expectSingleChip(const std::optional<TrackerModule>& module, const String& name) {
        expect(module.has_value(), name + " reads as a module");
        if (! module)
            return false;
        expectEquals((int) module->chips.size(), 1, name);
        return module->chips.size() == 1;
    }

    /** Rows start at frame 0 and last rowFrames[i % size] frames each. */
    void expectRows(const std::vector<size_t>& starts, const std::vector<size_t>& rowFrames, const String& name) {
        expect(starts.size() > 1 && starts.front() == 0, name + ": rows from frame 0");
        for (size_t i = 1; i < starts.size(); ++i) {
            if (starts[i] - starts[i - 1] != rowFrames[(i - 1) % rowFrames.size()]) {
                expect(false, name + ": row " + String((int) i - 1) + " lasts " + String((int) (starts[i] - starts[i - 1])));
                return;
            }
        }
    }

    static bool sameFrame(const PsgRegsFrame& a, const PsgRegsFrame& b) {
        for (size_t reg = 0; reg < a.registers.size(); ++reg)
            if (a.mask[reg] != b.mask[reg] || (a.mask[reg] && a.registers[reg] != b.registers[reg]))
                return false;
        return true;
    }

    void expectSameFrames(const std::vector<PsgRegsFrame>& actual, const std::vector<PsgRegsFrame>& expected,
                          const String& what) {
        expectEquals((int) actual.size(), (int) expected.size(), what + ": frame count");
        for (size_t i = 0; i < std::min(actual.size(), expected.size()); ++i) {
            if (! sameFrame(actual[i], expected[i])) {
                expect(false, what + ": frame " + String((int) i) + " differs");
                return;
            }
        }
    }
};

static TrackerModuleTest trackerModuleTest;

}  // namespace MoTool::uZX
