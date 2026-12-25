#include <JuceHeader.h>

#include "PsgClip.h"
#include "TrackColour.h"
#include "../formats/psg/PsgFile.h"
#include "../util/TestHelpers.h"

namespace MoTool::Tests {

using namespace tracktion::literals;

/** The colour a track's clips get: one for a track's index, for a clip of any kind. */
class TrackColourTests : public juce::UnitTest
{
public:
    TrackColourTests() : juce::UnitTest("TrackColour", "MoTool") {}

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("A track's colour is its index's, and comes round after 18 tracks");
        {
            for (int index = 0; index < 18; ++index) {
                expect(getTrackColour(index) == PsgClip::colourForTrackIndex(index), "as a PSG clip has it");
                expect(getTrackColour(index) == getTrackColour(index + 18));
                expect(getTrackColour(index) != getTrackColour(index + 1));
                expect(getTrackColour(index).isOpaque());
            }
        }

        beginTest("A clip with the colour its type starts with gets its track's: a MIDI clip the one a PSG clip has there");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto* first = tracktion::getAudioTracks(*edit)[0];
            auto* second = edit->insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            auto* third = edit->insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            const uZX::PsgRegsFrame tone {{uZX::PsgRegType::VolumeA, 15}};
            uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(50, tone), {50.0, 1}};

            for (auto* track : {first, second, third}) {
                const auto psg = PsgClip::insertTo(*track, data, {{0_tp, 1_tp}, {}}, "PSG");
                tracktion::MidiClip::Ptr midi = track->insertMIDIClip("MIDI", {2_tp, 3_tp}, nullptr);
                expect(psg != nullptr && midi != nullptr);
                if (psg == nullptr || midi == nullptr)
                    return;
                const auto colour = getTrackColour(track->getIndexInEditTrackList());
                expect(psg->getColour() == colour, "a PSG clip has its track's from the start");
                expect(midi->getColour() != colour, "a MIDI clip the engine's, a hue by the track's index");
                midi->setColour(Colour());  // back to the first colour of its type
                expect(midi->getColour() == midi->getDefaultColour());
                applyTrackColour(*midi);
                expect(midi->getColour() == colour && midi->getColour() == psg->getColour(), "the same as the PSG clip's");
            }
            expect(getTrackColour(first->getIndexInEditTrackList()) != getTrackColour(second->getIndexInEditTrackList()),
                   "another on the next track");
        }

        beginTest("A colour that was set stays, and giving the track's colour is one change to undo");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto* track = tracktion::getAudioTracks(*edit)[0];
            const auto trackColour = getTrackColour(track->getIndexInEditTrackList());
            tracktion::MidiClip::Ptr set = track->insertMIDIClip("Set", {0_tp, 1_tp}, nullptr);
            tracktion::MidiClip::Ptr plain = track->insertMIDIClip("Plain", {2_tp, 3_tp}, nullptr);
            auto& undo = edit->getUndoManager();
            set->setColour(Colours::orange);
            plain->setColour(Colour());
            TestHelpers::flushMessageQueue();
            undo.clearUndoHistory();

            undo.beginNewTransaction("Colour");
            applyTrackColour(*set);
            expect(set->getColour() == Colours::orange, "the colour somebody chose");
            expect(! undo.canUndo(), "and nothing is written");
            applyTrackColour(*plain);
            expect(plain->getColour() == trackColour);
            applyTrackColour(*plain);
            expect(plain->getColour() == trackColour, "given twice, it is the track's still");
            expectEquals(undo.getUndoDescription(), String("Colour"), "in the step that was open");
            expect(undo.undo());
            expect(plain->getColour() == plain->getDefaultColour(), "undone, the clip has the colour it started with");
            expect(! undo.canUndo());

            // A clip that has a colour keeps it where its track's colour is another by now
            applyTrackColour(*plain);
            auto* later = edit->insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(*edit), nullptr).get();
            expect(getTrackColour(later->getIndexInEditTrackList()) != trackColour);
            plain->moveTo(*later);
            TestHelpers::flushMessageQueue();
            expect(plain->getTrack() == later);
            applyTrackColour(*plain);
            expect(plain->getColour() == trackColour, "moved to another track, it is not coloured again");
        }
    }
};

static TrackColourTests trackColourTests;

}  // namespace MoTool::Tests
