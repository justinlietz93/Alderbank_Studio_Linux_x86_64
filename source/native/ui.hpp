#pragma once
#include "landscape.hpp"
#include <string>
#include <vector>

namespace ui {
struct Rect {
    int x,y,w,h;
    bool contains(int px,int py)const{return px>=x && px<x+w && py>=y && py<y+h;}
};
struct State {
    bw::Point selected;
    std::string feedback,saveStatus,routeLabel,actionLabel;
    int remainingSteps=0;
    bool motion=true,hasSelection=false,moreActions=false,selfTarget=false;
};
struct Button { Rect bounds; std::string id; };
Rect mapRect(int width,int height);
void loadAssets(const std::string& assetsDir);
struct Hud {
    std::string page="world";
    int mouseX=-1,mouseY=-1;
    std::vector<Button> buttons;
    void draw(Frame&,const bw::World&,const State&,MapPoint anchor);
    std::string hit(int x,int y)const;
    std::optional<bw::Point> center(const std::string& id)const;
    bool local(const std::string& id);
};
}
