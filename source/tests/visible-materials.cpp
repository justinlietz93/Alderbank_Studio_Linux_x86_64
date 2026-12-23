#include "../native/landscape.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

// Exercise the actual painter and pick surface, with the player's starting
// birch, body, and a reachable reed patch. No synthetic object coordinates.
int main(){
    try{
        auto world=bw::fresh();
        auto& actor=world.actors.at(bw::SETTLER);
        auto paint=[&](Camera camera,Frame& f,ObjectPicks& picks){
            drawLandscape(f,world,actor,camera,{-1,-1},{},nullptr,&picks);
        };
        auto use=[&](std::string kind,bw::Point p){
            auto result=bw::apply(world,bw::SETTLER,{kind,p.x,p.y,{}},world.revision);
            if(!result.ok)throw std::runtime_error(result.line);
        };
        for(const double zoom : {Camera::minZoom,Camera::maxZoom}){
            for(const auto dims : {bw::Point{1100,700},bw::Point{900,640}}){
                Camera c{9,13,113*Camera::circle/360,.50,zoom};
                Frame f(dims.x,dims.y);ObjectPicks picks;
                paint(c,f,picks);
                int birchOverOtherTile=0,bodyOverOtherTile=0;
                for(int y=0;y<f.height;y++)for(int x=0;x<f.width;x++){
                    auto id=picks.at(x,y);
                    const bool self=picks.selfAt(x,y);
                    if(!self && (!id||id->x!=8||id->y!=13))continue;
                    const auto ground=mapPick(c,f.width,f.height,x+.5,y+.5);
                    if(ground.first==(self?9:8) && ground.second==13)continue;
                    if(self)bodyOverOtherTile++;
                    else birchOverOtherTile++;
                }
                if(birchOverOtherTile<3 || bodyOverOtherTile<3)
                    throw std::runtime_error("Lost exposed body or birch pixels over a different ground cell");
                if(picks.at(-1,0)||picks.selfAt(f.width,f.height))
                    throw std::runtime_error("Invalid off-screen pick");
                std::cout<<dims.x<<"x"<<dims.y<<" zoom "<<zoom
                         <<" / distinct visible body "<<bodyOverOtherTile<<" birch "<<birchOverOtherTile<<" pixels\n";
            }
        }
        bw::Point patch{-1,-1};
        for(const auto& t:world.tiles){
            if(t.kind!="reeds")continue;
            auto route=bw::approach(world,actor,t.x,t.y);
            if(!route)continue;
            if(patch.x<0 || bw::range(t.x,t.y,9,13)<bw::range(patch.x,patch.y,9,13))patch={t.x,t.y};
        }
        if(patch.x<0)throw std::runtime_error("No reachable reeds");
        auto route=bw::approach(world,actor,patch.x,patch.y);
        for(auto p:*route)use("walk",p);
        const Camera c{double(patch.x),double(patch.y),113*Camera::circle/360,.5,3.};
        Frame f(900,640);ObjectPicks picks;paint(c,f,picks);
        auto countStems=[&](){
            auto id=1+patch.y*bw::W+patch.x;
            return std::count(picks.owners.begin(),picks.owners.end(),id);
        };
        const auto standing=countStems();
        for(int h=0;h<3;h++)use("gather",patch);
        paint(c,f,picks);
        const auto stubble=countStems();
        if(!stubble || standing<=2*stubble || bw::count(actor.bag,"reed")!=3)
            throw std::runtime_error("Harvested stalks did not leave smaller pickable stubble");
        std::cout<<"Reeds at "<<patch.x<<","<<patch.y<<" / standing "<<standing<<" cut "<<stubble<<" pixels\n";
    }
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
