#pragma once
#include "world.hpp"

namespace earthmire::scale {

// The occupied wood and crown are measured from this permanent root. Walking
// positions are the centres of cells; leaving both axes clear preserves the
// narrow routes in older groves. A felled birch retains exactly the same root.
struct TreeShape {
    double heightM, crownRadiusM, trunkRadiusM, rootRadiusM;
    double offsetX, offsetY;
    bool young;
};
inline TreeShape treeShape(const bw::World& world,const bw::Tile& tile){
    const auto sample=[&](int channel){return bw::noise(world.seed,tile.x,tile.y,channel);};
    const bool startingStand=tile.x==8 && tile.y==13;
    const bool young=!startingStand && sample(208)<.22;
    const double vigour=sample(209);
    const double height=young ? 3.5+1.3*vigour : 9.8+3.0*vigour;
    const double spread=young ? .75+.25*sample(210) : 1.8+.75*sample(210);
    const double radius=young ? .050+.025*vigour : .170+.075*vigour;
    const double dx=(startingStand||sample(211)>.5?1.:-1.)*(.245+.015*sample(212));
    const double dy=(!startingStand&&sample(213)>.5?1.:-1.)*(.245+.015*sample(214));
    return {height, spread, radius, radius*1.38, dx, dy, young};
}
} // namespace earthmire::scale
