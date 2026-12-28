#pragma once

#include <JuceHeader.h>
#include <functional>
#include <memory>
#include "../../controllers/EditState.h"
#include "../common/Icons.h"
#include "../common/LookAndFeel.h"
#include "juce_gui_basics/juce_gui_basics.h"

namespace MoTool {

// Forward declaration
class PluginDeviceUI;

//==============================================================================
/**
 * Base class for all device panel items.
 * Provides a common base for both devices and buttons in the panel.
 */
class DevicePanelItemBase : public Component {
public:
    using Component::Component;
};

//==============================================================================
/**
 * Base class for all devices in devices panel
 * Provides a common interface for both framed and frameless device UIs.
 */
class DeviceItem : public DevicePanelItemBase {
public:
    DeviceItem(std::unique_ptr<PluginDeviceUI> ui);

    tracktion::Plugin::Ptr getPlugin() const { return plugin_; }

    // Pure virtual method to access the underlying device UI for plus button logic
    PluginDeviceUI* getDeviceUI() const { return ui_.get(); }

    /** Height the device needs, frame included. */
    virtual int getMinimumHeight() const;

protected:
    tracktion::Plugin::Ptr plugin_;
    std::unique_ptr<PluginDeviceUI> ui_;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DeviceItem)
};

//==============================================================================
/**
 * Frameless wrapper for custom device UIs (like LevelMeter).
 * Directly displays the PluginDeviceUI without additional framing.
 */
class FramelessDeviceItem : public DeviceItem {
public:
    FramelessDeviceItem(std::unique_ptr<PluginDeviceUI> ui);

    // Component overrides
    void resized() override;
    void paint(Graphics& g) override;

private:

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FramelessDeviceItem)
};


//==============================================================================
/**
 * BackgroundlessIconButton - Button that draws only its icon, no background
 */
class BackgroundlessIconButton : public IconButton {
public:
    BackgroundlessIconButton(const String& name, const Path& icon);
    void paintButton(Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    virtual Colour getHighlightedTextColor(Colour textColor) const;

protected:
    virtual void setupColors();
};

//==============================================================================
/**
 * TitleBar - Internal component for handling title bar functionality: on/off, the plugin's name, the
 * control the device has for it (PluginDeviceUI::getTitleBarControl), and the menu
 */
class TitleBar : public Component {
public:
    TitleBar(tracktion::Plugin::Ptr plugin, PluginDeviceUI* deviceUI);

    void setCollapseToggle(std::function<void()> handler);
    void setCollapsed(bool collapsed);
    [[nodiscard]] bool isCollapsed() const { return isCollapsed_; }

    void paint(Graphics& g) override;
    void resized() override;
    void mouseUp(const MouseEvent& event) override;
    void mouseDoubleClick(const MouseEvent& event) override;

    static constexpr int height = 16;

private:
    void showDeviceMenu(juce::Component* target);
    void refreshMenuButtonState();
    /** The last of the buttons, which the device's control and the name come after. */
    const Component& getLastButton() const;
    tracktion::Plugin::Ptr plugin_;
    PluginDeviceUI* deviceUI_ = nullptr;
    Component* deviceControl_ = nullptr;  // the device's, which outlives the bar
    BackgroundlessIconButton enableButton_ { "Enabled", Icons::power() };
    BackgroundlessIconButton menuButton_ { "Plugin options", Icons::menu() };
    std::function<void()> toggleCollapsed_;

    bool isCollapsed_ = false;

    static constexpr int titleBarHeight = height;
    static constexpr int buttonMargin = 0;
    static constexpr int buttonWidth = titleBarHeight - buttonMargin * 2;
};

//==============================================================================
/**
 * Framed wrapper for regular device UIs. When editable, a title bar with the plugin's name, on/off
 * and menu sits on top; without one (the Player), only the frame: a scope's right-click has its settings.
 */
class FramedDeviceItem : public DeviceItem {
public:
    explicit FramedDeviceItem(std::unique_ptr<PluginDeviceUI> ui, bool editable = true);

    // Component overrides
    void resized() override;
    void paint(Graphics& g) override;
    /** A device that makes itself wider or narrower takes its frame with it. */
    void childBoundsChanged(Component* child) override;

    void setCollapsed(bool collapsed);
    /** Only the title bar collapses it: without one, never. */
    [[nodiscard]] bool isCollapsed() const { return titleBarHeight_ > 0 && isCollapsed_.get(); }
    int getMinimumHeight() const override;
    /** The width it was made with; a wider frame gives the rest to the device. */
    int getMinimumWidth() const { return minimumWidth_; }

    static constexpr float cornerSize = 4.0f;
private:
    void updateCollapsedInternal();

    CachedValue<bool> isCollapsed_;  // unset without a title bar: CachedValue leaves it uninitialised until referTo()
    int minimumWidth_ = 0;
    int expandedWidth_ = 0;
    int expandedHeight_ = 0;
    const int titleBarHeight_;  // 0 without a title bar

    TitleBar titleBar_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FramedDeviceItem)
};

}  // namespace MoTool
