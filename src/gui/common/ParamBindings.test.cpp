#include <JuceHeader.h>
#include <memory>

#include "../../controllers/BindedAutoParameter.h"
#include "../../plugins/uZX/aychip/aychip.h"
#include "../../util/TestHelpers.h"
#include "../timeline/ComponentTestHelpers.h"
#include "ParamBindings.h"
#include "ToggleButton.h"


namespace MoTool::Tests {

using namespace MoTool;
using namespace tracktion::literals;
using namespace std::literals;
namespace te = tracktion;

//==============================================================================
class WidgetBindingTests  : public UnitTest {
    class TestPlugin : public PluginBase {
    public:
        using PluginBase::PluginBase;

        String getName() const override { return "TestPlugin"; }
        String getSelectableDescription() override { return "Test Plugin for unit tests"; }
        String getPluginType() override { return "TestPlugin"; }
        BusLayout getBusses() const override { return {}; }
        void initialise(const te::PluginInitialisationInfo&) override {}
        void deinitialise() override {}
        void applyToBuffer(const te::PluginRenderContext&) noexcept override {}

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TestPlugin)
    };

    class TestBindedPlugin : public TestPlugin {
    public:
        TestBindedPlugin(ParameterValue<float>& value, te::PluginCreationInfo info)
            : TestPlugin(info)
            , parameterValue(value)
        {
            addParam(parameterValue);
        }

    private:
        ParameterValue<float>& parameterValue;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TestBindedPlugin)
    };

public:
    WidgetBindingTests() : UnitTest("WidgetBindingTests", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);

        beginTest("WidgetParamBinding from stored value");
        {
            ValueTree state {te::IDs::PLUGIN};

            ParameterValue<float> value {{"testParam", "testParam", "Test Param", "A parameter for testing", 0.5f, {0.f, 1.0f}}};
            value.referTo(state, nullptr);

            Slider slider;
            SliderParamEndpointBinding binding(slider, value);

            value.setStoredValue(0.8f);

            // Stored value listeners fire asynchronously on the message thread.
            TestHelpers::flushMessageQueue();

            expectWithinAbsoluteError(slider.getValue(), 0.8, 1e-6,
                                      "Slider updated from ParameterValue");
            expectWithinAbsoluteError(static_cast<double>(value.getStoredValue()), 0.8, 1e-6,
                                      "ParameterValue holds updated value");
        }

        beginTest("WidgetParamBinding from slider");
        {
            ValueTree state {te::IDs::PLUGIN};

            ParameterValue<float> value{
                {"testParam", "testParam", "Test Param", "A parameter for testing", 0.5f, {0.f, 1.0f}}};
            value.referTo(state, nullptr);

            Slider slider;
            SliderParamEndpointBinding binding(slider, value);

            slider.setValue(0.3, sendNotificationSync);

            expectWithinAbsoluteError((double) value.getStoredValue(), 0.3, 1e-6,
                                      "ParameterValue updated from slider");
            expectEquals(slider.getTitle(), String("Test Param"), "a screen reader names the slider");
            expectEquals(slider.getTooltip(), String("A parameter for testing"));

            expect(slider.isDoubleClickReturnEnabled(), "a double-click returns the slider to the default");
            expectWithinAbsoluteError(slider.getDoubleClickReturnValue(), 0.5, 1e-6);
        }

        beginTest("ParameterValue<ChipType> interaction");
        {
            ValueTree state {te::IDs::PLUGIN};

            ParameterValue<ChipType> value {{"chip", "chip", "Chip", "Chip type", ChipType::AY}};
            value.referTo(state, nullptr);

            expectEquals(value.getStoredValue(), ChipType(ChipType::AY), "Initial value from ParameterValue");

            TextButton button;
            ButtonParamEndpointBinding binding(button, value);

            expectEquals(button.getButtonText(), String("AY"), "Initial button text");

            value.setStoredValue(ChipType::YM);

            // Stored value listeners fire asynchronously on the message thread.
            TestHelpers::flushMessageQueue();

            expectEquals(button.getButtonText(), String("YM"), "Button text updated from ParameterValue");

            button.triggerClick();
            TestHelpers::flushMessageQueue();

            expectEquals(value.getStoredValue(), ChipType(ChipType::AY),
                         "ParameterValue updated from button click");
        }

        beginTest("WidgetAutoBinding from slider");
        {
            ValueTree pluginState {te::IDs::PLUGIN};
            pluginState.setProperty(te::IDs::type, "TestPlugin", nullptr);
            TestPlugin plugin({*edit, pluginState, true});

            auto param = te::AutomatableParameter::Ptr(
                new te::AutomatableParameter("volume", "Volume", plugin, {0.f, 1.0f}));

            Slider slider;
            SliderParamEndpointBinding binding(slider, param);

            param->setParameter(0.3f, sendNotification);

            expectWithinAbsoluteError(static_cast<double>(slider.getValue()), 0.3, 1e-6,
                                      "Slider updated from AutomatableParameter");

            slider.setValue(0.8, sendNotificationSync);

            expectWithinAbsoluteError(static_cast<double>(param->getCurrentValue()), 0.8, 1e-6,
                                      "AutomatableParameter updated from slider sync");

            // should wait to async backsync to slider
            TestHelpers::flushMessageQueue();

            slider.setValue(0.5, sendNotificationAsync);
            expectWithinAbsoluteError(static_cast<double>(param->getCurrentValue()), 0.8, 1e-6,
                                      "AutomatableParameter should stay the same after async slider set");

            TestHelpers::flushMessageQueue();

            expectWithinAbsoluteError(static_cast<double>(param->getCurrentValue()), 0.5, 1e-6,
                                      "AutomatableParameter should stay the same after async slider set");

        }
        beginTest("WidgetAutoBinding from button");
        {
            ValueTree pluginState {te::IDs::PLUGIN};
            pluginState.setProperty(te::IDs::type, "TestPlugin", nullptr);
            TestPlugin plugin({*edit, pluginState, true});

            auto param = te::AutomatableParameter::Ptr(
                new te::DiscreteLabelledParameter("mode", "Mode", plugin,
                                                  {0.0f, 2.0f}, 3, {"One", "Two", "Three"}));

            TextButton button;
            ButtonParamEndpointBinding binding(button, param);

            expect(param->isDiscrete(), "Parameter is discrete");
            expectEquals(param->getNumberOfStates(), 3, "Parameter has 3 states");
            expectEquals(param->getValueForState(0), 0.f, "Value to state 0");
            expectEquals(param->getValueForState(1), 1.f, "Value to state 1");
            expectEquals(param->getValueForState(2), 2.f, "Value to state 2");

            expectEquals(param->getStateForValue(1.f), 1, "State for value 1");
            expectEquals(param->snapToState(1.1f), 1.f, "To state 1");

            expectEquals(button.getButtonText(), String("One"), "Button initial updated from AutomatableParameter");

            param->setParameter(2.f, sendNotification);

            expectEquals(button.getButtonText(), String("Three"), "Button updated from AutomatableParameter");

            button.triggerClick();
            TestHelpers::flushMessageQueue();

            expectEquals(param->getCurrentValue(), 0.f, "AutomatableParameter updated from button click");
            expectEquals(button.getButtonText(), String("One"), "Button updated from AutomatableParameter");
        }

        beginTest("Slider binding with BindedAutoParameter from ParameterValue");
        {
            ValueTree pluginState {te::IDs::PLUGIN};
            pluginState.setProperty(te::IDs::type, "TestBindedPlugin", nullptr);

            ParameterDef<float> def {
                "bindedParam",
                "bindedParam",
                "Binded",
                "Binded parameter",
                0.5f,
                {0.0f, 1.0f}
            };

            ParameterValue<float> value { def };
            value.referTo(pluginState, nullptr);

            TestBindedPlugin plugin(value, {*edit, pluginState, true});

            auto liveParam = detail::resolveParamFromValue(value);
            expect(liveParam != nullptr, "Live automatable parameter is attached");

            Slider slider;
            SliderParamEndpointBinding binding(slider, value);

            expectWithinAbsoluteError(slider.getValue(), 0.5, 1e-6,
                                      "Slider initialised from binded parameter");

            liveParam->setParameter(0.8f, sendNotification);
            TestHelpers::flushMessageQueue();
            expectWithinAbsoluteError(slider.getValue(), 0.8, 1e-6,
                                      "Slider reflects automatable parameter updates");

            slider.setValue(0.2, sendNotificationSync);
            expectWithinAbsoluteError(static_cast<double>(liveParam->getCurrentValue()), 0.2, 1e-6,
                                      "Live param value updated from slider through binded parameter");

            TestHelpers::flushMessageQueue();
            expectWithinAbsoluteError(static_cast<double>(value.getStoredValue()), 0.2, 1e-6,
                                      "ParameterValue updated from slider through binded parameter");

            value.setStoredValue(0.65f);
            TestHelpers::flushMessageQueue();
            expectWithinAbsoluteError(static_cast<double>(liveParam->getCurrentValue()), 0.65, 1e-6,
                                      "Live param value follows a ParameterValue state change, as from undo");
            expectWithinAbsoluteError(slider.getValue(), 0.65, 1e-6,
                                      "Slider refreshed after ParameterValue state change");

            plugin.restorePluginStateFromValueTree(pluginState);
            TestHelpers::flushMessageQueue();
            expectWithinAbsoluteError(slider.getValue(), 0.65, 1e-6,
                                      "Slider refreshed after restoring ParameterValue state");

        }

        beginTest("ToggleButton - button click toggles parameter");
        {
            ValueTree state {te::IDs::PLUGIN};
            ParameterValue<bool> value{{"toggle", "toggle", "T", "Toggle test", false}};
            value.referTo(state, nullptr);

            TextButton button;
            ToggleParamEndpointBinding binding(button, value);

            // Initial state
            expect(!button.getToggleState(), "Button initially off");
            expect(!value.getStoredValue(), "Parameter initially false");

            // Click button
            button.triggerClick();
            TestHelpers::flushMessageQueue();

            // Should toggle parameter
            expect(value.getStoredValue(), "Parameter true after click");
            expect(button.getToggleState(), "Button on after click");

            // Click again
            button.triggerClick();
            TestHelpers::flushMessageQueue();

            // Should toggle back
            expect(!value.getStoredValue(), "Parameter false after second click");
            expect(!button.getToggleState(), "Button off after second click");
        }

        beginTest("ToggleButton - a right click opens its menu and switches nothing");
        {
            ValueTree state {"PLUGIN"};
            ParameterValue<bool> value {{"testParam", "testParam", "On", "A switch", false}};
            value.referTo(state, nullptr);
            MoTool::ToggleButton button(value);
            button.setSize(40, 20);
            button.setVisible(true);
            const Mouse mouse {button};
            mouse.click({20.0f, 10.0f}, ModifierKeys::rightButtonModifier);
            expect(! value.getStoredValue());
            mouse.click({20.0f, 10.0f});
            expect(value.getStoredValue(), "a left one does");
        }

        beginTest("ToggleButton - parameter change updates button");
        {
            ValueTree state {te::IDs::PLUGIN};
            ParameterValue<bool> value{{"toggle", "toggle", "T", "Toggle test", false}};
            value.referTo(state, nullptr);

            TextButton button;
            ToggleParamEndpointBinding binding(button, value);

            // Initial state
            expect(!button.getToggleState(), "Button initially off");

            // Change parameter
            value.setStoredValue(true);
            TestHelpers::flushMessageQueue();

            // Button should update
            expect(button.getToggleState(), "Button on after parameter changed to true");

            // Change back
            value.setStoredValue(false);
            TestHelpers::flushMessageQueue();

            // Button should update
            expect(!button.getToggleState(), "Button off after parameter changed to false");
        }

        beginTest("ToggleButton - displays shortLabel");
        {
            ValueTree state {te::IDs::PLUGIN};
            ParameterValue<bool> value{{"toggle", "toggle", "TestBtn", "Toggle test", false}};
            value.referTo(state, nullptr);

            TextButton button;
            ToggleParamEndpointBinding binding(button, value);

            expectEquals(button.getButtonText(), String("TestBtn"), "Button displays shortLabel");
        }

        beginTest("In a window, a slider's value bubble is the window's and stays inside it");
        {
            ValueTree state {te::IDs::PLUGIN};
            ParameterValue<float> value {{"testParam", "testParam", "Test Param", "A parameter for testing", 0.5f, {0.f, 1.0f}}};
            value.referTo(state, nullptr);

            Slider slider {Slider::RotaryVerticalDrag, Slider::NoTextBox};
            SliderParamEndpointBinding binding(slider, value);

            Component content;
            content.setSize(600, 200);
            DocumentWindow window("test", Colours::black, 0, false);
            window.setContentNonOwned(&content, true);
            content.addAndMakeVisible(slider);
            slider.setBounds(content.getWidth() - 44, 4, 40, 40);  // at the right edge, as the master volume knob

            const auto& mouse = Desktop::getInstance().getMainMouseSource();
            const auto press = [&](bool down) {
                const MouseEvent event(mouse, {20.0f, 20.0f}, {}, MouseInputSource::defaultPressure,
                                       MouseInputSource::defaultOrientation, MouseInputSource::defaultRotation,
                                       MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY,
                                       &slider, &slider, Time::getCurrentTime(), {20.0f, 20.0f},
                                       Time::getCurrentTime(), 1, false);
                down ? slider.mouseDown(event) : slider.mouseUp(event);
            };
            press(true);  // a drag shows the bubble, as a hover does
            Component* bubble = nullptr;
            for (auto* child : content.getChildren())
                if (dynamic_cast<BubbleComponent*>(child) != nullptr)
                    bubble = child;
            expect(bubble != nullptr, "the bubble is the window content's child");
            if (bubble != nullptr)  // beside the knob, on the side with room; its shadow's margin may pass the top
                expect(bubble->getX() >= 0 && bubble->getRight() <= slider.getX() + slider.getWidth() / 2,
                       "to the knob's left, inside the window: " + bubble->getBounds().toString());
            press(false);
        }

        beginTest("A slider's value bubble and its tooltip do not meet, wherever in the window the slider is");
        {
            ValueTree state {te::IDs::PLUGIN};
            ParameterValue<float> value {{"testParam", "testParam", "Test Param", "A parameter for testing", 0.5f, {0.f, 1.0f}}};
            value.referTo(state, nullptr);

            MoLookAndFeel lf;
            Slider slider {Slider::RotaryVerticalDrag, Slider::NoTextBox};
            slider.setLookAndFeel(&lf);
            SliderParamEndpointBinding binding(slider, value);

            Component content;
            DocumentWindow window("test", Colours::black, 0, false);
            window.setContentNonOwned(&content, false);
            content.addAndMakeVisible(slider);

            // As wide as high, a wide window and a tall one, which used to have the bubble above or below; and a bar
            for (const auto& [area, size] : {std::pair<Point<int>, Point<int>> {{600, 600}, {30, 30}},
                                             {{1200, 500}, {30, 30}}, {{300, 900}, {30, 30}}, {{600, 600}, {95, 20}}}) {
                content.setSize(area.x, area.y);
                for (float x : {0.1f, 0.45f, 0.7f, 0.95f}) {
                    for (float y : {0.1f, 0.45f, 0.55f, 0.95f}) {
                        slider.setBounds(Rectangle<int>(size.x, size.y).withCentre(
                            {roundToInt(x * (float) area.x), roundToInt(y * (float) area.y)}));
                        const MouseEvent event(Desktop::getInstance().getMainMouseSource(), {5.0f, 5.0f}, {},
                                               MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation,
                                               MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX,
                                               MouseInputSource::defaultTiltY, &slider, &slider, Time::getCurrentTime(),
                                               {5.0f, 5.0f}, Time::getCurrentTime(), 1, false);
                        slider.mouseDown(event);  // a drag shows the bubble, as a hover does
                        auto* bubble = slider.getCurrentPopupDisplay();
                        expect(bubble != nullptr);
                        if (bubble != nullptr) {
                            const auto drawn = bubble->getBounds().reduced(15);  // the rest is its shadow's
                            for (const auto mouse : {slider.getPosition(), slider.getBounds().getBottomRight()}) {
                                const auto tooltip = MoLookAndFeel::placeHover(
                                    100, 40, mouse, content.getLocalBounds(), slider.getBounds().getVerticalRange());
                                expect(!tooltip.intersects(drawn) && !tooltip.intersects(slider.getBounds()),
                                       "tooltip " + tooltip.toString() + ", bubble " + drawn.toString() + ", slider "
                                           + slider.getBounds().toString());
                            }
                        }
                        slider.mouseUp(event);
                    }
                }
            }
            slider.setLookAndFeel(nullptr);
        }

        beginTest("Slider outlives its binding");
        {
            ValueTree state {te::IDs::PLUGIN};
            ParameterValue<float> value {{"testParam", "testParam", "Test Param", "A parameter for testing", 0.5f, {0.f, 1.0f}}};
            value.referTo(state, nullptr);

            Slider slider;
            {
                SliderParamEndpointBinding binding(slider, value);
                expect(slider.onValueChange != nullptr && slider.onDragStart != nullptr && slider.onDragEnd != nullptr,
                       "Binding installs value and drag callbacks");
                expect(slider.textFromValueFunction != nullptr && slider.valueFromTextFunction != nullptr,
                       "Binding installs text conversion callbacks");
            }

            expect(slider.onValueChange == nullptr, "Value callback removed");
            expect(slider.onDragStart == nullptr, "Drag start callback removed");
            expect(slider.onDragEnd == nullptr, "Drag end callback removed");
            expect(slider.textFromValueFunction == nullptr, "Text formatting callback removed");
            expect(slider.valueFromTextFunction == nullptr, "Text parsing callback removed");

            slider.setValue(0.3, sendNotificationSync);
            expectWithinAbsoluteError(slider.getValueFromText(slider.getTextFromValue(0.25)), 0.25, 1e-6,
                                      "Slider converts text without its binding");
            expectWithinAbsoluteError(static_cast<double>(value.getStoredValue()), 0.5, 1e-6,
                                      "Parameter unchanged by an unbound slider");
        }

        beginTest("ComboBox and buttons outlive their bindings");
        {
            ValueTree state {te::IDs::PLUGIN};
            ParameterValue<ChipType> chip {{"chip", "chip", "Chip", "Chip type", ChipType::AY}};
            ParameterValue<bool> toggle {{"toggle", "toggle", "T", "Toggle test", false}};
            chip.referTo(state, nullptr);
            toggle.referTo(state, nullptr);

            ComboBox comboBox;
            TextButton choiceButton, toggleButton;
            {
                ComboBoxParamEndpointBinding comboBinding(comboBox, chip);
                ButtonParamEndpointBinding choiceBinding(choiceButton, chip);
                ToggleParamEndpointBinding toggleBinding(toggleButton, toggle);
                expect(comboBox.onChange != nullptr && choiceButton.onClick != nullptr
                           && toggleButton.onClick != nullptr,
                       "Bindings install their callbacks");
            }

            expect(comboBox.onChange == nullptr, "ComboBox callback removed");
            expect(choiceButton.onClick == nullptr, "Choice button callback removed");
            expect(toggleButton.onClick == nullptr, "Toggle button callback removed");

            comboBox.setSelectedId(2, sendNotificationSync);
            choiceButton.triggerClick();
            toggleButton.triggerClick();
            TestHelpers::flushMessageQueue();

            expectEquals(chip.getStoredValue(), ChipType(ChipType::AY), "Choice unchanged by unbound widgets");
            expect(!toggle.getStoredValue(), "Toggle unchanged by an unbound button");
        }

        beginTest("Destroyed binding keeps callbacks it no longer owns");
        {
            ValueTree state {te::IDs::PLUGIN};
            ParameterValue<float> first {{"first", "first", "First", "First parameter", 0.5f, {0.f, 1.0f}}};
            ParameterValue<float> second {{"second", "second", "Second", "Second parameter", 0.5f, {0.f, 1.0f}}};
            first.referTo(state, nullptr);
            second.referTo(state, nullptr);

            Slider slider;
            auto older = std::make_unique<SliderParamEndpointBinding>(slider, first);
            SliderParamEndpointBinding newer(slider, second);
            older.reset();

            slider.setValue(0.3, sendNotificationSync);
            expectWithinAbsoluteError(static_cast<double>(second.getStoredValue()), 0.3, 1e-6,
                                      "Rebound slider still drives the newer binding");
            expectWithinAbsoluteError(static_cast<double>(first.getStoredValue()), 0.5, 1e-6,
                                      "Older parameter is detached");
            expect(slider.textFromValueFunction != nullptr, "Newer binding keeps its text formatting");

            ParameterValue<bool> toggle {{"toggle", "toggle", "T", "Toggle test", false}};
            toggle.referTo(state, nullptr);

            TextButton button;
            int clicks = 0;
            {
                ToggleParamEndpointBinding binding(button, toggle);
                button.onClick = [&clicks] { ++clicks; };
            }

            button.triggerClick();
            TestHelpers::flushMessageQueue();
            expectEquals(clicks, 1, "Callback set after binding survives the binding");
        }

    }
};

static WidgetBindingTests widgetBindingTests;

}  // namespace MoTool::Tests
