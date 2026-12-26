#include <JuceHeader.h>

#include "DevicePanelItem.h"
#include "PluginDeviceUI.h"
#include "../timeline/ComponentTestHelpers.h"

namespace MoTool::Tests {

/** A framed device's title bar: where it puts the control a device has for it, and what stays as it was. */
class DevicePanelItemTests : public juce::UnitTest
{
public:
    DevicePanelItemTests() : juce::UnitTest("DevicePanelItem", "MoTool") {}

    static constexpr int controlWidth = 30, controlHeight = 12;

    /** A device with nothing for the title bar. */
    struct PlainDevice : PluginDeviceUI
    {
        PlainDevice(tracktion::Plugin::Ptr p, int width, int height = 200) : PluginDeviceUI(p) { setSize(width, height); }
    };

    /** A device with a control for the title bar, which draws nothing: what shows there is the bar's own. */
    struct DeviceWithControl : PluginDeviceUI
    {
        DeviceWithControl(tracktion::Plugin::Ptr p, int width, int height = 200) : PluginDeviceUI(p) {
            control.setSize(controlWidth, controlHeight);
            setSize(width, height);
        }
        juce::Component* getTitleBarControl() override { return &control; }

        Component control;
    };

    static Button* findButton(TitleBar& bar, const String& name) {
        for (auto* child : bar.getChildren())
            if (auto* button = dynamic_cast<Button*>(child); button != nullptr && button->getName() == name)
                return button;
        return nullptr;
    }

    /** Whether the bar draws anything but its background in `area`: the name's letters, as no button is there. */
    static bool hasInk(TitleBar& bar, Rectangle<int> area) {
        const auto image = bar.createComponentSnapshot(bar.getLocalBounds(), false, 1.0f);
        const auto background = bar.findColour(TextButton::buttonColourId);
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
                if (image.getPixelAt(x, y) != background)
                    return true;
        return false;
    }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        const auto newPlugin = [&] { return edit->getPluginCache().createNewPlugin(tracktion::ReverbPlugin::xmlTypeName, {}); };
        // Too narrow for the name beside the control: the name runs to the menu button where nothing stops it
        const int narrow = 100;

        beginTest("A device's control for the title bar sits beside the menu button, at the size the device gave it");
        {
            FramedDeviceItem plain(std::make_unique<PlainDevice>(newPlugin(), 240));
            FramedDeviceItem item(std::make_unique<DeviceWithControl>(newPlugin(), 240));
            auto* plainBar = findChild<TitleBar>(plain);
            auto* bar = findChild<TitleBar>(item);
            auto* control = &dynamic_cast<DeviceWithControl*>(item.getDeviceUI())->control;
            expect(plainBar != nullptr && bar != nullptr);
            if (plainBar == nullptr || bar == nullptr)
                return;
            expectEquals(plainBar->getNumChildComponents(), 2, "on/off and the menu, as before");
            expectEquals(bar->getNumChildComponents(), 3);
            expect(control->getParentComponent() == bar && control->isVisible());

            auto* menu = findButton(*bar, "Plugin options");
            auto* plainMenu = findButton(*plainBar, "Plugin options");
            auto* power = findButton(*bar, "Enabled");
            expect(menu != nullptr && plainMenu != nullptr && power != nullptr);
            if (menu == nullptr || plainMenu == nullptr || power == nullptr)
                return;
            expectEquals(menu->getBounds().toString(), plainMenu->getBounds().toString(), "the menu button stays");
            expectEquals(menu->getBounds().toString(), Rectangle<int>(240 - 16, 0, 16, 16).toString());
            expectEquals(power->getBounds().toString(), Rectangle<int>(0, 0, 16, 16).toString());

            expectEquals(control->getWidth(), controlWidth);
            expectEquals(control->getHeight(), controlHeight);
            expectEquals(control->getRight(), menu->getX() - Space::tight, "left of the menu button");
            expectEquals(control->getBounds().getCentreY(), TitleBar::height / 2, "in the middle of the bar");
            expect(bar->getComponentAt(control->getBounds().getCentre()) == control, "it takes the mouse there");

            // A wider frame, as the Player's footer and a resized strip give: the control follows the menu button
            item.setSize(300, item.getHeight());
            expectEquals(control->getRight(), menu->getX() - Space::tight);
            expectEquals(menu->getRight(), 300);
        }

        beginTest("The plugin's name ends before the device's control");
        {
            FramedDeviceItem plain(std::make_unique<PlainDevice>(newPlugin(), narrow));
            FramedDeviceItem item(std::make_unique<DeviceWithControl>(newPlugin(), narrow));
            auto* plainBar = findChild<TitleBar>(plain);
            auto* bar = findChild<TitleBar>(item);
            auto* control = &dynamic_cast<DeviceWithControl*>(item.getDeviceUI())->control;
            // The control's place and the gap before it, clear of the bar's rounded corners
            const auto kept = control->getBounds().withLeft(control->getX() - Space::inset).withY(3).withBottom(13);
            expect(hasInk(*plainBar, kept), "with no control the name is written there");
            expect(! hasInk(*bar, kept), "with one it is cut before it");
            // In a wide bar the whole name shows, as it does without a control
            FramedDeviceItem widePlain(std::make_unique<PlainDevice>(newPlugin(), 240));
            FramedDeviceItem wide(std::make_unique<DeviceWithControl>(newPlugin(), 240));
            auto* wideControl = &dynamic_cast<DeviceWithControl*>(wide.getDeviceUI())->control;
            const auto nameArea = Rectangle<int>(16, 0, wideControl->getX() - 16, TitleBar::height);
            const auto shot = [&](FramedDeviceItem& framed) {
                auto* titleBar = findChild<TitleBar>(framed);
                return titleBar->createComponentSnapshot(nameArea, false, 1.0f);
            };
            const auto withControl = shot(wide), without = shot(widePlain);
            bool same = true, anyName = false;
            for (int y = 0; y < nameArea.getHeight(); ++y)
                for (int x = 0; x < nameArea.getWidth(); ++x) {
                    same = same && withControl.getPixelAt(x, y) == without.getPixelAt(x, y);
                    anyName = anyName || (y > 3 && y < 13 && x > 8
                                          && without.getPixelAt(x, y) != plainBar->findColour(TextButton::buttonColourId));
                }
            expect(anyName, "the name is drawn");
            expect(same, "and is the same with the control beside it");
        }

        beginTest("A collapsed device keeps its control: under the buttons, turned as the name is, and it takes the mouse");
        {
            // So short that the name, in the middle of what the buttons leave, lies where the control goes
            const int deviceHeight = 84;
            FramedDeviceItem plain(std::make_unique<PlainDevice>(newPlugin(), 240, deviceHeight));
            FramedDeviceItem item(std::make_unique<DeviceWithControl>(newPlugin(), 240, deviceHeight));
            auto* plainBar = findChild<TitleBar>(plain);
            auto* bar = findChild<TitleBar>(item);
            auto* control = &dynamic_cast<DeviceWithControl*>(item.getDeviceUI())->control;
            plain.setCollapsed(true);
            item.setCollapsed(true);
            expect(item.isCollapsed() && ! item.getDeviceUI()->isVisible(), "only the title bar shows");
            expectEquals(bar->getBounds().toString(), Rectangle<int>(0, 0, 16, deviceHeight + TitleBar::height).toString());

            auto* menu = findButton(*bar, "Plugin options");
            expectEquals(menu->getBounds().toString(), Rectangle<int>(0, 16, 16, 16).toString(), "the menu button stays");
            const auto shown = control->getBoundsInParent();
            expectEquals(shown.toString(),
                         Rectangle<int>((16 - controlHeight) / 2, menu->getBottom() + Space::tight, controlHeight, controlWidth)
                             .toString(),
                         "a quarter turned, under the menu button");
            expectEquals(control->getWidth(), controlWidth, "its own size is kept");
            expectEquals(control->getHeight(), controlHeight);
            expect(bar->getComponentAt(shown.getCentre()) == control, "a click there is the control's");
            // Its left end is at the bottom, as the name's first letter is
            expect(bar->getLocalPoint(control, Point<int>(0, controlHeight / 2)).y
                       > bar->getLocalPoint(control, Point<int>(controlWidth, controlHeight / 2)).y);

            const auto kept = shown.withTop(shown.getY() - Space::tight).reduced(2, 0);
            expect(hasInk(*plainBar, kept), "with no control the name is written there");
            expect(! hasInk(*bar, kept), "with one it starts after it");
            expect(hasInk(*bar, bar->getLocalBounds().withTop(shown.getBottom()).reduced(2, 4)), "the name still shows");

            beginTest("Expanded again, the control is back beside the menu button");
            item.setCollapsed(false);
            expect(control->getTransform().isIdentity());
            expectEquals(control->getBounds().toString(),
                         Rectangle<int>(240 - 16 - Space::tight - controlWidth, (TitleBar::height - controlHeight) / 2,
                                        controlWidth, controlHeight)
                             .toString());
        }

        beginTest("A device that cannot be edited has no title bar, and its control for one does not show");
        {
            FramedDeviceItem item(std::make_unique<DeviceWithControl>(newPlugin(), 240), false);
            auto* control = &dynamic_cast<DeviceWithControl*>(item.getDeviceUI())->control;
            expect(findDescendant<TitleBar>(item) == nullptr);
            expect(! item.isParentOf(control), "it is nowhere in the device's frame");
            expectEquals(item.getNumChildComponents(), 1, "only the device");
        }
    }
};

static DevicePanelItemTests devicePanelItemTests;

}  // namespace MoTool::Tests
