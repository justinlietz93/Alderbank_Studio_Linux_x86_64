#pragma once
#include "../engine/orbit.hpp"
#include "frame.hpp"
#include "world.hpp"
#include "object_picks.hpp"
#include <utility>
#include <vector>

using MapPoint=engine::PlanePoint;
using Camera=engine::OrbitCamera;
struct Gait {
    double x, y; // Interpolated map position for the walking actor.
    double phase=0;
    double headingX=0,headingY=1; // Last facing direction on the ground plane.
};
MapPoint mapProject(const Camera&,int width,int height,double x,double y,double elevation=0);
std::pair<int,int> mapPick(const Camera&,int width,int height,double screenX,double screenY);
void drawLandscape(Frame& map,const bw::World& world,const bw::Actor& actor,
                   const Camera& camera,bw::Point selection,
                   const std::vector<bw::Point>& route={},const Gait* movement=nullptr,
                   ObjectPicks* picks=nullptr);
