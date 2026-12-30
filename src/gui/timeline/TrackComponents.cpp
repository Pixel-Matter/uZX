#include "TrackComponents.h"
#include "PsgClipComponent.h"
#include "../devices/TrackDevicesPanel.h"
#include "../../plugins/uZX/aychip/AYPluginEditor.h"

#include "../common/LookAndFeel.h"

namespace te = tracktion;
using namespace std::literals;
using namespace juce;

namespace MoTool {

//==============================================================================
TrackHeaderComponent::TrackHeaderComponent(EditViewState& evs, te::Track::Ptr t)
    : editViewState(evs)
    , track(t)
{
    ::Helpers::addAndMakeVisible(*this, { &trackName, &armButton, &muteButton, &soloButton, &inputButton });
    for (auto* button : {&armButton, &muteButton, &soloButton, &inputButton})
        button->setWantsKeyboardFocus(false);  // the keys stay with playback and the commands (docs/ux.md)

    armButton.setColour( TextButton::buttonOnColourId, Colors::Theme::muted);
    muteButton.setColour(TextButton::buttonOnColourId, Colors::Theme::muted);
    soloButton.setColour(TextButton::buttonOnColourId, Colors::Theme::soloed);

    // TODO move to L&f for Label font
    trackName.setFont(trackName.getFont().withPointHeight(Fonts::body).withExtraKerningFactor(0.03f));

    trackName.setText(t->getName(), dontSendNotification);
    trackName.setEditable(false, true, true);
    trackName.onTextChange = [this] {
        if (trackName.getText() != track->getName()) {
            track->setName(trackName.getText());
        }
    };
    trackName.setTooltip("Double-click to rename track");
    trackName.addMouseListener(this, false);

    // TODO move all the logic to TrackViewModel
    if (auto at = dynamic_cast<te::AudioTrack*>(track.get())) {
        inputButton.onClick = [this, at] {
            PopupMenu m;

            if (EngineHelpers::trackHasInput(*at)) {
                // Add monitor mode submenu
                for (auto instance : at->edit.getAllInputDevices()) {
                    if (instance->getTargets().contains(at->itemID)) {
                        auto currentMode = instance->getInputDevice().getMonitorMode();
                        m.addItem(1000, "Monitoring Off", true, currentMode == te::InputDevice::MonitorMode::off);
                        m.addItem(1001, "Monitoring Auto", true, currentMode == te::InputDevice::MonitorMode::automatic);
                        m.addItem(1002, "Monitoring On", true, currentMode == te::InputDevice::MonitorMode::on);

                        m.addSeparator();
                        break;
                    }
                }
            }

            int id = 1;
            for (auto instance : at->edit.getAllInputDevices()) {
                if (instance->getInputDevice().getDeviceType() == te::InputDevice::waveDevice) {
                    bool ticked = instance->getTargets().contains(at->itemID);
                    m.addItem(id++, instance->getInputDevice().getName(), true, ticked);
                }
            }

            m.addSeparator();

            id = 100;
            for (auto instance : at->edit.getAllInputDevices()) {
                if (instance->getInputDevice().isMidi()) {
                    bool ticked = instance->getTargets().contains(at->itemID);
                    m.addItem(id++, instance->getInputDevice().getName(), true, ticked);
                }
            }

            int res = m.show();

            if (res >= 1000) {  // Handle monitor mode selection
                te::InputDevice::MonitorMode newMode;
                switch (res) {
                    case 1000: newMode = te::InputDevice::MonitorMode::off; break;
                    case 1001: newMode = te::InputDevice::MonitorMode::automatic; break;
                    case 1002: newMode = te::InputDevice::MonitorMode::on; break;
                    default: newMode = te::InputDevice::MonitorMode::automatic; break;
                }

                // Set monitor mode for all input devices assigned to this track
                for (auto instance : at->edit.getAllInputDevices()) {
                    if (instance->getTargets().contains(at->itemID)) {
                        instance->getInputDevice().setMonitorMode(newMode);
                    }
                }
            } else if (res >= 100) {  // midi devices
                int id = 100;
                for (auto instance : at->edit.getAllInputDevices()) {
                    if (instance->getInputDevice().isMidi()) {
                        if (id == res) {
                            // Toggle: if already assigned, remove it; otherwise, set it
                            if (instance->getTargets().contains(at->itemID)) {
                                [[ maybe_unused ]] auto result = instance->removeTarget(at->itemID, &at->edit.getUndoManager());
                            } else {  // set it
                                // Remove any existing MIDI device assignments except all_midi_in
                                for (auto existingInstance : at->edit.getAllInputDevices()) {
                                    if (existingInstance->getInputDevice().isMidi() &&
                                        existingInstance->getTargets().contains(at->itemID) &&
                                        (
                                            existingInstance->getInputDevice().getDeviceID() == "all_midi_in" ||
                                            instance->getInputDevice().getDeviceID() == "all_midi_in"
                                        ))
                                    {
                                        [[ maybe_unused ]] auto result = existingInstance->removeTarget(at->itemID, &at->edit.getUndoManager());
                                    }
                                }
                                [[ maybe_unused ]] auto result = instance->setTarget(at->itemID, false, &at->edit.getUndoManager(), 0);
                            }
                        }
                        id++;
                    }
                }
            } else if (res >= 1) {  // wave devices
                int id = 1;
                for (auto instance : at->edit.getAllInputDevices()) {
                    if (instance->getInputDevice().getDeviceType() == te::InputDevice::waveDevice) {
                        if (id == res) {
                            // Toggle: if already assigned, remove it; otherwise, set it
                            if (instance->getTargets().contains(at->itemID)) {
                                [[ maybe_unused ]] auto result = instance->removeTarget(at->itemID, &at->edit.getUndoManager());
                            } else {
                                [[ maybe_unused ]] auto result = instance->setTarget(at->itemID, false, &at->edit.getUndoManager(), 0);
                            }
                        }
                        id++;
                    }
                }
            }
        };
        armButton.onClick = [this, at] {
            EngineHelpers::armTrack(*at, ! EngineHelpers::isTrackArmed(*at));
            armButton.setToggleState(EngineHelpers::isTrackArmed(*at), dontSendNotification);
        };
        muteButton.onClick = [at] { at->setMute(!at->isMuted(false)); };
        soloButton.onClick = [at] { at->setSolo(!at->isSolo(false)); };

        armButton.setToggleState(EngineHelpers::isTrackArmed(*at), dontSendNotification);
    } else {
        armButton.setVisible(false);
        muteButton.setVisible(false);
        soloButton.setVisible(false);
    }

    track->state.addListener(this);
    inputsState = track->edit.state.getChildWithName(te::IDs::INPUTDEVICES);
    inputsState.addListener(this);

    valueTreePropertyChanged(track->state, te::IDs::mute);
    valueTreePropertyChanged(track->state, te::IDs::solo);
    valueTreePropertyChanged(inputsState, te::IDs::targetIndex);
}

TrackHeaderComponent::~TrackHeaderComponent() {
    track->state.removeListener(this);
    trackName.removeMouseListener(this);
}

void TrackHeaderComponent::valueTreePropertyChanged(juce::ValueTree& v, const juce::Identifier& i) {
    if (te::TrackList::isTrack(v)) {
        if (i == te::IDs::mute)
            muteButton.setToggleState((bool)v[i], dontSendNotification);
        else if (i == te::IDs::solo)
            soloButton.setToggleState((bool)v[i], dontSendNotification);
        else if (i == te::IDs::name)
            trackName.setText(v[i], dontSendNotification);
    } else if (v.hasType (te::IDs::INPUTDEVICES)
              || v.hasType (te::IDs::INPUTDEVICE)
              || v.hasType (te::IDs::INPUTDEVICEDESTINATION)) {
        if (auto at = dynamic_cast<te::AudioTrack*>(track.get())) {
            armButton.setEnabled (EngineHelpers::trackHasInput(*at));
            armButton.setToggleState (EngineHelpers::isTrackArmed(*at), dontSendNotification);
        }
    }
}

void TrackHeaderComponent::valueTreeChildAdded(ValueTree&, ValueTree& c) {
    if (c.hasType(te::IDs::INPUTDEVICEDESTINATION)) {
        if (auto at = dynamic_cast<te::AudioTrack*>(track.get())) {
            if (c.getProperty(te::IDs::targetID) == at->itemID) {
                armButton.setEnabled(EngineHelpers::trackHasInput(*at));
                armButton.setToggleState(EngineHelpers::isTrackArmed(*at), dontSendNotification);
            }
        }
    }
}

void TrackHeaderComponent::valueTreeChildRemoved(ValueTree&, ValueTree& c, int) {
    if (c.hasType(te::IDs::INPUTDEVICEDESTINATION)) {
        if (auto at = dynamic_cast<te::AudioTrack*>(track.get())) {
            if (c.getProperty(te::IDs::targetID) == at->itemID) {
                armButton.setEnabled(EngineHelpers::trackHasInput(*at));
                armButton.setToggleState(EngineHelpers::isTrackArmed(*at), dontSendNotification);
            }
        }
    }
}

void TrackHeaderComponent::paint(Graphics& g) {
    bool isSelected = editViewState.selectionManager.isSelected(track.get());
    auto bgColor = Colors::Timeline::lane(isSelected);

    g.setColour(bgColor);
    g.fillRect(getLocalBounds().withTrimmedRight(2));
}

void TrackHeaderComponent::mouseDown (const MouseEvent&) {
    editViewState.selectionManager.selectOnly(track.get());
}

void TrackHeaderComponent::resized() {
    auto r = getLocalBounds().reduced(Space::inset, 0);
    trackName.setBounds(r.removeFromTop(8 + roundToInt(trackName.getFont().getHeight())));
    int w = 20;
    r.setHeight(w);
    for (auto* button : {&inputButton, &armButton, &muteButton, &soloButton}) {
        button->setBounds(r.removeFromLeft(w));
        r.removeFromLeft(Space::tight);
    }
}

//==============================================================================
// TrackBodyComponent
//==============================================================================

//==============================================================================
TrackBodyComponent::TrackBodyComponent(EditViewState& evs, TimelineGrid& g, te::Track::Ptr t, TrackPitchAxis& axis)
    : editViewState(evs)
    , track(t)
    , grid(g)
    , pitchAxis(axis)
{
    track->state.addListener(this);
    editViewState.zoom.addListener(this);
    grid.addListener(this);

    track->edit.getTransport().addChangeListener(this);
    editViewState.selectionManager.addChangeListener(this);

    // Not buffered to an image: following the playhead repaints the whole body every frame,
    // and a cache only adds a full-size clear and copy to each.
    setRepaintsOnMouseActivity(true);
    markAndUpdate(updateClips);
}

TrackBodyComponent::~TrackBodyComponent() {
    track->state.removeListener(this);
    track->edit.getTransport().removeChangeListener(this);
    editViewState.selectionManager.removeChangeListener(this);
    editViewState.zoom.removeListener(this);
    grid.removeListener(this);
}

void TrackBodyComponent::paint(Graphics& g) {
    g.fillAll(getLaneColour(editViewState, editViewState.selectionManager.isSelected(track.get())));

    auto ticks = grid.getTicks();
    MoLookAndFeel::drawTimelineGrid(g, getLocalBounds(), ticks, editViewState.getLineWidth());
}

void TrackBodyComponent::paintOverChildren(Graphics& g) {
    // Clips draw the grid under their contents (ClipComponent::paint); a recording clip has it over
    if (recordingClip != nullptr) {
        const auto clipBounds = recordingClip->getBounds().getIntersection(getLocalBounds());
        for (const auto& tick : grid.getTicks()) {
            if (clipBounds.isEmpty() || tick.level >= Colors::Timeline::trackGridTickColors.size()
                || ! clipBounds.contains(tick.x, clipBounds.getY()))
                continue;
            g.setColour(Colors::Timeline::trackGridTickColors[tick.level]);
            g.drawVerticalLine(tick.x, (float) clipBounds.getY(), (float) clipBounds.getBottom());
        }
    }

    // The ring around a selected clip, outside its header and body
    for (auto* header : clipHeaders) {
        auto& clip = header->getClip();
        if (! editViewState.selectionManager.isSelected(&clip))
            continue;
        constexpr float ring = (float) ClipComponent::ringWidth;
        const auto bounds = header->getBounds().toFloat().withBottom((float) getHeight() - ring).expanded(ring * 0.5f);
        g.setColour(ClipComponent::getRingColour(clip.getColour()));
        g.drawRoundedRectangle(bounds, ClipComponent::cornerSize + ring * 0.5f, ring);
    }
}

void TrackBodyComponent::mouseDown(const MouseEvent& e) {
    if (e.mods.isMiddleButtonDown())
        return;  // view navigation, see EditComponent
    editViewState.selectionManager.selectOnly(track.get());
    track->edit.getTransport().setPosition(grid.playheadTimeAtX(e.x, e.mods));
}

void TrackBodyComponent::changeListenerCallback(ChangeBroadcaster* source) {
    if (source == &editViewState.selectionManager) {
        // TODO repaint only on its own track or clips selection/deselection
        markAndUpdate(updateSelection);
    }
    markAndUpdate(updateRecordClips);
}

void TrackBodyComponent::valueTreePropertyChanged(juce::ValueTree& v, const juce::Identifier& i) {
    if (te::Clip::isClipState(v)) {
        if (i == te::IDs::start || i == te::IDs::length) {
            markAndUpdate(updatePositions);
        }
    }
    if (v.hasType(te::IDs::NOTE) || (v.hasType(te::IDs::MIDICLIP) && i == IDs::instrument))
        markAndUpdate(updateNotes);
}

void TrackBodyComponent::viewRangeChanged() {
    // At once, not deferred: the ruler and the other views repaint now, for the same frame
    resized();
    repaint();
}

void TrackBodyComponent::gridChanged() {
    repaint();
}

static bool hasNotes(const juce::ValueTree& tree) {
    return tree.hasType(te::IDs::NOTE) || tree.hasType(te::IDs::SEQUENCE);
}

void TrackBodyComponent::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree& c) {
    if (te::Clip::isClipState(c))
        markAndUpdate(updateClips);
    else if (hasNotes(c))
        markAndUpdate(updateNotes);
}

void TrackBodyComponent::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree& c, int) {
    if (te::Clip::isClipState(c))
        markAndUpdate(updateClips);
    else if (hasNotes(c))
        markAndUpdate(updateNotes);
}

void TrackBodyComponent::valueTreeChildOrderChanged(juce::ValueTree& v, int a, int b) {
    if (te::Clip::isClipState(v.getChild(a)))
        markAndUpdate(updatePositions);
    else if (te::Clip::isClipState(v.getChild(b)))
        markAndUpdate(updatePositions);
}

void TrackBodyComponent::handleAsyncUpdate() {
    if (compareAndReset(updateClips))
        buildClips();
    if (compareAndReset(updatePositions))
        resized();
    if (compareAndReset(updateRecordClips))
        buildRecordClips();
    if (compareAndReset(updateSelection))
        repaint();
    if (compareAndReset(updateNotes))
        updateMidiClips();
}

Range<int> TrackBodyComponent::getClipBodyRows(const EditViewState& evs, int height) {
    // Inset top and bottom, so a selected clip's ring fits around it
    constexpr int inset = ClipComponent::ringWidth;
    const int top = inset + (evs.showClipHeaders ? ClipHeader::height : 0);
    return {top, jmax(top, height - inset)};
}

void TrackBodyComponent::resized() {
    const auto clipX = [this](te::Clip& c) {
        auto pos = c.getPosition();
        int x1 = roundToInt(editViewState.zoom.timeToX(pos.getStart()));
        int x2 = roundToInt(editViewState.zoom.timeToX(pos.getEnd()));
        return Range<int>(x1, x2);
    };

    const auto rows = getClipBodyRows(editViewState, getHeight());
    for (auto cc : clips) {
        const auto x = clipX(cc->getClip());
        cc->setBounds(x.getStart(), rows.getStart(), x.getLength(), rows.getLength());
    }
    for (auto header : clipHeaders) {
        const auto x = clipX(header->getClip());
        header->setBounds(x.getStart(), ClipComponent::ringWidth, x.getLength(), ClipHeader::height);
    }
}

void TrackBodyComponent::buildClips() {
    clipHeaders.clear();
    clips.clear();

    if (auto ct = dynamic_cast<te::ClipTrack*>(track.get())) {
        for (auto c : ct->getClips()) {
            ClipComponent* cc = nullptr;
            const bool psg = dynamic_cast<PsgClip*>(c) != nullptr;

            if (dynamic_cast<te::WaveAudioClip*>(c))
                cc = new AudioClipComponent(editViewState, grid, c);
            else if (psg)  // must go before MidiClip
                cc = new PsgClipComponent(editViewState, grid, c, pitchAxis);
            else if (dynamic_cast<te::MidiClip*>(c))
                cc = new MidiClipComponent(editViewState, grid, c);
            else
                cc = new ClipComponent(editViewState, grid, c);

            clips.add(cc);
            addAndMakeVisible(cc);

            if (! editViewState.showClipHeaders)
                continue;
            auto* header = psg ? new PsgClipHeader(editViewState, c) : new ClipHeader(editViewState, c);
            clipHeaders.add(header);
            addAndMakeVisible(header);
        }
    }

    resized();
    updateMidiClips();
}

void TrackBodyComponent::updateMidiClips() {
    constexpr int margin = 3;  // keys free above and below the notes
    Range<int> keys;
    for (auto* cc : clips)
        if (auto* midi = dynamic_cast<MidiClipComponent*>(cc))
            for (auto* note : midi->getMidiClip()->getSequence().getNotes()) {
                const auto key = Range<int>::withStartAndLength(note->getNoteNumber(), 1).expanded(margin);
                keys = keys.isEmpty() ? key : keys.getUnionWith(key);
            }

    for (auto* cc : clips)
        if (auto* midi = dynamic_cast<MidiClipComponent*>(cc))
            midi->updateNotes(keys);
}

void TrackBodyComponent::buildRecordClips() {
    bool needed = false;

    if (track->edit.getTransport().isRecording()) {
        for (auto in : track->edit.getAllInputDevices()) {
            if (in->isRecordingActive() && track->itemID == in->getTargets().getFirst()) {
                needed = true;
                break;
            }
        }
    }

    if (needed)
    {
        recordingClip = std::make_unique<RecordingClipComponent> (track, editViewState);
        addAndMakeVisible (*recordingClip);
    }
    else
    {
        recordingClip = nullptr;
    }
}

//==============================================================================
TrackKeysComponent::TrackKeysComponent(EditViewState& evs, te::Track::Ptr t, TrackPitchAxis& axis)
    : editViewState(evs)
    , track(t)
    , pitchAxis(axis)
{
    setInterceptsMouseClicks(false, false);
    editViewState.selectionManager.addChangeListener(this);
    track->edit.engine.getPropertyStorage().getPropertiesFile().addChangeListener(this);
}

TrackKeysComponent::~TrackKeysComponent() {
    track->edit.engine.getPropertyStorage().getPropertiesFile().removeChangeListener(this);
    editViewState.selectionManager.removeChangeListener(this);
}

void TrackKeysComponent::paint(Graphics& g) {
    const auto background = getLaneColour(editViewState, editViewState.selectionManager.isSelected(track.get()));
    g.fillAll(background);
    if (TrackViewState::getPsgView(track->state) != TrackViewState::PsgView::notes)
        return;

    // As tall as the row's clips draw their lanes, and from the same axis
    const auto rows = TrackBodyComponent::getClipBodyRows(editViewState, getHeight());
    if (const auto view = makeLaneView(pitchAxis, static_cast<float>(rows.getLength()), editViewState.getLineWidth())) {
        g.reduceClipRegion(0, rows.getStart(), getWidth(), rows.getLength());
        g.setOrigin(0, rows.getStart());
        auto& engine = track->edit.engine;
        paintNoteKeys(g, *view, pitchAxis.getLanes(), pitchAxis.getKey(), getNoteKeys(engine),
                      getNoteLanes(editViewState), static_cast<float>(getWidth()), background);
    }
}

//==============================================================================
VizScopesGap::VizScopesGap(EditViewState& evs) : editViewState(evs) {
    setMouseCursor(MouseCursor::UpDownResizeCursor);
}

void VizScopesGap::paint(Graphics& g) {
    if (editViewState.isVizClassic()) {
        g.setColour(Colors::VizClassic::rule);
        fillHorizontalLine(g, getHeight() / 2, 0.0f, (float) getWidth(), editViewState.getLineWidth());
    }
}

void VizScopesGap::mouseDrag(const MouseEvent& e) {
    // The scopes take the row from the pointer down; every row follows (EditComponent lays them out again)
    if (auto* row = getParentComponent(); row != nullptr && row->getHeight() > 0) {
        const auto y = e.getEventRelativeTo(row).position.y + (float) getHeight() / 2.0f;
        const auto share = roundToInt(100.0f * ((float) row->getHeight() - y) / (float) row->getHeight());
        editViewState.vizScopesShare =
            jlimit(EditViewState::minVizScopesShare, EditViewState::maxVizScopesShare, share);
    }
}

//==============================================================================
TrackRowComponent::TrackRowComponent(EditViewState& evs, TimelineGrid& g, te::Track::Ptr t)
    : pitchAxis(*t)
    , header(evs, t)
    , keys(evs, t, pitchAxis)
    , body(evs, g, t, pitchAxis)
    , editViewState(evs)
    , track(t)
    , trackViewState(t->state)
    , resizer(this, &trackViewState.getConstrainer(), ResizableEdgeComponent::Edge::bottomEdge)
{
    addAndMakeVisible(header);
    addAndMakeVisible(keys);
    addAndMakeVisible(body);
    addAndMakeVisible(resizer);

    body.setVisible(editViewState.showsNotes());
    if (editViewState.showFooters && editViewState.vizMode) {
        if (auto* chip = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>()) {
            footer = std::make_unique<uZX::AYScopes>(
                *chip, uZX::AYScopes::Look{.classic = editViewState.isVizClassic(),
                                           .sideBySide = editViewState.vizOptions.areScopesSideBySide(),
                                           .lineScale = editViewState.lineScale});
            addAndMakeVisible(*footer);
            addChildComponent(scopesGap);
            scopesGap.setVisible(editViewState.areVizScopesUnderNotes());
        }
    } else if (editViewState.showFooters) {
        auto devices = std::make_unique<TrackDevicesPanel>(editViewState, false);
        devices->setPadding(footerPadding);
        devices->setCurrentTrack(track.get());
        addAndMakeVisible(*devices);
        footer = std::move(devices);
        updateMinimumHeight();
    }

    trackViewState.addListener(this);
    pitchAxis.onChange = [this] {
        keys.repaint();
        body.repaint();
    };
}

TrackRowComponent::~TrackRowComponent() {
    trackViewState.removeListener(this);
}

int TrackRowComponent::getTrackHeight() const noexcept {
    return trackViewState.getHeight();
}

int TrackRowComponent::getMinimumHeight() const {
    if (auto* devices = dynamic_cast<TrackDevicesPanel*>(footer.get()))
        return devices->getMinimumHeight() + dividerHeight_;
    return 0;
}

void TrackRowComponent::updateMinimumHeight() {
    auto& constrainer = trackViewState.getConstrainer();
    constrainer.setMinimumHeight(jmax(constrainer.getMinimumHeight(), getMinimumHeight()));
}

void TrackRowComponent::setDividerHeight(int height) {
    dividerHeight_ = height;
    resizer.setVisible(height > 0);
    updateMinimumHeight();
}

void TrackRowComponent::paint(Graphics& g) {
    // Classic colours draw a rule between rows, as between the scopes
    if (editViewState.isVizClassic() && resizer.isVisible()) {
        g.setColour(Colors::VizClassic::rule);
        const auto gap = resizer.getBounds();  // mid-gap, as the column's
        fillHorizontalLine(g, gap.getCentreY(), (float) gap.getX(), (float) gap.getRight(), editViewState.getLineWidth());
    }
}

void TrackRowComponent::trackViewStateChanged() {
    resized();
    keys.repaint();  // notes or registers
}

void TrackRowComponent::mouseDown(const MouseEvent& e) {
    // The keys take no clicks of their own: a right click on them opens their menu here
    if (e.mods.isPopupMenu() && keys.getBounds().contains(e.getPosition()))
        buildKeysColumnMenu(track->edit.engine).showMenuAsync({});
    else
        editViewState.selectionManager.selectOnly(track.get());
}

Rectangle<int> TrackRowComponent::takeFooterArea(Rectangle<int>& r) {
    if (! editViewState.vizMode)
        return r.removeFromRight(editViewState.getTrackFooterWidth());
    if (! editViewState.showsNotes())
        return footerPadding.subtractedFrom(r);  // the scopes alone take the whole row
    if (editViewState.areVizScopesUnderNotes()) {
        const auto band = r.removeFromBottom(editViewState.getVizScopesHeight(r.getHeight()));
        scopesGap.setBounds(band.withHeight(scopesBandPadding.getTop()));
        return scopesBandPadding.subtractedFrom(band);
    }
    return footerPadding.subtractedFrom(r.removeFromRight(editViewState.getTrackFooterWidth()));
}

void TrackRowComponent::resized() {
    trackViewState.setTrackHeight(getHeight());

    const int headerWidth = editViewState.getTrackHeaderWidth();
    auto r = getLocalBounds();
    resizer.setBounds(r.removeFromBottom(dividerHeight_));

    header.setBounds(r.removeFromLeft(headerWidth));
    header.setVisible(headerWidth > 0);  // the Player's: 0 px wide, its name and buttons were still in the accessibility tree
    if (footer != nullptr)
        footer->setBounds(takeFooterArea(r));
    // As tall as the body, so each key is beside its lane
    keys.setBounds(r.removeFromLeft(editViewState.getTrackKeysWidth()));
    body.setBounds(r);

    // do not remove
    body.resized();
}


//==============================================================================
TrackHeaderOverlayComponent::TrackHeaderOverlayComponent(EditViewState& evs)
    : editViewState (evs)
{
    setInterceptsMouseClicks(false, true);

    editViewState.state.addListener(this);
    setSize(editViewState.getTrackHeaderWidth(), getHeight());
    constrainer.setMinimumWidth(EditViewState::minHeadersWidth);
    constrainer.setMaximumWidth(EditViewState::maxHeadersWidth);
    addAndMakeVisible(resizer);
}

TrackHeaderOverlayComponent::~TrackHeaderOverlayComponent() {
    editViewState.state.removeListener(this);
}

void TrackHeaderOverlayComponent::paint(Graphics&) {
}

void TrackHeaderOverlayComponent::resized() {
    if (editViewState.showHeaders)  // hidden headers are 0 wide: keep the width Studio uses
        editViewState.headersWidth = getWidth();
    auto bounds = getLocalBounds();
    resizer.setBounds(bounds.removeFromRight(2));
}

void TrackHeaderOverlayComponent::valueTreePropertyChanged(juce::ValueTree& s, const juce::Identifier& i) {
    if (i == IDs::headersWidth && s.hasType(IDs::EDITVIEWSTATE)) {
        setSize(editViewState.getTrackHeaderWidth(), getHeight());
        resized();
    }
}


//==============================================================================
TrackFooterOverlayComponent::TrackFooterOverlayComponent(EditViewState& evs)
    : editViewState (evs)
{
    setInterceptsMouseClicks(false, true);
    editViewState.state.addListener(this);
    constrainer.setMinimumWidth(editViewState.vizMode ? EditViewState::minVizScopesWidth : EditViewState::footerWidth);
    addAndMakeVisible(resizer);
}

TrackFooterOverlayComponent::~TrackFooterOverlayComponent() {
    editViewState.state.removeListener(this);
}

void TrackFooterOverlayComponent::paint(Graphics& g) {
    // Classic colours draw the gap before the scopes as a rule, as between the scopes
    if (editViewState.isVizClassic()) {
        g.setColour(Colors::VizClassic::rule);
        fillVerticalLine(g, TrackRowComponent::footerPadding.getLeft() / 2, 0.0f, (float) getHeight(),
                         editViewState.getLineWidth());
    }
}

void TrackFooterOverlayComponent::resized() {
    if (editViewState.showFooters && getWidth() > 0)
        (editViewState.vizMode ? editViewState.vizScopesWidth : editViewState.footersWidth) = getWidth();
    resizer.setBounds(getLocalBounds().removeFromLeft(TrackRowComponent::footerPadding.getLeft()));
}

void TrackFooterOverlayComponent::valueTreePropertyChanged(juce::ValueTree& s, const juce::Identifier& i) {
    if ((i == IDs::vizScopesWidth || i == IDs::footersWidth) && s.hasType(IDs::EDITVIEWSTATE)
        && getParentComponent() != nullptr) {
        const auto width = editViewState.getTrackFooterWidth();
        setBounds(getBounds().withLeft(getRight() - width));
    }
}


//==============================================================================
TracksContainerComponent::TracksContainerComponent(te::Edit& e, EditViewState& evs, TimelineGrid& g)
    : edit(e)
    , editViewState(evs)
    , grid(g)
{
    edit.state.addListener(this);
    editViewState.selectionManager.addChangeListener(this);
    editViewState.zoom.addListener(this);
    grid.addListener(this);

    addAndMakeVisible(trackHeaderOverlay);
    trackHeaderOverlay.setAlwaysOnTop(true);
    trackHeaderOverlay.addComponentListener(this);
    if (hasFooterGap()) {
        addAndMakeVisible(trackFooterOverlay);
        trackFooterOverlay.setAlwaysOnTop(true);
        trackFooterOverlay.addComponentListener(this);
    }

    markAndUpdate(updateTracks);
}

TracksContainerComponent::~TracksContainerComponent() {
    editViewState.zoom.removeListener(this);
    editViewState.selectionManager.removeChangeListener(this);
    edit.state.removeListener(this);
    grid.removeListener(this);
}

void TracksContainerComponent::mouseDown(const MouseEvent& e) {
    if (e.mods.isMiddleButtonDown())
        return;  // view navigation, see EditComponent
    editViewState.selectionManager.deselectAll();

    auto x = e.x - gridRect.getX();
    if (x >= 0 && x < gridRect.getWidth())
        edit.getTransport().setPosition(grid.playheadTimeAtX(x, e.mods));
}

void TracksContainerComponent::setAutoFitTrackHeights(bool enabled) {
    autoFitTrackHeights_ = enabled;
}

static constexpr int minFittedRowHeight = 40;

int TracksContainerComponent::getMinimumHeight() const {
    int height = 0;
    for (auto* row : trackRows)
        height += jmax(minFittedRowHeight, row->getMinimumHeight());
    return height;
}

Array<int> TracksContainerComponent::fitHeights(const Array<int>& current, const Array<int>& minimum, int total) {
    const int n = current.size();
    Array<int> heights(minimum);
    Array<bool> held;
    held.insertMultiple(0, false, n);

    for (bool holding = true; holding;) {
        holding = false;
        int space = total, weight = 0;
        for (int i = 0; i < n; ++i) {
            if (held[i])
                space -= minimum[i];
            else
                weight += jmax(1, current[i]);
        }
        for (int i = 0; i < n; ++i) {
            if (held[i])
                continue;
            heights.set(i, roundToInt((double) space * jmax(1, current[i]) / jmax(1, weight)));
            if (heights[i] < minimum[i]) {
                heights.set(i, minimum[i]);
                held.set(i, true);
                holding = true;
            }
        }
    }

    int above = 0;  // the last row takes the rounding
    for (int i = 0; i < n - 1; ++i)
        above += heights[i];
    heights.set(n - 1, jmax(minimum[n - 1], total - above));
    return heights;
}

int TracksContainerComponent::getIdealHeight() const {
    return std::accumulate (trackRows.begin(), trackRows.end(), 0, [] (auto acc, auto& track) {
        return acc + track->getTrackHeight();
    });
}

void TracksContainerComponent::resized() {
    // also get called on updated zoom
    const auto timelineLeft = editViewState.getTimelineLeft();
    auto r = getLocalBounds();
    setSize(r.getWidth(), getHeight());
    r = getLocalBounds();

    trackHeaderOverlay.setBounds(r.withWidth(editViewState.getTrackHeaderWidth()));
    if (hasFooterGap()) {
        constexpr int minNotesWidth = 160;
        const int minWidth = editViewState.vizMode ? EditViewState::minVizScopesWidth : EditViewState::footerWidth;
        trackFooterOverlay.setMaximumWidth(jmax(minWidth, getWidth() - timelineLeft - minNotesWidth));
        trackFooterOverlay.setBounds(r.withLeft(r.getRight() - editViewState.getTrackFooterWidth()));
    }

    if (autoFitTrackHeights_ && !trackRows.isEmpty()) {
        const int totalHeight = getHeight();
        Array<int> heights, minimums;
        for (auto* row : trackRows) {
            heights.add(row->getTrackHeight());
            minimums.add(jmax(minFittedRowHeight, row->getMinimumHeight()));
        }

        bool refit = totalHeight != lastFitHeight_;  // the container was resized: scale all rows
        if (! refit) {
            // a row was resized by hand: the last one takes up the difference while it can
            int above = 0;
            for (int i = 0; i < heights.size() - 1; ++i)
                above += heights[i];
            heights.set(heights.size() - 1, totalHeight - above);
            refit = heights.getLast() < minimums.getLast();
        }
        if (refit)
            heights = fitHeights(heights, minimums, totalHeight);

        int y = 0;
        for (int i = 0; i < trackRows.size(); ++i) {
            trackRows[i]->setBounds(0, y, getWidth(), heights[i]);
            trackRows[i]->resized();
            y += heights[i];
        }

        lastFitHeight_ = totalHeight;
        return;
    }

    const int trackGap = 0;
    int y = roundToInt(editViewState.zoom.getViewY());

    for (auto t : trackRows) {
        t->setBounds(0, y, getWidth(), t->getTrackHeight());
        // do not remove t->resized(); because it triggers repainting on zoom/scroll change when bounds not change
        t->resized();
        y += t->getTrackHeight() + trackGap;
    }

    gridRect = Rectangle<int>(
        timelineLeft, y,
        getWidth() - timelineLeft - editViewState.getTrackFooterWidth(),
        getHeight() - y
    );
}

Array<Rectangle<int>> TracksContainerComponent::getScopesBands() const {
    Array<Rectangle<int>> bands;
    if (! editViewState.areVizScopesUnderNotes())
        return bands;
    for (auto* row : trackRows)
        if (row->footer != nullptr) {
            const auto top = row->footer->getY() - TrackRowComponent::scopesBandPadding.getTop();
            bands.add(row->footer->getBounds().withTop(top).withBottom(row->getHeight()) + row->getPosition());
        }
    return bands;
}

void TracksContainerComponent::paint(Graphics& g) {
    // g.setColour(Colors::Theme::backgroundAlt);
    // g.fillRect(gridSpace);
    if (! editViewState.showsNotes())
        return;  // no timeline under the scopes alone
    for (auto band : getScopesBands())
        g.excludeClipRegion(band);
    auto ticks = grid.getTicks();
    MoLookAndFeel::drawTimelineGrid(g, gridRect, ticks);
}

void TracksContainerComponent::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree& c) {
    if (te::TrackList::isTrack(c) || (editViewState.vizMode && te::Clip::isClipState(c)))
        markAndUpdate(updateTracks);
}

void TracksContainerComponent::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree& c, int) {
    if (te::TrackList::isTrack(c) || (editViewState.vizMode && te::Clip::isClipState(c)))
        markAndUpdate(updateTracks);
}

void TracksContainerComponent::valueTreeChildOrderChanged(juce::ValueTree& v, int a, int b) {
    if (te::TrackList::isTrack(v.getChild(a)))
        markAndUpdate(updateTracks);
    else if (te::TrackList::isTrack(v.getChild(b)))
        markAndUpdate(updateTracks);
}

void TracksContainerComponent::viewRangeChanged() {
    repaint();  // at once, like the tracks
}

void TracksContainerComponent::gridChanged() {
    markAndUpdate(needsRepaint);
}

void TracksContainerComponent::changeListenerCallback(ChangeBroadcaster*) {
    // selection changed
    repaint();
}

void TracksContainerComponent::componentMovedOrResized(Component& /*component*/, bool /*wasMoved*/, bool /*wasResized*/) {
    markAndUpdate(needsResize);
}

void TracksContainerComponent::buildTracks() {
    for (auto tr : trackRows) {
        tr->removeComponentListener(this);
        removeChildComponent(tr);
    }
    trackRows.clear();

    for (auto t : getAllTracks(edit)) {
        if (t->isMasterTrack() || t->isTempoTrack() || t->isMarkerTrack() || t->isChordTrack() || t->isArrangerTrack())
            continue;  // only the content tracks are shown
        auto* clipTrack = dynamic_cast<te::ClipTrack*>(t);
        if (editViewState.vizMode && (clipTrack == nullptr || clipTrack->getClips().isEmpty()))
            continue;  // Viz mode displays the tune: an empty track would only be a blank band

        auto* c = new TrackRowComponent(editViewState, grid, t);
        trackRows.add(c);
        c->addComponentListener(this);
        addAndMakeVisible(c);
    }

    if (autoFitTrackHeights_) {
        lastFitHeight_ = 0;
        // Rows apart on the Player's grid, none under the last
        for (int i = 0; i < trackRows.size(); ++i)
            trackRows[i]->setDividerHeight(i < trackRows.size() - 1 ? TrackRowComponent::playerDividerHeight : 0);
    }

    markAndUpdate(needsResize);
    if (onRowsChanged)
        onRowsChanged();
}

void TracksContainerComponent::handleAsyncUpdate() {
    if (compareAndReset(updateTracks)) {
        buildTracks();
    }
    if (compareAndReset(needsResize)) {
        resized();
    }
    if (compareAndReset(needsRepaint)) {
        repaint();
    }
}

}  // namespace MoTool
