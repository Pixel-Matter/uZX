#include "Scenario.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include "../../controllers/MainCommands.h"

namespace MoTool::Scenario {

double ease(Ease kind, double t) {
    t = juce::jlimit(0.0, 1.0, t);
    switch (kind) {
        case Ease::linear:
            return t;
        case Ease::in:
            return t * t * t;
        case Ease::out:
            return 1.0 - std::pow(1.0 - t, 3.0);
        case Ease::inOut:
            return t < 0.5 ? 4.0 * t * t * t : 1.0 - std::pow(-2.0 * t + 2.0, 3.0) / 2.0;
    }
    jassertfalse;
    return t;
}

double interpolate(double from, double to, double t) {
    return from + (to - from) * t;
}

double interpolateLog(double from, double to, double t) {
    return std::exp(interpolate(std::log(from), std::log(to), t));
}

//==============================================================================
int Scenario::frameAt(double time) const {
    return juce::jmax(0, (int) std::ceil(time * fps - 1.0e-6));
}

juce::Array<juce::Range<double>> Scenario::playedSections() const {
    juce::Array<juce::Range<double>> sections;
    double from = start;
    int frame = 0;  // where the stretch from `from` starts in the video
    const int frames = totalFrames();
    for (const auto& event : events) {
        if (event.action != Event::Action::seek)
            continue;
        const int at = juce::jmin(frameAt(event.time), frames);
        if (at > frame)
            sections.add({from, from + (at - frame) / (double) fps});
        from = event.value;
        frame = at;
    }
    if (frames > frame || sections.isEmpty())
        sections.add({from, from + (frames - frame) / (double) fps});
    return sections;
}

Video::Settings Scenario::videoSettings() const {
    Video::Settings s;
    s.renderHeight = frameHeight();
    s.renderWidth = frameWidth();
    s.scale = 1;  // drawn at the size: a scale draws finer, not bigger pixels
    s.fps = fps;
    s.codec = codec;
    s.quality = quality;
    s.audio = audio;
    s.normalize = normalize;
    return s;
}

//==============================================================================
namespace {

const juce::StringArray layoutNames{"notes-and-scopes", "notes", "scopes"};
const juce::StringArray scopesNames{"stacked", "side-by-side"};
const juce::StringArray colourNames{"slate", "classic"};
const juce::StringArray decorationsNames{"auto", "always"};
const juce::StringArray codecNames{"h264", "hevc", "av1"};
const juce::StringArray qualityNames{"high", "very-high", "near-lossless"};
const juce::StringArray audioNames{"aac", "opus", "alac"};
const juce::StringArray zoomLevelNames{"frames", "rows", "beats", "bars"};
const juce::StringArray easeNames{"linear", "in", "out", "in-out"};
const juce::StringArray channelNames{"A", "B", "C"};
const juce::StringArray partNames{"channel", "tone", "noise", "envelope"};

const juce::StringArray
    actionNames{"viz", "layout", "scopes", "colours", "zoom", "scroll", "seek", "follow", "solo", "mute", "command"};
constexpr int commandAction = 10;  // "command": an Event of another action

/** A failure while reading: what and where. */
struct Failure
{
    juce::String message;
};

/** Reads one JSON object, its keys checked against those it takes. */
class Reader
{
public:
    Reader(const juce::var& v, juce::String where) : object(v.getDynamicObject()), place(std::move(where)) {
        if (object == nullptr)
            fail("is not an object, {...}");
    }

    const juce::String& where() const { return place; }

    [[noreturn]] void fail(const juce::String& what) const { throw Failure{place + " " + what}; }

    bool has(const char* key) const { return object->hasProperty(key); }

    /** Fails on a key not in `known`. */
    void allowOnly(const juce::StringArray& known) const {
        for (const auto& p : object->getProperties())
            if (!known.contains(p.name.toString()))
                fail("has \"" + p.name.toString() + "\", which isn't one of: " + known.joinIntoString(", "));
    }

    juce::var get(const char* key) const { return object->getProperty(key); }

    double number(const char* key, double fallback, double min, double max) const {
        if (!has(key))
            return fallback;
        const auto v = get(key);
        if (!(v.isInt() || v.isInt64() || v.isDouble()))
            fail("\"" + juce::String(key) + "\" is not a number");
        const double n = v;
        if (!(n >= min && n <= max))
            fail("\"" + juce::String(key) + "\" is " + juce::String(n) + ", not from " + juce::String(min) + " to "
                 + juce::String(max));
        return n;
    }

    double requiredNumber(const char* key, double min, double max) const {
        if (!has(key))
            fail("has no \"" + juce::String(key) + "\"");
        return number(key, 0.0, min, max);
    }

    int whole(const char* key, int fallback, int min, int max) const {
        const double n = number(key, fallback, min, max);
        if (!juce::exactlyEqual(n, std::floor(n)))
            fail("\"" + juce::String(key) + "\" is not a whole number");
        return (int) n;
    }

    bool boolean(const char* key, bool fallback) const {
        if (!has(key))
            return fallback;
        if (!get(key).isBool())
            fail("\"" + juce::String(key) + "\" is not true or false");
        return get(key);
    }

    juce::String string(const char* key) const {
        if (!get(key).isString())
            fail("\"" + juce::String(key) + "\" is not a string");
        return get(key).toString();
    }

    /** The index of a name in `names`; `fallback` if missing. */
    int choice(const char* key, const juce::StringArray& names, int fallback) const {
        if (!has(key))
            return fallback;
        const auto name = string(key);
        const int i = names.indexOf(name);
        if (i < 0)
            fail("\"" + juce::String(key) + "\" is \"" + name + "\", not one of: " + names.joinIntoString(", "));
        return i;
    }

private:
    juce::DynamicObject* object;
    juce::String place;
};

int requiredChoice(const Reader& r, const char* key, const juce::StringArray& names) {
    if (!r.has(key))
        r.fail("has no \"" + juce::String(key) + "\": one of " + names.joinIntoString(", "));
    return r.choice(key, names, 0);
}

/** A command, as the Player performs it, in the actions of a scenario. */
struct Command
{
    const char* name;
    Commands::MainAppCommands::CommandIDs id;
    std::function<void(Event&)> set;
};

const std::vector<Command>& commands() {
    using C = Commands::MainAppCommands;
    using A = Event::Action;
    auto zoomLevel = [](ZoomViewState::ZoomLevel level) {
        return [level](Event& e) {
            e.action = A::zoom;
            e.zoomTo = Event::ZoomTo::level;
            e.choice = (int) level;
        };
    };
    static const std::vector<Command> list{
        {"viewVizMode",
         C::viewVizMode,
         [](Event& e) {
             e.action = A::viz;
             e.toggle = true;
         }},
        {"viewExitVizMode",
         C::viewExitVizMode,
         [](Event& e) {
             e.action = A::viz;
             e.on = false;
         }},
        {"viewNextVizLayout",
         C::viewNextVizLayout,
         [](Event& e) {
             e.action = A::layout;
             e.choice = Event::next;
         }},
        {"viewSwitchVizScopes",
         C::viewSwitchVizScopes,
         [](Event& e) {
             e.action = A::scopes;
             e.choice = Event::next;
         }},
        {"viewZoomIn",
         C::viewZoomIn,
         [](Event& e) {
             e.action = A::zoom;
             e.zoomTo = Event::ZoomTo::steps;
             e.value = 1.0;
         }},
        {"viewZoomOut",
         C::viewZoomOut,
         [](Event& e) {
             e.action = A::zoom;
             e.zoomTo = Event::ZoomTo::steps;
             e.value = -1.0;
         }},
        {"viewZoomFrames", C::viewZoomFrames, zoomLevel(ZoomViewState::ZoomLevel::frames)},
        {"viewZoomRows", C::viewZoomRows, zoomLevel(ZoomViewState::ZoomLevel::rows)},
        {"viewZoomBeats", C::viewZoomBeats, zoomLevel(ZoomViewState::ZoomLevel::beats)},
        {"viewZoomBars", C::viewZoomBars, zoomLevel(ZoomViewState::ZoomLevel::bars)},
        {"viewZoomToProject",
         C::viewZoomToProject,
         [](Event& e) {
             e.action = A::zoom;
             e.zoomTo = Event::ZoomTo::project;
         }},
        {"transportFollow",
         C::transportFollow,
         [](Event& e) {
             e.action = A::follow;
             e.toggle = true;
         }},
        {"transportToStart",
         C::transportToStart,
         [](Event& e) {
             e.action = A::seek;
             e.value = 0.0;
         }},
    };
    return list;
}

Event readEvent(const Reader& r, const Scenario& s) {
    Event e;
    e.time = r.requiredNumber("time", 0.0, std::nextafter(s.duration, 0.0));
    const int action = requiredChoice(r, "action", actionNames);
    const auto takes = [&](juce::StringArray keys) {
        keys.addArray(juce::StringArray{"time", "action"});
        r.allowOnly(keys);
    };
    const auto readChip = [&] {
        e.chip = r.whole("chip", 1, 1, 64) - 1;
        e.channel = r.choice("channel", channelNames, -1);
        e.on = r.boolean("on", true);
    };

    if (action == commandAction) {
        takes({"name"});
        const auto name = r.has("name") ? r.string("name") : juce::String();
        for (const auto& command : commands()) {
            if (name == command.name || (name.containsOnly("0123456789") && name.getIntValue() == command.id)) {
                command.set(e);
                return e;
            }
        }
        r.fail("\"name\" is \"" + name + "\", not one of: " + commandNames().joinIntoString(", "));
    }

    e.action = (Event::Action) action;
    switch (e.action) {
        case Event::Action::viz:
        case Event::Action::follow:
            takes({"on"});
            if (r.has("on"))
                e.on = r.boolean("on", true);
            else
                e.toggle = true;
            break;
        case Event::Action::layout:
            takes({"layout"});
            e.choice = r.has("layout") && r.get("layout") == juce::var("next")
                           ? Event::next
                           : requiredChoice(r, "layout", layoutNames);
            break;
        case Event::Action::scopes:
            takes({"scopes"});
            e.choice = r.has("scopes") && r.get("scopes") == juce::var("other")
                           ? Event::next
                           : requiredChoice(r, "scopes", scopesNames);
            break;
        case Event::Action::colours:
            takes({"colours"});
            e.choice = requiredChoice(r, "colours", colourNames);
            break;
        case Event::Action::zoom: {
            takes({"level", "project", "seconds", "steps", "duration", "ease"});
            const int targets =
                (int) r.has("level") + (int) r.has("project") + (int) r.has("seconds") + (int) r.has("steps");
            if (targets != 1)
                r.fail("needs one of \"level\", \"project\", \"seconds\" or \"steps\"");
            if (r.has("level")) {
                e.zoomTo = Event::ZoomTo::level;
                e.choice = r.choice("level", zoomLevelNames, 0);
            } else if (r.has("project")) {
                e.zoomTo = Event::ZoomTo::project;
                if (!r.boolean("project", true))
                    r.fail("\"project\" can only be true");
            } else if (r.has("seconds")) {
                e.zoomTo = Event::ZoomTo::seconds;
                e.value = r.number("seconds", 0.0, 0.001, 3600.0);
            } else {
                e.zoomTo = Event::ZoomTo::steps;
                e.value = r.number("steps", 0.0, -16.0, 16.0);
            }
            e.duration = r.number("duration", 0.0, 0.0, 3600.0);
            e.ease = (Ease) r.choice("ease", easeNames, (int) Ease::inOut);
            break;
        }
        case Event::Action::scroll:
            takes({"to", "duration", "ease"});
            e.value = r.requiredNumber("to", 0.0, 1.0e6);
            e.duration = r.number("duration", 0.0, 0.0, 3600.0);
            e.ease = (Ease) r.choice("ease", easeNames, (int) Ease::inOut);
            break;
        case Event::Action::seek:
            takes({"to"});
            e.value = r.requiredNumber("to", 0.0, 1.0e6);
            break;
        case Event::Action::solo:
            takes({"chip", "channel", "on"});
            readChip();
            break;
        case Event::Action::mute:
            takes({"chip", "channel", "part", "on"});
            readChip();
            e.part = (Event::Part) r.choice("part", partNames, (int) Event::Part::channel);
            if (e.part != Event::Part::channel && e.channel < 0)
                r.fail("mutes a \"part\" of a \"channel\", and has none");
            break;
    }
    return e;
}

juce::StringArray readTune(const Reader& r) {
    if (!r.has("tune"))
        r.fail("has no \"tune\": a tune's file, a list of its chip files, or a .uzx project");
    juce::StringArray files;
    if (const auto* list = r.get("tune").getArray()) {
        for (const auto& f : *list)
            if (f.isString() && f.toString().isNotEmpty())
                files.add(f.toString());
            else
                r.fail("\"tune\" lists something other than a file name");
    } else {
        files.add(r.string("tune"));
    }
    if (files.isEmpty() || files[0].isEmpty())
        r.fail("\"tune\" names no file");
    return files;
}

void read(const juce::var& root, Scenario& s) {
    const Reader r(root, "The scenario");
    r.allowOnly(
        {"tune", "window", "fps", "start", "duration", "codec", "quality", "audio", "normalize", "viz", "events"});
    s.tune = readTune(r);

    if (r.has("window")) {
        const Reader w(r.get("window"), "Its \"window\"");
        w.allowOnly({"width", "height", "scale"});
        s.width = w.whole("width", s.width, 160, 7680);
        s.height = w.whole("height", s.height, 90, 4320);
        s.scale = w.number("scale", s.scale, 0.25, 4.0);
        if (s.frameWidth() % 2 != 0 || s.frameHeight() % 2 != 0)
            w.fail("is " + juce::String(s.frameWidth()) + " x " + juce::String(s.frameHeight())
                   + " pixels at its scale: a video's frames need an even width and height");
    }
    s.fps = r.whole("fps", s.fps, 1, 240);
    if (std::find(Video::Settings::frameRates.begin(), Video::Settings::frameRates.end(), s.fps)
        == Video::Settings::frameRates.end())
        r.fail("\"fps\" is " + juce::String(s.fps) + ", not 60, 50, 48, 30, 25 or 24");
    s.start = r.number("start", 0.0, 0.0, 1.0e6);
    s.duration = r.requiredNumber("duration", 1.0 / s.fps, 3600.0);
    s.codec = (Video::Settings::Codec) r.choice("codec", codecNames, (int) s.codec);
    s.quality = (Video::Settings::Quality) r.choice("quality", qualityNames, (int) s.quality);
    s.audio = (Video::Settings::Audio) r.choice("audio", audioNames, (int) s.audio);
    s.normalize = r.boolean("normalize", s.normalize);

    if (r.has("viz")) {
        const Reader v(r.get("viz"), "Its \"viz\"");
        v.allowOnly({"layout", "scopes", "colours", "decorations"});
        s.viz.layout = (VizOptions::Layout) v.choice("layout", layoutNames, (int) s.viz.layout);
        s.viz.scopes = (VizOptions::Scopes) v.choice("scopes", scopesNames, (int) s.viz.scopes);
        s.viz.colours = (VizOptions::Colours) v.choice("colours", colourNames, (int) s.viz.colours);
        s.viz.decorations =
            (VizOptions::Decorations) v.choice("decorations", decorationsNames, (int) s.viz.decorations);
    }

    s.events.clear();
    if (r.has("events")) {
        const auto* list = r.get("events").getArray();
        if (list == nullptr)
            r.fail("\"events\" is not a list, [...]");
        for (int i = 0; i < list->size(); ++i)
            s.events.push_back(readEvent(Reader((*list)[i], "Event " + juce::String(i + 1)), s));
    }
    std::stable_sort(s.events.begin(), s.events.end(), [](const Event& a, const Event& b) { return a.time < b.time; });
}

}  // namespace

juce::Result parse(const juce::String& json, Scenario& result) {
    juce::var root;
    if (const auto parsed = juce::JSON::parse(json, root); parsed.failed())
        return juce::Result::fail("The scenario is not valid JSON: " + parsed.getErrorMessage());
    Scenario s;
    try {
        read(root, s);
    } catch (const Failure& failure) {
        return juce::Result::fail(failure.message + ".");
    }
    result = std::move(s);
    return juce::Result::ok();
}

juce::StringArray commandNames() {
    juce::StringArray names;
    for (const auto& command : commands())
        names.add(command.name);
    return names;
}

}  // namespace MoTool::Scenario
