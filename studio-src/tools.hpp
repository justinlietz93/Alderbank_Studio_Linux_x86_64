#pragma once
#include "play.hpp"
#include "lettering.hpp"
namespace studio {
inline std::string title(const Study& s){
    const std::string pace=s.pace==0?"Original":s.pace==1?"Ramble":"Brisk";
    std::string label=!s.trial?"A  /  Alderbank":s.paint?"B  /  Paint":"B  /  Alderbank";
    if(s.trial&&s.showProp)label+=" + prop";
    return label+"    /    "+pace+" "+std::to_string(s.rhythm().interval)+" ms";
}
inline void tools(Frame& frame,const Study& s){
    constexpr unsigned gold=0xe4bb77,cream=0xf6edda,sage=0xb5c7ae,ink=0x202d27;
    const int x=frame.width-301,y=16;
    frame.rect(x,y,285,232,ink);frame.rect(x,y,285,2,gold);
    auto print=[&](int dx,int dy,const std::string& line,double scale,unsigned color){
        lettering::draw(frame,x+dx,y+dy,line,scale,color);
    };
    print(14,14,"Alderbank Studio",1.8,cream);
    print(211,17,"F2  Hide",1.4,sage);
    print(14,42,title(s),1.30,gold);
    frame.rect(x+14,y+66,257,1,0x465646);
    int row=79;
    auto line=[&](std::string key,std::string desc){
        print(14,row,key,1.37,gold);print(88,row,desc,1.37,cream);row+=21;
    };
    line("1   2   3","Grove / yard / detail");
    line("V    C","Compare / change paint");
    line("P    T    G","Place / turn / hide prop");
    line("F","Change pace and orbit");
    line("F3","Reload workshop");
    line("F4","Save clean A and B");
    line("H","Hide all labels");
}
inline void seed(const std::filesystem::path& install,const local::Slot& slot){
    auto target=slot.dir/"world.json";
    if(std::filesystem::exists(target)||std::filesystem::exists(slot.dir/"checkpoint.json"))return;
    const auto world=local::read(install/"evidence/views/settlement-scale-world.json");
    (void)bw::restore(world);
    if(!std::filesystem::exists(slot.dir/"settings.ini"))
        local::write(slot.dir/"settings.ini","view1 -0.88660183660255165 0.62 1.7 1\n");
    local::write(target,world);
}
// A lossless 24-bit BMP keeps comparison shots readable without image libraries.
inline std::string bitmap(const Frame& map,const engine::Viewport& v){
    const int w=v.windowWidth,h=v.windowHeight;
    require(size_t(w)*h<=5300000,"For captures use a window up to 5.3 MP");
    const int stride=(w*3+3)&~3;
    std::string bytes(54+stride*h,'\0');bytes[0]='B';bytes[1]='M';
    auto put=[&](int at,std::uint32_t value){for(int b=0;b<4;b++)bytes[at+b]=char((value>>(8*b))&255);};
    put(2,bytes.size());put(10,54);put(14,40);put(18,w);put(22,h);put(26,1|(24<<16));put(34,stride*h);
    for(int y=0;y<h;y++){
        auto* row=&bytes[54+(h-y-1)*stride];
        const auto* image=&map.pixels[v.sampleY(y)*map.width];
        for(int x=0;x<w;x++){
            auto c=image[v.sampleX(x)];
            *row++=char(c);*row++=char(c>>8);*row++=char(c>>16);
        }
    }
    return bytes;
}
inline void compare(const std::filesystem::path& profile,const Study& lab,
                    const engine::Viewport& v,const Play& game){
    require(lab.ready(),"Use F3 to load a kit before capture");
    auto parent=profile/"studies";std::filesystem::create_directories(parent);
    const auto stamp=std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    auto dir=parent/(".pending-"+stamp);
    require(std::filesystem::create_directory(dir),"Could not start new capture");
    const auto pose=game.pose();
    Camera view=game.camera;view.focusX=pose.x;view.focusY=pose.y;
    auto state=lab;
    Frame map(v.width,v.height);ObjectPicks pairPicks;
    for(bool b:{false,true}){
        state.trial=b;
        drawStudio(map,game.world,game.actor(),view,{-1,-1},{},&pose,&pairPicks,state);
        local::write(dir/(b?"B.bmp":"A.bmp"),bitmap(map,v));
    }
    local::write(dir/"world.json",bw::save(game.world));
    local::saveView(dir/"settings.ini",view,game.view.motion);
    state.saveOptions(dir);
    std::filesystem::create_directory(dir/"workshop");
    for(const auto& [name,bytes]:lab.kit.files)local::write(dir/"workshop"/name,bytes);
    std::ostringstream shot;shot<<std::setprecision(17);
    shot<<title(state)<<"\nTurn "<<game.world.turn<<"\nProp tile "<<state.spot.x<<" "<<state.spot.y
        <<"\nProp angle (rad) "<<state.angle()<<"\nWindow "<<v.windowWidth<<" x "<<v.windowHeight
        <<"\nSettler pose "<<pose.x<<" "<<pose.y<<" / "<<pose.phase<<" / "<<pose.headingX<<" "<<pose.headingY<<"\n";
    local::write(dir/"shot.txt",shot.str());
    std::filesystem::rename(dir,parent/("pair-"+stamp));
}
}
