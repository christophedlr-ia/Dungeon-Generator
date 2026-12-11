#pragma once

#include "dg/map/Decor.hpp"
#include "dg/map/Map.hpp"
#include "dg/render/Painter.hpp"

namespace dg {

// Painted before the lighting.
void paintDoor(Painter& painter, const Door& door);
void paintProp(Painter& painter, const Prop& prop);
// Painted after the lighting: what shines on its own.
void paintEmissive(Painter& painter, const Prop& prop);

} // namespace dg
