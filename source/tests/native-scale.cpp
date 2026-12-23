#include "../native/tree_scale.hpp"
#include "../native/world_scale.hpp"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
using namespace bw;
namespace sc=earthmire::scale;
void check(bool yes,const char* message){if(!yes)throw std::runtime_error(message);}
Tile& tile(World& w,int x,int y){return w.tiles[y*W+x];}
void ground(World& w,int x,int y,const char* kind){
    Tile t;t.x=x;t.y=y;t.kind=kind;t.changed=true;tile(w,x,y)=t;
}
Result command(World& w,const char* kind,int x=NO_COORD,int y=NO_COORD,std::string item={}){
    return apply(w,SETTLER,{kind,x,y,std::move(item)},w.revision);
}
void accept(World& w,const char* kind,int x=NO_COORD,int y=NO_COORD,std::string item={}){
    const auto r=command(w,kind,x,y,std::move(item));
    if(!r.ok)throw std::runtime_error(std::string(kind)+": "+r.line);
}
void reject(World& w,const char* kind,int x,int y,std::string item={}){
    const auto before=save(w);check(!command(w,kind,x,y,item).ok,"incorrectly accepted rule");
    check(save(w)==before,"rejected command changed the saved world");
}
void go(World& w,int x,int y){
    const auto& a=w.actors.at(SETTLER);
    for(const auto p:travel(w,a,x,y))accept(w,"walk",p.x,p.y);
    check(a.player.x==x && a.player.y==y,"route did not reach the destination");
}
void verifyTrees(){
    double leastLane=10,leastEave=10,minH=100,maxH=0,maxHand=0;
    int count=0,mature=0;
    for(int seed=0;seed<512;seed++){
        auto w=fresh(seed);
        ground(w,9,13,"cabin");
        for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++)if(dx||dy)ground(w,9+dx,13+dy,"tree");
        refreshDoorways(w);
        const auto floor=sc::cabinShape(w,get(w,9,13));
        for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++)if(dx||dy){
            const auto& t=get(w,9+dx,13+dy);const auto tree=sc::treeShape(w,t);count++;
            const double margin=std::min(std::abs(tree.offsetX),std::abs(tree.offsetY))*sc::tileM
                                -tree.rootRadiusM-sc::bodyRadiusM;
            check(margin>0,"swept walking body touched a root");leastLane=std::min(leastLane,margin);
            maxHand=std::max(maxHand,std::hypot(tree.offsetX,tree.offsetY)*sc::tileM-tree.trunkRadiusM);
            constexpr double eave=.10;
            const double x=(dx+tree.offsetX)*sc::tileM,y=(dy+tree.offsetY)*sc::tileM;
            const double ex=x-std::clamp(x,floor.xMin*sc::tileM-eave,floor.xMax*sc::tileM+eave);
            const double ey=y-std::clamp(y,floor.yMin*sc::tileM-eave,floor.yMax*sc::tileM+eave);
            const double air=std::hypot(ex,ey)-tree.rootRadiusM;
            check(air>.07,"root intersects adjacent or diagonal cabin eave");leastEave=std::min(leastEave,air);
            if(!tree.young){
                ++mature;minH=std::min(minH,tree.heightM);maxH=std::max(maxH,tree.heightM);
                check(tree.heightM>=9.8 && tree.heightM<=12.8 && tree.crownRadiusM>=1.8,"mature dimensions");
            }else check(tree.heightM>=3.5 && tree.heightM<=4.8 && tree.crownRadiusM<=1,"young dimensions");
        }
    }
    auto w=fresh();const auto& t=get(w,8,13);const auto old=sc::treeShape(w,t);
    check(!old.young,"starter birch must be mature");
    reject(w,"gather",8,13);
    auto route=approach(w,w.actors.at(SETTLER),8,13);
    check(route && route->size()==1 && route->back().x==8 && route->back().y==13,"approach stopped outside arm's reach");
    accept(w,"walk",8,13);accept(w,"gather",8,13);w.actors.at(SETTLER).bag["axe"]={11};
    accept(w,"chop",8,13);check(t.stump && sc::treeShape(w,t).offsetX==old.offsetX,"stump shifted");
    std::cout<<"Checked "<<count<<" stems ("<<mature<<" mature). Observed mature height "<<minH<<".."<<maxH
             <<" m, minimum swept lane clearance "<<leastLane<<" m, root-to-eave clearance "<<leastEave
             <<" m. Maximum standing-centre to bark "<<maxHand<<" m.\n";
}
void verifySites(){
    auto w=fresh();
    for(int y=10;y<17;y++)for(int x=5;x<14;x++)ground(w,x,y,"grass");
    auto& a=w.actors.at(SETTLER);a.bag["log"]={10,10,10,10,10};a.bag["branch"]={10,10,10};
    accept(w,"craft",9,13,"cabin");
    auto house=sc::cabinShape(w,get(w,9,13));
    check(std::abs((house.xMax-house.xMin)*sc::tileM-4.2)<1e-8 &&
          std::abs((house.yMax-house.yMin)*sc::tileM-4.56)<1e-8,"nominal wall footprint");
    check(house.doorMask==4 && house.doorSide==2,"single south entry");
    check(sc::doorwayFits(house,2,.23,sc::bodyRadiusM) && !sc::doorwayFits(house,2,.25,sc::bodyRadiusM) &&
          !sc::doorwayFits(house,0,0,sc::bodyRadiusM),"jamb or solid wall admits body incorrectly");
    check(sc::doorHeightM>sc::bodyHeightM && sc::doorHeightM+sc::sillM<sc::wallHeightM,"headroom");
    a.bag["log"]={10,10,10,10,10};a.bag["branch"]={10,10,10,10,10};a.bag["seed"]={10};
    accept(w,"walk",9,14);reject(w,"craft",9,14,"fire");reject(w,"plant",9,14);reject(w,"craft",9,14,"cabin");
    go(w,8,13);reject(w,"walk",9,13);reject(w,"deposit",9,13,"log");
    go(w,9,14);accept(w,"deposit",9,13,"log");accept(w,"walk",9,13);accept(w,"withdraw",9,13,"log");
    std::cout<<"House footprint 4.200 x 4.560 m; passage 1.000 x 2.050 m; wall 2.500 m, ridge 3.850 m; "
             <<"0.520 m body width with 0.240 m each side, 0.300 m headroom.\n";
    auto neck=baseTerrain(42);
    for(auto& t:neck.tiles)t.kind="water";
    for(int x=6;x<=12;x++)ground(neck,x,13,"grass");
    addActor(neck,SETTLER,9,13);auto& builder=neck.actors.at(SETTLER);
    builder.bag["branch"]={10,10,10};builder.bag["log"]={10,10,10,10,10};
    reject(neck,"craft",9,13,"cabin"); // Cannot seal the single passage with a new house.
    ground(neck,9,13,"cabin");ground(neck,10,13,"cabin");refreshDoorways(neck);
    check(neck.doors[13*W+9]==10 && neck.doors[13*W+10]==10,"legacy row needs aligned east/west doors");
    go(neck,6,13);go(neck,12,13);
    const auto aSide=sc::cabinShape(neck,get(neck,9,13)),bSide=sc::cabinShape(neck,get(neck,10,13));
    const double gap=(1+bSide.xMin-aSide.xMax)*sc::tileM;
    check(gap>.2,"legacy homes touch across eaves");
    std::cout<<"Existing two-home chokepoint kept east/west portals and "<<gap<<" m between wall faces; "
             <<"new construction on a single passage rejected without spending resources.\n";
}
void verifyOld(const char* path){
    std::ifstream file(path);check(bool(file),"legacy file missing");std::ostringstream bytes;bytes<<file.rdbuf();
    auto w=restore(bytes.str());const auto initial=save(w);
    check(restore(initial).revision==w.revision && initial==save(restore(initial)),"legacy reload drift");
    const auto& a=w.actors.at(SETTLER);
    const auto& t=get(w,8,13);const int shape=sc::packPlan(sc::cabinShape(w,t));
    check(t.kind=="cabin" && !t.floorPlan && w.doors[13*W+8]==4,"legacy geometry or entrance changed");
    const auto turn=w.turn;const auto oldStock=t.stores;
    go(w,8,13);reject(w,"walk",8,12);reject(w,"walk",9,13);accept(w,"walk",8,14);accept(w,"walk",8,13);
    go(w,6,14);
    while(count(a.bag,"branch")<5){
        if(!available(w,get(w,6,14)))accept(w,"rest");else accept(w,"gather",6,14);
    }
    go(w,7,13);accept(w,"craft",7,13,"fire");
    check(t.floorPlan==shape && t.entrances==4 && t.stores==oldStock,"changed yard changed wall, door or stored items");
    auto after=restore(save(w));
    check(sc::packPlan(sc::cabinShape(after,get(after,8,13)))==shape && after.doors[13*W+8]==4,
          "rebuilt old dimensions changed on restore");
    std::cout<<"Turn "<<turn<<" v2 world: stood under roof, closed north/east walls, used south threshold, "
             <<"earned five branches, built adjacent hearth and reloaded. Wall distances N/E/S/W (hundredths of tile) "
             <<shape<<" stable; shelves preserved.\n";
}
}
int main(int argc,char** argv){
    try{
        std::cout<<std::fixed<<std::setprecision(4);verifyTrees();verifySites();
        if(argc!=3)throw std::runtime_error("Pass the two pre-visitor earned world paths");
        verifyOld(argv[1]);verifyOld(argv[2]);
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
