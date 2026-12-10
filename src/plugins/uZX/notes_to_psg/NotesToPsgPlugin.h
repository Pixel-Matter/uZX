#pragma once

#include <JuceHeader.h>
#include <memory>

#include "NotesToPsgMapper.h"

#include "../midi_effects/MidiEffect.h"
#include "../../../models/tuning/TuningSystemBase.h"
#include "../../../controllers/Parameters.h"

namespace te = tracktion;

namespace MoTool::uZX {

namespace IDs {
    #define DECLARE_ID(name)  inline const juce::Identifier name(#name);
    DECLARE_ID(midiBase)
    DECLARE_ID(midiChans)
    DECLARE_ID(tuningTable)
    DECLARE_ID(useProjectTuning)
    DECLARE_ID(chipClock)
    DECLARE_ID(scaleType)
    #undef DECLARE_ID
}


class NotesToPsgPlugin : public MidiFxPluginBase<NotesToPsgMapper>
                       , public ChangeBroadcaster
{
public:
    using Ptr = ReferenceCountedObjectPtr<NotesToPsgPlugin>;
    NotesToPsgPlugin(te::PluginCreationInfo);
    ~NotesToPsgPlugin() override;

    //==============================================================================
    static const char* getPluginName() { return "μZX MIDI to PSG"; }
    static const char* xmlTypeName;

    String getVendor() override { return "PixelMatter"; }
    String getName() const override { return String::fromUTF8(getPluginName()); }
    String getPluginType() override { return xmlTypeName; }
    String getShortName(int) override { return "MIDI-PSG"; }
    String getSelectableDescription() override { return "Converts MIDI notes to PSG MIDI CC messages"; }

    void initialise(const te::PluginInitialisationInfo&) override;
    void deinitialise() override;
    void midiPanic() override;
    void reset() override;

    //==============================================================================
    void restorePluginStateFromValueTree(const ValueTree&) override;
    std::unique_ptr<te::Plugin::EditorComponent> createEditor() override;

    class StaticParams : public ParamsBase<StaticParams> {
    public:
        using ParamsBase<StaticParams>::ParamsBase;
        using TunType = BuiltinTuningType;

        ParameterValue<int>     baseMidiChannel {{"midiBase",    IDs::midiBase,    "MIDI",          "PSG output channels",
                                                  1, {1, 16 - 3, 1}}};
        ParameterValue<bool>    useProjectTuning {{"useProjectTuning", IDs::useProjectTuning, "Project tuning",
                                                   "Play in the project's tuning and key, not the preset below", true}};
        ParameterValue<TunType> tuningTable     {{"tuningTable", IDs::tuningTable, "Tuning preset", "Selected tuning table",
                                                  TunType::EqualTemperament, TunType::getLabels()}};
        // ParameterValue<Scale::ScaleType> scaleType {{"scaleType", IDs::scaleType, "Scale", "Selected scale type",
        //                                              Scale::ScaleType::IonianOrMajor, Scale::ScaleType::getLongLabels()}};
        // ParameterValue<double>  chipClock       {{"clock",       IDs::chipClock,   "Clock",         "Clock frequncy",
        //                                           1.7734, {0.894887, 2.0, 0.01}, "MHz"}};

        template<typename Visitor>
        void visit(Visitor&& visitor) {
            visitor(baseMidiChannel);
            visitor(useProjectTuning);
            visitor(tuningTable);
            // visitor(scaleType);
            // visitor(chipClock);
        }
    };

    /** Makes every MIDI to PSG in an edit play its own preset. For an edit saved before the plugin could
        follow the project tuning, where the preset is what it played. */
    static void keepPresetTunings(const ValueTree& editState);

    // specific for MidiToPsg methods
    /** The tuning the notes play in: the project's at the chip's clock while useProjectTuning is on, else
        the preset; or whatever setTuningSystem gave last. */
    TuningSystem& getTuningSystem() const;
    /** The clock of the chip the notes play on: the first AY chip after this plugin, or the AY's
        default without one. The chip owns it; this plugin follows it and never sets it. The same
        chip's stereo layout says which chip channel a panned note takes. */
    double getChipClock() const { return chipClock_; }
    void setTuningSystem(std::shared_ptr<TuningSystem> tuningSystem);

    /** Gives the PSG the plugin writes to a recorder as well; see NotesToPsgMapper::setRecorder. */
    void setRecorder(PsgRecorder* recorder) { midiEffect.setRecorder(recorder); }

    // Scale::ScaleType getScaleType() const;
    // void setScaleType(Scale::ScaleType scaleType);

    StaticParams staticParams;

private:
    //==============================================================================
    NotesToPsgMapper transformer;

    /** Listens to the list this plugin is in for a chip added, removed, moved or set differently. */
    class ChipWatcher : public ValueTree::Listener {
    public:
        explicit ChipWatcher(NotesToPsgPlugin& p) : plugin(p) {}
        ~ChipWatcher() override { list.removeListener(this); }
        void watch(ValueTree);

    private:
        NotesToPsgPlugin& plugin;
        ValueTree list;

        void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
        void valueTreeChildAdded(ValueTree& parent, ValueTree&) override;
        void valueTreeChildRemoved(ValueTree& parent, ValueTree&, int) override;
        void valueTreeChildOrderChanged(ValueTree& parent, int, int) override;
    };

    /** Listens to the edit for a change of the project tuning, undo and redo included. */
    class ProjectTuningWatcher : public ValueTree::Listener {
    public:
        explicit ProjectTuningWatcher(NotesToPsgPlugin& p) : plugin(p), editState(p.edit.state) {
            editState.addListener(this);
        }
        ~ProjectTuningWatcher() override { editState.removeListener(this); }

    private:
        NotesToPsgPlugin& plugin;
        ValueTree editState;

        void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
    };

    double chipClock_;
    ChipWatcher chipWatcher {*this};
    ProjectTuningWatcher projectTuningWatcher {*this};

    void followChip();
    void valueTreeParentChanged(ValueTree&) override;
    void valueTreeChanged() override;
    void valueTreePropertyChanged(ValueTree& v, const Identifier& id) override;
    void recreateTuningSystem();
    void updateParams();
    void processMidiMessageWithSource(const te::MidiMessageWithSource& msg);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NotesToPsgPlugin)
};

} // namespace MoTool::uZX