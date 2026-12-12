#include "ScopePluginUI.h"
#include "juce_core/juce_core.h"

#include <algorithm>
#include <cstring>

namespace MoTool::uZX {

void addScopeSettingsMenu(juce::PopupMenu& parentMenu, ScopeSettings& settings, const juce::String& title) {
    // Determine target menu - use parent directly or create submenu
    juce::PopupMenu* targetMenu = &parentMenu;
    juce::PopupMenu scopeSubmenu;
    if (title.isNotEmpty()) {
        targetMenu = &scopeSubmenu;
    }

    // Window size presets
    juce::PopupMenu windowMenu;
    const int currentWindow = settings.windowSamples.getStoredValue();
    const std::array<int, 5> windowPresets = {256, 512, 1024, 2048, 4096};
    for (int preset : windowPresets) {
        windowMenu.addItem(juce::String(preset) + " samples",
            true,
            preset == currentWindow,
            [&settings, preset]() {
                settings.windowSamples.setStoredValue(preset);
            });
    }
    targetMenu->addSubMenu("Window Size (" + juce::String(currentWindow) + ")", windowMenu);

    // Gain presets
    juce::PopupMenu gainMenu;
    const float currentGain = settings.gain.getStoredValue();
    const std::array<float, 5> gainPresets = {0.5f, 1.0f, 2.0f, 5.0f, 10.0f};
    for (float preset : gainPresets) {
        gainMenu.addItem(juce::String(preset, 1) + "x",
            true,
            std::abs(preset - currentGain) < 0.01f,
            [&settings, preset]() {
                settings.gain.setStoredValue(preset);
            });
    }
    targetMenu->addSubMenu("Gain (" + juce::String(currentGain, 1) + "x)", gainMenu);

    // Trigger mode
    juce::PopupMenu triggerMenu;
    const auto currentMode = settings.triggerMode.getStoredValue();
    triggerMenu.addItem("Free Running",
        true,
        currentMode == TriggerMode::FreeRunning,
        [&settings]() {
            settings.triggerMode.setStoredValue(TriggerMode::FreeRunning);
        });
    triggerMenu.addItem("Rising Edge",
        true,
        currentMode == TriggerMode::RisingEdge,
        [&settings]() {
            settings.triggerMode.setStoredValue(TriggerMode::RisingEdge);
        });
    triggerMenu.addItem("Falling Edge",
        true,
        currentMode == TriggerMode::FallingEdge,
        [&settings]() {
            settings.triggerMode.setStoredValue(TriggerMode::FallingEdge);
        });
    if (settings.signal == ScopeSettings::Signal::ChipLevels) {
        triggerMenu.addItem("Chip Sync",
            true,
            currentMode == TriggerMode::ChipSync,
            [&settings]() {
                settings.triggerMode.setStoredValue(TriggerMode::ChipSync);
            });
    }
    targetMenu->addSubMenu("Trigger Mode", triggerMenu);

    // Trigger level presets: around zero for audio, above the silence for a chip channel's levels
    juce::PopupMenu levelMenu;
    const float currentLevel = settings.triggerLevel.getStoredValue();
    const auto levelPresets = settings.signal == ScopeSettings::Signal::ChipLevels
                                  ? std::vector<float> {0.0f, 0.1f, 0.25f, 0.5f}
                                  : std::vector<float> {-0.5f, -0.1f, 0.0f, 0.1f, 0.5f};
    for (float preset : levelPresets) {
        levelMenu.addItem(juce::String(preset, 2),
            true,
            std::abs(preset - currentLevel) < 0.01f,
            [&settings, preset]() {
                settings.triggerLevel.setStoredValue(preset);
            });
    }
    const bool usesLevel = currentMode == TriggerMode::RisingEdge || currentMode == TriggerMode::FallingEdge;
    targetMenu->addSubMenu("Trigger Level (" + juce::String(currentLevel, 2) + ")", levelMenu, usesLevel);

    // If title was provided, add the submenu to parent
    if (title.isNotEmpty()) {
        parentMenu.addSubMenu(title, scopeSubmenu);
    }
}

std::vector<std::pair<float, float>> minMaxColumns(const float* samples, int numSamples, int columns) {
    jassert(columns > 0 && numSamples >= columns);
    std::vector<std::pair<float, float>> spans;
    spans.reserve(static_cast<size_t>(columns));

    for (int c = 0; c < columns; ++c) {
        const auto sliceStart = static_cast<int>(static_cast<juce::int64>(c) * numSamples / columns);
        const int begin = std::max(0, sliceStart - 1);
        const auto end = static_cast<int>(static_cast<juce::int64>(c + 1) * numSamples / columns);
        const auto [lo, hi] = std::minmax_element(samples + begin, samples + end);
        const bool falling = samples[end - 1] < samples[begin];
        spans.push_back(falling ? std::pair{*hi, *lo} : std::pair{*lo, *hi});
    }
    return spans;
}

//==============================================================================
// WaveformDisplay implementation
//==============================================================================

WaveformDisplay::WaveformDisplay(juce::Colour colour,
                                 const juce::String& label,
                                 const ScopeBuffer& buffer,
                                 ScopeSettings& settings)
    : sourceBuffer_(buffer)
    , scopeSettings_(settings)
    , colour_(colour)
    , background_(Colors::Theme::backgroundDark)
    , label_(label)
{
    applySettings();
    scopeSettings_.addListener(this);
}

WaveformDisplay::~WaveformDisplay() {
    scopeSettings_.removeListener(this);
}

void WaveformDisplay::applySettings() {
    const int samples = scopeSettings_.windowSamples.getStoredValue();
    if (windowSize_ != samples) {
        windowSize_ = samples;
        displaySamples_.resize(static_cast<size_t>(windowSize_));
        workBuffer_.resize(static_cast<size_t>(windowSize_ * kTriggerSearchMultiplier));
        syncWork_.resize(workBuffer_.size());
        amplitudeWork_.resize(workBuffer_.size());
    }

    gain_ = scopeSettings_.gain.getStoredValue();
    triggerStrategy_ = TriggerStrategy::fromMode(scopeSettings_.triggerMode.getStoredValue());
    triggerLevel_ = scopeSettings_.triggerLevel.getStoredValue();
    settingsChanged_ = true;
}

void WaveformDisplay::setColours(juce::Colour trace, juce::Colour background) {
    colour_ = trace;
    background_ = background;
    repaint();
}

void WaveformDisplay::setLineWidths(float trace, int line) {
    traceWidth_ = trace;
    lineWidth_ = line;
    repaint();
}

void WaveformDisplay::refresh() {
    const bool samplesChanged = updateWaveform();  // always runs: a settings change takes the new window too
    if (! samplesChanged && ! settingsChanged_)
        return;

    settingsChanged_ = false;
    buildPath();
    repaint();
}

bool WaveformDisplay::updateWaveform() {
    // Copy samples from ring buffer into work buffer for trigger search
    const int workSamples = windowSize_ * kTriggerSearchMultiplier;
    if (sourceBuffer_.copyTo(workBuffer_.data(), workSamples, syncWork_.data(), amplitudeWork_.data()) == 0)
        return false;

    // The trigger lands in the window's centre, with half a window on each side of it
    const int triggerOffset = findTriggerPoint();
    jassert(triggerOffset >= 0 && triggerOffset + windowSize_ <= workSamples);
    const float* window = workBuffer_.data() + triggerOffset;
    const auto bytes = displaySamples_.size() * sizeof(float);

    // A chip channel is centred on half the highest level its volume reaches in the window
    const auto amplitudes = amplitudeWork_.begin() + triggerOffset;
    const float centre = *std::max_element(amplitudes, amplitudes + windowSize_) * 0.5f;

    // Silence, a held tone or a stopped transport give the same window: nothing to repaint
    if (std::memcmp(displaySamples_.data(), window, bytes) == 0 && juce::exactlyEqual(centre, centre_))
        return false;

    std::memcpy(displaySamples_.data(), window, bytes);
    centre_ = centre;
    return true;
}

int WaveformDisplay::findTriggerPoint() {
    // Searched from half a window in, the trigger's index there is where the window around it starts
    const bool chipSync = triggerStrategy_.mode == TriggerMode(TriggerModeEnum::ChipSync);
    return triggerStrategy_((chipSync ? syncWork_ : workBuffer_).data() + windowSize_ / 2, windowSize_, triggerLevel_);
}

WaveformDisplay::YAxis WaveformDisplay::yAxis(float height) const {
    constexpr float margin = 0.05f;
    if (scopeSettings_.signal == ScopeSettings::Signal::ChipLevels) {
        const float scale = height * (1.0f - 2.0f * margin) * gain_;
        return {height * 0.5f + centre_ * scale, scale};
    }
    return {height * 0.5f, height * (0.5f - margin) * gain_};
}

void WaveformDisplay::buildPath() {
    waveformPath_.clear();

    if (displaySamples_.empty() || getWidth() <= 0 || getHeight() <= 0)
        return;

    const float width = static_cast<float>(getWidth());
    const float height = static_cast<float>(getHeight());
    const auto axis = yAxis(height);

    const auto toY = [&](float sample) { return juce::jlimit(0.0f, height, axis.zero - sample * axis.scale); };
    const auto addPoint = [this](size_t i, float x, float y) {
        if (i == 0)
            waveformPath_.startNewSubPath(x, y);
        else
            waveformPath_.lineTo(x, y);
    };

    const int numSamples = static_cast<int>(displaySamples_.size());
    const int columns = juce::roundToInt(width * Component::getApproximateScaleFactorForComponent(this));

    // More samples than physical pixels: one min/max span per pixel column
    if (columns >= 2 && numSamples > 2 * columns) {
        const auto spans = minMaxColumns(displaySamples_.data(), numSamples, columns);
        const float xStep = width / static_cast<float>(columns - 1);
        for (size_t c = 0; c < spans.size(); ++c) {
            const float x = static_cast<float>(c) * xStep;
            addPoint(c, x, toY(spans[c].first));
            waveformPath_.lineTo(x, toY(spans[c].second));
        }
        return;
    }

    const float xStep = width / static_cast<float>(numSamples - 1);
    for (size_t i = 0; i < displaySamples_.size(); ++i)
        addPoint(i, static_cast<float>(i) * xStep, toY(displaySamples_[i]));
}

void WaveformDisplay::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();

    // Background
    g.setColour(background_);
    g.fillRect(bounds);

    // Zero line for audio; a chip channel's zero moves with each centred window
    const auto axis = yAxis(bounds.getHeight());
    const bool chipLevels = scopeSettings_.signal == ScopeSettings::Signal::ChipLevels;
    if (! chipLevels) {
        g.setColour(Colors::Theme::border);
        fillHorizontalLine(g, static_cast<int>(axis.zero), 0.0f, bounds.getWidth(), lineWidth_);
    }

    // Trigger level line for the modes that use it, unless it would lie along the chip's silence
    const auto mode = triggerStrategy_.mode.asEnum();
    const bool usesLevel = mode == TriggerModeEnum::RisingEdge || mode == TriggerModeEnum::FallingEdge;
    if (usesLevel && (! chipLevels || triggerLevel_ > 0.0f)) {
        g.setColour(Colors::Timeline::trackGridTickColors[1]);  // as faint as the timeline's labeled grid lines
        const float trigY = axis.zero - triggerLevel_ * axis.scale;
        fillHorizontalLine(g, static_cast<int>(trigY), 0.0f, bounds.getWidth(), lineWidth_);
    }

    // Waveform
    g.setColour(colour_);
    g.strokePath(waveformPath_, juce::PathStrokeType(traceWidth_));

    // Channel label
    g.setColour(colour_.withAlpha(0.7f));
    g.setFont(Fonts::ui(Fonts::caption));
    g.drawText(label_, bounds.reduced(4.0f), juce::Justification::topLeft);
}

void WaveformDisplay::resized() {
    buildPath();
}

void WaveformDisplay::mouseDown(const juce::MouseEvent& event) {
    if (event.mods.isPopupMenu()) {
        showPopupMenu();
    }
}

void WaveformDisplay::showPopupMenu() {
    juce::PopupMenu menu;

    // Add scope settings directly to menu (no submenu grouping)
    addScopeSettingsMenu(menu, scopeSettings_);

    menu.showMenuAsync(juce::PopupMenu::Options());
}


//==============================================================================
// ScopePluginUI implementation
//==============================================================================

ScopePluginUI::ScopePluginUI(tracktion::Plugin::Ptr pluginPtr)
    : PluginDeviceUI(pluginPtr)
    , plugin_(*dynamic_cast<ScopePlugin*>(pluginPtr.get()))
    , triggerButton_(plugin_, plugin_.scopeSettings.triggerMode)
    , windowSlider_(plugin_, plugin_.scopeSettings.windowSamples)
    , gainSlider_(plugin_, plugin_.scopeSettings.gain)
    , levelSlider_(plugin_, plugin_.scopeSettings.triggerLevel)
{
    jassert(dynamic_cast<ScopePlugin*>(pluginPtr.get()) != nullptr);

    constrainer_.setMinimumWidth(224);
    constrainer_.setMinimumHeight(kChannelHeight * 2 + kControlsHeight + kSpacing * 3);

    // Create display components for stereo L and R
    for (size_t i = 0; i < displays_.size(); ++i) {
        displays_[i] = std::make_unique<WaveformDisplay>(
            channelColours_[i],
            juce::String(stereoLabels_[i]),
            *plugin_.getBuffer(static_cast<int>(i)),
            plugin_.scopeSettings
        );
        addAndMakeVisible(*displays_[i]);
    }

    // Add controls
    addAndMakeVisible(triggerButton_);
    addAndMakeVisible(windowSlider_);
    addAndMakeVisible(gainSlider_);
    addAndMakeVisible(levelSlider_);

    // Initial size - match AY plugin width
    setSize(224, kChannelHeight * 2 + kControlsHeight + kSpacing * 3);
}

void ScopePluginUI::paint(juce::Graphics& g) {
    // Background handled by displays and parent
}

void ScopePluginUI::resized() {
    auto r = getLocalBounds().reduced(kSpacing * 2);

    // Controls at top
    auto row = r.removeFromTop(kControlsHeight);

    // Layout controls horizontally with 40%, 20%, 20%, 20% widths
    const int totalWidth = row.getWidth();
    const int buttonWidth = static_cast<int>(row.getWidth() * 0.4f);
    triggerButton_.setBounds(row.removeFromLeft(buttonWidth).withSizeKeepingCentre(buttonWidth, 20));

    row.removeFromLeft(kSpacing * 2);
    const int moduleWidth = row.getWidth() / 3;
    levelSlider_.setBounds(row.removeFromLeft(static_cast<int>(moduleWidth)));
    windowSlider_.setBounds(row.removeFromLeft(static_cast<int>(moduleWidth)));
    gainSlider_.setBounds(row);

    r.removeFromTop(kSpacing * 2);

    // Distribute remaining space among 2 displays (L and R)
    const int displayHeight = (r.getHeight() - (kSpacing * (displays_.size() - 1))) / displays_.size();

    for (size_t i = 0; i < displays_.size(); ++i) {
        if (displays_[i]) {
            displays_[i]->setBounds(r.removeFromTop(displayHeight));
            r.removeFromTop(kSpacing);
        }
    }
}

juce::ComponentBoundsConstrainer* ScopePluginUI::getBoundsConstrainer() {
    return &constrainer_;
}

bool ScopePluginUI::hasDeviceMenu() const {
    return true;
}

void ScopePluginUI::populateDeviceMenu(juce::PopupMenu& menu) {
    // Add scope settings directly (Window, Gain, Trigger Mode, Trigger Level)
    addScopeSettingsMenu(menu, plugin_.scopeSettings);
}

//==============================================================================
// Register plugin UI adapter
//==============================================================================

REGISTER_PLUGIN_UI_ADAPTER(ScopePlugin, ScopePluginUI)

}  // namespace MoTool::uZX
