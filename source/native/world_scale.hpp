#pragma once
#include "world.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace earthmire::scale {
// Shared dimensions use metres. The existing navigation grid represents
// three-metre patches, with an established 48.08326112 art-unit pitch.
inline constexpr double tileM=3., unitsPerM=48.08326112/tileM;
inline constexpr double bodyHeightM=1.75,bodyRadiusM=.26;
inline constexpr double doorWidthM=1.,doorHeightM=2.05,sillM=.10;
inline constexpr double wallHeightM=2.50,ridgeHeightM=3.85;
inline constexpr std::array<bw::Point,4> directions{{{0,-1},{1,0},{0,1},{-1,0}}};
inline constexpr std::array<int,4> preferredDoor{{2,1,0,3}};

struct CabinShape {
    double xMin=-.70,xMax=.70,yMin=-.76,yMax=.76;
    int doorMask=0,doorSide=2;
};
// Distance between the outside wall and a neighbouring centre. Trunks and
// hearths occupy their own ground. The back faces of two older homes share
// the intervening strip rather than being painted through one another.
inline CabinShape fittedCabin(const bw::World& world,const bw::Tile& tile){
    CabinShape shape;
    shape.doorMask=world.doors[tile.y*bw::W+tile.x];
    for(int side:preferredDoor)if(shape.doorMask&(1<<side)){shape.doorSide=side;break;}
    auto extent=[&](int dx,int dy,double regular){
        const auto& next=bw::get(world,tile.x+dx,tile.y+dy);
        if(next.kind.empty() || next.kind=="water" || next.kind=="ford")return .47;
        if(next.kind=="cabin")return .44;
        if(next.kind=="boulder")return .55;
        // Reserve a separate yard for the hearth, garden and other work even
        // when the neighbouring plot changes use. The grid's centre lane and
        // its settler-sized clear width remain outside the walls.
        if(next.kind=="fire" || next.kind=="furrow")return .54;
        if(next.kind=="tree" || next.stump)return std::min(regular,.57);
        return regular;
    };
    shape.xMin=-extent(-1,0,.70);shape.xMax=extent(1,0,.70);
    shape.yMin=-extent(0,-1,.76);shape.yMax=extent(0,1,.76);
    for(int sign:{-1,1}){
        for(int dx:{-1,1}){
            const auto& corner=bw::get(world,tile.x+dx,tile.y+sign);
            // Facing a diagonal woodlot, the root flare can reach the corner
            // even though the centrelines of both adjacent lanes are clear.
            double edge=sign<0?-shape.yMin:shape.yMax;
            if(corner.kind=="cabin")edge=.44;
            if(corner.kind=="tree" || corner.stump)edge=std::min(edge,.57);
            if(corner.kind=="furrow")edge=std::min(edge,.54);
            if(sign<0)shape.yMin=-edge;else shape.yMax=edge;
        }
    }
    return shape;
}
inline int packPlan(const CabinShape& s){
    const auto cm=[](double cells){return static_cast<int>(std::lround(100*cells));};
    return ((cm(-s.yMin)*100+cm(s.xMax))*100+cm(s.yMax))*100+cm(-s.xMin);
}
inline CabinShape cabinShape(const bw::World& w,const bw::Tile& tile){
    auto s=fittedCabin(w,tile);
    int dims=tile.floorPlan;
    if(dims){
        s.xMin=-(dims%100)/100.;dims/=100;
        s.yMax=(dims%100)/100.;dims/=100;
        s.xMax=(dims%100)/100.;dims/=100;
        s.yMin=-dims/100.;
    }
    return s;
}
inline int sideOf(int dx,int dy){
    for(int side=0;side<4;++side)if(directions[side].x==dx && directions[side].y==dy)return side;
    return -1;
}
inline bool doorwayFits(const CabinShape& cabin,int side,double lateralM,double actorRadiusM){
    return side>=0 && (cabin.doorMask&(1<<side)) &&
           std::abs(lateralM)+actorRadiusM<=doorWidthM*.5;
}
} // namespace earthmire::scale
