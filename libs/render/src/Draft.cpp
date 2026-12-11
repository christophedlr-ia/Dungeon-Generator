#include "dg/render/Draft.hpp"

#include "Parallel.hpp"

namespace dg {

Draft prepare(const Map& map, const std::vector<Prop>& props, const std::vector<Light>& lights, int tile)
{
    Draft out{tile, bakeGround(map, tile), LightMap(map, lights.empty() ? Daylight : Darkness), map.doors, {}, {}, lights};
    out.light.set(lights);
    for (const Door& door : map.doors)
        out.doorSprites.push_back(paintSprite(door, tile));
    out.props.resize(props.size());
    parallelRows(static_cast<int>(props.size()), [&](int i) {
        DraftProp& p = out.props[static_cast<std::size_t>(i)];
        p.prop = props[static_cast<std::size_t>(i)];
        p.sprite = paintSprite(looksOf(p.prop), tile);
        p.glow = paintGlow(looksOf(p.prop), tile);
    });
    return out;
}

} // namespace dg
