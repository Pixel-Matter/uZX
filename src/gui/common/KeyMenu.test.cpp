#include <JuceHeader.h>

#include "KeyMenu.h"

namespace MoTool::Tests {

/** A key's menu: twelve tonics and Scale's scales. */
class KeyMenuTests : public juce::UnitTest
{
public:
    KeyMenuTests() : juce::UnitTest("KeyMenu", "MoTool") {}

    void runTest() override {
        using ScaleType = Scale::ScaleType;
        const DetectedKey dDorian {Scale::Tonic::D, ScaleType::Dorian, 1.0f};
        const auto menu = buildKeyMenu(dDorian);

        // Every item, those of the submenus too, by its id
        std::map<int, String> names;
        StringArray ticked, top, families;
        for (PopupMenu::MenuItemIterator i(menu, true); i.next();) {
            const auto& item = i.getItem();
            if (item.itemID != 0) {
                expect(! names.contains(item.itemID), "ids are unique: " + item.text);
                names[item.itemID] = item.text;
            }
            if (item.isTicked)
                ticked.add(item.text);
        }
        for (PopupMenu::MenuItemIterator i(menu); i.next();) {
            if (i.getItem().subMenu != nullptr)
                families.add(i.getItem().text);
            else if (i.getItem().itemID != 0)
                top.add(i.getItem().text);
        }

        beginTest("Twelve tonics, then Major, Minor and the other modes; the other scales by family");
        expectEquals(top.joinIntoString(" "),
                     String::fromUTF8("C C♯ D D♯ E F F♯ G G♯ A A♯ B Major Minor Dorian Phrygian Lydian Mixolydian Locrian"));
        expectEquals(families.joinIntoString(", "),
                     String("Minor Variations, Harmonic Minor Modes, Melodic Minor Modes, Pentatonic, Blues, "
                            "Symmetrical, Exotic/World, Bebop"));
        expectEquals(ticked.joinIntoString(" "), String("D Dorian"), "the key's tonic and scale are ticked");
        {
            const auto inFamily = buildKeyMenu({Scale::Tonic::A, ScaleType::HarmonicMinor});
            StringArray harmonic;
            for (PopupMenu::MenuItemIterator i(inFamily, true); i.next();)
                if (i.getItem().isTicked)
                    harmonic.add(i.getItem().text);
            expectEquals(harmonic.joinIntoString(", "), String("A, Minor Variations, Harmonic Minor"),
                         "a scale in a family ticks the family too");
        }

        beginTest("Every scale that has notes is there once; an item changes the tonic or the scale alone");
        int scales = 0;
        for (const auto& [id, name] : names) {
            const auto key = getKeyForMenuId(id, dDorian);
            const bool tonicChanged = key.tonic != dDorian.tonic, scaleChanged = key.scale != dDorian.scale;
            expect(! (tonicChanged && scaleChanged), name);
            expect(tonicChanged || scaleChanged || name == "D" || name == "Dorian", name + " chooses something");
            if (id == getScaleMenuId(key.scale)) {
                ++scales;
                expectEquals(name, getKeyScaleName(key.scale));
                expect(! Scale(key.scale).getIntervals().empty(), name);
            }
        }
        int withNotes = 0;
        for (const auto scale : Scale::getAllScaleTypes())
            withNotes += scale != ScaleType::User ? 1 : 0;
        expectEquals(scales, withNotes);
        expectEquals(static_cast<int>(names.size()), 12 + withNotes);

        beginTest("No item, or one of no menu: the key as it was");
        for (const int id : {0, -1, 13, 99, getScaleMenuId(ScaleType::User), 100000})
            expect(getKeyForMenuId(id, dDorian).isSameKey(dDorian), String(id));

        beginTest("Keys are named as written: major and minor in small letters, a mode with its capital");
        expectEquals(DetectedKey {Scale::Tonic::E, ScaleType::AeolianOrMinor}.getName(), String("E minor"));
        expectEquals(DetectedKey {Scale::Tonic::C, ScaleType::IonianOrMajor}.getName(), String("C major"));
        expectEquals(dDorian.getName(), String("D Dorian"));
        expectEquals(DetectedKey {Scale::Tonic::FSharp, ScaleType::PhrygianDominant}.getName(),
                     String::fromUTF8("F♯ Phrygian Dominant"));
    }
};

static KeyMenuTests keyMenuTests;

}  // namespace MoTool::Tests
