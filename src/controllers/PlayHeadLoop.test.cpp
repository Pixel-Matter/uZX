#include <JuceHeader.h>

#include <atomic>
#include <chrono>
#include <thread>

namespace MoTool::Tests {

namespace te = tracktion;

//==============================================================================
class PlayHeadLoopTests : public juce::UnitTest {
public:
    PlayHeadLoopTests() : UnitTest("PlayHeadLoop", "MoTool") {}

    void runTest() override {
        // Looping used to be switched on before its range was stored, so the audio thread could divide by
        // the length of an empty range. x86 traps on that, so without the fix this crashes the test runner.
        beginTest("Looping can be switched while the audio thread reads the position");
        {
            constexpr int64_t position = 1500;
            const juce::Range<int64_t> loop {1000, 2000};

            te::PlayHead playHead;
            playHead.setPosition(position);

            std::atomic<bool> started {false}, stop {false};
            std::atomic<int> wrongPositions {0}, wrongRanges {0};

            std::thread audio([&] {
                for (int64_t n = 0; !stop; n += 480) {
                    const juce::Range<int64_t> block {n, n + 480};
                    playHead.setReferenceSampleRange(block);

                    if (playHead.getPosition() != position)
                        ++wrongPositions;

                    const auto split = te::referenceSampleRangeToSplitTimelineRange(playHead, block);
                    if (split.isSplit || split.timelineRange1.getStart() != position)
                        ++wrongRanges;

                    if (const auto active = playHead.getActiveLoopRange(); active && *active != loop)
                        ++wrongRanges;

                    started = true;
                }
            });

            while (!started)
                std::this_thread::yield();

            const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
            while (std::chrono::steady_clock::now() < end) {
                playHead.setLoopRange(true, loop);
                playHead.setLoopRange(false, {});
            }

            stop = true;
            audio.join();

            expectEquals(wrongPositions.load(), 0);
            expectEquals(wrongRanges.load(), 0);
        }
    }
};

static PlayHeadLoopTests playHeadLoopTests;

}  // namespace MoTool::Tests
