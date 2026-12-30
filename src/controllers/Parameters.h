#pragma once

#include <JuceHeader.h>
#include "../util/enumchoice.h"
#include "../util/convert.h"

#include <array>
#include <memory>
#include <optional>
#include <type_traits>
#include <cmath>
#include <limits>


namespace MoTool {

//==============================================================================
// Parameter storage traits
//==============================================================================
/**
    Converts between the strongly typed values we expose to the UI layer and the
    lightweight types we persist inside state trees or JUCE dynamic values.

    Each specialisation also knows how to map the underlying type to a
    floating-point representation which the automation layer expects.
*/
template <typename T, typename Enable = void>
struct ParameterConversionTraits;

template <typename T>
struct ParameterConversionTraits<T, std::enable_if_t<std::is_floating_point_v<T>>> {
    using LiveType = T;

    template <typename ConvType>
    static constexpr auto to(T value) noexcept -> ConvType { return static_cast<ConvType>(value); }

    template <typename ConvType>
    static constexpr auto from(ConvType value) noexcept -> T { return static_cast<T>(value); }

};

template <typename T>
struct ParameterConversionTraits<T, std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>>> {
    using LiveType = T;

    template <typename ConvType>
    static constexpr auto to(T value) noexcept -> ConvType { return static_cast<ConvType>(value); }

    template <typename ConvType>
    static constexpr auto from(ConvType value) noexcept -> T {
        if constexpr (std::is_same_v<std::remove_cv_t<std::remove_reference_t<ConvType>>, float>)
            return static_cast<T>(roundToInt(value));
        else
            return static_cast<T>(value);
    }

};

template <>
struct ParameterConversionTraits<bool> {
    using LiveType = bool;

    static constexpr auto toInt(bool value) noexcept -> int { return value ? 1 : 0; }
    static constexpr auto fromInt(int value) noexcept -> bool { return value != 0; }

    template <typename ConvType>
    static constexpr auto to(bool value) noexcept -> ConvType { return static_cast<ConvType>(toInt(value)); }

    template <typename ConvType>
    static constexpr auto from(ConvType value) noexcept -> bool {
        if constexpr (std::is_same_v<std::remove_cv_t<std::remove_reference_t<ConvType>>, float>)
            return value >= 0.5f;
        else
            return fromInt(static_cast<int>(value));
    }

};

template <Util::EnumChoiceConcept E>
struct ParameterConversionTraits<E> {
    using LiveType = int;

    static constexpr auto toInt(E value) noexcept -> int {
        using EnumType = typename E::Enum;
        using Underlying = typename E::UnderlyingType;
        return static_cast<int>(static_cast<Underlying>(static_cast<EnumType>(value)));
    }

    static constexpr auto fromInt(int value) noexcept -> E { return E(value); }

    template <typename ConvType>
    static constexpr auto to(E value) noexcept -> ConvType {
        if constexpr (std::is_same_v<std::remove_cv_t<std::remove_reference_t<ConvType>>, String>)
            return String(std::string(value.getLabel()));
        else
            return static_cast<ConvType>(toInt(value));
    }

    template <typename ConvType>
    static constexpr auto from(ConvType value) noexcept -> E {
        if constexpr (std::is_same_v<std::remove_cv_t<std::remove_reference_t<ConvType>>, float>)
            return fromInt(roundToInt(value));
        else if constexpr (std::is_same_v<std::remove_cv_t<std::remove_reference_t<ConvType>>, String>)
            return E(value.toStdString());
        else
            return fromInt(static_cast<int>(value));
    }

};

//==============================================================================
// Parameter definition
//==============================================================================
/**
    Describes a parameter exposed by a controller or plugin, including metadata
    for labelling and converting values to text for the UI.
*/
template <typename Type>
struct ParameterDef {
    String identifier;
    Identifier propertyID;
    String shortLabel;
    String description;
    Type defaultValue;
    NormalisableRange<Type> valueRange;
    String units = {};
    std::function<String(Type)> valueToStringFunction = {};
    std::function<Type(const String&)> stringToValueFunction = {};
    StringArray entries = {};

    /** A whole number's steps are ones where the range has none: without them it would have no states, and every
        value would snap to the lowest. */
    constexpr NormalisableRange<float> getFloatValueRange() const {
        auto interval = static_cast<float>(valueRange.interval);
        if constexpr (std::is_integral_v<Type>)
            interval = jmax(1.0f, interval);
        return {static_cast<float>(valueRange.start),
                static_cast<float>(valueRange.end),
                interval,
                static_cast<float>(valueRange.skew)};
    }

    String toString() const {
        // output definition to string for output/debugging
        String s = identifier + ": " + description + " [" + String(valueRange.start)
                   + " - " + String(valueRange.end) + "]";
        if (units.isNotEmpty())
            s += " " + units;
        s += " (default " + String(defaultValue) + ")";
        return s;
    }

    constexpr inline bool isDiscrete() const noexcept {
        if constexpr (std::is_floating_point_v<Type>)
            return std::abs(valueRange.interval) > std::numeric_limits<Type>::epsilon();
        else
            return true;
    }

    constexpr inline int numberOfStates() const noexcept {
        if (!isDiscrete())
            return 0;

        const auto floatRange = getFloatValueRange();
        if (floatRange.interval <= 0.0f)
            return 0;
        const auto steps = (floatRange.end - floatRange.start) / floatRange.interval;
        return jmax(0, static_cast<int>(std::floor(steps + 0.5f)) + 1);
    }

    /** float to state index for discrete parameters */
    inline int floatToState(float v) const {
        const auto stateCount = numberOfStates();
        if (stateCount <= 0)
            return 0;

        const auto floatRange = getFloatValueRange();
        auto interval = floatRange.interval;
        JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wfloat-equal")
        if (interval == 0.0f)
        JUCE_END_IGNORE_WARNINGS_GCC_LIKE
            interval = 1.0f;
        const auto index = roundToInt((v - floatRange.start) / interval);
        return jlimit(0, stateCount - 1, index);
    }

    inline float stateToFloat(int state) const {
        const auto stateCount = numberOfStates();
        if (stateCount <= 0)
            return ParameterConversionTraits<Type>::template to<float>(valueRange.start);

        state = jlimit(0, stateCount - 1, state);
        const auto typedValue = valueFromState(state);
        return ParameterConversionTraits<Type>::template to<float>(typedValue);
    }

    inline String stateToLabel(int state) const {
        const auto stateCount = numberOfStates();
        if (stateCount <= 0)
            return {};

        state = jlimit(0, stateCount - 1, state);
        const auto typedValue = valueFromState(state);

        if (valueToStringFunction)
            return valueToStringFunction(typedValue);

        return String(typedValue);
    }

    constexpr int decimalPlaces() const noexcept {
        if constexpr (std::is_floating_point_v<Type>)
            return 2;
        else
            return 0;
    }

    String valueToText(Type value) const {
        if (valueToStringFunction)
            return valueToStringFunction(value);

        if constexpr (std::is_same_v<Type, bool>)
            return value ? "On" : "Off";
        if constexpr (Util::EnumChoiceConcept<Type>)
            return String(std::string(value.getLabel()));
        if constexpr (std::is_floating_point_v<Type>)
            return String(value, decimalPlaces());
        return ParameterConversionTraits<Type>::template to<String>(value);
    }

    std::optional<Type> textToValue(const String& text) const {
        if (stringToValueFunction)
            return stringToValueFunction(text);

        if constexpr (std::is_integral_v<Type> && !std::is_same_v<Type, bool>) {
            return static_cast<Type>(text.getIntValue());
        } else if constexpr (std::is_floating_point_v<Type>) {
            return static_cast<Type>(text.getDoubleValue());
        } else {
            return ParameterConversionTraits<Type>::template from<String>(text);
        }
    }

private:
    Type valueFromState(int state) const {
        auto interval = valueRange.interval;

        if constexpr (std::is_floating_point_v<Type>) {
            if (std::abs(interval) <= std::numeric_limits<Type>::epsilon())
                interval = static_cast<Type>(1);
        } else {
            if (interval == static_cast<Type>(0))
                interval = static_cast<Type>(1);
        }

        return static_cast<Type>(valueRange.start + interval * static_cast<Type>(state));
    }
};

template <>
struct ParameterDef<bool> {
    String identifier;
    Identifier propertyID;
    String shortLabel;
    String description;
    bool defaultValue;
    String units = {};

    NormalisableRange<float> getFloatValueRange() const {
        return {0.0f, 1.0f, 1.0f};
    }

    // Keep the existing toString() method
    String toString() const {
        String s = identifier + ": " + description;
        s += " (default " + String(defaultValue ? "true" : "false") + ")";
        return s;
    }

    inline constexpr bool isDiscrete() const noexcept {
        return true;
    }

    inline constexpr int numberOfStates() const noexcept {
        return 2;
    }

    /** float to state index for discrete parameters */
    inline int floatToState(float v) const {
        return v >= 0.5f ? 1 : 0;
    }

    inline float stateToFloat(int state) const {
        const auto bounded = jlimit(0, numberOfStates() - 1, state);
        return bounded != 0 ? 1.0f : 0.0f;
    }

    inline String stateToLabel(int state) const {
        const auto bounded = jlimit(0, numberOfStates() - 1, state);
        return bounded == 0 ? "Off" : "On";
    }

    constexpr int decimalPlaces() const noexcept {
        return 0;
    }

    String valueToText(bool value) const {
        return value ? "On" : "Off";
    }

    std::optional<bool> textToValue(const String& text) const {
        if (text.equalsIgnoreCase("true") || text.equalsIgnoreCase("on") || text == "1")
            return true;
        if (text.equalsIgnoreCase("false") || text.equalsIgnoreCase("off") || text == "0")
            return false;
        return std::nullopt;
    }
};

template <Util::EnumChoiceConcept E>
struct ParameterDef<E> {
    String identifier;
    Identifier propertyID;
    String shortLabel;
    String description;
    E defaultValue;
    StringArray labels = toStringArray(E::getLabels());
    String units = {};

    ParameterDef(
        const String& id,
        const Identifier& propID,
        const String& shortLbl,
        const String& desc,
        const E& deflt
    )
        : identifier(id)
        , propertyID(propID)
        , shortLabel(shortLbl)
        , description(desc)
        , defaultValue(deflt)
    {}

    ParameterDef(
        const String& id,
        const Identifier& propID,
        const String& shortLbl,
        const String& desc,
        const E& deflt,
        const auto& lbls
    )
        : identifier(id)
        , propertyID(propID)
        , shortLabel(shortLbl)
        , description(desc)
        , defaultValue(deflt)
        , labels(toStringArray(lbls))
    {}

    constexpr NormalisableRange<float> getFloatValueRange() const {
        return {0.0f, static_cast<float>(numberOfStates() - 1), 1.0f};
    }

    // Keep the existing toString() method
    String toString() const {
        String s = identifier + ": " + description
          + "Choices: " + labels.joinIntoString(", ")
          + "; Default: " + String(std::string(defaultValue.getLabel())) + ")";
        return s;
    }

    inline constexpr bool isDiscrete() const noexcept {
        return true;
    }

    int constexpr numberOfStates() const noexcept {
        return labels.size();
    }

    /** float to state index for discrete parameters */
    inline int floatToState(float v) const {
        const auto stateCount = numberOfStates();
        return jlimit(0, stateCount - 1, roundToInt(v));
    }

    inline float stateToFloat(int state) const {
        const auto bounded = jlimit(0, numberOfStates() - 1, state);
        auto value = ParameterConversionTraits<E>::fromInt(bounded);
        return ParameterConversionTraits<E>::template to<float>(value);
    }

    inline String stateToLabel(int state) const {
        const auto bounded = jlimit(0, numberOfStates() - 1, state);
        auto value = ParameterConversionTraits<E>::fromInt(bounded);
        return valueToText(value);
    }

    constexpr int decimalPlaces() const noexcept {
        return 0;
    }

    inline String valueToText(E value) const {
        int idx = ParameterConversionTraits<E>::toInt(value);
        jassert(idx >= 0 && idx < labels.size());
        if (idx >= 0 && idx < labels.size())
            return labels[idx];
        else
            return ParameterConversionTraits<E>::template to<String>(value);
    }

    inline std::optional<E> textToValue(const String& text) const {
        for (int i = 0; i < labels.size(); ++i) {
            if (labels[i].equalsIgnoreCase(text))
                return ParameterConversionTraits<E>::fromInt(i);
        }
        return {};
    }
};

//==============================================================================
template <typename T>
concept ParameterValueConcept = requires(T& t) {
    typename T::Type;
    typename ParameterConversionTraits<typename T::Type>;
    { t.getStoredValue() } -> std::same_as<typename T::Type>;
    { t.setStoredValue(std::declval<typename T::Type>()) } -> std::same_as<void>;
    { t.getPropertyAsValue() } -> std::same_as<Value>;
};

//==============================================================================
// Value with definition, CachedValue and LiveAccessor
//==============================================================================
/**
    Wraps a parameter definition with accessors to the underlying storage and
    optional runtime readers.

    The stored value typically mirrors a `ValueTree` property while the
    live accessor can be hooked up to engine state that updates in real time.
*/
template <typename T>
struct ParameterValue {
    using Type = T;
    using TypeTraits = ParameterConversionTraits<Type>;

    /**
        Lightweight functor used by UI controls to query the most up-to-date
        runtime value without touching the persistent store.
    */
    struct LiveAccessor {
        using Reader = Type(*)(void*);

        LiveAccessor(Reader r, void* ctx) noexcept
            : reader(r)
            , context(ctx)
        {}

        auto get() const -> Type {
            jassert(reader != nullptr);
            return reader(context);
        }

        auto getContext() const noexcept -> void* {
            return context;
        }

    private:
        Reader reader { nullptr };
        void* context { nullptr };
    };

    explicit ParameterValue(const ParameterDef<Type>& def)
        : definition(def)
    {
    }

    ParameterValue(ParameterValue&&) = default;

    ParameterValue(const ParameterDef<Type>& def, ValueTree& state, UndoManager* undoMgr = nullptr)
        : definition(def)
        , cachedValue(state, def.identifier, undoMgr, def.defaultValue)
    {}

    inline void referTo(ValueTree& v, UndoManager* um) {
        cachedValue.referTo(v, definition.propertyID, um, definition.defaultValue);

        if (cachedValue.isUsingDefault()) {
            // ensure the default value is written to the state tree
            cachedValue = definition.defaultValue;
        }
        rawValue = cachedValue.getPropertyAsValue();
    }

    void addListener(Value::Listener* listener) {
        rawValue.addListener(listener);
    }

    void removeListener(Value::Listener* listener) {
        rawValue.removeListener(listener);
    }

    Type getStoredValue() const {
        return cachedValue.get();
    }

    template <typename U>
    U getStoredValueAs() const {
        using Traits = ParameterConversionTraits<Type>;
        return Traits::template to<U>(getStoredValue());
    }

    Type getLiveValue() const {
        if (liveAccessor != nullptr)
            return liveAccessor->get();
        else
            return getStoredValue();
    }

    template <typename U>
    U getLiveValueAs() const {
        using Traits = ParameterConversionTraits<Type>;
        return Traits::template to<U>(getLiveValue());
    }

    void* getLiveContext() const noexcept {
        if (liveAccessor != nullptr)
            return liveAccessor->getContext();
        else
            return nullptr;
    }

    bool hasLiveReader() const noexcept {
        return liveAccessor != nullptr;
    }

    void setStoredValue(Type newValue) {
        cachedValue = newValue;
    }

    void setStoredValueAs(auto newValue) {
        using Traits = ParameterConversionTraits<Type>;
        cachedValue = Traits::from(newValue);
    }

    Value getPropertyAsValue() {
        return rawValue;
    }

    void setLiveReader(typename LiveAccessor::Reader reader, void* context) noexcept {
        liveAccessor = std::make_unique<LiveAccessor>(reader, context);
    }

    void clearLiveReader() noexcept {
        liveAccessor.reset();
    }

    const ParameterDef<Type> definition;

    CachedValue<Type>& getCachedValue() noexcept {
        return cachedValue;
    }

    inline void forceUpdateOfCachedValue() {
        cachedValue.forceUpdateOfCachedValue();
    }

private:
    CachedValue<Type> cachedValue;
    Value rawValue;
    std::unique_ptr<LiveAccessor> liveAccessor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ParameterValue)
};

//==============================================================================
// CRTP base class for parameter structs in plugins
template <typename Derived>
class ParamsBase {
public:
    void referTo(ValueTree& v, UndoManager* um) {
        static_assert(std::is_base_of<ParamsBase, Derived>::value, "Derived must inherit from ParamsBase");
        static_cast<Derived*>(this)->visit([&v, um] (auto& value) {
            value.referTo(v, um);
        });
    }

    void addListener(Value::Listener* listener) {
        static_assert(std::is_base_of<ParamsBase, Derived>::value, "Derived must inherit from ParamsBase");
        static_cast<Derived*>(this)->visit([&listener] (auto& value) {
            value.addListener(listener);
        });
    }

    void removeListener(Value::Listener* listener) {
        static_assert(std::is_base_of<ParamsBase, Derived>::value, "Derived must inherit from ParamsBase");
        static_cast<Derived*>(this)->visit([&listener] (auto& value) {
            value.removeListener(listener);
        });
    }

    void restoreStateFromValueTree(const ValueTree& v) {
        static_cast<Derived*>(this)->visit([&v] (auto& prop) {
            // As the CachedValue reads it itself. A cast from var, as in tracktion::copyPropertiesToCachedValues,
            // takes a choice for a number, but it is stored as its name.
            auto& cached = prop.getCachedValue();
            if (auto p = v.getPropertyPointer(cached.getPropertyID()))
                cached = VariantConverter<std::decay_t<decltype(cached.get())>>::fromVar(*p);
            else
                cached.resetToDefault();
        });
    }

    // Derived classes must implement
    /**

    template<typename Visitor>
    void visit(Visitor&& visitor) {
        visitor(someParam);
        visitor(anotherParam);
    }

    ParameterValue<float> someParam;
    ParameterValue<float> anotherParam;
    */
};


}  // namespace MoTool
