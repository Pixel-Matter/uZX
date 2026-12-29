#pragma once
#include <JuceHeader.h>
#include "../../util/Oklch.h"

namespace MoTool {

namespace Colors {

/** A colour at the shared accent level. Every accent has the same OKLCH
    lightness and chroma, so only its hue sets it apart and none outshines
    another. L 0.68, C 0.168 is about the most chroma the PSG channel hues
    share in sRGB: indigo caps it. */
inline constexpr float accentLightness = 0.68f;

inline Colour accent(float hue) {
    return Oklch::toColour({accentLightness, 0.168f, hue});
}

// Tailwind CSS color palette
// https://tailwindcss.com/docs/customizing-colors
struct Palette {
    inline static const Colour slate50    = Colour::fromString("#0xFFF8FAFC");
    inline static const Colour slate100   = Colour::fromString("#0xFFF1F5F9");
    inline static const Colour slate200   = Colour::fromString("#0xFFE2E8F0");
    inline static const Colour slate300   = Colour::fromString("#0xFFCBD5E1");
    inline static const Colour slate400   = Colour::fromString("#0xFF94A3B8");
    inline static const Colour slate500   = Colour::fromString("#0xFF64748B");
    inline static const Colour slate600   = Colour::fromString("#0xFF475569");
    inline static const Colour slate700   = Colour::fromString("#0xFF334155");
    inline static const Colour slate750   = Colour::fromString("#0xFF283548");
    inline static const Colour slate800   = Colour::fromString("#0xFF1E293B");
    inline static const Colour slate850   = Colour::fromString("#0xFF162032");
    inline static const Colour slate900   = Colour::fromString("#0xFF0F172A");
    inline static const Colour slate950   = Colour::fromString("#0xFF020617");

    // 500
    inline static const Colour red500     = Colour::fromString("#0xFFFB2C36");
    inline static const Colour orange500  = Colour::fromString("#0xFFFF6900");
    inline static const Colour amber500   = Colour::fromString("#0xFFFE9A00");
    inline static const Colour yellow500  = Colour::fromString("#0xFFF0B100");
    inline static const Colour lime500    = Colour::fromString("#0xFF7CCF00");
    inline static const Colour green500   = Colour::fromString("#0xFF00C950");
    inline static const Colour emerald500 = Colour::fromString("#0xFF00BC7D");
    inline static const Colour teal500    = Colour::fromString("#0xFF00BBA7");
    inline static const Colour cyan500    = Colour::fromString("#0xFF00B8DB");
    inline static const Colour sky500     = Colour::fromString("#0xFF00A6F4");
    inline static const Colour blue500    = Colour::fromString("#0xFF2B7FFF");
    inline static const Colour indigo500  = Colour::fromString("#0xFF615FFF");
    inline static const Colour violet500  = Colour::fromString("#0xFF8E51FF");
    inline static const Colour purple500  = Colour::fromString("#0xFFAD46FF");
    inline static const Colour fuchsia500 = Colour::fromString("#0xFFE12AFB");
    inline static const Colour pink500    = Colour::fromString("#0xFFF6339A");
    inline static const Colour rose500    = Colour::fromString("#0xFFFF2056");
    inline static const Colour stone500   = Colour::fromString("#0xFF79716B");
    inline static const Colour neutral500 = Colour::fromString("#0xFF737373");
    inline static const Colour zink500    = Colour::fromString("#0xFF71717B");
    inline static const Colour gray500    = Colour::fromString("#0xFF6A7282");

    // 400
    inline static const Colour red400     = Colour::fromString("#0xFFFF6467");
    inline static const Colour orange400  = Colour::fromString("#0xFFFF8904");
    inline static const Colour amber400   = Colour::fromString("#0xFFFFB900");
    inline static const Colour yellow400  = Colour::fromString("#0xFFFDC700");
    inline static const Colour lime400    = Colour::fromString("#0xFF9AE600");
    inline static const Colour green400   = Colour::fromString("#0xFF05DF72");
    inline static const Colour emerald400 = Colour::fromString("#0xFF00D492");
    inline static const Colour teal400    = Colour::fromString("#0xFF00D5BE");
    inline static const Colour cyan400    = Colour::fromString("#0xFF00D3F2");
    inline static const Colour sky400     = Colour::fromString("#0xFF00BCFF");
    inline static const Colour blue400    = Colour::fromString("#0xFF51A2FF");
    inline static const Colour indigo400  = Colour::fromString("#0xFF7C86FF");
    inline static const Colour violet400  = Colour::fromString("#0xFFA684FF");
    inline static const Colour purple400  = Colour::fromString("#0xFFC27AFF");
    inline static const Colour fuchsia400 = Colour::fromString("#0xFFED6AFF");
    inline static const Colour pink400    = Colour::fromString("#0xFFFB64B6");
    inline static const Colour rose400    = Colour::fromString("#0xFFFF637E");
    inline static const Colour stone400   = Colour::fromString("#0xFFA6A09B");
    inline static const Colour neutral400 = Colour::fromString("#0xFFA1A1A1");
    inline static const Colour zink400    = Colour::fromString("#0xFF9F9FA9");
    inline static const Colour gray400    = Colour::fromString("#0xFF99A1AF");
};

// Main theme colors using slate
struct Theme {
    // Base colors
    inline static const Colour backgroundDark= Palette::slate950;  // Even darker background
    inline static const Colour background    = Palette::slate900;  // Main app background
    inline static const Colour backgroundAlt = Palette::slate800;  // Elevated surfaces
    inline static const Colour backgroundSel = Palette::slate750;  // Selected items background
    inline static const Colour surface       = Palette::slate700;  // UI elements
    inline static const Colour surfaceElevated= Palette::slate500; // Elevated UI elements
    inline static const Colour surfaceAlt    = Palette::slate400;  // Secondary UI elements

    // Text colors
    inline static const Colour textPrimary   = Palette::slate200;  // Main text
    inline static const Colour textSecondary = Palette::slate400;  // Secondary text
    inline static const Colour textDisabled  = Palette::slate500;  // Disabled text

    // The neutral extremes, for what is drawn over the accents and the dark lanes; callers set the alpha.
    // Literal values: copying juce::Colours here could run before they are set up
    inline static const Colour light = Colour(0xffffffff);  // marks and text on the lanes, white keys
    inline static const Colour dark  = Colour(0xff000000);  // text on accent fills, black keys, shadows

    // Border and separator colors
    inline static const Colour borderLight   = Palette::slate500;  // Lighter borders
    inline static const Colour border        = Palette::slate600;  // Normal borders
    inline static const Colour borderDark    = Palette::slate700;  // Darker borders

    // Other UI colors, at the accent level; hues are those of the Tailwind
    // colours they replace, success shares PSG channel B's green
    inline static const Colour primary       = accent(240.4f);  // sky-500
    inline static const Colour secondary     = accent(293.9f);  // violet-500
    inline static const Colour moved         = secondary;       // on a control: something else moves its value or sets it
    inline static const Colour success       = accent(152.0f);
    inline static const Colour soloed        = success;
    inline static const Colour warning       = accent(44.4f);   // orange-500
    inline static const Colour error         = accent(27.0f);   // red-500; also record and automation write
    inline static const Colour muted         = error;
    // A yellow at accent lightness reads as olive, so highlights stay light
    inline static const Colour highlight     = Oklch::toColour({0.85f, 0.168f, 100.0f});
    // Behind selected text, under textPrimary: the primary's hue, dark as macOS's selection in dark mode.
    // JUCE halves it in an editor without the keyboard focus, which only darkens it under the light text
    inline static const Colour selection     = Oklch::toColour({0.45f, 0.12f, 240.4f});
};

// Level meter zones
struct Meter {
    inline static const Colour midi = accent(218.0f);
    inline static const Colour low  = Theme::success;
    inline static const Colour mid  = Theme::highlight;
    inline static const Colour high = Theme::error;
};

/** Viz mode's Classic colours, as on an oscilloscope: white traces on black, thin grey rules between. */
struct VizClassic {
    // Literal values: copying juce::Colours here could run before they are set up
    inline static const Colour background = Colour(0xff000000);
    inline static const Colour trace      = Colour(0xffffffff);
    inline static const Colour rule       = Colour(0xff404040);
};

// Timeline specific colors
struct Timeline {
    /** A track's lane, behind its clips, and its header. */
    static Colour lane(bool trackSelected) {
        return trackSelected ? Theme::backgroundSel : Theme::backgroundAlt;
    }

    /** Behind the notes in Viz mode, where they are a display like the scopes, so as deep. */
    inline static const Colour vizLane = Theme::backgroundDark;

    /** The note lanes' rows over a clip's background, which the light rows keep: a dark row darker, and the
        key's root lighter. Neutral, as the notes are in many hues; translucent, so the timeline grid shows
        through. On Viz mode's near-black, a dark row barely differs. */
    inline static const Colour darkLane = Theme::dark.withAlpha(0.15f);
    inline static const Colour rootLane = Theme::light.withAlpha(0.06f);

    inline static const Colour grid         = Palette::slate600;
    inline static const Colour cursor       = Theme::primary;
    inline static const Colour clipBg       = Colour::fromString("#FF3B82F6"); // blue-500
    inline static const Colour clipSelected = Colour::fromString("#FF2563EB"); // blue-600
    /** The loop range on the ruler, and the marks of its ends, triangles on the ruler and lines down the tracks:
        lit while looping, dim while not. */
    inline static const Colour loopOn       = Theme::primary.withAlpha(0.45f);
    inline static const Colour loopOff      = Palette::slate700;
    inline static const Colour loopEndOn    = Theme::primary;
    inline static const Colour loopEndOff   = Palette::slate400;

    // Track colors array
    static inline const std::array<Colour, 8> trackColors = {
        Palette::blue500,
        Palette::emerald500,
        Palette::violet500,
        Palette::amber500,
        Palette::pink500,
        Palette::cyan500,
        Palette::lime500,
        Palette::orange500,
    };

    static inline const std::array<Colour, 3> trackGridTickColors = {
        Palette::slate400.withAlpha(0.1f),
        Palette::slate400.withAlpha(0.33f),
        Palette::slate400.withAlpha(0.66f),
    };

    static inline const std::array<Colour, 3> trackGridLabelColors = {
        Palette::slate600,
        Palette::slate500,
        Palette::slate400,
    };
};

// PSG specific colors
struct PSG {
    // Channel and envelope colours at the accent level; hues are near
    // orange-400, emerald-500, indigo-400 and purple-400 (green nudged to 152
    // to reach the shared chroma)
    inline static const auto A   = accent(55.0f);
    inline static const auto B   = accent(152.0f);
    inline static const auto C   = accent(276.9f);

    // Notes two channels play at once: yellow-500, pink-500 and cyan-500 hues
    inline static const auto AB  = accent(82.7f);
    inline static const auto AC  = accent(352.7f);
    inline static const auto BC  = accent(218.0f);

    inline static const auto Env = accent(307.1f);
    inline static const auto Mix = Palette::slate500;

    // What no channel owns that a timer writes, the mixer and the noise period: the accents' lightness, no hue
    inline static const auto Grey = Oklch::toColour({accentLightness, 0.0f, 0.0f});
};

} // namespace Colors

/** The type scale, in point heights, which set the em. FontOptions(h) sets ascent plus descent
    instead, so its sizes fall between these. At caption, body and title Inter's caps and x-height
    land on pixel edges on macOS, on Retina screens and at 1x; 14 blurs its caps. */
namespace Fonts {
inline constexpr float caption = 10.5f;   // legends, clip headers, rulers, labels of grids and meters
                                          // (not "small": Windows headers #define small as char)
inline constexpr float body    = 12.0f;   // dialogs, tooltips, buttons
inline constexpr float menu    = 13.25f;  // popup menus, where 12 reads small; sharp on Retina screens
inline constexpr float title   = 16.0f;   // the empty window's hint
inline constexpr float readout = 15.8f;   // the transport's numbers, Iosevka Aile Semibold
inline constexpr float mono    = 11.75f;  // Iosevka Fixed as tall as body text
inline constexpr float monoSmall = 9.2f;  // Iosevka Fixed in the register lanes, its one size sharp at 1x and 2x

/** Inter, the UI's font, at a point height of the scale. */
inline FontOptions ui(float pointHeight) { return FontOptions().withPointHeight(pointHeight); }

/** The largest step of the scale no taller than pointHeight, for text sized by its control;
    below caption, pointHeight itself, so a squeezed control still fits its text. */
inline float fit(float pointHeight) {
    for (float step : {title, body, caption})
        if (pointHeight >= step)
            return step;
    return pointHeight;
}
} // namespace Fonts

/** Gaps by what they separate, on a 4 px grid: the closer two things belong, the smaller the gap
    between them, so the layout shows the hierarchy. Name the relationship, not the size. */
namespace Space {
inline constexpr int inset   = 4;   // text and icons from their own control's edge
inline constexpr int tight   = 4;   // a label to its value; the parts of one control
inline constexpr int related = 8;   // siblings in a group: transport buttons, a panel's rows, devices
inline constexpr int apart   = 12;  // items that each stand alone in a row: the transport's readouts
inline constexpr int group   = 24;  // groups within a bar
inline constexpr int margin  = 8;   // a panel's edges and between panels; a popup's padding
inline constexpr int dialog  = 16;  // a dialog's or window's content from its edges
} // namespace Space

/** Sizes of controls, so rows of them line up from window to window. */
namespace Controls {
inline constexpr int height       = 24;   // combo boxes, text boxes and buttons in a row of controls
inline constexpr int actionHeight = 28;   // a dialog's action buttons
inline constexpr int actionWidth  = 100;
} // namespace Controls

/** drawVerticalLine() `width` whole pixels wide, centred on column x. */
inline void fillVerticalLine(Graphics& g, int x, float top, float bottom, int width = 1) {
    g.fillRect(Rectangle<float>((float) (x - width / 2), top, (float) width, bottom - top));
}

/** drawHorizontalLine() `width` whole pixels tall, centred on row y. */
inline void fillHorizontalLine(Graphics& g, int y, float left, float right, int width = 1) {
    g.fillRect(Rectangle<float>(left, (float) (y - width / 2), right - left, (float) width));
}

class MoLookAndFeel : public LookAndFeel_V4 {
public:

    struct TimelineGridTick {
        int x;
        size_t level; // 0: finest, 1: coarse, 2: coarser
        String label;
    };

    MoLookAndFeel();

    Typeface::Ptr getTypefaceForFont(const Font& font) override;

private:
    Typeface::Ptr interRegularTypeface_;
    Typeface::Ptr interBoldTypeface_;
    Typeface::Ptr iosevkaRegularTypeface_;
    Typeface::Ptr iosevkaSemiBoldTypeface_;
    Typeface::Ptr iosevkaFixedTypeface_;

public:


    // Helper method to debug current color scheme
    void debugColourScheme();

    // Custom drawing methods
    void drawButtonBackground(Graphics& g, Button& button,
                            const Colour& backgroundColour,
                            bool shouldDrawButtonAsHighlighted,
                            bool shouldDrawButtonAsDown) override;

    Font getSmallFont(float pointHeigth);

    Font getComboBoxFont(ComboBox& box) override;

    float getPopupMenuItemFontProportion();

    Font getPopupMenuFont() override;

    void drawPopupMenuItem(Graphics& g, const Rectangle<int>& area,
                           const bool isSeparator, const bool isActive, const bool isHighlighted,
                           const bool isTicked, const bool hasSubMenu,
                           const String& text, const String& shortcutKeyText,
                           const Drawable* icon, const Colour* const textColourToUse) override;

    PopupMenu::Options getOptionsForComboBoxPopupMenu(ComboBox& box, Label& label) override;

    float getComboBoxPopupMenuItemHeight(Label& label);

    void getIdealPopupMenuItemSize(const String& text, const bool isSeparator,
                                  int standardMenuItemHeight,
                                  int& idealWidth, int& idealHeight) override;

    /** A button's text grows with its height, but past body only for a button marked with setLargeText:
        a dialog's actions, the AY channels' letters. Buttons in a row of controls stay as small as the
        labels beside them. */
    Font getTextButtonFont(TextButton&, int buttonHeight) override;

    /** A label at JUCE's default height, 15, which nothing asks for on purpose, is body text. */
    Font getLabelFont(Label& label) override;

    /** JUCE's tick box, with its text at body size or smaller. */
    void drawToggleButton(Graphics& g, juce::ToggleButton& button, bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;
    static void setLargeText(Button& button) { button.getProperties().set(largeTextProperty, true); }
    static constexpr const char* largeTextProperty = "largeText";

    /** Has a knob show that its value is moved, down and up from it: times the one range, plus the other. */
    static void setMovedRange(Slider&, Range<float> factor, Range<float> added);
    /** Has a button or a box, whose text says so, show that something else sets its value. */
    static void setTakenOver(Component&, bool);

    void drawComboBox(Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY, int buttonW,
                      int buttonH, ComboBox&) override;

    void drawButtonText(Graphics& g,
                        TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;

    void drawClip(Graphics& g, const Rectangle<int>& bounds,
                 bool isSelected, const Colour& clipColor);

    static TextLayout layoutTooltipText(TypefaceMetricsKind metrics, const String& text, Colour colour) noexcept;
    /** A tooltip's text from its edges: a popup's padding across, a control's inset down, for one line. */
    static constexpr int tooltipPadX = Space::margin, tooltipPadY = Space::inset;

    Rectangle<int> getTooltipBounds(const String& tipText, Point<int> screenPos, Rectangle<int> parentArea) override;

    /** Where a hover of that size goes: beside the mouse towards the centre of the area, and above or below the rows it
        is to leave free, which have the mouse's own in them. */
    static Rectangle<int> placeHover(int width, int height, Point<int> mouse, Rectangle<int> area, Range<int> freeRows);

    // Slider specific LookAndFeel overrides
    void drawRotarySlider(Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, Slider& slider) override;

    int getSliderThumbRadius(Slider& slider) override;

    /** The value's bubble is level with the slider: above and below it is the tooltip's place. */
    int getSliderPopupPlacement(Slider&) override { return BubbleComponent::left | BubbleComponent::right; }

    void drawGroupComponentOutline(Graphics& g, int width, int height,
                                   const String& text, const Justification& position, GroupComponent& group) override;

    // Custom tooltip drawing
    void drawTooltip(Graphics& g, const String& text, int width, int height) override;

    void drawProgressBar(Graphics& g, ProgressBar& bar, int width, int height, double progress,
                         const String& textToShow) override;

    // Timeline specific drawing methods
    void drawTimelineCursor(Graphics& g, float position, int height);

    /** The lines of a time grid down `bounds`, each `lineWidth` whole pixels wide and in the colour of its
        tick's level; a tick's x is from the left of `bounds`. Static: it draws the same whatever look is set,
        so a painter needs no app to ask for one. */
    static void drawTimelineGrid(Graphics& g, const Rectangle<int>& bounds,
                                 const std::vector<TimelineGridTick>& ticks, int lineWidth = 1);

};

//==============================================================================
// Readout specific LookAndFeel subclass
//==============================================================================
class ReadoutLookAndFeel : public MoLookAndFeel {
public:
    ReadoutLookAndFeel();

    // Font override methods for different UI elements
    Font getSliderPopupFont(Slider& slider) override;
    Label* createSliderTextBox(Slider& slider) override;

    Font getNumericReadoutFont() const;
    void setupReadoutLabel(Label& label);
    void setupNumericTextEditor(TextEditor& editor) const;
};

}  // namespace MoTool
