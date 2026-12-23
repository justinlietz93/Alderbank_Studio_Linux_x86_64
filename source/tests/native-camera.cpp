#include "../native/landscape.hpp"
#include "../engine/stride.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}

void testProjection(){
    int inverseSamples=0,displaySamples=0;
    for(auto dims: {std::pair<int,int>{783,615},{491,373},{1100,720},{1600,900},{1920,1080},{901,647}}){
        engine::Viewport v(dims.first,dims.second);
        for(int i=0;i<73;++i)
            for(double tilt: {.32,.5,.72})
                for(double zoom: {Camera::minZoom,2.15,Camera::maxZoom}){
                    Camera c{14.17,11.63,Camera::circle*i/73,tilt,zoom};
                    // Include beyond-map points; the mathematical inverse itself
                    // must not silently clamp them onto a real border tile.
                    for(const bw::Point tile: std::array<bw::Point,7>{{{9,13},{0,0},{35,29},{-1,15},{36,18},{20,-1},{4,30}}})
                        for(auto offset: std::array<MapPoint,5>{{{0,0},{-.49,-.49},{.49,-.49},{.49,.49},{-.49,.49}}}){
                            auto s=mapProject(c,v.width,v.height,tile.x+offset.x,tile.y+offset.y);
                            auto pick=mapPick(c,v.width,v.height,s.x,s.y);
                            require(pick==std::make_pair(tile.x,tile.y),"ground projection lost an edge");
                            ++inverseSamples;
                        }
                    for(int x=12;x<=16;++x)for(int y=10;y<=14;++y){
                        auto p=mapProject(c,v.width,v.height,x+.34,y-.31);
                        const auto physical=v.toDisplay(p);
                        const int px=int(std::lround(physical.x)),py=int(std::lround(physical.y));
                        if(px<0||py<0||px>=v.windowWidth||py>=v.windowHeight)continue;
                        auto hit=mapPick(c,v.width,v.height,v.sampleX(px),v.sampleY(py));
                        require(hit==std::make_pair(x,y),"raw displayed pixel picked a different tile");
                        ++displaySamples;
                    }
                }
    }
    std::cout<<inverseSamples<<" ground inversions and "<<displaySamples
             <<" displayed-pixel picks after orbit, zoom and resize passed.\n";
}

void testInput(){
    using D=engine::Direction;
    using Clock=std::chrono::steady_clock;
    using namespace std::chrono_literals;
    int cases=0;
    for(int i=0;i<73;++i)for(int h=-1;h<=1;++h)for(int v=-1;v<=1;++v){
        if(!h&&!v)continue;
        const double yaw=Camera::circle*i/73;
        engine::StrideInput input;
        if(h)input.press(h<0?D::Left:D::Right);
        if(v)input.press(v<0?D::Up:D::Down);
        Clock::time_point now{};
        int stepsX=0,stepsY=0;
        for(int s=0;s<40;++s){
            auto step=input.poll(yaw,now);
            require(step&&std::abs(step->dx)+std::abs(step->dy)==1,"stride skipped or doubled a tile");
            stepsX+=step->dx;stepsY+=step->dy;
            require(!input.poll(yaw,now+1ms),"combined keys doubled stride rate");
            now+=input.interval;
        }
        const double gx=h*std::cos(yaw)+v*std::sin(yaw),gy=-h*std::sin(yaw)+v*std::cos(yaw);
        const double denom=std::abs(gx)+std::abs(gy);
        require(std::abs(stepsX-40*gx/denom)<=.51 && std::abs(stepsY-40*gy/denom)<=.51,
                "held keys diverged from the continuous ground heading");
        ++cases;
    }
    engine::StrideInput in;Clock::time_point now{};
    in.press(D::Up);in.release(D::Up);
    require(bool(in.poll(1.97,now))&&!in.active(),"quick native key tap dropped or repeated");
    now+=in.interval;in.press(D::Up);require(bool(in.poll(1.97,now)),"fresh press blocked");
    in.press(D::Right);in.release(D::Right);in.release(D::Up);
    require(!in.active()&&!in.poll(1.97,now+1s),"released chord left a trailing step");
    in.press(D::Left);in.press(D::Right);
    require(!in.poll(.3,now+1s),"opposite keys should cancel");
    in.clear();
    require(!in.poll(.3,now+2s),"focus cancellation retained a held input");
    std::cout<<cases<<" held directions, equal cadence, tap and cancellation checks passed.\n";
}
}
int main(){
    try{testProjection();testInput();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
