#include "../native/landscape.hpp"
#include "../native/tree_scale.hpp"
#include "../native/world_scale.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

// Test the painter and pixel owners together. The character comparison keeps
// the actual pose and clothing from the home save and strips the scenery only
// from the reference render. Each tested view uses the complete, live scene.
namespace {
void require(bool ok,const std::string& why){if(!ok)throw std::runtime_error(why);}
int owners(const ObjectPicks& p,int id){return int(std::count(p.owners.begin(),p.owners.end(),id));}
int ownerId(int x,int y){return 1+x+bw::W*y;}
bw::World bare(const bw::World& original){
    auto copy=original;
    for(auto& tile:copy.tiles){tile.kind="grass";tile.stump=false;tile.fish.reset();}
    return copy;
}
bw::World load(const char* name){
    std::ifstream f(name);require(bool(f),"Provide the old first-supper save");
    std::ostringstream data;data<<f.rdbuf();return bw::restore(data.str());
}
void bodyViews(const bw::World& world,const std::string& tag){
    const auto& actor=world.actors.at(bw::SETTLER);
    const auto reference=bare(world);
    const int x=actor.player.x,y=actor.player.y;
    int worst=100,checks=0;
    for(double zoom:{Camera::minZoom,Camera::maxZoom})
        for(int heading:{0,47,90,113,168,221,270,314}){
            Camera c{double(x),double(y),heading*Camera::circle/360,.50,zoom};
            Frame want(731,513),actual(731,513),colorOnly(731,513);
            ObjectPicks referencePicks,actualPicks;
            drawLandscape(want,reference,actor,c,{-1,-1},{},nullptr,&referencePicks);
            drawLandscape(actual,world,actor,c,{-1,-1},{},nullptr,&actualPicks);
            drawLandscape(colorOnly,world,actor,c,{-1,-1});
            require(actual.pixels==colorOnly.pixels,"Capturing owners changed the presented scene");
            int available=0,readable=0;
            for(size_t i=0;i<actualPicks.owners.size();++i){
                if(referencePicks.owners[i]!=ObjectPicks::self)continue;
                ++available;
                if(actualPicks.owners[i]==ObjectPicks::self){
                    require(actual.pixels[i]==want.pixels[i],"Body pick points through opaque scenery");
                    ++readable;
                }
            }
            require(available>40,"Reference body too small to test");
            const int percent=int(100L*readable/available);
            if(percent<75)throw std::runtime_error(tag+" body obscured at yaw "+std::to_string(heading)+
                    " zoom "+std::to_string(zoom)+": "+std::to_string(percent)+"%");
            worst=std::min(worst,percent);checks++;
        }
    std::cout<<tag<<": "<<checks<<" heading/end-point pairs; minimum actual pickable body "
             <<worst<<"% of the isolated silhouette. All RGB frames identical with/without pick surface.\n";
}
void nextToWall(const bw::World& w){
    const auto& actor=w.actors.at(bw::SETTLER);
    require(actor.player.x==9 && actor.player.y==13,"Expected original hearth stance");
    const engine::Viewport resized(1311,793);
    for(double zoom:{Camera::minZoom,Camera::maxZoom}){
        Camera c{9,13,Camera::circle*113.296/360.,.5,zoom};
        Frame f(resized.width,resized.height);ObjectPicks picks;
        drawLandscape(f,w,actor,c,{-1,-1},{},nullptr,&picks);
        const auto wall=mapProject(c,f.width,f.height,8.58,13,18.);
        auto who=picks.at(int(std::round(wall.x)),int(std::round(wall.y)));
        require(who && who->x==8 && who->y==13,
            "Distant tree or other scenery intercepts adjacent cabin wall at zoom "+std::to_string(zoom)+
            " owner "+(who?std::to_string(who->x)+","+std::to_string(who->y):"self/ground"));
    }
    std::cout<<"At 113.296 degrees an exposed point on the neighboring east wall selects the cabin at both zoom endpoints after resize.\n";
}
void highCrown(){
    const auto seeded=bw::fresh();
    auto world=bare(seeded);
    const bw::Point tile{8,13};
    world.tiles[tile.y*bw::W+tile.x]=bw::get(seeded,tile.x,tile.y);
    const auto& actor=world.actors.at(bw::SETTLER);
    const auto tree=earthmire::scale::treeShape(world,bw::get(world,tile.x,tile.y));
    const double height=tree.heightM*earthmire::scale::unitsPerM;
    require(!tree.young && tree.heightM>=9.,"Expected a mature source tree");
    for(int yaw:{17,113,243}){
        Frame f(803,503),empty(803,503);ObjectPicks picks;
        Camera c{tile.x+tree.offsetX,tile.y+tree.offsetY,yaw*Camera::circle/360,.50,Camera::maxZoom};
        engine::OrbitLens initial(c,f.width,f.height);
        const double distance=(f.height*.5+height*.77*initial.z-initial.oy)/initial.rise;
        c.focusX-=initial.s*distance;c.focusY-=initial.c*distance;
        const auto root=mapProject(c,f.width,f.height,tile.x+tree.offsetX,tile.y+tree.offsetY);
        require(root.y>f.height+90*initial.z,"Test crown did not clear the former culling margin");
        drawLandscape(f,world,actor,c,tile,{},nullptr,&picks);
        drawLandscape(empty,bare(world),actor,c,tile);
        int visible=owners(picks,ownerId(tile.x,tile.y)),changed=0;
        for(size_t i=0;i<f.pixels.size();++i)
            if(picks.owners[i]==ownerId(tile.x,tile.y) && f.pixels[i]!=empty.pixels[i])++changed;
        require(visible>300 && changed*100>visible*96,"Elevated crown failed color/pick visibility");
        std::cout<<"Mature crown yaw "<<yaw<<": "<<changed<<" visibly different and owned pixels with base "
                 <<int(root.y-f.height)<<" raster pixels below frame.\n";
    }
}
}
int main(int argc,char** argv){
    try{
        require(argc==2,"Usage: scale-visibility first-supper-world.json");
        const auto old=load(argv[1]);
        bodyViews(bw::fresh(),"Standing in the launch grove");
        bodyViews(old,"Earned homestead exterior");
        auto inside=old;
        auto& a=inside.actors.at(bw::SETTLER);
        auto building=std::find_if(inside.tiles.begin(),inside.tiles.end(),[](const bw::Tile& t){return t.kind=="cabin";});
        require(building!=inside.tiles.end(),"Missing earned cabin");
        // Enter via the real route and authority from the older player's actual location.
        for(auto step:bw::travel(inside,a,building->x,building->y))
            require(bw::apply(inside,bw::SETTLER,{"walk",step.x,step.y,{}},inside.revision).ok,"Rejected entry step");
        require(a.player.x==building->x && a.player.y==building->y,"Cabin unreachable");
        bodyViews(inside,"Inside earned cabin");
        nextToWall(old);
        highCrown();
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
