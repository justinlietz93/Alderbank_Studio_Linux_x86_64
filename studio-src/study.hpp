#pragma once
#include "mesh.hpp"
#include <array>
#include <set>
namespace studio {
struct Rhythm {
    int interval=155,duration=140;
    double drag=1,wheel=1.1,easing=1;
};
struct Palette {
    std::array<std::array<Ink,5>,4> canopy{{
        {{0x3c533d,0x506640,0x6a7b47,0x849453,0xaeba74}},
        {{0x555d39,0x6a7442,0x82864c,0xa29d59,0xb9ac6d}},
        {{0x405840,0x576f48,0x718651,0x91a167,0xb2bc7a}},
        {{0x505a38,0x697240,0x82884a,0x9c9957,0xb9ad6a}}}};
    std::array<Ink,2> bark{0x899180,0xd9d4ba},meadow{0x596647,0x959361},river{0x3a6265,0x587b74},
        timber{0x785f45,0xb09168},scarf{0xa7674d,0xb47254};
    std::array<Ink,3> coat{0x755e42,0x816947,0x9f855b};
    std::array<Ink,4> roof{0x505b51,0x5b6357,0x7f826d,0x8f8b73};
};
inline Palette loadPalette(const Sources& src){
    Palette p; std::set<std::string> seen;
    lines(src,"paint.ini",[&](const std::string& key,std::istringstream& s){
        require(seen.insert(key).second,"duplicate swatch");
        auto read=[&](auto& swatches){
            std::string word;
            for(auto& color:swatches){
                require((s>>word)&&word.size()==6&&word.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos,
                        "expected RRGGBB");
                color=std::stoul(word,nullptr,16);
            }
            require(!(s>>word),"extra swatch");
        };
        if(key.size()==7&&key.substr(0,6)=="canopy"&&key[6]>='1'&&key[6]<='4')read(p.canopy[key[6]-'1']);
        else if(key=="bark")read(p.bark);
        else if(key=="meadow")read(p.meadow);
        else if(key=="river")read(p.river);
        else if(key=="timber")read(p.timber);
        else if(key=="roof")read(p.roof);
        else if(key=="coat")read(p.coat);
        else if(key=="scarf")read(p.scarf);
        else throw std::runtime_error("unknown swatch");
    });
    require(seen.size()==11,"paint.ini needs all 11 swatch rows");
    return p;
}
struct Kit {
    Palette colors;
    std::array<Rhythm,3> feel{};
    Mesh prop;
    Sources files;
    static Kit load(const std::filesystem::path& folder){
        Kit k;std::set<std::string> seen;
        for(const auto* file:{"paint.ini","feel.ini","waypost.obj","waypost.mtl"})
            k.files[file]=local::read(folder/file,4*1024*1024);
        k.colors=loadPalette(k.files);
        lines(k.files,"feel.ini",[&](const std::string& key,std::istringstream& row){
            require((key=="Ramble"||key=="Brisk")&&seen.insert(key).second,"expected Ramble or Brisk once each");
            auto& f=k.feel[key=="Ramble"?1:2];std::string extra;
            require((row>>f.interval>>f.duration>>f.drag>>f.wheel>>f.easing)&&!(row>>extra),"expected five settings");
            require(f.interval>=80&&f.interval<=650&&f.duration>=40&&f.duration<=f.interval&&
                f.drag>=.25&&f.drag<=3&&f.wheel>=1.01&&f.wheel<=1.5&&f.easing>=0&&f.easing<=1,
                "check timing and camera limits");
        });
        require(seen.size()==2,"feel.ini needs both rows");
        k.prop=loadMesh(k.files);
        return k;
    }
};
struct Study {
    Kit kit;
    bool trial=false,paint=false,showProp=true;
    int pace=0,rotation=0;
    bw::Point spot{7,14};
    bool ready() const{return !kit.prop.faces.empty();}
    const Rhythm& rhythm() const{return kit.feel.at(pace);}
    const Palette& colors() const{
        static const Palette original{};
        return trial&&paint?kit.colors:original;
    }
    bool hasProp(const bw::Tile& t)const{
        return trial&&showProp&&spot.x==t.x&&spot.y==t.y&&t.kind=="grass"&&!t.stump;
    }
    double angle() const {return (.12+rotation/24.)*engine::OrbitCamera::circle;}
    void saveOptions(const std::filesystem::path& profile) const{
        std::ostringstream text;
        text<<"studio1 "<<spot.x<<' '<<spot.y<<' '<<rotation<<' '<<pace<<' '<<paint<<' '<<showProp<<' '<<trial<<'\n';
        local::write(profile/"studio.ini",text.str());
    }
    void resume(const std::filesystem::path& profile){
        std::ifstream s(profile/"studio.ini");
        int x,y,r,f;bool col,prop,b;std::string version;
        if((s>>version>>x>>y>>r>>f>>col>>prop>>b)&&version=="studio1"&&bw::inBounds(x,y)&&
           r>=0&&r<24&&f>=0&&f<3){
            spot={x,y};rotation=r;pace=f;paint=col;showProp=prop;trial=b;
        }
    }
    void reload(const std::filesystem::path& folder){kit=Kit::load(folder);}
};
}
void drawStudio(Frame&,const bw::World&,const bw::Actor&,const Camera&,bw::Point,
                const std::vector<bw::Point>&,const Gait*,ObjectPicks*,const studio::Study&);
