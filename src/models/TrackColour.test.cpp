#include <JuceHeader.h>

#include "PsgClip.h"
#include "TrackColour.h"
#include "../util/TestHelpers.h"

namespace MoTool::Tests {

using namespace tracktion::literals;

/** The colour a PSG clip gets from its track. The palette is Oklch's test, a MIDI clip's colour Helpers'. */
class TrackColourTests : public juce::UnitTest
{
public:
    TrackColourTests() : juce::UnitTest("TrackColour", "MoTool") {}

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("A new PSG clip has its track's colour, and one that was set stays when the project is opened again");
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        edit->insertNewAudioTrack(tracktion::TrackInsertPoint::getEndOfTracks(*edit), nullptr);
        const uZX::PsgRegsFrame tone {{uZX::PsgRegType::VolumeA, 15}};
        uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(50, tone), {50.0, 1}};
        for (auto* track : tracktion::getAudioTracks(*edit)) {
            const auto clip = PsgClip::insertTo(*track, data, {{0_tp, 1_tp}, {}}, "PSG");
            expect(clip != nullptr && clip->getColour() == getTrackColour(track->getIndexInEditTrackList()));
        }
        auto* first = tracktion::getAudioTracks(*edit)[0];
        first->getClips().getFirst()->setColour(Colours::orange);
        TestHelpers::flushMessageQueue();
        edit->flushState();

        const auto reopened = tracktion::Edit::createEdit({engine, juce::ValueTree::fromXml(edit->state.toXmlString()),
                                                           tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))});
        const auto tracks = tracktion::getAudioTracks(*reopened);
        expect(tracks[0]->getClips().getFirst()->getColour() == Colours::orange, "the colour somebody chose");
        expect(tracks[1]->getClips().getFirst()->getColour() == getTrackColour(tracks[1]->getIndexInEditTrackList()));
    }
};

static TrackColourTests trackColourTests;

}  // namespace MoTool::Tests
