#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace engine {

struct PlanePoint { double x=0,y=0; };

// Low-resolution artwork and unrestricted window coordinates use one sampling
// convention. Pixel centres transform through the same raster used to display them.
struct Viewport {
    int windowWidth,windowHeight,width,height;
    explicit Viewport(int w=1,int h=1):windowWidth(std::max(1,w)),windowHeight(std::max(1,h)){
        const double scale=std::min({1.,1120./windowWidth,720./windowHeight});
        width=std::max(1,int(std::lround(windowWidth*scale)));
        height=std::max(1,int(std::lround(windowHeight*scale)));
    }
    int sampleX(int x)const{return int((2LL*x+1)*width/(2LL*windowWidth));}
    int sampleY(int y)const{return int((2LL*y+1)*height/(2LL*windowHeight));}
    PlanePoint toDisplay(PlanePoint p)const{
        return {(p.x+.5)*windowWidth/width-.5,(p.y+.5)*windowHeight/height-.5};
    }
};

struct OrbitCamera {
    static constexpr double minZoom=1.7,maxZoom=11.5;
    static constexpr double minTilt=.32,maxTilt=.72;
    static constexpr double circle=6.283185307179586;
    double focusX=0,focusY=0;
    double yaw=circle/8,tilt=.50,zoom=2.15;

    void turn(double azimuth,double pitchChange,double magnification){
        yaw=std::remainder(yaw+azimuth,circle);
        tilt=std::clamp(tilt+pitchChange,minTilt,maxTilt);
        zoom=std::clamp(zoom*magnification,minZoom,maxZoom);
    }
    double closeness()const{
        const double u=std::clamp((zoom-minZoom)/(maxZoom-minZoom),0.,1.);
        return u*u*(3.-2.*u);
    }
    double pitch()const{return std::max(.16,tilt-.24*closeness());}
};

// Planar world coordinates describe distance along ground axes. Elevation is
// in reference art pixels, so the actor, tree trunk and tool scale together.
struct OrbitLens {
    double cx,cy,ox,oy,along,rise,c,s,z;
    OrbitLens(const OrbitCamera& cam,int w,int h):
        cx(cam.focusX),cy(cam.focusY),ox(w*.50),oy(h*(.54+.26*cam.closeness())),
        along(48.08326112*cam.zoom*h/720.),rise(along*cam.pitch()),
        c(std::cos(cam.yaw)),s(std::sin(cam.yaw)),z(cam.zoom*h/720.){}
    PlanePoint at(double x,double y,double elevation=0)const{
        x-=cx;y-=cy;
        return {ox+(x*c-y*s)*along,oy+(x*s+y*c)*rise-elevation*z};
    }
    PlanePoint ground(double x,double y)const{
        double u=(x-ox)/along,v=(y-oy)/rise;
        return {cx+u*c+v*s,cy-u*s+v*c};
    }
    double depth(double x,double y)const{return x*s+y*c;}
    std::pair<int,int> pick(double x,double y)const{
        const auto p=ground(x,y);
        return {int(std::floor(p.x+.5)),int(std::floor(p.y+.5))};
    }
};

} // namespace engine
