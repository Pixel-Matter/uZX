#include "AboutDialog.h"

#include <limits>
#include "../../version.h"
#include "controllers/App.h"
#include <cmath>

using namespace juce;
namespace te = tracktion;

namespace MoTool {

MultiLineTextComponent::MultiLineTextComponent() {
    setInterceptsMouseClicks(false, false);
    setWantsKeyboardFocus(false);
    setOpaque(false);
}

void MultiLineTextComponent::setText(const String& text) {
    if (text_ == text) {
        return;
    }

    text_ = text;
    invalidateLayout();
    repaint();
}

void MultiLineTextComponent::setFont(Font font) {
    if (font_ == font) {
        return;
    }

    font_ = font;
    invalidateLayout();
    repaint();
}

void MultiLineTextComponent::setColour(Colour colour) {
    if (colour_ == colour) {
        return;
    }

    colour_ = colour;
    repaint();
}

void MultiLineTextComponent::setJustification(Justification justification) {
    if (justification_ == justification) {
        return;
    }

    justification_ = justification;
    invalidateLayout();
    repaint();
}

void MultiLineTextComponent::setLineSpacing(float lineSpacing) {
    if (lineSpacingFactor_ == lineSpacing) {
        return;
    }

    lineSpacingFactor_ = lineSpacing;
    invalidateLayout();
    repaint();
}

void MultiLineTextComponent::setPadding(BorderSize<int> padding) {
    if (contentPadding_ == padding) {
        return;
    }

    contentPadding_ = padding;
    invalidateLayout();
    repaint();
}

int MultiLineTextComponent::getPreferredHeight(int width) {
    refreshLayout(width);

    const auto contentHeight = layout_.getNumLines() > 0
        ? layout_.getHeight()
        : 0.0f;

    return contentPadding_.getTopAndBottom() + static_cast<int>(std::ceil(contentHeight));
}

void MultiLineTextComponent::paint(Graphics& g) {
    refreshLayout(getWidth());

    if (layout_.getNumLines() == 0) {
        return;
    }

    auto area = contentPadding_.subtractedFrom(getLocalBounds()).toFloat();
    layout_.draw(g, area);
}

void MultiLineTextComponent::resized() {
    refreshLayout(getWidth());
}

void MultiLineTextComponent::refreshLayout(int width) {
    if (width <= 0) {
        layout_ = TextLayout {};
        layoutWidth_ = width;
        return;
    }

    if (width == layoutWidth_) {
        return;
    }

    layoutWidth_ = width;

    const auto availableWidth = jmax(0, width - contentPadding_.getLeftAndRight());

    if (availableWidth <= 0 || text_.isEmpty()) {
        layout_ = TextLayout {};
        return;
    }

    AttributedString attributed;
    attributed.setJustification(justification_);
    const auto extraSpacing = lineSpacingFactor_ > 0.0f
        ? jmax(0.0f, (lineSpacingFactor_ - 1.0f) * font_.getHeight())
        : 0.0f;
    attributed.setLineSpacing(extraSpacing);
    attributed.append(text_, font_, colour_);

    layout_.createLayout(attributed, static_cast<float>(availableWidth));
}

void MultiLineTextComponent::invalidateLayout() {
    layoutWidth_ = -1;
    layout_ = TextLayout {};
}

ScrollerComponent::ScrollerComponent(String text)
    : text_(std::move(text)) {
    setInterceptsMouseClicks(false, false);
}

void ScrollerComponent::advance(double timestampSec) {
    static constexpr double pixelsPerSecond = 50.0, holdSec = 5.0;
    if (startSec_ < 0.0)
        startSec_ = timestampSec;
    const auto elapsed = timestampSec - startSec_ - holdSec;
    if (elapsed <= 0.0)
        return;
    offset_ = elapsed * pixelsPerSecond - fadeWidth;
    repaint();
}

void ScrollerComponent::paint(Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    const float loop = GlyphArrangement::getStringWidth(font_, text_) + bounds.getWidth() * 0.5f;
    g.setFont(font_);
    g.setColour(Colors::Theme::textPrimary);
    for (auto left = -(float) std::fmod(offset_, (double) loop); left < bounds.getRight(); left += loop)
        g.drawText(text_, bounds.withX(left).withWidth(loop), Justification::centredLeft, false);

    const auto background = Colors::Theme::backgroundAlt;  // the dialog's
    g.setGradientFill({background, 0.0f, 0.0f, background.withAlpha(0.0f), fadeWidth, 0.0f, false});
    g.fillRect(bounds.withWidth(fadeWidth));
    g.setGradientFill({background.withAlpha(0.0f), bounds.getRight() - fadeWidth, 0.0f,
                       background, bounds.getRight(), 0.0f, false});
    g.fillRect(bounds.withTrimmedLeft(bounds.getWidth() - fadeWidth));
}

static std::unique_ptr<Drawable> createAppLogo() {
    switch (MoToolApp::getTarget()) {
        case MoToolApp::Target::uZXPlayer:
            return Drawable::createFromImageData(BinaryData::icon_player_svg, BinaryData::icon_player_svgSize);
        case MoToolApp::Target::uZXStudio:
            return Drawable::createFromImageData(BinaryData::icon_studio_svg, BinaryData::icon_studio_svgSize);
        default:
            return {};
    }
}

AboutDialogComponent::AboutDialogComponent()
    : companyLogo_(Drawable::createFromImageData(BinaryData::pixel_matter_logo_svg,
                                                 BinaryData::pixel_matter_logo_svgSize)),
      appLogo_(createAppLogo()),
      greets_(String("Greets to diver, spke, n1k-o, bfox, wbcbz7, Pator, Megus, Volutar, fatalsnipe, EA, Chiyoko,")
              + " Abstract 64, Natt, Alex Winston, Rei8bit, oisee, Otomata Labs"
              + " and all ZX Spectrum musicians and demosceners!") {
    setOpaque(true);

    titleLabel_.setText(JUCEApplication::getInstance()->getApplicationName(), dontSendNotification);
    titleLabel_.setFont(FontOptions(40.0f, Font::bold));
    titleLabel_.setBorderSize({});
    titleLabel_.setColour(Label::textColourId, Colors::Theme::textPrimary);
    addAndMakeVisible(titleLabel_);

    for (auto* link : {&websiteLink_, &githubLink_}) {
        link->setTooltip(link->getURL().toString(false));
        link->setColour(HyperlinkButton::textColourId, Colors::Theme::primary);
        addAndMakeVisible(*link);
    }

    StringArray infoLines;
    auto version = "Version " + MoToolApp::getReleaseVersion();
    auto channelStr = String::fromUTF8(MoTool::Build::channel);

    auto coreInfo = String("core ") + MoTool::Build::coreVersion;
    auto gitHash = String::fromUTF8(MoTool::Build::gitHash);
    if (channelStr.isNotEmpty() && gitHash.isNotEmpty()) {
        coreInfo += "+" + gitHash;
    }
    if (MoTool::Build::gitDirty) {
        coreInfo += "-dirty";
    }
    version += " (" + coreInfo + ")";

    infoLines.add(version);

    const auto buildTimestamp = String::fromUTF8(MoTool::Build::buildTimestamp);
    if (channelStr.isNotEmpty() && buildTimestamp.isNotEmpty()) {
        infoLines.add("Built at " + buildTimestamp);
    }

    infoLines.add(String("Powered by ") + SystemStats::getJUCEVersion()
                  + " and Tracktion Engine " + MoTool::Build::tracktionVersion);
    infoLines.add("Includes ayumi library by Peter Sovietov (true-grue)");
    infoLines.add("Opens tracker modules with zxtune by Vitamin/CAIG");

    infoText_.setFont(Fonts::ui(Fonts::body));
    infoText_.setColour(Colors::Theme::textPrimary);
    infoText_.setJustification(Justification::centred);
    infoText_.setLineSpacing(1.5f);
    infoText_.setPadding(BorderSize<int>(4, 0, 4, 0));
    auto infoContent = infoLines.joinIntoString("\n");
    infoText_.setText(infoContent);
    addAndMakeVisible(infoText_);
    addAndMakeVisible(greets_);

    auto year = buildTimestamp.substring(0, 4);
    copyrightLabel_.setText(String::fromUTF8("© 2025–") + year + " "
                            + String::fromUTF8(ProjectInfo::companyName), dontSendNotification);
    copyrightLabel_.setJustificationType(Justification::centred);
    copyrightLabel_.setColour(Label::textColourId, Colors::Theme::textSecondary);
    addAndMakeVisible(copyrightLabel_);

    closeButton_.setButtonText("Cool");
    MoLookAndFeel::setLargeText(closeButton_);
    closeButton_.onClick = [this] {
        if (auto* window = findParentComponentOfClass<DialogWindow>())
            window->exitModalState(0);
    };
    closeButton_.setColour(TextButton::buttonColourId, Colors::Theme::primary);
    closeButton_.setColour(TextButton::textColourOffId, Colors::Theme::background);
    addAndMakeVisible(closeButton_);

    setSize(420, layOut(420));  // as tall as its content
}

void AboutDialogComponent::paint(Graphics& g) {
    g.fillAll(Colors::Theme::backgroundAlt);
    companyLogo_->drawWithin(g, companyLogoArea_.toFloat(), RectanglePlacement::centred, 1.0f);
    if (appLogo_ != nullptr)
        appLogo_->drawWithin(g, appLogoArea_.toFloat(), RectanglePlacement::centred, 1.0f);
}

void AboutDialogComponent::resized() {
    layOut(getWidth());
}

int AboutDialogComponent::layOut(int width) {
    // Each row is its text with about 4 px above and below, as the info lines' 1.5 spacing gives them; groups are
    // `gap` apart, so the space between groups and around them reads as one 20 px.
    static constexpr int gap = Space::apart;  // between sections, each standing alone
    auto bounds = Rectangle<int>(width, std::numeric_limits<int>::max() / 2).reduced(Space::dialog);

    bounds.removeFromTop(Space::related);
    companyLogoArea_ = bounds.removeFromTop(44).withSizeKeepingCentre(92, 44);  // a pixel of the logo is one here

    bounds.removeFromTop(Space::group);
    const int logoSize = appLogo_ != nullptr ? 56 : 0;
    const int logoGap = appLogo_ != nullptr ? Space::apart : 0;
    const auto title = titleLabel_.getText();
    const int titleWidth = GlyphArrangement::getStringWidthInt(titleLabel_.getFont(), title) + 1;
    auto titleArea = bounds.removeFromTop(56).withSizeKeepingCentre(logoSize + logoGap + titleWidth, 56);
    appLogoArea_ = titleArea.removeFromLeft(logoSize);
    titleArea.removeFromLeft(logoGap);
    titleLabel_.setBounds(titleArea.translated(0, -1));  // its capitals level with the logo's letters

    bounds.removeFromTop(gap);
    websiteLink_.setBounds(bounds.removeFromTop(24));
    githubLink_.setBounds(bounds.removeFromTop(24));

    bounds.removeFromTop(gap);
    infoText_.setBounds(bounds.removeFromTop(jmax(infoText_.getPreferredHeight(bounds.getWidth()), 0)));

    bounds.removeFromTop(gap);
    greets_.setBounds(bounds.removeFromTop(22));

    bounds.removeFromTop(gap);
    copyrightLabel_.setBounds(bounds.removeFromTop(24));

    bounds.removeFromTop(gap);
    const auto buttonArea = bounds.removeFromTop(Controls::actionHeight);
    closeButton_.setBounds(buttonArea.withSizeKeepingCentre(Controls::actionWidth, Controls::actionHeight));

    return buttonArea.getBottom() + Space::dialog;
}

} // namespace MoTool
