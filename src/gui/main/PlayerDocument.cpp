#include "PlayerDocument.h"

#include "../../controllers/App.h"
#include "../../controllers/PlayerController.h"
#include "../../util/Helpers.h"

#include <algorithm>

namespace MoTool {

//==============================================================================
/** What Viz mode can show, a line per key with the choice shown lit, and how to leave: on top for
    a moment, then fading. The scopes' line is dim while there are no scopes to arrange. */
class VizHint : public Component,
                private Timer
{
public:
    explicit VizHint(const VizOptions& shown)
        : lines_ {{{VizOptions::layoutNames, (int) shown.layout, "V", true},
                   {VizOptions::scopesNames, (int) shown.scopes, "S", shown.showsScopes()}}} {
        setInterceptsMouseClicks(false, false);
        int width = GlyphArrangement::getStringWidthInt(smallFont(), leave);
        for (auto& line : lines_)
            width = jmax(width, namesWidth(line.names) + gap + keyWidth);
        setSize(width + pad * 4, pad * 2 + lineHeight * (int) lines_.size() + leaveHeight);
        startTimer(shownMs);
    }

    void paint(Graphics& g) override {
        g.setColour(Colors::Theme::dark.withAlpha(0.8f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), (float) pad);

        auto r = getLocalBounds().reduced(pad * 2, pad);
        for (auto& line : lines_) {
            auto row = r.removeFromTop(lineHeight);
            // the options not chosen are to be read (4.5:1 and more); a line with nothing to arrange is off
            const auto dim = line.active ? Colors::Theme::textSecondary
                                         : Colors::Theme::textDisabled.withMultipliedAlpha(0.5f);
            g.setFont(nameFont());
            g.setColour(line.active ? Colors::Theme::textSecondary : dim);
            g.drawText(line.key, row.removeFromRight(keyWidth), Justification::centredRight);
            for (int i = 0; i < line.names.size(); ++i) {
                const int width = GlyphArrangement::getStringWidthInt(nameFont(), line.names[i]);
                g.setColour(i == line.shown && line.active ? Colors::Theme::textPrimary : dim);
                g.drawText(line.names[i], row.removeFromLeft(width), Justification::centredLeft);
                row.removeFromLeft(gap);
            }
        }
        g.setFont(smallFont());
        g.setColour(Colors::Theme::textSecondary);
        g.drawText(leave, r, Justification::centred);
    }

private:
    struct Line
    {
        StringArray names;
        int shown;
        String key;
        bool active;
    };

    void timerCallback() override {
        stopTimer();
        Desktop::getInstance().getAnimator().fadeOut(this, 400);
    }

    static Font nameFont() { return Fonts::ui(Fonts::body); }
    static Font smallFont() { return Fonts::ui(Fonts::caption); }
    static int namesWidth(const StringArray& names) {
        int width = gap * (names.size() - 1);
        for (auto& name : names)
            width += GlyphArrangement::getStringWidthInt(nameFont(), name);
        return width;
    }

    static constexpr int pad = Space::margin, gap = Space::group, keyWidth = 16, lineHeight = 24, leaveHeight = 20, shownMs = 2500;
    inline static const String leave = "Esc leaves";
    const std::array<Line, 2> lines_;
};

//==============================================================================
PlayerDocumentComponent::PlayerDocumentComponent(te::Edit& edit, EditViewState& evs)
    : editViewState_ {evs}
    , transportBar_ {evs, {.showRecord = false, .showAutomation = false, .showProjectTuning = false,
                           .readoutsNeedClips = true}}
    , editComponent_ {edit, evs, {.showEditingPanels = false, .autoFitTrackHeights = true, .transparentClips = true, .disableClipSelection = true}}
{
    if (! evs.vizMode)
        addAndMakeVisible(transportBar_);
    addAndMakeVisible(editComponent_);
}

PlayerDocumentComponent::~PlayerDocumentComponent() {}

void PlayerDocumentComponent::showVizHint() {
    if (! editViewState_.vizMode)
        return;
    vizHint_ = std::make_unique<VizHint>(editViewState_.vizOptions);
    addAndMakeVisible(*vizHint_);
    resized();
}

void PlayerDocumentComponent::paint(Graphics& g) {
    if (editViewState_.isVizClassic())  // the margin at the left, black like the rest
        g.fillAll(Colors::VizClassic::background);
}

void PlayerDocumentComponent::resized() {
    auto r = getLocalBounds();
    if (transportBar_.isVisible())
        transportBar_.setBounds(r.removeFromTop(TransportBar::height));
    editComponent_.setBounds(r.withTrimmedLeft(Space::margin));
    if (vizHint_ != nullptr)
        vizHint_->setTopLeftPosition((getWidth() - vizHint_->getWidth()) / 2, 24);
}

bool PlayerDocumentComponent::isInterestedInFileDrag(const StringArray& files) {
    return std::ranges::any_of(files, [](const String& path) {
        return Helpers::isTuneFile(File(path)) || File(path).hasFileExtension("uzx");
    });
}

void PlayerDocumentComponent::fileDragEnter(const StringArray&, int, int) {
    fileDragOver_ = true;  // only called for files isInterestedInFileDrag accepts
    repaint();
}

void PlayerDocumentComponent::fileDragExit(const StringArray&) {
    fileDragOver_ = false;
    repaint();
}

void PlayerDocumentComponent::paintOverChildren(Graphics& g) {
    if (! fileDragOver_)
        return;
    g.setColour(Colors::Theme::primary);
    g.drawRect(getLocalBounds(), 3);
}

void PlayerDocumentComponent::filesDropped(const StringArray& paths, int /*x*/, int /*y*/) {
    fileDragOver_ = false;
    repaint();
    Array<File> files;
    for (auto& path : paths)
        files.add(File(path));
    MoToolApp::getPlayerController().handleOpenFiles(files);
}

}  // namespace MoTool
