#pragma once
#include "world.hpp"
#include <algorithm>
#include <cstdint>
#include <vector>
#include <limits>

// The pick surface follows the painter's order, including holes between leaves.
struct ObjectPicks {
    static constexpr std::uint16_t self = 65535;
    int width=0,height=0;
    std::vector<std::uint16_t> owners;
    void clear(int w,int h){
        width=w;height=h;
        owners.assign(static_cast<size_t>(w)*h,0);
    }
    std::uint16_t read(int x,int y)const{
        return x>=0 && y>=0 && x<width && y<height ? owners[size_t(y)*width+x] : 0;
    }
    // Pin labels to the foremost visible surface, even when an orbit or a
    // close view takes the foot of a tall object outside the window.
    std::optional<bw::Point> nearestOwned(bw::Point tile,int aimX,int aimY)const{
        const auto id=std::uint16_t(1+tile.x+tile.y*bw::W);
        if(read(aimX,aimY)==id)return bw::Point{aimX,aimY};
        std::optional<bw::Point> best;
        std::int64_t distance=std::numeric_limits<std::int64_t>::max();
        for(int y=0;y<height;++y){
            const std::int64_t dy=y-aimY;
            if(dy*dy>=distance)continue;
            const auto* row=owners.data()+size_t(y)*width;
            for(int x=0;x<width;++x){
                if(row[x]!=id)continue;
                const std::int64_t dx=x-aimX;
                const auto d=dx*dx+dy*dy;
                if(d<distance){distance=d;best=bw::Point{x,y};}
            }
        }
        return best;
    }
    bool selfAt(int x,int y)const{return read(x,y)==self;}
    std::optional<bw::Point> at(int x,int y)const{
        const int cell=read(x,y)-1;
        if(cell<0 || cell>=bw::W*bw::H)return {};
        return bw::Point{cell%bw::W,cell/bw::W};
    }
};
