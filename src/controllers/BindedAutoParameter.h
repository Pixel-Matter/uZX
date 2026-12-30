#pragma once

#include "Parameters.h"

#include <optional>


namespace MoTool {

//==============================================================================
// Type-erased base for automatable parameters with updateFromAttachedParamValue
// To be used within PluginBase::restorePluginStateFromValueTree
class BindedAutoParameterBase : public tracktion::AutomatableParameter {
public:
    using tracktion::AutomatableParameter::AutomatableParameter;

    virtual void updateFromAttachedParamValue() = 0;

    /** Stores a value that was set just now, which otherwise waits for the next message. */
    virtual void flushToStoredValue() = 0;

    /** What the parameter is, from its definition: "Output volume". */
    virtual String getDescription() const = 0;
};

//==============================================================================
// Base for automatable parameters with binding to ParameterValue
template <typename Type>
class BindedAutoParameter : public BindedAutoParameterBase,
                            public AsyncUpdater {
public:
    using BindedAutoParameterBase::BindedAutoParameterBase;
    using TypeTraits = ParameterConversionTraits<Type>;

    BindedAutoParameter(tracktion::AutomatableEditItem& editItem, ParameterValue<Type>& paramValue)
        : BindedAutoParameterBase(paramValue.definition.identifier, paramValue.definition.shortLabel,
                                  editItem, paramValue.definition.getFloatValueRange())
        , definition(paramValue.definition), parameterValue(paramValue)
{
        updateFromAttachedParamValue();

        parameterValue.setLiveReader(&readLiveValue, this);

        valueToStringFunction = [this](float v) {
            return parameterValue.definition.valueToText(TypeTraits::from(v));
        };

        stringToValueFunction = [this](const String& text) {
            auto value = parameterValue.definition.textToValue(text);
            return value.has_value()? TypeTraits::template to<float>(value.value()) : 0.0f;
        };
    }

    ~BindedAutoParameter () override {
        cancelPendingUpdate();
        parameterValue.clearLiveReader();
    }

    String getParameterName() const          override { return definition.identifier; }
    String getParameterShortName (int) const override { return definition.shortLabel; }
    String getDescription() const            override { return definition.description; }
    // suffix or units
    String getLabel()                        override { return definition.units; }

    bool isDiscrete() const override { return definition.isDiscrete(); }

    int getNumberOfStates() const override {
        return definition.numberOfStates();
    }

    float getValueForState(int i) const override {
        return definition.stateToFloat(i);
    }

    int getStateForValue(float value) const override {
        return definition.floatToState(value);
    }

    float snapToState(float val) const override {
        if (isDiscrete())
            return getValueForState(getStateForValue(val));
        else
            return val;
    }

    std::optional<float> getDefaultValue() const override {
        return TypeTraits::template to<float>(definition.defaultValue);
    }

    bool hasLabels() const override {
        if constexpr (Util::EnumChoiceConcept<Type>)
            return true;
        else
            return false;
    }

    StringArray getAllLabels() const override {
        if constexpr (Util::EnumChoiceConcept<Type>)
            return definition.labels;
        else
            return {};
    }

    String getLabelForValue(float val) const override {
        if constexpr (Util::EnumChoiceConcept<Type>) {
            int s = getStateForValue(val);
            if (isPositiveAndBelow(s, getNumberOfStates()))
                return definition.stateToLabel(s);
        }
        return {};
    }

    //--------------------------------------------------------------
    void updateFromAttachedParamValue() override {
        auto stored = parameterValue.template getStoredValueAs<float>();
        setParameter(stored, dontSendNotification);
    }

    void flushToStoredValue() override { handleUpdateNowIfNeeded(); }

    void handleAsyncUpdate() override {
        parameterValue.setStoredValueAs(getCurrentExplicitValue());
    }

    void parameterChanged(float, bool byAutomation) override {
        if (!byAutomation) {
            triggerAsyncUpdate();
        }
    }

private:
    // The stored value also changes by undo, redo and code: the parameter follows it.
    // Automation never writes it (see parameterChanged), so an automated value isn't pinned.
    void valueTreePropertyChanged(ValueTree& v, const Identifier& i) override {
        BindedAutoParameterBase::valueTreePropertyChanged(v, i);
        if (i != definition.propertyID || v != parameterValue.getCachedValue().getValueTree())
            return;

        parameterValue.forceUpdateOfCachedValue();
        const auto stored = parameterValue.template getStoredValueAs<float>();
        if (! exactlyEqual(stored, getCurrentExplicitValue()))
            setParameter(stored, sendNotification);
    }

    static auto readLiveValue(void* context) noexcept -> Type {
        auto* param = static_cast<tracktion::AutomatableParameter*>(context);
        jassert(param != nullptr);
        if (param == nullptr)
            return {};

        return TypeTraits::from(param->getCurrentValue());
    }

    const ParameterDef<Type>& definition;
    ParameterValue<Type>& parameterValue;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BindedAutoParameter)
};

//==============================================================================
// Base for plugins using ParameterValues
class PluginBase : public tracktion::Plugin {
public:
    using tracktion::Plugin::Plugin;

    template <typename Type>
    tracktion::AutomatableParameter* addParam(ParameterValue<Type>& paramValue){
        auto p = new BindedAutoParameter<Type>(*this, paramValue);
        addAutomatableParameter(*p);
        return p;
    }

    //==============================================================================
    void restorePluginStateFromValueTree(const ValueTree&) {
        for (auto p : getAutomatableParameters()) {
            if (auto bindedParam = dynamic_cast<BindedAutoParameterBase*>(p))
                bindedParam->updateFromAttachedParamValue();
            else
                p->updateFromAttachedValue();
        }
    }

    void flushPluginStateToValueTree() override {
        for (auto* p : getAutomatableParameters())
            if (auto* bindedParam = dynamic_cast<BindedAutoParameterBase*>(p))
                bindedParam->flushToStoredValue();
        tracktion::Plugin::flushPluginStateToValueTree();
    }

};

}  // namespace MoTool
