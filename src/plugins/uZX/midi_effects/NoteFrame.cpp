#include "NoteFrame.h"

namespace MoTool::uZX {

namespace {

/** The semitones a pitch wheel bends the notes of a channel. */
double bendOfWheel(int wheel, int channel) noexcept {
    return double(MPEValue::from14BitInt(wheel).asSignedFloat()) * notePitchBendRange(channel);
}

/** The controllers that turn what a channel was last sent into what a voice is now. */
void sendControllers(const NoteVoice& before, const NoteVoice& now, int channel, tracktion::MidiMessageArray& out,
                     double time) {
    const auto send = [&](NoteCC controller, int value) {
        out.addMidiMessage(MidiMessage::controllerEvent(channel, static_cast<int>(controller), value), time, 0);
    };
    const auto sendIfChanged = [&](NoteCC controller, int was, int is) {
        if (was != is)
            send(controller, is);
    };
    const auto onOff = [](bool on) { return on ? 127 : 0; };
    const auto panOf = [](const NoteVoice& voice) { return voice.pan ? roundToInt(*voice.pan * 127.0f) : -1; };

    sendIfChanged(NoteCC::Tone, onOff(before.timbre.tone), onOff(now.timbre.tone));
    sendIfChanged(NoteCC::Noise, onOff(before.timbre.noise), onOff(now.timbre.noise));
    sendIfChanged(NoteCC::Envelope, onOff(before.timbre.envelope), onOff(now.timbre.envelope));
    sendIfChanged(NoteCC::EnvelopeDriver, onOff(before.timbre.drivesEnvelope), onOff(now.timbre.drivesEnvelope));
    const auto shapeOf = [](const NoteVoice& voice) {
        return stepToController(static_cast<int>(voice.timbre.envelopeShape), static_cast<int>(EnvelopeShape::size()));
    };
    sendIfChanged(NoteCC::EnvelopeShape, shapeOf(before), shapeOf(now));
    const int offsetBefore = semitonesToOffset(before.envelopeOffset), offsetNow = semitonesToOffset(now.envelopeOffset);
    sendIfChanged(NoteCC::EnvelopeOffset, offsetBefore >> 7, offsetNow >> 7);
    sendIfChanged(NoteCC::EnvelopeOffsetFine, offsetBefore & 0x7f, offsetNow & 0x7f);
    sendIfChanged(NoteCC::NoisePitch, noisePitchToController(before.timbre.noisePitch),
                  noisePitchToController(now.timbre.noisePitch));
    sendIfChanged(NoteCC::Priority, before.priority, jlimit(0, 127, now.priority));
    sendIfChanged(NoteCC::Released, onOff(before.released), onOff(now.released));
    // Released at once, so the value a host sends again is the released one
    const auto sendEvent = [&](NoteCC controller) {
        send(controller, 127);
        send(controller, 0);
    };
    if (now.pan)
        sendIfChanged(NoteCC::Pan, panOf(before), panOf(now));
    else if (before.pan)
        sendEvent(NoteCC::PanOff);
    if (now.restartEnvelope)
        sendEvent(NoteCC::EnvelopeRestart);
}

}  // namespace

void NoteEncoder::encode(const NoteFrame& frame, tracktion::MidiMessageArray& out, double time) {
    const auto channelOf = [](size_t slot) { return firstChannel + static_cast<int>(slot); };

    // Each voice that goes on has the channel it had. Of those that are gone, or start again, the channels are free
    std::array<size_t, NoteFrame::maxVoices> slots;
    slots.fill(sent_.size());
    for (size_t slot = 0; slot < sent_.size(); ++slot) {
        if (!sent_[slot])
            continue;
        const auto* now = std::find_if(frame.begin(), frame.end(), [&](const NoteVoice& voice) {
            return !voice.attack && (voice.was.channel != 0 ? voice.was : voice.id()) == sent_[slot]->voice.id();
        });
        if (now != frame.end()) {
            slots[static_cast<size_t>(now - frame.begin())] = slot;
        } else {
            out.addMidiMessage(MidiMessage::noteOff(channelOf(slot), sent_[slot]->key, 0.0f), time, 0);
            sent_[slot].reset();
        }
    }

    for (const auto& voice : frame) {
        auto slot = slots[static_cast<size_t>(&voice - frame.begin())];
        const bool starts = slot == sent_.size();

        if (starts) {
            // The channel after the last one taken that is free: of the free ones, free the longest
            for (size_t i = 0; i < sent_.size() && slot == sent_.size(); ++i)
                if (const auto candidate = (next_ + i) % sent_.size(); !sent_[candidate])
                    slot = candidate;
            static_assert(NoteFrame::maxVoices <= maxVoices, "a frame has no more voices than there are channels");
            next_ = (slot + 1) % sent_.size();
        }

        const int channel = channelOf(slot);
        const auto range = static_cast<float>(notePitchBendRange(channel));
        const bool farFromKey = starts && std::abs(voice.pitch - voice.key) > range / 2;
        const int key = starts ? (farFromKey ? jlimit(0, 127, roundToInt(voice.pitch)) : voice.key) : sent_[slot]->key;
        const auto bend = jlimit(-range, range, static_cast<float>(voice.pitch - key));
        const int wheel = MidiMessage::pitchbendToPitchwheelPos(bend, range);
        // The wheel misses the voice's pitch by up to a cent. An envelope apart from it does not move by that: its
        // offset is from the pitch the wheel gives
        auto now = voice;
        if (now.timbre.drivesEnvelope && !approximatelyEqual(now.envelopeOffset, 0.0))
            now.envelopeOffset += voice.pitch - (key + bendOfWheel(wheel, channel));
        // A new voice finds the controllers of whichever voice had the channel before, so they are reset
        NoteVoice before{.priority = -1};
        if (starts)
            out.addMidiMessage(MidiMessage::allControllersOff(channel), time, 0);
        else
            before = sent_[slot]->voice;
        sendControllers(before, now, channel, out, time);

        if (starts || !approximatelyEqual(before.pitch, voice.pitch))
            out.addMidiMessage(MidiMessage::pitchWheel(channel, wheel), time, 0);

        // At least 1: a note on with velocity 0 is a note off
        if (starts)
            out.addMidiMessage(
                MidiMessage::noteOn(channel, key, static_cast<uint8>(jlimit(1, 127, roundToInt(voice.level * 127.0f)))),
                time,
                0);
        else if (!approximatelyEqual(before.level, voice.level))
            out.addMidiMessage(MidiMessage::channelPressureChange(channel, roundToInt(voice.level * 127.0f)), time, 0);

        sent_[slot] = Sent{now, key};
        sent_[slot]->voice.priority = jlimit(0, 127, voice.priority);
    }
}

//==============================================================================
bool NoteControllers::decode(const juce::MidiMessage& m) noexcept {
    const auto channel = m.getChannel();
    if (channel < 1 || channel > 16 || !m.isController())
        return false;
    auto& chan = channels_[static_cast<size_t>(channel - 1)];

    if (m.isResetAllControllers()) {
        chan = {};
        return true;
    }

    const auto value = m.getControllerValue();
    const bool on = value >= 64;
    switch (static_cast<NoteCC>(m.getControllerNumber())) {
        case NoteCC::Tone:
            chan.tone = on;
            break;
        case NoteCC::Noise:
            chan.noise = on;
            break;
        case NoteCC::Envelope:
            chan.envelope = on;
            break;
        case NoteCC::EnvelopeShape:
            chan.envelopeShape = EnvelopeShape(controllerToStep(value, static_cast<int>(EnvelopeShape::size())));
            break;
        case NoteCC::EnvelopeRestart:
            chan.restartEnvelope = chan.restartEnvelope || on;
            break;
        case NoteCC::EnvelopeDriver:
            chan.drivesEnvelope = on;
            break;
        case NoteCC::NoisePitch:
            chan.noisePitch = controllerToNoisePitch(value);
            break;
        case NoteCC::EnvelopeOffset:
            chan.envelopeOffset = (value << 7) | (chan.envelopeOffset & 0x7f);
            break;
        case NoteCC::EnvelopeOffsetFine:
            chan.envelopeOffset = (chan.envelopeOffset & ~0x7f) | value;
            break;
        case NoteCC::Priority:
            chan.priority = value;
            break;
        case NoteCC::Released:
            chan.released = on;
            break;
        case NoteCC::Pan:
            chan.pan = static_cast<float>(value) / 127.0f;
            break;
        case NoteCC::PanOff:
            if (on)
                chan.pan.reset();
            break;
        default:
            return false;
    }
    return true;
}

void NoteControllers::applyTo(NoteVoice& voice) const noexcept {
    const auto& chan = channels_[static_cast<size_t>(voice.channel - 1)];
    voice.timbre.tone = chan.tone.value_or(voice.timbre.tone);
    voice.timbre.noise = chan.noise.value_or(voice.timbre.noise);
    voice.timbre.envelope = chan.envelope.value_or(voice.timbre.envelope);
    voice.timbre.drivesEnvelope = chan.drivesEnvelope.value_or(voice.timbre.drivesEnvelope);
    voice.timbre.envelopeShape = chan.envelopeShape.value_or(voice.timbre.envelopeShape);
    voice.timbre.noisePitch = chan.noisePitch.value_or(voice.timbre.noisePitch);
    voice.envelopeOffset = offsetToSemitones(chan.envelopeOffset);
    voice.priority = chan.priority.value_or(voice.priority);
    if (chan.pan)
        voice.pan = chan.pan;
    voice.restartEnvelope = voice.restartEnvelope || chan.restartEnvelope;
    voice.released = voice.released || chan.released;
}

void NoteControllers::takeRestarts(const NoteFrame& frame) noexcept {
    for (const auto& voice : frame)
        channels_[static_cast<size_t>(voice.channel - 1)].restartEnvelope = false;
}

//==============================================================================
bool NoteDecoder::decode(const juce::MidiMessage& m) noexcept {
    const auto channel = m.getChannel();
    if (channel < 1 || channel > 16)
        return false;

    if (m.isNoteOn()) {
        held_.remove({channel, m.getNoteNumber()});
        held_.add({.channel = channel, .key = m.getNoteNumber(), .level = m.getFloatVelocity(), .attack = true});
    } else if (m.isNoteOff()) {
        held_.remove({channel, m.getNoteNumber()});
    } else if (m.isAftertouch()) {
        if (auto* voice = held_.find({channel, m.getNoteNumber()}))
            voice->level = static_cast<float>(m.getAfterTouchValue()) / 127.0f;
    } else if (m.isChannelPressure()) {
        // Not on channel 1, where a keyboard's one pressure would level all the notes it holds. And not a note
        // that starts in this frame: it sounds at its velocity, whichever of the two messages came first.
        if (channel != 1)
            for (auto& voice : held_)
                if (voice.channel == channel && !voice.attack)
                    voice.level = static_cast<float>(m.getChannelPressureValue()) / 127.0f;
    } else if (m.isPitchWheel()) {
        bends_[static_cast<size_t>(channel - 1)] = bendOfWheel(m.getPitchWheelValue(), channel);
    } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
        held_.removeIf([=](const NoteVoice& v) { return v.channel == channel; });
    } else {
        if (m.isResetAllControllers())
            bends_[static_cast<size_t>(channel - 1)] = 0.0;  // the wheel is one of them
        return controllers_.decode(m);
    }
    return true;
}

NoteFrame NoteDecoder::takeFrame() noexcept {
    auto frame = held_;
    for (auto& voice : frame) {
        voice.pitch = voice.key + bends_[static_cast<size_t>(voice.channel - 1)];
        voice.priority = voice.channel;  // "the higher channel wins" for plain MIDI
        controllers_.applyTo(voice);
    }
    controllers_.takeRestarts(frame);
    frame.putReleasedFirst();
    for (auto& voice : held_)
        voice.attack = false;
    return frame;
}

}  // namespace MoTool::uZX
