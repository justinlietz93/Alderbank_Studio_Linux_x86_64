#include "../native/landscape.hpp"
#include "../native/world_scale.hpp"
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>

// A legacy room with aligned doors lets a ray actually leave through its back
// opening. Sweep the production pick raster to locate timber on either side
// and the underside of the header. No collision-geometry query counts as a hit.
namespace {
namespace s = earthmire::scale;
void require(bool valid,const char* what){if(!valid)throw std::runtime_error(what);}

void measure(bw::World& w,bw::Tile& room,int side,double zoom){
    const auto& actor=w.actors.at(bw::SETTLER);
    const int cell=room.y*bw::W+room.x;
    w.doors[cell]=static_cast<unsigned char>((1<<side)|(1<<((side+2)%4)));
    const auto dimensions=s::cabinShape(w,room);
    const auto forward=s::directions[side];
    const bw::Point right{forward.y,-forward.x};
    const double x=(forward.x<0?dimensions.xMin:dimensions.xMax)*std::abs(forward.x);
    const double y=(forward.y<0?dimensions.yMin:dimensions.yMax)*std::abs(forward.y);
    const double yaw=std::atan2(double(forward.x),double(forward.y));
    Camera camera{double(room.x),double(room.y),yaw,.36,zoom};
    Frame f(1100,720);ObjectPicks picks;
    drawLandscape(f,w,actor,camera,{-1,-1},{},nullptr,&picks);
    auto project=[&](double station,double high){
        return mapProject(camera,f.width,f.height,
                          room.x+x+right.x*station/s::tileM,
                          room.y+y+right.y*station/s::tileM,
                          (s::sillM+high)*s::unitsPerM);
    };
    const auto sill=project(0,0),head=project(0,s::bodyHeightM);
    const double horizontal=project(1,0).x-sill.x, vertical=sill.y-project(0,1).y;
    const int centreX=int(std::floor(head.x)),headY=int(std::floor(head.y)),owner=cell+1;
    auto inRoom=[&](int x,int y){return picks.read(x,y)==owner;};
    require(!inRoom(centreX,headY),"Standing head ray met the wall inside the doorway");
    int left=centreX,rightEdge=centreX,top=headY;
    while(left>=0&&!inRoom(left,headY))--left;
    while(rightEdge<f.width&&!inRoom(rightEdge,headY))++rightEdge;
    while(top>=0&&!inRoom(centreX,top))--top;
    require(left>=0 && rightEdge<f.width && top>=0,"Missing wall or header at doorway edge");
    const double width=(rightEdge-left-1)/horizontal;
    const double high=(sill.y-(top+1.))/vertical;
    require(std::abs(width-s::doorWidthM)<1.25/horizontal &&
            std::abs(high-s::doorHeightM)<.03+1.25/vertical,
            "Visible doorway differs from the shared wall opening");
    require(high-s::bodyHeightM>.23 && width-2*s::bodyRadiusM>.40,
            "Doorway fails to clear the standing settler");
    // Leave the front cut intact but close the opposite wall. Through exactly
    // the same ray we now see the darker inside face, owned by the room.
    w.doors[cell]=static_cast<unsigned char>(1<<side);
    drawLandscape(f,w,actor,camera,{-1,-1},{},nullptr,&picks);
    require(inRoom(centreX,headY),"Single doorway should reveal its back wall");
    std::cout<<"Face "<<side<<", zoom "<<zoom<<": measured aperture "<<width<<" m wide, "
             <<high<<" m above sill.\n";
}
}
int main(){
    try{
        auto w=bw::fresh();
        for(auto& t:w.tiles)t.kind="grass";
        auto& room=w.tiles[14*bw::W+13];room.kind="cabin";
        auto& actor=w.actors.at(bw::SETTLER);actor.player.x=room.x+3;actor.player.y=room.y+1;
        std::cout<<std::fixed<<std::setprecision(3);
        for(int side=0;side<4;side++)for(double zoom:{Camera::minZoom,Camera::maxZoom})measure(w,room,side,zoom);
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
