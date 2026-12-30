#include <JuceHeader.h>

#include "ChipInstrumentUI.h"
#include "InstrumentLayers.h"
#include "InstrumentSteps.h"

#include "../aychip/AYPlugin.h"
#include "../notes_to_psg/NotesToPsgPlugin.h"
#include "../../../gui/devices/TrackDevicesPanel.h"
#include "../../../gui/timeline/ComponentTestHelpers.h"
#include "../../../util/Helpers.h"
#include "../../../util/TestHelpers.h"

namespace MoTool::Tests {

/** μZX Instrument among a track's devices: the MPE button in its title bar, which shows and switches how the
    instrument reads the MIDI channels it is played on. What the two ways sound like is ChipInstrumentPlugin's
    and PerformanceBends' to test. */
class ChipInstrumentUITests : public juce::UnitTest
{
public:
    ChipInstrumentUITests() : juce::UnitTest("ChipInstrumentUI", "MoTool") {}

    /** A track with the devices Add > MIDI Clip gives it: new, or opened from a project's file. */
    struct Song
    {
        explicit Song(tracktion::Engine& e) : engine(e), edit(tracktion::Edit::createSingleTrackEdit(e)) {
            track = Helpers::addAndSelectAudioTrack(*edit, selection);
            Helpers::addMidiClip(*edit, selection);
            TestHelpers::flushMessageQueue();
            findDevices();
        }
        Song(tracktion::Engine& e, const String& fileXml)
            : engine(e),
              edit(tracktion::Edit::createEdit({e, juce::ValueTree::fromXml(fileXml),
                                                tracktion::ProjectItemID::createNewID(tracktion::ProjectID(0))})) {
            for (auto* candidate : tracktion::getAudioTracks(*edit))
                if (candidate->pluginList.findFirstPluginOfType<uZX::ChipInstrumentPlugin>() != nullptr)
                    track = candidate;
            TestHelpers::flushMessageQueue();
            findDevices();
        }

        void findDevices() {
            if (track == nullptr)
                return;
            instrument = track->pluginList.findFirstPluginOfType<uZX::ChipInstrumentPlugin>();
            toPsg = track->pluginList.findFirstPluginOfType<uZX::NotesToPsgPlugin>();
            ay = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>();
        }
        bool isWhole() const { return instrument != nullptr && toPsg != nullptr && ay != nullptr; }
        auto& mpe() const { return instrument->instrument.staticParams.mpe; }
        /** The project as its file would hold it. */
        String toFileXml() const { return edit->state.toXmlString(); }

        tracktion::Engine& engine;
        std::unique_ptr<tracktion::Edit> edit;
        tracktion::SelectionManager selection {engine};
        EditViewState view {*edit, selection};
        tracktion::AudioTrack* track = nullptr;
        uZX::ChipInstrumentPlugin* instrument = nullptr;
        uZX::NotesToPsgPlugin* toPsg = nullptr;
        uZX::AYChipPlugin* ay = nullptr;
    };

    /** The devices of a song's track, as Studio shows them or as the Player does. */
    struct Strip
    {
        explicit Strip(Song& song, bool editable = true) : panel(song.view, editable) {
            panel.setSize(1000, 300);
            panel.setCurrentTrack(song.track);
        }
        TrackDevicesPanel panel;
    };

    static FramedDeviceItem* findItem(Component& in, const tracktion::Plugin* plugin) {
        for (auto* child : in.getChildren()) {
            if (auto* item = dynamic_cast<FramedDeviceItem*>(child); item != nullptr && item->getPlugin().get() == plugin)
                return item;
            if (auto* item = findItem(*child, plugin))
                return item;
        }
        return nullptr;
    }

    static void collectButtons(Component& in, const String& text, Array<Button*>& found) {
        for (auto* child : in.getChildren()) {
            if (auto* button = dynamic_cast<Button*>(child); button != nullptr && button->getButtonText() == text)
                found.add(button);
            collectButtons(*child, text, found);
        }
    }
    /** The MPE buttons under a component. */
    static Array<Button*> findMpeButtons(Component& in) {
        Array<Button*> found;
        collectButtons(in, "MPE", found);
        return found;
    }
    static Button* findMpeButton(Component& in) { return findMpeButtons(in).getFirst(); }

    static Button* findNamed(Component& bar, const String& name) {
        for (auto* child : bar.getChildren())
            if (auto* button = dynamic_cast<Button*>(child); button != nullptr && button->getName() == name)
                return button;
        return nullptr;
    }

    /** A click as the app has no mouse to give in a test: the button's own, delivered with the messages. */
    static void click(Button& button) {
        button.triggerClick();
        TestHelpers::flushMessageQueue();
    }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("The instrument has an MPE button in its title bar, and no other device has one");
        {
            Song song(engine);
            expect(song.isWhole());
            if (! song.isWhole())
                return;
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            expect(item != nullptr);
            if (item == nullptr)
                return;
            auto* bar = findChild<TitleBar>(*item);
            auto* button = findMpeButton(studio.panel);
            expect(bar != nullptr && button != nullptr);
            if (bar == nullptr || button == nullptr)
                return;
            expect(button->getParentComponent() == bar, "in the instrument's title bar");
            expect(button->isVisible() && ! button->getBounds().isEmpty());
            expectEquals(findMpeButtons(studio.panel).size(), 1);
            expect(button->getTooltip().contains("MPE"), button->getTooltip());

            for (tracktion::Plugin* other : {static_cast<tracktion::Plugin*>(song.toPsg), static_cast<tracktion::Plugin*>(song.ay)}) {
                auto* otherItem = findItem(studio.panel, other);
                expect(otherItem != nullptr, other->getName());
                if (otherItem == nullptr)
                    continue;
                auto* otherBar = findChild<TitleBar>(*otherItem);
                expect(otherBar != nullptr);
                expect(otherItem->getDeviceUI()->getTitleBarControl() == nullptr, other->getName());
                expectEquals(otherBar != nullptr ? otherBar->getNumChildComponents() : 0, 2,
                             other->getName() + ": on/off and the menu, nothing else");
            }
            expectEquals(bar->getNumChildComponents(), 3, "on/off, the menu, and MPE");
        }

        beginTest("The oscillators are one under another, what moves them right of them, all whole in Studio's devices");
        {
            Song song(engine);
            expect(song.isWhole());
            if (! song.isWhole())
                return;
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            auto* controls = item != nullptr ? findDescendant<uZX::ChipOscillatorControls>(*item) : nullptr;
            expect(controls != nullptr);
            if (controls == nullptr)
                return;
            const auto boundsOf = [&](const String& group) {
                for (auto* child : controls->getChildren())
                    if (auto* found = dynamic_cast<GroupComponent*>(child); found != nullptr && found->getText() == group)
                        return studio.panel.getLocalArea(controls, found->getBounds());
                return Rectangle<int>();
            };
            const auto tone = boundsOf("Tone"), noise = boundsOf("Noise"), envelope = boundsOf("Envelope");
            expect(noise.getWidth() == tone.getWidth() && envelope.getWidth() == tone.getWidth(), "all of one width");
            expect(! tone.isEmpty() && noise.getX() == tone.getX() && noise.getY() > tone.getBottom());
            expect(envelope.getX() == tone.getX() && envelope.getY() > noise.getBottom());
            const auto amp = boundsOf("Amp"), pitch = boundsOf("Pitch");
            expect(amp.getX() > envelope.getRight() && amp.getY() == tone.getY());
            expect(! amp.isEmpty() && pitch.getX() == amp.getX() && pitch.getY() > amp.getBottom());
            const auto device = studio.panel.getLocalArea(item, item->getLocalBounds());
            const auto shown = device.getIntersection(studio.panel.getLocalBounds());
            for (const auto& group : {tone, noise, envelope, amp, pitch})
                expect(shown.contains(group), group.toString() + " in " + shown.toString());
            expect(item->getWidth() <= 480, String(item->getWidth()));
            for (auto* child : controls->getChildren())
                expect(controls->getLocalBounds().contains(child->getBounds()) && ! child->getBounds().isEmpty(),
                       child->getName() + " " + child->getBounds().toString());
            expect(item->getMinimumHeight() <= 300 && item->getMinimumHeight() >= envelope.getBottom() - device.getY(),
                   "and the lowest row it is shown in has them all: " + String(item->getMinimumHeight()));
        }

        beginTest("The switches and the shape in the device are the oscillators' own");
        {
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            auto* controls = item != nullptr ? findDescendant<uZX::ChipOscillatorControls>(*item) : nullptr;
            expect(controls != nullptr);
            if (controls == nullptr)
                return;
            auto& params = song.instrument->instrument.oscParams;
            Array<Button*> switches;
            collectButtons(*controls, "On", switches);
            expectEquals(switches.size(), 3);
            if (switches.size() != 3)
                return;
            expect(switches[0]->getToggleState() && ! switches[1]->getToggleState() && ! switches[2]->getToggleState(),
                   "a new instrument is a tone");
            click(*switches[0]);
            click(*switches[1]);
            click(*switches[2]);
            expect(! params.toneOn.getStoredValue() && params.noiseOn.getStoredValue() && params.envelopeOn.getStoredValue());

            auto* shape = findChild<ComboBox>(*controls);
            expect(shape != nullptr && shape->getNumItems() == 8);
            if (shape == nullptr)
                return;
            shape->setSelectedItemIndex(3, sendNotificationSync);
            TestHelpers::flushMessageQueue();
            expect(params.envelopeShape.getStoredValue() == uZX::EnvelopeShape::SawDown);
            expectEquals(shape->getText(), String("Sawtooth, falling"));
            expect(shape->getTooltip().startsWith("Sawtooth, falling"), "which the closed box draws");
            for (PopupMenu::MenuItemIterator items(*shape->getRootMenu()); items.next();)
                expect(items.getItem().image != nullptr, items.getItem().text);
        }

        beginTest("The voice mode and the glide are set in the device, for the instrument that is shown; the Player has neither");
        {
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            expect(item != nullptr);
            if (item == nullptr)
                return;
            const auto set = [&](int mode, double seconds) {
                auto* controls = findDescendant<uZX::VoiceControls>(*item);
                auto* box = controls != nullptr ? findChild<ComboBox>(*controls) : nullptr;
                auto* bar = controls != nullptr ? findChild<BarSlider>(*controls) : nullptr;
                expect(box != nullptr && bar != nullptr);
                if (box == nullptr || bar == nullptr)
                    return;
                expect(item->getLocalBounds().contains(item->getLocalArea(controls, controls->getLocalBounds())));
                expect(! box->getWantsKeyboardFocus() && ! bar->getWantsKeyboardFocus());
                box->setSelectedItemIndex(mode, sendNotificationSync);
                bar->setValue(seconds, sendNotificationSync);
                TestHelpers::flushMessageQueue();
            };
            auto& params = song.instrument->instrument.oscParams;
            set(2, 0.1);
            expect(params.voiceMode.getStoredValue() == uZX::VoiceMode::Legato);
            expectWithinAbsoluteError(params.glide.getStoredValue(), 0.1f, 1.0e-6f);

            song.instrument->addInstrument();
            TestHelpers::flushMessageQueue();
            set(1, 0.2);
            const auto patch = song.instrument->instrument.soundFor(1).patch;
            expect(patch.voiceMode == uZX::VoiceModeEnum::Mono);
            expectWithinAbsoluteError(patch.glide, 0.2f, 1.0e-6f);
            expect(params.voiceMode.getStoredValue() == uZX::VoiceMode::Legato, "the device's own keeps its own");

            Strip player(song, false);
            expect(findDescendant<uZX::VoiceControls>(player.panel) == nullptr);
            auto* inPlayer = findItem(player.panel, song.instrument);
            expect(inPlayer != nullptr && inPlayer->getMinimumHeight() < item->getMinimumHeight() - 16,
                   "whose rows are no higher for them");
        }

        beginTest("Layers are added, chosen by number and removed in the device, and its controls are the chosen one's");
        {
            namespace Layers = uZX::InstrumentLayers;
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            expect(item != nullptr);
            if (item == nullptr)
                return;
            const auto find = [&](const String& text, int index = 0) {
                Array<Button*> found;
                collectButtons(*item, text, found);
                return found[index];
            };
            auto *add = find("+"), *remove = find(String::fromUTF8("−"));
            auto &own = song.instrument->state;
            auto& params = song.instrument->instrument.oscParams;
            expect(add != nullptr && remove != nullptr);
            if (add == nullptr || remove == nullptr)
                return;
            expect(add->isEnabled() && ! remove->isEnabled(), "the first layer stays");
            expect(find("1")->isVisible() && ! find("2")->isVisible());

            params.tonePitch.setStoredValue(5);
            click(*add);
            expectEquals((int) Layers::getAdded(own).size(), 1);
            expect(find("2")->isVisible() && find("2")->getToggleState() && ! find("1")->getToggleState(), "the new one is shown");
            expectWithinAbsoluteError((float) Layers::getAdded(own)[0]["tonePitch"], 5.0f, 1.0e-6f, "a copy");
            click(*find("On", 1));
            expect((bool) Layers::getAdded(own)[0]["noiseOn"] && ! params.noiseOn.getStoredValue(), "its switch is its own");
            click(*find("One-Shot", 0));
            click(*find("One-Shot", 1));
            expect((bool) Layers::getAdded(own)[0]["ampOneShot"] && ! params.ampOneShot.getStoredValue());
            expect((bool) Layers::getAdded(own)[0]["pitchOneShot"] && ! params.pitchOneShot.getStoredValue());
            click(*find("1"));
            expect(! find("On", 1)->getToggleState() && ! find("One-Shot")->getToggleState());
            click(*find("On", 0));
            expect(! params.toneOn.getStoredValue() && (bool) Layers::getAdded(own)[0]["toneOn"]);

            // A copy of it in the project has the layers, and its own
            song.instrument->addInstrument();
            TestHelpers::flushMessageQueue();
            auto inPalette = InstrumentPalette::find(*song.edit, 1);
            click(*add);
            click(*add);
            expectEquals((int) Layers::getAdded(inPalette).size(), 3);
            expectEquals((int) Layers::getAdded(own).size(), 1);
            expect(! add->isEnabled() && find("4")->getToggleState(), "there are four at most");
            for (auto* button : {find("4"), add, remove}) {
                expect(button->getParentComponent()->getLocalBounds().contains(button->getBounds()), button->getButtonText());
                expect(! button->getWantsKeyboardFocus());
            }
            click(*find("2"));
            click(*remove);
            expectEquals((int) Layers::getAdded(inPalette).size(), 2);
            expect(find("1")->getToggleState() && ! find("4")->isVisible());
            song.edit->getUndoManager().undo();
            TestHelpers::flushMessageQueue();
            expect(find("4")->isVisible(), "an undo is shown");
        }

        beginTest("A layer's pan has a button for each place: a modifier marks those it moves to, and steps take their place");
        {
            namespace Modifiers = uZX::InstrumentModifiers;
            Song song(engine);
            Strip studio(song), player(song, false);
            auto* item = findItem(studio.panel, song.instrument);
            expect(item != nullptr);
            if (item == nullptr)
                return;
            auto& own = song.instrument->state;
            auto& undo = song.edit->getUndoManager();
            const auto buttonsIn = [](Component& in) { return findDescendant<uZX::LayerPanButtons>(in); };
            // `[L]` is lit, `*L` marked as moved
            const auto show = [&] {
                String text;
                for (auto* child : buttonsIn(*item)->getChildren())
                    if (auto* button = dynamic_cast<Button*>(child); button != nullptr && button->isVisible())
                        text << (button->getToggleState() ? "[" + button->getButtonText() + "]"
                                                          : (button->getProperties()["takenOver"] ? "*" : "") + button->getButtonText());
                return text;
            };
            const auto press = [&](const String& text) {
                Array<Button*> found;
                collectButtons(*item, text, found);
                expect(! found.isEmpty(), text);
                if (! found.isEmpty())
                    click(*found[0]);
            };
            const auto any = String::fromUTF8("–");
            expectEquals(show(), "[" + any + "]LCR");
            press("L");
            expectEquals(show(), any + "[L]CR");
            expectEquals(own[uZX::IDs::pan].toString(), String("Left"));
            press("+");
            press("R");
            press("1");
            expectEquals(show(), any + "[L]CR", "each layer has its own");
            press(any);
            expectEquals(show(), "[" + any + "]LCR");

            const auto lfo = Modifiers::add(own, uZX::modifierKinds[1], undo);
            Modifiers::addRoute(own, *Modifiers::findTarget(own, "pan"), Modifiers::getNumber(lfo), undo);
            TestHelpers::flushMessageQueue();
            expectEquals(show(), "[" + any + "]*L*C*R", "any is moved from the centre");
            press("L");
            expectEquals(show(), any + "[L]*CR", "and the buttons still say from where");
            expect(dynamic_cast<Button*>(buttonsIn(*item)->getChildComponent(2))->getTooltip() == "Centre channel\nMoved by LFO 1");

            uZX::InstrumentSteps::set(own, uZX::stepLanes.back(), {.values = {1, 3}}, &undo);
            TestHelpers::flushMessageQueue();
            expectEquals(show(), String("*Steps"));
            uZX::InstrumentSteps::set(own, uZX::stepLanes.back(), {}, &undo);
            TestHelpers::flushMessageQueue();
            expectEquals(show(), any + "[L]*CR");

            // Beside the other controls of its row, in the Player's narrow one too
            for (auto* in : {item, findItem(player.panel, song.instrument)}) {
                auto* buttons = in != nullptr ? buttonsIn(*in) : nullptr;
                expect(buttons != nullptr && buttons->getParentComponent()->getLocalBounds().contains(buttons->getBounds()));
                if (buttons == nullptr)
                    continue;
                for (auto* other : buttons->getParentComponent()->getChildren())
                    expect(other == buttons || ! other->isVisible() || ! other->getBounds().intersects(buttons->getBounds()),
                           other->getName());
            }
        }

        beginTest("Frames opens beside the knobs and makes the device wider; it stays open with the project, and the Player has none");
        {
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            auto* frames = item != nullptr ? findDescendant<uZX::FramesView>(*item) : nullptr;
            Array<Button*> buttons;
            collectButtons(studio.panel, "Frames", buttons);
            expect(frames != nullptr && buttons.size() == 1);
            if (frames == nullptr || buttons.size() != 1)
                return;
            auto* next = findItem(studio.panel, song.toPsg);
            const int width = item->getWidth(), nextX = next->getX();
            expect(! frames->isVisible());
            const int undoSteps = song.edit->getUndoManager().getNumberOfUnitsTakenUpByStoredCommands();
            click(*buttons[0]);
            expect(frames->isVisible() && buttons[0]->getToggleState());
            expect(item->getLocalBounds().contains(item->getLocalArea(frames, frames->getLocalBounds())), frames->getBounds().toString());
            expect(item->getWidth() >= width + uZX::FramesView::getNeededWidth());
            expectEquals(next->getX() - nextX, item->getWidth() - width, "the devices after it move");
            expect(item->getMinimumHeight() <= 300, String(item->getMinimumHeight()));
            expectEquals(song.edit->getUndoManager().getNumberOfUnitsTakenUpByStoredCommands(), undoSteps, "no undo step");

            Song opened(engine, song.toFileXml());
            Strip again(opened);
            auto* shown = findDescendant<uZX::FramesView>(again.panel);
            expect(shown != nullptr && shown->isVisible());
            Strip player(opened, false);
            auto* hidden = findDescendant<uZX::FramesView>(player.panel);
            expect(hidden != nullptr && ! hidden->isVisible());
            click(*buttons[0]);
            expect(! frames->isVisible() && item->getWidth() == width && next->getX() == nextX);
        }

        beginTest("A modifier's button opens it between the knobs and the frames, and closes it; the Player has none");
        {
            namespace Modifiers = uZX::InstrumentModifiers;
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            auto* list = item != nullptr ? findDescendant<uZX::ModifierList>(*item) : nullptr;
            expect(list != nullptr);
            if (list == nullptr)
                return;
            const auto editor = [&] { return findDescendant<uZX::ModifierEditor>(*item); };
            const auto press = [&](Component& in, const String& text) {
                Array<Button*> found;
                collectButtons(in, text, found);
                expect(! found.isEmpty(), text);
                if (! found.isEmpty())
                    click(*found[0]);
            };
            const int width = item->getWidth();
            list->showMenu = [](PopupMenu menu) {
                for (PopupMenu::MenuItemIterator items(menu); items.next();)
                    if (items.getItem().text == "LFO")
                        items.getItem().action();
            };
            press(*list, "+");
            press(*item, "Frames");
            expect(Modifiers::get(song.instrument->state).size() == 1 && editor() != nullptr, "a new one is open");
            if (editor() == nullptr)
                return;
            const auto boundsOf = [&](Component* in) { return item->getLocalArea(in, in->getLocalBounds()); };
            auto* frames = findDescendant<uZX::FramesView>(*item);
            auto* controls = findDescendant<uZX::ChipOscillatorControls>(*item);
            expect(boundsOf(editor()).getX() > boundsOf(controls).getRight() - 1 && boundsOf(editor()).getRight() < boundsOf(frames).getX());
            expect(item->getLocalBounds().contains(boundsOf(frames)) && item->getMinimumHeight() <= 300);
            expect(boundsOf(controls).contains(boundsOf(list)) && ! boundsOf(list).isEmpty(), "the list is among the knobs");
            press(*item, "Frames");
            expectEquals(item->getWidth(), width + uZX::ModifierEditor::getNeededWidth() + 8);

            press(*list, "LFO 1");
            expect(editor() == nullptr && item->getWidth() == width);
            press(*list, "LFO 1");
            press(*item, "Close Modifier");
            expect(editor() == nullptr && item->getWidth() == width && Modifiers::get(song.instrument->state).size() == 1);
            press(*list, "LFO 1");
            song.edit->getUndoManager().undo();
            TestHelpers::flushMessageQueue();
            expect(editor() == nullptr && item->getWidth() == width && Modifiers::get(song.instrument->state).empty(),
                   "an undo of its adding closes it");
            song.edit->getUndoManager().redo();
            TestHelpers::flushMessageQueue();
            press(*list, "LFO 1");
            song.instrument->addInstrument();
            TestHelpers::flushMessageQueue();
            expect(editor() == nullptr, "another instrument is shown");
            press(*list, "LFO 1");
            expect(editor() != nullptr, "which is a copy, so it has it too");

            Strip player(song, false);
            auto* hidden = findDescendant<uZX::ModifierList>(player.panel);
            expect(hidden != nullptr && ! hidden->isVisible());
        }

        beginTest("The mouse reaches every control of the device, also after another layer or instrument is shown");
        {
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            auto* list = item != nullptr ? findDescendant<uZX::ModifierList>(*item) : nullptr;
            expect(list != nullptr);
            if (list == nullptr)
                return;
            const auto expectReached = [&](const String& when) {
                int count = 0;
                const std::function<void(Component&)> visit = [&](Component& in) {
                    for (auto* child : in.getChildren()) {
                        if (! child->isVisible())
                            continue;
                        if (dynamic_cast<Button*>(child) == nullptr && dynamic_cast<Slider*>(child) == nullptr
                            && dynamic_cast<ComboBox*>(child) == nullptr) {
                            visit(*child);
                            continue;
                        }
                        ++count;
                        auto* hit = item->getComponentAt(item->getLocalPoint(child, child->getLocalBounds().getCentre()));
                        auto* button = dynamic_cast<Button*>(child);
                        expect(hit == child || child->isParentOf(hit),
                               when + ": " + (button != nullptr ? button->getButtonText() : child->getTitle()));
                    }
                };
                visit(*item);
                expect(count > 20, String(count));
            };
            expectReached("at first");
            uZX::InstrumentModifiers::add(song.instrument->state, uZX::modifierKinds[1], song.edit->getUndoManager());
            uZX::InstrumentLayers::add(song.instrument->state, 0, song.edit->getUndoManager());
            TestHelpers::flushMessageQueue();
            expectReached("with a modifier and a second layer");
            Array<Button*> found;
            collectButtons(*item, "2", found);
            expect(found.size() == 1);
            if (! found.isEmpty())
                click(*found[0]);
            expectReached("the second layer");
            song.instrument->addInstrument();
            TestHelpers::flushMessageQueue();
            expectReached("another instrument");
        }

        beginTest("What modifiers and steps drive is marked: a button they set takes no clicks and says so");
        {
            namespace Modifiers = uZX::InstrumentModifiers;
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            expect(item != nullptr);
            if (item == nullptr)
                return;
            auto& undo = song.edit->getUndoManager();
            auto& own = song.instrument->state;
            const auto knob = [&](const String& tooltip) {
                Slider* found = nullptr;
                const std::function<void(Component&)> visit = [&](Component& in) {
                    for (auto* child : in.getChildren()) {
                        if (auto* slider = dynamic_cast<Slider*>(child); slider != nullptr && slider->getTooltip().startsWith(tooltip))
                            found = slider;
                        visit(*child);
                    }
                };
                visit(*item);
                return found;
            };
            const auto count = [&](const String& text) {
                Array<Button*> found;
                collectButtons(*item, text, found);
                return found.size();
            };
            auto* pitch = knob("Tone Pitch");
            expect(pitch != nullptr && pitch->getTooltip() == "Tone Pitch");
            if (pitch == nullptr)
                return;
            const auto draw = [&] {
                Image image(Image::ARGB, pitch->getWidth(), pitch->getHeight(), true, SoftwareImageType());
                Graphics g(image);
                pitch->paintEntireComponent(g, true);
                int moved = 0;
                for (int y = 0; y < image.getHeight(); ++y)
                    for (int x = 0; x < image.getWidth(); ++x)
                        moved += image.getPixelAt(x, y) == Colors::Theme::moved ? 1 : 0;
                return moved;
            };
            expectEquals(draw(), 0);

            const auto lfo = Modifiers::add(own, uZX::modifierKinds[1], undo);
            const auto route = [&](const String& id) {
                return Modifiers::addRoute(own, *Modifiers::findTarget(own, id), Modifiers::getNumber(lfo), undo);
            };
            auto toPitch = route("tonePitch");
            route("toneOn");
            TestHelpers::flushMessageQueue();
            expectEquals(pitch->getTooltip(), String("Tone Pitch\nMoved by LFO 1"));
            const int narrow = draw();
            toPitch.setProperty(MoTool::IDs::amount, 24.0f, nullptr);
            TestHelpers::flushMessageQueue();
            expect(narrow > 0 && draw() > 2 * narrow, String(narrow) + ", " + String(draw()));
            expectEquals(count("On"), 2, "the tone's says something else");
            Array<Button*> taken;
            collectButtons(*item, "Mod", taken);
            expectEquals(taken.size(), 1);
            if (taken.isEmpty())
                return;
            click(*taken[0]);
            expect(song.instrument->instrument.oscParams.toneOn.getStoredValue(), "which takes no click");

            uZX::InstrumentLayers::add(own, 0, undo);
            uZX::InstrumentSteps::set(uZX::InstrumentLayers::getLayer(own, 1), uZX::stepLanes[7], {.values = {1, 2}}, &undo);
            TestHelpers::flushMessageQueue();
            auto* shape = findChild<ComboBox>(*findDescendant<uZX::ChipOscillatorControls>(*item));
            const auto own1 = shape->getText();
            expect(shape->isEnabled() && own1 != "Steps", "the first layer has none");
            Array<Button*> second;
            collectButtons(*item, "2", second);
            click(*second[0]);
            shape = findChild<ComboBox>(*findDescendant<uZX::ChipOscillatorControls>(*item));
            expect(! shape->isEnabled() && shape->getText() == "Steps" && shape->getTooltip().endsWith("Set by the steps in Frames"));
            uZX::InstrumentSteps::set(uZX::InstrumentLayers::getLayer(own, 1), uZX::stepLanes[7], {}, &undo);
            TestHelpers::flushMessageQueue();
            expect(shape->isEnabled() && shape->getText() == own1, "it has its own again");

            Modifiers::remove(lfo, undo);
            TestHelpers::flushMessageQueue();
            expectEquals(count("Mod"), 0);
            expectEquals(count("On"), 3);
        }

        beginTest("The Player's track devices show no MPE button");
        {
            Song song(engine);
            Strip player(song, false);
            auto* item = findItem(player.panel, song.instrument);
            expect(item != nullptr, "the instrument is shown");
            expect(findMpeButtons(player.panel).isEmpty(), "no MPE button among the Player's devices");
            expect(findDescendant<TitleBar>(player.panel) == nullptr, "it has no title bar to hold one");
        }

        beginTest("The button is lit for MPE, as a new instrument is; a click turns MPE off, and the next one on");
        {
            Song song(engine);
            Strip studio(song);
            auto* button = findMpeButton(studio.panel);
            expect(button != nullptr);
            if (button == nullptr)
                return;
            expect(song.mpe().getStoredValue() && button->getToggleState(), "MPE, and lit");
            expect(song.instrument->instrument.isMpe());

            click(*button);
            expect(! song.mpe().getStoredValue(), "the instrument's state has MPE off");
            expect(! button->getToggleState(), "and the button is dark");
            expect(! song.instrument->instrument.isMpe(), "the instrument is told, for its next block");
            expect(song.instrument->state.hasProperty(uZX::IDs::mpe) && ! static_cast<bool>(song.instrument->state[uZX::IDs::mpe]),
                   "it is in the plugin's state, which the project's file holds");

            click(*button);
            expect(song.mpe().getStoredValue() && button->getToggleState(), "MPE again, and lit");
            expect(song.instrument->instrument.isMpe());
        }

        beginTest("The button shows the mode: the app's lit button for MPE, a dark slot in the bar with MPE off");
        {
            Song song(engine);
            Strip studio(song);
            auto* button = findMpeButton(studio.panel);
            expect(button != nullptr);
            if (button == nullptr)
                return;
            // How much of the button is drawn in a colour: its fill is about half of it, the letters and the corners the rest
            const auto shareOf = [button](Colour colour) {
                const auto image = button->createComponentSnapshot(button->getLocalBounds(), false, 1.0f);
                int same = 0;
                for (int y = 0; y < image.getHeight(); ++y)
                    for (int x = 0; x < image.getWidth(); ++x)
                        same += image.getPixelAt(x, y) == colour ? 1 : 0;
                return same / static_cast<double>(image.getWidth() * image.getHeight());
            };
            const auto lit = button->findColour(TextButton::buttonOnColourId);
            const auto dark = Colors::Theme::backgroundAlt;
            expect(lit != dark && lit == Colors::Theme::primary);

            expect(shareOf(lit) > 0.3, "MPE: filled as the app's lit buttons are, " + String(shareOf(lit), 2));
            expect(shareOf(dark) < 0.05, String(shareOf(dark), 2));
            // Not by a click, which a button shows pressed for a moment
            song.mpe().setStoredValue(false);
            TestHelpers::flushMessageQueue();
            expect(shareOf(dark) > 0.3, "MPE off: dark, " + String(shareOf(dark), 2));
            expect(shareOf(lit) < 0.05, String(shareOf(lit), 2));
            song.mpe().setStoredValue(true);
            TestHelpers::flushMessageQueue();
            expect(shareOf(lit) > 0.3, "and lit again");
        }

        beginTest("The button follows the mode when something else changes it, in every view of the instrument");
        {
            Song song(engine);
            Strip studio(song), second(song);
            auto* button = findMpeButton(studio.panel);
            auto* other = findMpeButton(second.panel);
            expect(button != nullptr && other != nullptr && button != other);
            if (button == nullptr || other == nullptr)
                return;

            song.mpe().setStoredValue(false);
            TestHelpers::flushMessageQueue();
            expect(! button->getToggleState() && ! other->getToggleState(), "the state changed under them: both dark");

            click(*other);
            expect(song.mpe().getStoredValue());
            expect(button->getToggleState() && other->getToggleState(), "a click in one view lights the other too");

            // A preset or a pasted state, as the plugin restores one
            auto saved = song.instrument->state.createCopy();
            saved.setProperty(uZX::IDs::mpe, false, nullptr);
            song.instrument->restorePluginStateFromValueTree(saved);
            TestHelpers::flushMessageQueue();
            expect(! song.mpe().getStoredValue());
            expect(! button->getToggleState() && ! other->getToggleState(), "a restored state: both dark");
        }

        beginTest("A click is an undo step, as the title bar's on/off is: undo lights the button again, redo darkens it");
        {
            Song song(engine);
            Strip studio(song);
            auto* button = findMpeButton(studio.panel);
            expect(button != nullptr);
            if (button == nullptr)
                return;
            auto& undo = song.edit->getUndoManager();
            // An earlier step, which the undo of the click must leave
            TestHelpers::flushMessageQueue();
            undo.beginNewTransaction();
            song.instrument->setEnabled(false);
            TestHelpers::flushMessageQueue();
            undo.beginNewTransaction();

            click(*button);
            expect(! song.mpe().getStoredValue() && ! button->getToggleState());

            expect(undo.undo());
            TestHelpers::flushMessageQueue();
            expect(song.mpe().getStoredValue(), "undo: MPE again");
            expect(button->getToggleState(), "and the button is lit");
            expect(song.instrument->instrument.isMpe());
            expect(! song.instrument->isEnabled(), "the step before it is left");

            expect(undo.redo());
            TestHelpers::flushMessageQueue();
            expect(! song.mpe().getStoredValue() && ! button->getToggleState(), "redo: off and dark");
            expect(! song.instrument->instrument.isMpe());
        }

        beginTest("A project opens with the button as its instrument was saved, and lit where the file says nothing");
        {
            String withMpeOff, withNothing;
            {
                Song song(engine);
                song.mpe().setStoredValue(false);
                withMpeOff = song.toFileXml();
                song.instrument->state.removeProperty(uZX::IDs::mpe, nullptr);
                withNothing = song.toFileXml();
                expect(withMpeOff.contains("mpe=\"0\"") && ! withNothing.contains("mpe="));
            }
            {
                Song song(engine, withMpeOff);
                expect(song.isWhole());
                if (! song.isWhole())
                    return;
                Strip studio(song);
                auto* button = findMpeButton(studio.panel);
                expect(button != nullptr && ! button->getToggleState(), "saved with MPE off: dark");
            }
            {
                Song song(engine, withNothing);
                expect(song.isWhole());
                if (! song.isWhole())
                    return;
                Strip studio(song);
                auto* button = findMpeButton(studio.panel);
                expect(button != nullptr && button->getToggleState(), "a project saved before the button: lit");
            }
        }

        beginTest("The title bar keeps the instrument's whole name, and its menu button where every device has it");
        {
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            auto* otherItem = findItem(studio.panel, song.toPsg);
            expect(item != nullptr && otherItem != nullptr);
            if (item == nullptr || otherItem == nullptr)
                return;
            auto* bar = findChild<TitleBar>(*item);
            auto* otherBar = findChild<TitleBar>(*otherItem);
            auto* button = findMpeButton(*bar);
            auto* menu = findNamed(*bar, "Plugin options");
            auto* otherMenu = findNamed(*otherBar, "Plugin options");
            expect(button != nullptr && menu != nullptr && otherMenu != nullptr);
            if (button == nullptr || menu == nullptr || otherMenu == nullptr)
                return;

            expectEquals(menu->getRight(), bar->getWidth(), "at the bar's right end");
            expectEquals(bar->getWidth() - menu->getX(), otherBar->getWidth() - otherMenu->getX(), "as far from it as MIDI to PSG's");
            expectEquals(menu->getBounds().withX(0).toString(), otherMenu->getBounds().withX(0).toString());
            expect(button->getRight() <= menu->getX(), "the button is left of it");
            expect(button->getY() >= 0 && button->getBottom() <= TitleBar::height, "and inside the bar: " + button->getBounds().toString());

            // The same plugin's title bar with no control: its name is drawn the same, and ends before the button
            TitleBar plain(song.instrument, nullptr);
            plain.setSize(bar->getWidth(), bar->getHeight());
            const auto nameArea = Rectangle<int>(16, 0, button->getX() - 16, TitleBar::height);
            const auto withButton = bar->createComponentSnapshot(nameArea, false, 1.0f);
            const auto without = plain.createComponentSnapshot(nameArea, false, 1.0f);
            const auto background = bar->findColour(TextButton::buttonColourId);
            bool same = true;
            int nameEnd = 0;
            for (int y = 0; y < nameArea.getHeight(); ++y)
                for (int x = 0; x < nameArea.getWidth(); ++x) {
                    same = same && withButton.getPixelAt(x, y) == without.getPixelAt(x, y);
                    if (y > 2 && y < 13 && withButton.getPixelAt(x, y) != background)
                        nameEnd = jmax(nameEnd, nameArea.getX() + x + 1);
                }
            expect(same, "the name is drawn as it is without the button");
            expect(nameEnd > 60, "there is a name: it ends at " + String(nameEnd));
            expect(nameEnd + Space::related <= button->getX(),
                   "with room before the button, which starts at " + String(button->getX()) + ": " + String(nameEnd));
        }

        beginTest("A collapsed instrument keeps its MPE button in the title bar, and it still switches the mode");
        {
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            auto* button = findMpeButton(studio.panel);
            expect(item != nullptr && button != nullptr);
            if (item == nullptr || button == nullptr)
                return;
            item->setCollapsed(true);
            auto* bar = findChild<TitleBar>(*item);
            expect(item->isCollapsed() && ! item->getDeviceUI()->isVisible(), "the title bar is all that shows");
            expect(button->getParentComponent() == bar && button->isVisible());
            const auto shown = button->getBoundsInParent();
            expect(bar->getLocalBounds().contains(shown), "inside the bar: " + shown.toString());
            expect(shown.getHeight() > shown.getWidth(), "turned, as the name is");
            expect(shown.getY() >= findNamed(*bar, "Plugin options")->getBottom(), "under the menu button");
            expect(bar->getComponentAt(shown.getCentre()) == button, "the mouse there is the button's");

            click(*button);
            expect(! song.mpe().getStoredValue() && ! button->getToggleState());
            click(*button);
            expect(song.mpe().getStoredValue() && button->getToggleState());
        }

        beginTest("The MPE button takes no keyboard focus, as the title bar's other buttons take none");
        {
            Song song(engine);
            Strip studio(song);
            auto* item = findItem(studio.panel, song.instrument);
            auto* bar = item != nullptr ? findChild<TitleBar>(*item) : nullptr;
            expect(bar != nullptr);
            if (bar == nullptr)
                return;
            int buttons = 0;
            for (auto* child : bar->getChildren()) {
                auto* button = dynamic_cast<Button*>(child);
                expect(! child->getWantsKeyboardFocus(),
                       "wants the keys: " + (button != nullptr ? button->getButtonText() + " " : String()) + child->getName());
                buttons += button != nullptr ? 1 : 0;
            }
            expectEquals(buttons, 3);
            for (auto* c : KeyboardFocusTraverser().getAllComponents(&studio.panel))
                expect(dynamic_cast<Button*>(c) == nullptr, "a button in the focus order: " + c->getName());
        }

        beginTest("Real clicks through a window switch the mode, expanded and collapsed, and leave the keyboard focus");
        runWindowClickTests(engine);
    }

    /** The mouse as the system gives it to a window: JUCE finds the button, turned or not. Needs a display. */
    void runWindowClickTests(tracktion::Engine& engine) {
        if (Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr) {
            logMessage("no display: skipping");
            return;
        }
        Song song(engine);
        Strip studio(song);
        // What has the keys in Studio while the devices are clicked: the note editor, here a stand-in
        struct Keys : Component
        {
            Keys() { setWantsKeyboardFocus(true); }
        } keys;
        Component window;
        window.setSize(1000, 340);
        window.addAndMakeVisible(keys);
        window.addAndMakeVisible(studio.panel);
        keys.setBounds(0, 0, 1000, 40);
        studio.panel.setBounds(0, 40, 1000, 300);
        window.addToDesktop(0);
        window.setTopLeftPosition(60, 80);  // clear of a menu bar
        window.setVisible(true);
        const ScopeGuard offDesktop {[&] {
            window.removeFromDesktop();
            window.setVisible(false);
        }};

        auto* item = findItem(studio.panel, song.instrument);
        auto* button = findMpeButton(studio.panel);
        expect(item != nullptr && button != nullptr);
        if (item == nullptr || button == nullptr)
            return;
        auto* peer = window.getPeer();
        if (peer != nullptr)
            peer->grabFocus();
        keys.grabKeyboardFocus();
        const bool focusable = peer != nullptr && peer->isFocused() && keys.hasKeyboardFocus(false);

        // Clicks seconds apart, so that two at one place are no double-click
        int64 time = Time::currentTimeMillis();
        const auto clickOnButton = [&] {
            time += 5000;
            clickThroughWindow(window, window.getLocalPoint(button, button->getLocalBounds().getCentre()), time);
            TestHelpers::flushMessageQueue();
        };

        time += 5000;
        if (! windowGetsClicks(window, time)) {
            logMessage("the window got no click (it is behind another?): skipping");
            return;
        }
        clickOnButton();
        expect(! song.mpe().getStoredValue(), "a click: MPE off");
        expect(! button->getToggleState(), "and dark");
        if (focusable)
            expect(keys.hasKeyboardFocus(false), "the keys stay where they were");
        else
            logMessage("the window has no keyboard focus here: skipping the focus");

        item->setCollapsed(true);
        TestHelpers::flushMessageQueue();
        expect(window.getComponentAt(window.getLocalPoint(button, button->getLocalBounds().getCentre())) == button,
               "collapsed, the turned button is under its own middle");
        clickOnButton();
        expect(song.mpe().getStoredValue() && button->getToggleState(), "a click on the turned button: MPE, and lit");
        if (focusable)
            expect(keys.hasKeyboardFocus(false), "the keys stay where they were, after the turned button too");
    }
};

static ChipInstrumentUITests chipInstrumentUITests;

}  // namespace MoTool::Tests
