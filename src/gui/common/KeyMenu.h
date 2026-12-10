#pragma once

#include <JuceHeader.h>

#include "../../models/tuning/TuningDetector.h"

namespace MoTool {

/** A key is picked as a tonic and a scale, whatever it is the key of: the project, or a PSG clip. */

/** The scales a key can have: Major, Minor and the other modes, then the rest of Scale's, a submenu for
    each of its categories. `current` is ticked. An item's id is getScaleMenuId() of its scale. */
void addScaleItems(PopupMenu&, Scale::ScaleType current);

int getScaleMenuId(Scale::ScaleType);

/** A key's menu: the twelve tonics in a column, the scales in the next, `current`'s ticked in both. */
PopupMenu buildKeyMenu(const DetectedKey& current);

/** `current` with the tonic or the scale of the item of either menu; `current` for any other id. */
DetectedKey getKeyForMenuId(int id, const DetectedKey& current);

}  // namespace MoTool
