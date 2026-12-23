#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// Painter cutaways omit the same spans from the color and ownership surfaces.
// The larger opening clips leaf masses only. Posts, lower branches and the
// ground under the tree remain available for ordinary targeting.
namespace scene {
struct Span {int first=0,last=0;};
struct Aperture {
    std::vector<Span> rows;
    double depth=0,centreX=0,centreY=0,radiusX=0,radiusY=0;
    bool containsCluster(double x,double y,double rx,double ry)const{
        const double dx=(x-centreX)/(radiusX+.33*rx),dy=(y-centreY)/(radiusY+.33*ry);
        return dx*dx+dy*dy<1.;
    }
    Aperture(int h,double x,double y,double rx,double ry,double d):rows(h),depth(d),centreX(x),centreY(y),radiusX(rx),radiusY(ry){
        for(int row=std::max(0,int(std::ceil(y-ry-.5)));row<std::min(h,int(std::ceil(y+ry-.5)));++row){
            const double v=(row+.5-y)/ry;
            const double half=rx*std::sqrt(std::max(0.,1.-v*v));
            rows[row]={int(std::ceil(x-half-.5)),int(std::ceil(x+half-.5))};
        }
    }
};
struct Cutaway {
    const Aperture* body=nullptr;
    const Aperture* leaves=nullptr;
    const Aperture* target=nullptr;
    bool overhead=false;
    template<class Draw> void span(int y,int first,int last,bool canopy,Draw draw)const{
        if(!body && !target && !((canopy||overhead)&&leaves)){draw(first,last);return;}
        std::array<Span,3> holes{};
        int count=0;
        for(auto* window:{body,(canopy||overhead)?leaves:nullptr,target}){
            if(!window)continue;
            const auto h=window->rows[y];
            if(h.last<=first || h.first>=last || h.last<=h.first)continue;
            int i=count++;
            while(i && h.first<holes[i-1].first){holes[i]=holes[i-1];--i;}
            holes[i]=h;
        }
        for(int i=0;i<count && first<last;i++){
            if(first<holes[i].first)draw(first,std::min(last,holes[i].first));
            first=std::max(first,holes[i].last);
        }
        if(first<last)draw(first,last);
    }
};
}
