#pragma once
#include "frame.hpp"
#include <array>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace lettering {
struct Letter {int width=0; std::array<unsigned,9> rows{};};
inline std::array<Letter,128> table{};
inline void load(const std::string& path) {
    std::ifstream input(path);
    std::string line;
    if(!std::getline(input,line) || line!="BW-FIELD-1") throw std::runtime_error("Missing or unreadable lettering at "+path);
    std::array<Letter,128> fresh{};
    constexpr const char* digits = "0123456789abcdefABCDEF";
    while(std::getline(input,line)){
        if(line.empty() || line[0]=='#') continue;
        std::istringstream record(line);
        std::string key,bits,extra;
        int width;
        if(!(record>>key>>width>>bits) || (record>>extra) || key.size()!=2 || bits.size()!=18 ||
           key.find_first_not_of(digits)!=std::string::npos || bits.find_first_not_of(digits)!=std::string::npos ||
           width<1 || width>8) throw std::runtime_error("Invalid lettering record in "+path);
        int code=std::stoi(key,nullptr,16);
        if(code<32 || code>126 || fresh[code].width) throw std::runtime_error("Duplicate or invalid glyph in "+path);
        auto& g=fresh[code]; g.width=width;
        for(int row=0;row<9;++row){
            unsigned value=std::stoul(bits.substr(row*2,2),nullptr,16);
            if(value>=(1u<<width)) throw std::runtime_error("Glyph exceeds column width in "+path);
            g.rows[row]=value;
        }
    }
    for(char c:std::string(" ?ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789./,+-():"))
        if(!fresh[static_cast<unsigned char>(c)].width) throw std::runtime_error("Incomplete lettering at "+path);
    table=fresh;
}
inline const Letter& glyph(unsigned char ch) {
    return ch<128 && table[ch].width ? table[ch] : table['?'];
}
inline int width(std::string_view text, double scale) {
    int n=0;
    for(unsigned char c:text)n+=glyph(c).width+1;
    return int(std::round(std::max(0,n-1)*scale));
}
// Cache area coverage so the same letter keeps its stroke weight at every HUD size.
struct Bitmap {int w=0,h=0;std::vector<unsigned char> alpha;};
inline const Bitmap& raster(unsigned char c, double scale) {
    static std::map<std::pair<unsigned char,int>,Bitmap> cache;
    const int units=int(std::round(scale*100));
    auto [it,added]=cache.try_emplace({c,units});
    auto& b=it->second;
    if(!added)return b;
    const auto& g=glyph(c);
    b.w=int(std::ceil(g.width*scale));b.h=int(std::ceil(9*scale));
    b.alpha.resize(b.w*b.h);
    for(int y=0;y<b.h;++y)for(int x=0;x<b.w;++x){
        double coverage=0;
        for(int row=int(y/scale);row<9&&row*scale<y+1;++row){
            double h=std::min(double(y+1),(row+1)*scale)-std::max(double(y),row*scale);
            for(int col=int(x/scale);col<g.width&&col*scale<x+1;++col){
                if(!(g.rows[row]&(1u<<(g.width-1-col))))continue;
                double w=std::min(double(x+1),(col+1)*scale)-std::max(double(x),col*scale);
                coverage+=h*w;
            }
        }
        b.alpha[y*b.w+x]=static_cast<unsigned char>(std::lround(255*std::clamp(coverage,0.0,1.0)));
    }
    return b;
}
inline void draw(Frame& f,int x,int y,std::string_view text,double scale,uint32_t color) {
    int units=0;
    for(unsigned char c:text){
        const auto& b=raster(c,scale);
        const int left=x+int(std::round(units*scale));
        for(int row=std::max(0,-y);row<b.h&&y+row<f.height;++row){
            for(int col=std::max(0,-left);col<b.w&&left+col<f.width;++col){
                unsigned alpha=b.alpha[row*b.w+col];
                if(!alpha)continue;
                auto& pixel=f.pixels[(y+row)*f.width+left+col];
                if(alpha==255){pixel=color|0xff000000u;continue;}
                uint32_t mixed=0xff000000;
                for(int shift:{0,8,16}){
                    unsigned bg=(pixel>>shift)&255u, fg=(color>>shift)&255u;
                    mixed|=((bg*(255-alpha)+fg*alpha+127)/255)<<shift;
                }
                pixel=mixed;
            }
        }
        units+=glyph(c).width+1;
    }
}
}
