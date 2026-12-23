#pragma once
#include <chrono>
#include <cmath>
#include <optional>

namespace engine {

enum class Direction : unsigned {Up,Down,Left,Right};
struct Step {int dx,dy;};

// A continuous heading is sampled by the cardinal-step authority. Fractional
// error carries into the next step so turning the camera never snaps held
// input to four headings. Chords share the same cadence as a single key.
class StrideInput {
    using Clock=std::chrono::steady_clock;
    unsigned held=0,pending=0,lastIntent=0;
    int lastX=0,lastY=0;
    double xCredit=.5;
    Clock::time_point next{};
    static unsigned bit(Direction d){return 1u<<static_cast<unsigned>(d);}
public:
    static constexpr auto interval=std::chrono::milliseconds(155);
    void press(Direction d){
        if(held&bit(d))return;
        const bool unsampled=!held||pending;
        held|=bit(d);
        // Preserve a tap that starts and ends between samples, but never
        // queue extra movement when a chord is released during an active stride.
        if(unsampled)pending=held;
    }
    void release(Direction d){held&=~bit(d);}
    void clear(){*this=StrideInput{};}
    bool active()const{return held||pending;}
    std::optional<Step> poll(double yaw,Clock::time_point now,std::chrono::milliseconds delay=interval){
        if(!active()||now<next)return {};
        const unsigned input=held?held:pending;
        pending=0;
        const auto down=[&](Direction d){return int(bool(input&bit(d)));};
        const int horizontal=down(Direction::Right)-down(Direction::Left);
        const int vertical=down(Direction::Down)-down(Direction::Up);
        if(!horizontal&&!vertical){lastIntent=0;return {};}
        const double co=std::cos(yaw),si=std::sin(yaw);
        const double x=horizontal*co+vertical*si;
        const double y=-horizontal*si+vertical*co;
        const int sx=x>=0?1:-1,sy=y>=0?1:-1;
        if(input!=lastIntent||sx!=lastX||sy!=lastY)xCredit=.5;
        lastX=sx;lastY=sy;lastIntent=input;
        xCredit+=std::abs(x)/(std::abs(x)+std::abs(y));
        next=now+delay;
        if(xCredit>=1.){xCredit-=1.;return Step{sx,0};}
        return Step{0,sy};
    }
};

} // namespace engine
