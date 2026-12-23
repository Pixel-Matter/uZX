#include "BatchRender.h"

#include <JuceHeader.h>

namespace MoTool::BatchRender {

class BatchRenderOptionsTest : public juce::UnitTest
{
public:
    BatchRenderOptionsTest() : UnitTest("BatchRenderOptions", "MoTool") {}

    void runTest() override {
        const auto apply = [](std::initializer_list<std::pair<const char*, const char*>> options,
                              Video::Settings& settings,
                              VizOptions& viz) {
            juce::StringPairArray given;
            for (const auto& [name, value] : options)
                given.set(name, value);
            return applyVideoOptions(given, settings, viz);
        };

        beginTest("Each Render Video option sets its setting or Viz option by name");
        {
            Video::Settings s;
            VizOptions v;
            expectEquals(apply({{"--show", "notes"},
                                {"--scopes", "side-by-side"},
                                {"--scopes-size", "40"},
                                {"--colours", "classic"},
                                {"--decorations", "always"},
                                {"--zoom", "rows"},
                                {"--fps", "50"},
                                {"--codec", "av1"},
                                {"--quality", "near-lossless"},
                                {"--audio", "opus"},
                                {"--normalize", "off"}},
                               s,
                               v),
                         juce::String());
            expect(v.layout == VizOptions::Layout::notes && v.scopes == VizOptions::Scopes::sideBySide);
            expect(v.colours == VizOptions::Colours::classic && v.decorations == VizOptions::Decorations::always);
            expectWithinAbsoluteError(s.scopesSize, 40.0f, 1.0e-6f);
            expect(s.zoom == Video::Settings::Zoom::rows);
            expectEquals(s.fps, 50);
            expect(s.codec == Video::Settings::Codec::av1 && s.quality == Video::Settings::Quality::nearLossless);
            expect(s.audio == Video::Settings::Audio::opus && !s.normalize);
        }

        beginTest("The scopes' size takes a decimal, as 3/16 of the frame");
        {
            Video::Settings s;
            VizOptions v;
            expectEquals(apply({{"--scopes-size", "18.75"}}, s, v), juce::String());
            expectWithinAbsoluteError(s.scopesSize, 18.75f, 1.0e-6f);
        }

        beginTest("The output size follows the render size whichever comes first, and a new render size keeps it");
        {
            Video::Settings s;
            VizOptions v;
            expectEquals(apply({{"--output", "4320"}, {"--render", "1440"}}, s, v), juce::String());
            expectEquals(s.renderHeight, 1440);
            expectEquals(s.scale, 3);
            expectEquals(apply({{"--render", "2160"}}, s, v), juce::String());
            expectEquals(s.outputHeight(), 4320);
        }

        beginTest("Tunes with the same name render to files of their own, in the same order on every run");
        {
            const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory);
            const auto a = temp.getChildFile("a"), b = temp.getChildFile("b");
            juce::StringArray taken;
            expectEquals(takeOutputName(a, "song", taken), juce::String("song"));
            expectEquals(takeOutputName(a, "Song", taken), juce::String("Song (2)"), "one file on macOS and Windows");
            expectEquals(takeOutputName(a, "song", taken), juce::String("song (3)"));
            expectEquals(takeOutputName(a, "song v1.2", taken), juce::String("song v1.2"));
            expectEquals(takeOutputName(b, "song", taken), juce::String("song"), "another folder");
        }

        beginTest("A value an option doesn't take names the option and what it takes");
        for (const auto& [name, value] : std::vector<std::pair<const char*, const char*>>{{"--codec", "x264"},
                                                                                         {"--render", "1000"},
                                                                                         {"--output", "1000"},
                                                                                         {"--output", "2160"},
                                                                                         {"--fps", "59"},
                                                                                         {"--scopes-size", "0"},
                                                                                         {"--scopes-size", "half"},
                                                                                         {"--scopes-size", "1.2.3"},
                                                                                         {"--render", "1440.5"}}) {
            Video::Settings s;
            s.renderHeight = 1440;
            VizOptions v;
            const auto error = apply({{name, value}}, s, v);
            expect(error.startsWith(juce::String(name) + " " + value + ": "), error);
        }
    }
};

static BatchRenderOptionsTest batchRenderOptionsTest;

}  // namespace MoTool::BatchRender
