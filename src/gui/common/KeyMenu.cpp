#include "KeyMenu.h"

namespace MoTool {

namespace {

// Tonics are 1 to 12; scales follow
constexpr int firstScaleId = 100;

// Major and Minor lead the modes, as the two keys are told apart before any other
const Scale::ScaleType::Enum firstScales[] {Scale::ScaleType::IonianOrMajor, Scale::ScaleType::AeolianOrMinor};

void addScaleItem(PopupMenu& menu, Scale::ScaleType scale, Scale::ScaleType current) {
    menu.addItem(getScaleMenuId(scale), getKeyScaleName(scale), true, scale == current);
}

}  // namespace

int getScaleMenuId(Scale::ScaleType scale) {
    return firstScaleId + static_cast<int>(scale.asUnderlying());
}

void addScaleItems(PopupMenu& menu, Scale::ScaleType current) {
    for (const auto scale : firstScales)
        addScaleItem(menu, scale, current);
    for (const auto category : Scale::getAllScaleCategories()) {
        if (category == Scale::ScaleCategory::User)
            continue;  // has no notes of its own
        const bool modes = category == Scale::ScaleCategory::Diatonic;
        PopupMenu family;
        bool hasCurrent = false;
        for (const auto scale : Scale::getAllScaleTypesForCategory(category)) {
            if (std::find(std::begin(firstScales), std::end(firstScales), scale.asEnum()) != std::end(firstScales))
                continue;
            addScaleItem(modes ? menu : family, scale, current);
            hasCurrent = hasCurrent || scale == current;
        }
        if (modes)
            menu.addSeparator();
        else
            menu.addSubMenu(Scale::getNameForCategory(category), family, true, nullptr, hasCurrent);
    }
}

PopupMenu buildKeyMenu(const DetectedKey& current) {
    PopupMenu menu;
    for (int tonic = 0; tonic < 12; ++tonic)
        menu.addItem(tonic + 1, Scale::getTonicName(Scale::Tonic(tonic)), true, current.tonic == Scale::Tonic(tonic));
    menu.addColumnBreak();
    addScaleItems(menu, current.scale);
    return menu;
}

DetectedKey getKeyForMenuId(int id, const DetectedKey& current) {
    auto key = current;
    if (id >= 1 && id <= 12)
        key.tonic = Scale::Tonic(id - 1);
    else if (const Scale::ScaleType scale(id - firstScaleId);
             id >= firstScaleId && scale.isValid() && getScaleMenuId(scale) == id && scale != Scale::ScaleType::User)
        key.scale = scale;
    return key;
}

}  // namespace MoTool
