#include "ProjectTuning.h"

#include "../Ids.h"

#include <cmath>

namespace MoTool {

void ProjectTuning::pickTable(BuiltinTuningType newTable) {
    TuningOptions options {.builtinTable = newTable};
    makeBuiltinTuning(options);  // fills in the A4
    table = newTable;
    a4Frequency = options.a4Frequency;
}

std::unique_ptr<TuningSystem> ProjectTuning::makeTuningSystem(double chipClock) const {
    TuningOptions options {.builtinTable = table};
    auto tuning = makeBuiltinTuning(options);  // fills in the system the table is made of
    if (usesA4()) {
        tuning->setClockFrequency(chipClock);
        tuning->setReferenceTuning(
            makeReferenceTuningSystem(options.tuningSystemType, tonic, scale, a4Frequency));
    }
    return tuning;
}

PeriodGrid ProjectTuning::makePeriodGrid(double chipClock) const {
    return usesA4() ? MoTool::makePeriodGrid(*makeTuningSystem(chipClock)) : getBuiltinPeriodGrid(table);
}

namespace Helpers {

ProjectTuning getProjectTuning(tracktion::Edit& edit) {
    const auto& state = edit.state;
    ProjectTuning tuning;

    if (const auto table = juce::VariantConverter<BuiltinTuningType>::fromVar(state[IDs::projectTuningTable]);
        state.hasProperty(IDs::projectTuningTable) && table.isValid())
        tuning.table = table;

    if (const double a4 = state.getProperty(IDs::projectTuningA4, tuning.a4Frequency);
        std::isfinite(a4) && a4 >= minTuningA4 && a4 <= maxTuningA4)
        tuning.a4Frequency = a4;

    if (const int tonic = state.getProperty(IDs::projectKeyTonic, -1); tonic >= 0 && tonic < 12) {
        tuning.tonic = Scale::Tonic(tonic);
        tuning.scale = readKeyScale(state, IDs::projectKeyScale, IDs::projectKeyMinor);
    }
    return tuning;
}

void setProjectTuning(tracktion::Edit& edit, const ProjectTuning& tuning) {
    auto* um = &edit.getUndoManager();
    auto& state = edit.state;
    state.setProperty(IDs::projectTuningTable, juce::VariantConverter<BuiltinTuningType>::toVar(tuning.table), um);
    state.setProperty(IDs::projectTuningA4, tuning.a4Frequency, um);
    state.setProperty(IDs::projectKeyTonic, static_cast<int>(tuning.tonic.asUnderlying()), um);
    writeKeyScale(state, IDs::projectKeyScale, IDs::projectKeyMinor, tuning.scale, um);
}

bool isProjectTuningProperty(const juce::Identifier& property) {
    return property == IDs::projectTuningTable || property == IDs::projectTuningA4
        || property == IDs::projectKeyTonic || property == IDs::projectKeyScale || property == IDs::projectKeyMinor;
}

}  // namespace Helpers

}  // namespace MoTool
