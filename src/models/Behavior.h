
#pragma once

#include <JuceHeader.h>

#include "PsgClip.h"
#include "PsgCC.h"


namespace te = tracktion;

namespace MoTool {

class ExtEngineBehaviour : public te::EngineBehaviour {
public:
    ExtEngineBehaviour() = default;

    bool autoInitialiseDeviceManager() override {
        return true;
    }

    bool shouldOpenAudioInputByDefault() override {
        return false;
    }

    /** Wave devices are always the device's channels in stereo pairs. Tracktion's own layout is saved per driver
        type, not per device: one saved for a one-channel device stuck on a stereo one as two mono outputs, and
        everything played on the left. Nothing here lets the user group channels, so none is kept. */
    bool isDescriptionOfWaveDevicesSupported() override {
        return true;
    }

    void describeWaveDevices(std::vector<te::WaveDeviceDescription>& devices, juce::AudioIODevice& device,
                             bool isInput) override {
        const auto names = isInput ? device.getInputChannelNames() : device.getOutputChannelNames();
        devices = stereoPairs(names.size());
    }

    /** Channels in pairs, the last one alone if there is an odd number. */
    static std::vector<te::WaveDeviceDescription> stereoPairs(int numChannels) {
        std::vector<te::WaveDeviceDescription> devices;
        for (int i = 0; i < numChannels; i += 2)
            devices.push_back(te::WaveDeviceDescription::withNumChannels(
                {}, (uint32_t) i, (uint32_t) juce::jmin(2, numChannels - i), true));
        return devices;
    }

    te::Clip::Ptr createCustomClipForState(
        const juce::ValueTree& v, te::EditItemID id, te::ClipOwner& targetParent
    ) override {
        // DBG("createCustomClipForState");
        auto type = v.getType();

        // Check for our custom clip types
        if (type == IDs::PSGCLIP)
            return new PsgClip(v, id, targetParent);

        // Add more custom clip types as needed

        return {};
    }

    bool isCustomClipType(const juce::Identifier& identifier) override {
        // DBG("isCustomClipType " << identifier.toString());
        return identifier == IDs::PSGCLIP;
    }

    MidiMessageSequence createPlaybackMidiSequence(const te::MidiList& list, te::MidiClip& clip, te::MidiList::TimeBase tb, bool generateMPE) override {
        // DBG("ExtEngineBehaviour::createPlaybackMidiSequence for clip " << clip.getName());
        if (auto psgClip = dynamic_cast<PsgClip*>(&clip)) {
            return psgClip->createPlaybackMidiSequence(tb);
        }
        auto seq = te::MidiList::createDefaultPlaybackMidiSequence(list, clip, tb, generateMPE);
        // for (auto& msg : seq) {
        //     DBG(msg->message.getDescription());
        // }
        return seq;
    }

    bool shouldPlayMidiGuideNotes() override {
        // For tuning preview
        return true;
    }

};

}  // namespace MoTool