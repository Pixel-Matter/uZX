#pragma once

#include <JuceHeader.h>

namespace MoTool::TestHelpers {

/** Flush all pending async messages on the message thread.
    Each round posts a sentinel via callAsync and spins the dispatch loop until it arrives,
    so everything queued before it has been processed. Messages those post in turn (an async
    track build posting an async clip build) need further rounds: Windows dispatches only
    the batch queued at the time, where macOS delivers the newcomers as well. */
inline void flushMessageQueue(int rounds = 4)
{
    for (int round = 0; round < rounds; ++round) {
        bool flushed = false;
        juce::MessageManager::callAsync([&flushed] { flushed = true; });

        for (int i = 0; i < 200 && !flushed; ++i)
            juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
    }
}

/** Runs numBlocks 512-sample blocks through the test engine's hosted audio device. */
inline void processBlocks(tracktion::Engine& engine, int numBlocks)
{
    auto& audioIO = engine.getDeviceManager().getHostedAudioDeviceInterface();
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;

    for (int i = 0; i < numBlocks; ++i) {
        buffer.clear();
        audioIO.processBlock(buffer, midi);
    }
}

/** The notes a track is sent live while this is there, as the engine's guide notes are sent: "on 60 ch1 v100"
    and "off 60 ch1", in the order they came. */
struct LiveNotes : tracktion::AudioTrack::Listener
{
    explicit LiveNotes(tracktion::AudioTrack& t) : track(t) { track.addListener(this); }
    ~LiveNotes() override { track.removeListener(this); }

    /** What came since this was last asked, joined by ", ": empty when nothing did. */
    juce::String take()
    {
        const auto all = heard.joinIntoString(", ");
        heard.clear();
        return all;
    }

    void injectLiveMidiMessage(tracktion::AudioTrack&, const tracktion::MidiMessageWithSource& message, bool& wasUsed) override
    {
        const auto note = juce::String(message.getNoteNumber()) + " ch" + juce::String(message.getChannel());
        if (message.isNoteOn())
            heard.add("on " + note + " v" + juce::String(static_cast<int>(message.getVelocity())));
        else if (message.isNoteOff())
            heard.add("off " + note);
        else
            heard.add(message.getDescription());
        wasUsed = true;
    }

    void recordedMidiMessageSentToPlugins(tracktion::AudioTrack&, const juce::MidiMessage&) override {}

    tracktion::AudioTrack& track;
    juce::StringArray heard;
};

/** The Player's demo tune (resources/demos) whose file name starts with `namePrefix`, such as "nq - Bad Apple";
    an empty File when there is none. */
inline juce::File demoFile(const juce::String& namePrefix)
{
    for (const auto& file : juce::File(UZX_DEMOS_DIR).findChildFiles(juce::File::findFiles, false))
        if (file.getFileName().startsWith(namePrefix))
            return file;
    return {};
}

}  // namespace MoTool::TestHelpers
