// Developer-only command replay and map audit for the native authority.
#include "../native/world.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <queue>
#include <sstream>
#include <stdexcept>

using namespace bw;

static int audit(int seeds){
    std::uint32_t digest=2166136261u;
    int blocked=0,missingBank=0,missingHome=0,minEast=W*H;
    auto hash=[&](const std::string& value){
        for(unsigned char ch:value)digest=(digest^ch)*16777619u;
        digest=(digest^0u)*16777619u;
    };
    for(int seed=0;seed<seeds;seed++){
        const World w=fresh(seed);
        const auto& p=w.actors.at(SETTLER).player;
        for(const auto& t:w.tiles){hash(t.kind);hash(t.ground);}
        std::array<bool,W*H> seen{};
        std::queue<Point> queue;queue.push({p.x,p.y});seen[p.y*W+p.x]=true;
        int east=0,reedBeds=0,closeTrees=0;
        bool waterfront=false,stone=false,bush=false,reeds=false,landing=false;
        while(!queue.empty()){
            auto [x,y]=queue.front();queue.pop();
            const auto& t=get(w,x,y);const auto& shore=get(w,x+1,y);
            east+=x>=21;reedBeds+=t.kind=="reeds";
            waterfront|=shore.kind=="water"||shore.kind=="ford";
            const bool close=range(p.x,p.y,x,y)<=8;
            if(close){
                closeTrees+=t.kind=="tree";bush|=t.kind=="bush";reeds|=t.kind=="reeds";
                landing|=t.kind=="grass"&&t.ground=="gravel"&&shore.kind=="water";
            }
            for(Point d:std::array<Point,4>{{{1,0},{-1,0},{0,1},{0,-1}}}){
                const auto& other=get(w,x+d.x,y+d.y);
                if(close&&other.kind=="boulder")stone=true;
                if(other.kind.empty()||other.kind=="water"||other.kind=="boulder")continue;
                const int i=other.y*W+other.x;
                if(!seen[i]){queue.push({other.x,other.y});seen[i]=true;}
            }
        }
        minEast=std::min(minEast,east);blocked+=east==0;
        missingBank+=!waterfront||reedBeds<2;
        missingHome+=!stone||!bush||!reeds||!landing||closeTrees<3;
    }
    std::cout<<"{\"tested\":"<<seeds<<",\"isolated\":"<<blocked<<",\"unavailableFishing\":"<<missingBank
             <<",\"inaccessibleHomesteads\":"<<missingHome<<",\"minEast\":"<<minEast<<",\"terrainDigest\":"<<digest<<"}\n";
    return blocked||missingBank||missingHome;
}
int main(int argc,char** argv){
    try{
        if(argc==3&&std::string(argv[1])=="--audit")return audit(std::stoi(argv[2]));
        World w;
        if(argc==3&&std::string(argv[1])=="--import"){
            std::ifstream f(argv[2]);if(!f)throw std::runtime_error("Cannot open save.");
            w=restore(std::string(std::istreambuf_iterator<char>(f),{}));
        }else w=fresh();
        std::string line;
        while(std::getline(std::cin,line)){
            std::istringstream in(line);char op;in>>op;
            if(op=='R'){w=restore(save(w));continue;}
            if(op=='N'){
                std::string id;int x,y;in>>id>>x>>y;addActor(w,id,x,y);continue;
            }
            if(op=='P'){
                std::string actor,how;int x,y;in>>actor>>how>>x>>y;
                std::optional<std::vector<Point>> path=how=="travel"?travel(w,w.actors.at(actor),x,y):approach(w,w.actors.at(actor),x,y);
                std::cout<<"path\t";
                if(!path)std::cout<<"none";
                else for(auto p:*path)std::cout<<p.x<<','<<p.y<<' ';
                std::cout<<'\n';continue;
            }
            if(op!='A')throw std::runtime_error("Unknown replay operation.");
            std::string id;Tick revision;Command c;
            if(!(in>>id>>revision>>c.kind>>c.x>>c.y))throw std::runtime_error("Incomplete command.");
            in>>c.item;
            auto r=apply(w,id,c,revision);
            std::cout<<(r.ok?1:0)<<'\t'<<r.revision<<'\t'<<r.line<<'\n';
        }
        std::cout<<"STATE\n"<<save(w)<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
