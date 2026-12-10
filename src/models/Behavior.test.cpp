#include <JuceHeader.h>

#include "Behavior.h"

namespace MoTool::Tests {

class EngineBehaviourTests : public juce::UnitTest
{
public:
    EngineBehaviourTests() : UnitTest("EngineBehaviour", "MoTool") {}

    void runTest() override {
        beginTest("Wave devices are the channels in stereo pairs, the last alone if odd");
        {
            const auto channelsOf = [] (int numChannels) {
                std::vector<std::pair<int, int>> result;
                for (const auto& d : ExtEngineBehaviour::stereoPairs(numChannels))
                    result.push_back({(int) d.getDeviceChannelRange().first, (int) d.getNumChannels()});
                return result;
            };
            expect(channelsOf(0).empty());
            expect(channelsOf(1) == std::vector<std::pair<int, int>>{{0, 1}});
            expect(channelsOf(2) == std::vector<std::pair<int, int>>{{0, 2}}, "a stereo device is one stereo out");
            expect(channelsOf(5) == std::vector<std::pair<int, int>>{{0, 2}, {2, 2}, {4, 1}});
            for (const auto& d : ExtEngineBehaviour::stereoPairs(4))
                expect(d.enabled);
        }
    }
};

static EngineBehaviourTests engineBehaviourTests;

}  // namespace MoTool::Tests
