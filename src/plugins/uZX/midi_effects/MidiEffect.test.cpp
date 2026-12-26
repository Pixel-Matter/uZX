#include "MidiEffect.h"

#include <JuceHeader.h>

#include <sstream>
#include <vector>

#include "../instrument/ChipInstrumentPlugin.h"
#include "../midi_logger/MidiLoggerPlugin.h"
#include "../notes_to_psg/NotesToPsgPlugin.h"

namespace MoTool::Tests {

using namespace MoTool::uZX;

/** The block of MIDI an effect is handed by its plugin (MidiFxPluginBase): no message of the engine's block
    is outside it or out of order. Blocks of 512 samples at the plugins' 44.1 kHz, built by hand as the
    engine builds them, and played into the plugins one by one, with no graph. */
class MidiEffectTests : public juce::UnitTest
{
public:
    MidiEffectTests() : juce::UnitTest("MidiEffect", "MoTool") {}

    static constexpr int blockSize = 512;
    static constexpr double sampleRate = 44100.0;

    /** A message at a place in the block counted in samples, which need not be a whole one. */
    static void addAt(tracktion::MidiMessageArray& block, const juce::MidiMessage& message, double sample) {
        block.addMidiMessage(message, sample / sampleRate, 0);
    }
    /** The messages of a block, each as the sample its time rounds to and what it is. */
    static String describe(const tracktion::MidiMessageArray& block) {
        StringArray lines;
        for (const auto& m : block)
            lines.add(String(roundToInt(m.getTimeStamp() * sampleRate)) + " " + m.getDescription());
        return lines.joinIntoString("; ");
    }
    static void play(tracktion::Plugin& plugin, tracktion::MidiMessageArray& block) {
        plugin.applyToBuffer({nullptr, 0, blockSize, &block, 0.0, tracktion::TimeRange(), true, false, false, false});
    }
    /** Plays a block and that many empty ones after it, and gives all that came out. */
    static std::vector<juce::MidiMessage> playOn(tracktion::Plugin& plugin, tracktion::MidiMessageArray& block,
                                                 int emptyBlocks) {
        std::vector<juce::MidiMessage> out;
        for (int i = 0; i <= emptyBlocks; ++i) {
            play(plugin, block);
            for (const auto& m : block)
                out.push_back(m);
            block.clear();
        }
        return out;
    }

    void runTest() override {
        const auto c4On = juce::MidiMessage::noteOn(2, 60, uint8(100));
        const auto c4Off = juce::MidiMessage::noteOff(2, 60);
        const auto d4On = juce::MidiMessage::noteOn(2, 62, uint8(100));

        beginTest("A message in a block's last half sample is on its last sample, and one from before it on its first");
        {
            tracktion::MidiMessageArray block;
            addAt(block, c4On, -3.0);     // a live message in a later sub-block
            addAt(block, d4On, 100.0);
            addAt(block, c4Off, 511.59);  // rounds to 512: the engine ends a clip's note 0.1 ms early
            addAt(block, d4On, 900.0);    // sent with this block, and never again
            block.isAllNotesOff = true;
            fitToBlock(block, blockSize, sampleRate);
            expectEquals(describe(block),
                         "0 " + c4On.getDescription() + "; 100 " + d4On.getDescription() + "; 511 "
                             + c4Off.getDescription() + "; 511 " + d4On.getDescription());
            expectEquals(block[1].getTimeStamp(), 100.0 / sampleRate, "a message inside the block keeps its time");
            expect(block.isAllNotesOff, "and the block its all-notes-off");
        }

        beginTest("Live messages behind a clip's come first, in the order they were sent");
        {
            // A key struck and let go in one block: on, off. The engine's own sort would make it off, on
            tracktion::MidiMessageArray block;
            addAt(block, d4On, 300.0);
            addAt(block, c4On, 0.0);
            addAt(block, c4Off, 0.0);
            addAt(block, juce::MidiMessage::allNotesOff(3), 0.0);
            fitToBlock(block, blockSize, sampleRate);
            expectEquals(describe(block),
                         "0 " + c4On.getDescription() + "; 0 " + c4Off.getDescription() + "; 0 "
                             + juce::MidiMessage::allNotesOff(3).getDescription() + "; 300 " + d4On.getDescription());
        }

        beginTest("A long block out of order is put in the order of its times, the messages of one time as they came");
        {
            // More than the 32 that the sort does by insertion. Controller 1's value is the place it came in
            tracktion::MidiMessageArray block;
            juce::Random random(7);
            for (int i = 0; i < 100; ++i)
                addAt(block, juce::MidiMessage::controllerEvent(1, 1, i), 40.0 * random.nextInt(12));
            fitToBlock(block, blockSize, sampleRate);
            expectEquals(block.size(), 100);
            int outOfOrder = 0;
            for (int i = 1; i < block.size(); ++i) {
                const bool sameTime = roundToInt(block[i].getTimeStamp() * sampleRate)
                                      == roundToInt(block[i - 1].getTimeStamp() * sampleRate);
                if (block[i].getTimeStamp() < block[i - 1].getTimeStamp()
                    || (sameTime && block[i].getControllerValue() < block[i - 1].getControllerValue()))
                    ++outOfOrder;
            }
            expectEquals(outOfOrder, 0);
        }

        auto& engine = *tracktion::Engine::getEngines()[0];
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);

        beginTest("An effect on the wrapper is handed the block fitted");
        {
            // The logger passes on what it is handed
            juce::ValueTree state(tracktion::IDs::PLUGIN);
            state.setProperty(tracktion::IDs::type, MidiLoggerPlugin::xmlTypeName, nullptr);
            MidiLoggerPlugin logger({*edit, state, true});
            std::ostringstream log;
            logger.setOutputStream(log);
            tracktion::MidiMessageArray block;
            addAt(block, d4On, 300.0);
            addAt(block, c4Off, 511.59);
            addAt(block, c4On, 0.0);
            play(logger, block);
            expectEquals(describe(block),
                         "0 " + c4On.getDescription() + "; 300 " + d4On.getDescription() + "; 511 "
                             + c4Off.getDescription());
        }

        const auto count = [](const std::vector<juce::MidiMessage>& messages, bool noteOns, int key) {
            int found = 0;
            for (const auto& m : messages)
                if ((noteOns ? m.isNoteOn() : m.isNoteOff()) && m.getNoteNumber() == key)
                    ++found;
            return found;
        };

        beginTest("The instrument ends a note whose end is in a block's last half sample");
        {
            // A frame of the instrument is 882 samples: the note is sent in the second block, and its end in
            // the fourth, when a frame finds the voice gone
            auto instrument = edit->getPluginCache().createNewPlugin(ChipInstrumentPlugin::xmlTypeName, {});
            tracktion::MidiMessageArray block;
            addAt(block, c4On, 100.0);
            auto out = playOn(*instrument, block, 0);
            addAt(block, c4Off, 511.59);
            for (const auto& m : playOn(*instrument, block, 2))
                out.push_back(m);
            expectEquals(count(out, true, 60), 1, "the note is sent on");
            expectEquals(count(out, false, 60), 1, "and its end");
        }

        beginTest("The instrument ends its notes by a notes-off that comes behind a clip's note, and plays that note");
        {
            // What a write to a clip in playback sends its track (EndEditedNotes), in a block where a note of
            // the clip starts
            auto instrument = edit->getPluginCache().createNewPlugin(ChipInstrumentPlugin::xmlTypeName, {});
            tracktion::MidiMessageArray block;
            addAt(block, c4On, 100.0);
            auto out = playOn(*instrument, block, 1);
            expectEquals(count(out, true, 60), 1, "a note sounds");
            addAt(block, d4On, 300.0);
            addAt(block, juce::MidiMessage::allNotesOff(2), 0.0);
            out = playOn(*instrument, block, 2);
            expectEquals(count(out, false, 60), 1, "the note that sounded is ended");
            expectEquals(count(out, true, 62), 1, "the clip's note of that block is sent on");
            expectEquals(count(out, false, 62), 0, "and not ended");
        }

        beginTest("MIDI to PSG reads a notes-off that comes behind a note as of its time, before the note");
        {
            // It reads every message and loses none, but in the order it finds them: the notes-off of the
            // block's start, read after the note of sample 300, would end that note. Two of it, played the
            // same block in the engine's order and in the order of the times
            const auto build = [&](bool inOrder) {
                tracktion::MidiMessageArray block;
                if (inOrder)
                    addAt(block, juce::MidiMessage::allNotesOff(2), 0.0);
                addAt(block, c4On, 300.0);
                if (! inOrder)
                    addAt(block, juce::MidiMessage::allNotesOff(2), 0.0);
                return block;
            };
            auto first = edit->getPluginCache().createNewPlugin(NotesToPsgPlugin::xmlTypeName, {});
            auto second = edit->getPluginCache().createNewPlugin(NotesToPsgPlugin::xmlTypeName, {});
            auto asSent = build(false), ordered = build(true);
            play(*first, asSent);
            play(*second, ordered);
            expect(ordered.isNotEmpty(), "the note reaches the chip's registers");
            expectEquals(describe(asSent), describe(ordered));
        }
    }
};

static MidiEffectTests midiEffectTests;

}  // namespace MoTool::Tests
