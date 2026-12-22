#include "ScenarioScene.h"

#include "../../plugins/uZX/aychip/AYPlugin.h"
#include "../../util/Helpers.h"
#include "../common/LevelMeter.h"
#include "../common/Transport.h"
#include "../devices/LevelMeterUI.h"
#include "../main/PlayerDocument.h"

namespace MoTool {

namespace {

/** Calls `fn` on each component of type T in `component` and its children. */
template <typename T, typename Fn>
void forEach(juce::Component& component, Fn&& fn) {
    if (auto* c = dynamic_cast<T*>(&component))
        fn(*c);
    for (auto* child : component.getChildren())
        forEach<T>(*child, fn);
}

}  // namespace

double ScenarioScene::Animation::progress(int frame) const {
    return frames <= 0 ? 1.0 : Scenario::ease(ease, (frame - startFrame) / (double) frames);  // 0 frames: at once
}

ScenarioScene::ScenarioScene(tracktion::Edit& e, const Scenario::Scenario& s)
    : edit(e), scenario(s), sections(s.playedSections()), selection(e.engine), view(e, selection, true),
      follow(view.zoom.followsPlayback()), options(s.viz) {
    if (s.scopesWidth > 0.0) {  // not below the track devices' narrowest
        const int width = juce::roundToInt(s.width * s.scopesWidth / 100.0);
        view.footersWidth = width;
        view.vizScopesWidth = width;
    }
    view.zoom.showOfflineFrame(playheadAt(0), follow);
    showView();
}

ScenarioScene::~ScenarioScene() = default;

juce::String ScenarioScene::check() const {
    const int chips = getChips().size();
    for (const auto& event : scenario.events)
        if ((event.action == Scenario::Event::Action::solo || event.action == Scenario::Event::Action::mute)
            && event.chip >= chips)
            return "The event at " + juce::String(event.time) + " s acts on chip " + juce::String(event.chip + 1)
                   + ", and the tune has " + juce::String(chips) + ".";
    return {};
}

tracktion::TimePosition ScenarioScene::playheadAt(int frame) const {
    return tracktion::TimePosition::fromSeconds(Video::timelineTimeAt(sections, frame / (double) scenario.fps));
}

juce::Array<uZX::AYChipPlugin*> ScenarioScene::getChips() const {
    juce::Array<uZX::AYChipPlugin*> chips;
    for (auto* track : tracktion::getAudioTracks(edit))
        if (auto* chip = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>())
            chips.add(chip);
    return chips;
}

void ScenarioScene::showView() {
    document.reset();  // the old document goes first, as when the window's content is replaced
    view.showAsPlayer(vizMode, options);
    document = std::make_unique<PlayerDocumentComponent>(edit, view);
    document->setSize(scenario.width, scenario.height);
    // Read on the video's clock instead
    forEach<MasterLevelMeter>(*document, [](auto& m) { m.stopReading(); });
    forEach<CpuLoadMeter>(*document, [](auto& m) { m.stopReading(); });
    forEach<LevelMeterUI>(*document, [](auto& m) { m.stopReading(); });
    forEach<PlayButton>(*document, [](auto& b) { b.showPlayingOffline(); });  // the edit plays, with no transport
}

void ScenarioScene::startFrame(int frame) {
    // The frame's playhead first: what happens acts there, a zoom around it
    const auto playhead = playheadAt(frame);
    view.zoom.showOfflineFrame(playhead, followsPlayhead());
    edit.getTransport().setPosition(playhead);  // for the transport bar's position

    using Action = Scenario::Event::Action;
    for (; nextEvent < scenario.events.size() && scenario.frameAt(scenario.events[nextEvent].time) <= frame;
         ++nextEvent) {
        const auto& event = scenario.events[nextEvent];
        apply(event, frame);
        if (event.action == Action::viz || event.action == Action::follow)
            view.zoom.showOfflineFrame(playhead, followsPlayhead());
    }
    animate(frame);
}

void ScenarioScene::apply(const Scenario::Event& event, int frame) {
    using Action = Scenario::Event::Action;
    // the choice, or what comes after the current one
    const auto choose = [&event](int next) { return event.choice == Scenario::Event::next ? next : event.choice; };
    switch (event.action) {
        case Action::viz:
            if (const bool on = event.toggle ? !vizMode : event.on; on != vizMode) {
                vizMode = on;
                showView();
            }
            break;
        case Action::layout:
            options.layout = (VizOptions::Layout) choose((int) options.nextLayout());
            if (vizMode)
                showView();
            break;
        case Action::scopes:
            options.scopes = (VizOptions::Scopes) choose((int) options.otherScopes());
            if (vizMode)
                showView();
            break;
        case Action::colours:
            options.colours = (VizOptions::Colours) event.choice;
            if (vizMode)
                showView();
            break;
        case Action::zoom:
            zoom(event, frame);
            break;
        case Action::scroll: {
            Animation a;
            a.startFrame = frame;
            a.frames = juce::roundToInt(event.duration * scenario.fps);
            a.ease = event.ease;
            a.fromStart = view.zoom.getStart().inSeconds();
            a.toStart = event.value;
            scrollAnimation = a;
            break;
        }
        case Action::seek:
            break;  // the played sections jump there
        case Action::follow:
            follow = event.toggle ? !follow : event.on;
            view.zoom.setFollowsPlayback(follow);  // the transport bar's Follow button shows it
            break;
        case Action::solo:
        case Action::mute:
            soloOrMute(event);
            break;
    }
}

void ScenarioScene::zoom(const Scenario::Event& event, int frame) {
    using ZoomTo = Scenario::Event::ZoomTo;
    const double now = view.zoom.getTimePerPixel().inSeconds();
    const double width = juce::jmax(1, view.zoom.getViewWidthPx());
    Animation a;
    a.startFrame = frame;
    a.frames = juce::roundToInt(event.duration * scenario.fps);
    a.ease = event.ease;
    a.fromTimePerPixel = now;
    switch (event.zoomTo) {
        case ZoomTo::level:
            a.toTimePerPixel = view.zoom.getTimePerPixelForLevel((ZoomViewState::ZoomLevel) event.choice).inSeconds();
            break;
        case ZoomTo::project:
            if (const auto range = Helpers::getEffectiveClipsTimeRange(edit); !range.isEmpty()) {
                a.toTimePerPixel = range.getLength().inSeconds() / width;
                a.fromStart = view.zoom.getStart().inSeconds();
                a.toStart = range.getStart().inSeconds();
            } else {
                a.toTimePerPixel = now;
            }
            break;
        case ZoomTo::seconds:
            a.toTimePerPixel = event.value / width;
            break;
        case ZoomTo::steps:
            a.toTimePerPixel = now * std::pow(2.0, -event.value);  // as View > Zoom In, a step halves it
            break;
    }
    a.toTimePerPixel = juce::jlimit(
        ZoomViewState::MinTimePerPixel.inSeconds(), ZoomViewState::MaxTimePerPixel.inSeconds(), a.toTimePerPixel);
    zoomAnimation = a;
}

void ScenarioScene::animate(int frame) {
    if (zoomAnimation) {
        const auto& a = *zoomAnimation;
        const double t = a.progress(frame);
        const auto timePerPixel =
            tracktion::TimeDuration::fromSeconds(Scenario::interpolateLog(a.fromTimePerPixel, a.toTimePerPixel, t));
        if (a.toStart)
            view.zoom.setRange(
                {tracktion::TimePosition::fromSeconds(Scenario::interpolate(*a.fromStart, *a.toStart, t)),
                 timePerPixel * (double) view.zoom.getViewWidthPx()});
        else
            view.zoom.setTimePerPixelAroundPlayhead(timePerPixel);
        if (frame >= a.startFrame + a.frames)
            zoomAnimation.reset();
    }
    if (scrollAnimation) {
        const auto& a = *scrollAnimation;
        view.zoom.setStart(
            tracktion::TimePosition::fromSeconds(Scenario::interpolate(*a.fromStart, *a.toStart, a.progress(frame))));
        if (frame >= a.startFrame + a.frames)
            scrollAnimation.reset();
    }
}

void ScenarioScene::soloOrMute(const Scenario::Event& event) {
    auto* chip = getChips()[event.chip];
    if (chip == nullptr)
        return;
    auto* track = chip->getOwnerTrack();
    if (event.channel < 0) {  // the chip's whole track
        if (track != nullptr) {
            if (event.action == Scenario::Event::Action::solo)
                track->setSolo(event.on);
            else
                track->setMute(event.on);
        }
        return;
    }

    const auto chan = (size_t) event.channel;
    auto& muter = chip->channelMuter;
    if (event.action == Scenario::Event::Action::solo) {
        if (muter.getSoloParam(chan).getStoredValue() != event.on)
            chip->toggleSolo(chan);  // as Alt-click on the channel's switch
        return;
    }
    using Part = Scenario::Event::Part;
    const std::array channels{&muter.channelA, &muter.channelB, &muter.channelC};
    const std::array tones{&muter.toneA, &muter.toneB, &muter.toneC};
    const std::array noises{&muter.noiseA, &muter.noiseB, &muter.noiseC};
    const std::array envelopes{&muter.envelopeA, &muter.envelopeB, &muter.envelopeC};
    auto* param = event.part == Part::tone       ? tones[chan]
                  : event.part == Part::noise    ? noises[chan]
                  : event.part == Part::envelope ? envelopes[chan]
                                                 : channels[chan];
    param->setStoredValue(!event.on);  // a switch is on while it plays
}

void ScenarioScene::drawFrame(juce::Image& image,
                              int frame,
                              tracktion::TimePosition playhead,
                              std::array<float, 2> peak) {
    view.zoom.showOfflineFrame(playhead, followsPlayhead());
    refreshScopes(*document);

    // The meters read as often as on screen, at the video's time
    for (size_t ch = 0; ch < 2; ++ch)
        meterPeak[ch] = juce::jmax(meterPeak[ch], peak[ch]);
    if (const int reads = (int) ((frame + 1) * (juce::int64) LedMeter::levelRefreshHz / scenario.fps);
        reads > meterReads) {
        meterReads = reads;
        const auto db = [](float gain) { return juce::Decibels::gainToDecibels(gain, -100.0f); };
        forEach<MasterLevelMeter>(*document, [&](auto& m) { m.showLevels(db(meterPeak[0]), db(meterPeak[1])); });
        forEach<LevelMeterUI>(*document, [](auto& m) { m.readLevels(); });
        meterPeak = {};
    }

    juce::Graphics g(image);
    g.addTransform(juce::AffineTransform::scale((float) image.getWidth() / (float) scenario.width,
                                                (float) image.getHeight() / (float) scenario.height));
    g.fillAll(document->getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
    document->paintEntireComponent(g, true);
}

}  // namespace MoTool
