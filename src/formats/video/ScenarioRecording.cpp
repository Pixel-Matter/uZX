#include "ScenarioRecording.h"

#include "Scenario.h"

namespace MoTool::Scenario {

namespace {

constexpr double seekTolerance = 0.1;  // seconds the playhead may be off where it should be before it jumped
constexpr double zoomSettle = 0.3;     // seconds with no zoom change that end a zoom gesture
constexpr int fps = 60;

/** A time or a length, rounded to a millisecond, which a 60 fps video doesn't show. */
juce::var rounded(double seconds) {
    return std::round(seconds * 1000.0) / 1000.0;
}

juce::var object(std::initializer_list<std::pair<const char*, juce::var>> properties) {
    auto* o = new juce::DynamicObject();
    for (const auto& [name, value] : properties)
        o->setProperty(name, value);
    return juce::var(o);
}

juce::var vizJson(const VizOptions& o) {
    return object({{"layout", layoutNames[(int) o.layout]},
                   {"scopes", scopesNames[(int) o.scopes]},
                   {"colours", colourNames[(int) o.colours]},
                   {"decorations", decorationsNames[(int) o.decorations]}});
}

juce::String line(const juce::var& v) {
    return juce::JSON::toString(v, juce::JSON::FormatOptions{}.withSpacing(juce::JSON::Spacing::singleLine));
}

}  // namespace

void Recording::update(const Snapshot& s, double now) {
    if (!started) {
        if (s.playing)
            start(s);
        last = s;
        lastNow = now;
        return;
    }

    if (last.playing)
        videoTime += now - lastNow;
    lastNow = now;

    if (zoom && now - zoom->lastChangeNow > zoomSettle)
        endZoom();
    // A zoom changes how much time a pixel shows; the window resizing, as Viz mode does, keeps it
    if (s.viewWidth == last.viewWidth && std::abs(s.timePerPixel / last.timePerPixel - 1.0) > 1.0e-3) {
        if (!zoom)
            zoom = Zoom{videoTime, now, videoTime};
        zoom->lastChangeNow = now;
        zoom->lastChangeTime = videoTime;
    }

    if (s.playing) {
        const double expected = anchorPosition + (videoTime - anchorTime);
        if (std::abs(s.position - expected) > seekTolerance)
            add(videoTime, object({{"action", "seek"}, {"to", rounded(s.position)}}));
        if (std::abs(s.position - expected) > seekTolerance || !last.playing) {
            anchorPosition = s.position;  // from a resume too: playing starts a moment late
            anchorTime = videoTime;
        }
    }

    compare(last, s);
    last = s;
}

void Recording::start(const Snapshot& s) {
    started = true;
    initial = s;
    anchorPosition = s.position;
    anchorTime = 0.0;
    // The render opens the tune as the Player left it: these are set whether the recording changes them or not
    add(0.0, object({{"action", "viz"}, {"on", s.viz}}));
    add(0.0, object({{"action", "follow"}, {"on", s.follow}}));
    add(0.0, object({{"action", "zoom"}, {"seconds", rounded(s.timePerPixel * s.viewWidth)}}));
}

void Recording::add(double time, juce::var json, juce::String key) {
    events.push_back({time, std::move(json), std::move(key)});
}

void Recording::compare(const Snapshot& from, const Snapshot& to) {
    const double t = videoTime;
    // Adds the event, and the state it changes at the start, the first time it changes
    const auto change = [&](const juce::String& key, juce::var before, juce::var after) {
        const bool known =
            std::any_of(startState.begin(), startState.end(), [&](const Event& e) { return e.key == key; });
        if (!known)
            startState.push_back({0.0, std::move(before), key});
        add(t, std::move(after), key);
    };

    if (to.viz != from.viz)
        add(t, object({{"action", "viz"}, {"on", to.viz}}));
    if (to.vizOptions.layout != from.vizOptions.layout)
        add(t, object({{"action", "layout"}, {"layout", layoutNames[(int) to.vizOptions.layout]}}));
    if (to.vizOptions.scopes != from.vizOptions.scopes)
        add(t, object({{"action", "scopes"}, {"scopes", scopesNames[(int) to.vizOptions.scopes]}}));
    if (to.vizOptions.colours != from.vizOptions.colours)
        add(t, object({{"action", "colours"}, {"colours", colourNames[(int) to.vizOptions.colours]}}));
    if (to.follow != from.follow)
        add(t, object({{"action", "follow"}, {"on", to.follow}}));

    for (size_t i = 0; i < std::min(from.chips.size(), to.chips.size()); ++i) {
        const auto& a = from.chips[i];
        const auto& b = to.chips[i];
        const int chip = (int) i + 1;
        for (size_t c = 0; c < 3; ++c) {
            const auto channel = channelNames[(int) c];
            const auto switchEvent = [&](const char* action, const juce::String& part, bool on) {
                auto e = object({{"action", action}, {"chip", chip}, {"channel", channel}});
                if (part.isNotEmpty())
                    e.getDynamicObject()->setProperty("part", part);
                e.getDynamicObject()->setProperty("on", on);
                return e;
            };
            const auto mute = [&](const juce::String& part, bool wasOn, bool isOn) {
                if (wasOn != isOn)
                    change("mute " + juce::String(chip) + channel + part,
                           switchEvent("mute", part, !wasOn),
                           switchEvent("mute", part, !isOn));
            };
            // The solo first: soloing a muted channel turns it on
            if (a.solo[c] != b.solo[c])
                change("solo " + juce::String(chip) + channel,
                       switchEvent("solo", {}, a.solo[c]),
                       switchEvent("solo", {}, b.solo[c]));
            mute({}, a.channel[c], b.channel[c]);
            mute("tone", a.tone[c], b.tone[c]);
            mute("noise", a.noise[c], b.noise[c]);
            mute("envelope", a.envelope[c], b.envelope[c]);
        }

        const auto trackEvent = [&](const char* action, bool on) {
            return object({{"action", action}, {"chip", chip}, {"on", on}});
        };
        if (a.trackMute != b.trackMute)
            change("mute " + juce::String(chip), trackEvent("mute", a.trackMute), trackEvent("mute", b.trackMute));
        // A channel's solo solos its track as well: only a solo of the track itself is its own event
        const bool soloesChannel = std::any_of(b.solo.begin(), b.solo.end(), [](bool on) { return on; });
        if (a.trackSolo != b.trackSolo && b.trackSolo != soloesChannel)
            change("solo " + juce::String(chip), trackEvent("solo", a.trackSolo), trackEvent("solo", b.trackSolo));
    }
}

void Recording::endZoom() {
    auto e = object({{"action", "zoom"}, {"seconds", rounded(last.timePerPixel * last.viewWidth)}});
    if (const double length = zoom->lastChangeTime - zoom->startTime; length >= 1.0 / fps) {
        e.getDynamicObject()->setProperty("duration", rounded(length));
        e.getDynamicObject()->setProperty("ease", "linear");  // the gesture had its own pace
    }
    add(zoom->startTime, e);
    zoom.reset();
}

juce::String Recording::toJson(const juce::String& tune, int windowWidth, int windowHeight, double scale) const {
    auto all = startState;
    all.insert(all.end(), events.begin(), events.end());
    std::stable_sort(all.begin(), all.end(), [](const Event& a, const Event& b) { return a.time < b.time; });
    const double duration = all.empty() ? videoTime : std::max(videoTime, all.back().time + 1.0 / fps);

    juce::StringArray lines;
    lines.add("{");
    lines.add("  \"tune\": " + line(tune) + ",");
    lines.add("  \"window\": "
              + line(object({{"width", windowWidth}, {"height", windowHeight}, {"scale", rounded(scale)}})) + ",");
    lines.add("  \"fps\": " + juce::String(fps) + ",");
    lines.add("  \"start\": " + line(rounded(initial.position)) + ",");
    lines.add("  \"duration\": " + line(rounded(std::ceil(duration * 1000.0) / 1000.0)) + ",");
    lines.add("  \"viz\": " + line(vizJson(initial.vizOptions)) + ",");
    lines.add("  \"events\": [");
    for (size_t i = 0; i < all.size(); ++i) {
        auto e = all[i].json.clone();
        auto* o = e.getDynamicObject();
        // "time" first, as the hand-written scenarios have it
        auto timed = object({{"time", rounded(all[i].time)}});
        for (const auto& p : o->getProperties())
            timed.getDynamicObject()->setProperty(p.name, p.value);
        lines.add("    " + line(timed) + (i + 1 < all.size() ? "," : ""));
    }
    lines.add("  ]");
    lines.add("}");
    return lines.joinIntoString("\n") + "\n";
}

}  // namespace MoTool::Scenario
