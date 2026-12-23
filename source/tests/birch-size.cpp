#include "../native/landscape.hpp"
#include "../native/tree_scale.hpp"
#include "../native/world_scale.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

int main(){
    using namespace earthmire::scale;
    try{
        auto world=bw::fresh();
        auto& actor=world.actors.at(bw::SETTLER);
        actor.player.x=30;actor.player.y=27; // Outside the camera cutaway for this dimension check.
        const auto start=actor.player;
        for(auto& t:world.tiles) t.kind="grass"; // A clear test plot isolates the object's own silhouette.
        for(const auto subject:{bw::Point{8,13},bw::Point{6,14}}){
            auto& tree=world.tiles[subject.y*bw::W+subject.x];
            tree.kind="tree";tree.stump=false;
            const auto shape=treeShape(world,tree);
            const double rx=tree.x+shape.offsetX,ry=tree.y+shape.offsetY;
            Camera camera{rx,ry,0,.50,Camera::minZoom};
            Frame frame(1100,720);ObjectPicks picks;
            int minCrown=frame.width,maxCrown=0;
            for(int i=0;i<12;i++){
                camera.yaw=i*Camera::circle/12;
                drawLandscape(frame,world,actor,camera,{-1,-1},{},nullptr,&picks);
                auto at=[&](int x,int y){auto p=picks.at(x,y);return p&&p->x==tree.x&&p->y==tree.y;};
                int top=frame.height,left=frame.width,right=-1,minBole=frame.width,maxBole=-1;
                const auto root=mapProject(camera,frame.width,frame.height,rx,ry);
                const int breast=int(root.y-1.3*unitsPerM*camera.zoom);
                for(int y=0;y<frame.height;y++)for(int x=0;x<frame.width;x++){
                    if(!at(x,y))continue;
                    top=std::min(top,y);left=std::min(left,x);right=std::max(right,x);
                    if(y==breast){minBole=std::min(minBole,x);maxBole=std::max(maxBole,x);}
                }
                double visible=(root.y-top)/(unitsPerM*camera.zoom);
                if(std::abs(visible-shape.heightM)>.24)
                    throw std::runtime_error("Painted tree top differs from its measured height at yaw "+std::to_string(i*30));
                if(maxBole<minBole || maxBole-minBole+1<2*shape.trunkRadiusM*unitsPerM*camera.zoom-2.3)
                    throw std::runtime_error("No substantial metre-scaled bole at breast height");
                minCrown=std::min(minCrown,right-left+1);maxCrown=std::max(maxCrown,right-left+1);
            }
            double minSpan=minCrown/(unitsPerM*camera.zoom),maxSpan=maxCrown/(unitsPerM*camera.zoom);
            if(minSpan<shape.crownRadiusM*1.10 || maxSpan>shape.crownRadiusM*2.12)
                throw std::runtime_error("Crown outside expected physical envelope");
            tree.kind="grass";tree.stump=true;
            drawLandscape(frame,world,actor,camera,{-1,-1},{},nullptr,&picks);
            auto middle=mapProject(camera,frame.width,frame.height,rx,ry,(shape.young?.11:.19)*unitsPerM);
            auto id=picks.at(int(middle.x),int(middle.y));
            if(!id||id->x!=tree.x||id->y!=tree.y)throw std::runtime_error("Cut stump lost its standing root");
            tree.stump=false;
            std::cout<<(shape.young?"Young":"Mature")<<" birch "<<tree.x<<","<<tree.y
                     <<" / height "<<shape.heightM<<" m, bole diameter "<<2*shape.trunkRadiusM
                     <<" m, visible crown spans "<<minSpan<<"–"<<maxSpan<<" m (12 headings); stump at same root.\n";
        }
        if(actor.player.x!=start.x || actor.player.y!=start.y)
            throw std::runtime_error("Drawing changed actor position");
    }
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
