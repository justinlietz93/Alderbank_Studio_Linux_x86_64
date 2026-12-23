#include "ui.hpp"
#include "tree_scale.hpp"
#include "lettering.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace ui {
namespace {
using C=uint32_t;
constexpr C linen=0xf0e9d4, bone=0xc3c5af, gold=0xd9ba78, fern=0x839779;
void wash(Frame& f,Rect r,C color,unsigned opacity){
    const int x0=std::clamp(r.x,0,f.width),x1=std::clamp(r.x+r.w,0,f.width);
    const int y0=std::clamp(r.y,0,f.height),y1=std::clamp(r.y+r.h,0,f.height);
    for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
        auto& p=f.pixels[size_t(y)*f.width+x];
        const unsigned a=255-opacity;
        const unsigned r=(((p>>16)&255)*a+((color>>16)&255)*opacity)/255;
        const unsigned g=(((p>>8)&255)*a+((color>>8)&255)*opacity)/255;
        const unsigned b=((p&255)*a+(color&255)*opacity)/255;
        p=0xff000000|(r<<16)|(g<<8)|b;
    }
}
std::string plain(std::string s){
    for(const auto& [from,to]:std::array<std::pair<std::string,std::string>,4>{{{"·","/"},{"×","x"},{"’","'"},{"—","-"}}}){
        size_t n=0;
        while((n=s.find(from,n))!=std::string::npos){s.replace(n,from.size(),to);n+=to.size();}
    }
    return s;
}
void text(Frame& f,int x,int y,std::string s,double scale,C c){
    lettering::draw(f,x,y,plain(std::move(s)),scale,c);
}
int width(const std::string& s,double scale){return lettering::width(plain(s),scale);}
std::string fit(std::string s,int space,double size){
    if(width(s,size)<=space)return s;
    while(!s.empty() && width(s+"...",size)>space)s.pop_back();
    return s+"...";
}
void line(Frame& f,int x,int y,int a,int b,C c){
    int dx=std::abs(a-x),sx=x<a?1:-1,dy=-std::abs(b-y),sy=y<b?1:-1,err=dx+dy;
    for(;;){f.rect(x,y,1,1,c);if(x==a&&y==b)return;int t=2*err;if(t>=dy){err+=dy;x+=sx;}if(t<=dx){err+=dx;y+=sy;}}
}
std::string name(const bw::World& w,const bw::Tile& t){
    if(t.kind=="tree")return earthmire::scale::treeShape(w,t).young?"Young birch":"Mature birch";
    if(t.stump)return "Birch stump";
    const auto f=bw::features.find(t.kind);
    return f==bw::features.end()?"Ground":f->second;
}
std::string condition(const bw::World& w,const bw::Tile& t){
    if(t.kind=="tree" || t.kind=="bush" || t.kind=="reeds" || t.kind=="boulder"){
        const int n=bw::available(w,t);
        if(n==0)return t.kind=="boulder"?"Worked face":t.kind=="tree"?"Stripped lower boughs":t.kind=="bush"?"Picked clean":"Cut stubble";
        if(t.kind=="tree")return n==1?"1 loose branch":std::to_string(n)+" loose branches";
        if(t.kind=="bush")return n==1?"1 ripe cluster":std::to_string(n)+" ripe clusters";
        if(t.kind=="reeds")return n==1?"1 standing sheaf":std::to_string(n)+" standing sheaves";
    }
    if(t.kind=="fire"){
        const int fuel=bw::fuelLeft(w,t);
        if(t.fish){
            if(bw::roasted(*t.fish))return "Roasted fish";
            return bw::cookingHeat(w,t)>0?"Fish warming":"Raw fish on cold stones";
        }
        return fuel?std::to_string(fuel)+" ticks of fuel":"Cold stones";
    }
    if(t.kind=="furrow")return w.turn>=t.ripe?"Ready to pull":"New growth";
    if(t.kind=="water")return "Deep water";
    if(t.kind=="ford")return "Wading depth";
    return {};
}
void targetPrompt(Frame& f,const bw::World& w,const State& v,MapPoint anchor){
    if(!v.hasSelection || anchor.x<-2||anchor.y<-2||anchor.x>f.width+2||anchor.y>f.height+2)return;
    const auto& t=bw::get(w,v.selected.x,v.selected.y);
    std::string title=v.selfTarget?"Your hands":name(w,t);
    std::string detail=v.selfTarget?"":condition(w,t);
    const int cap=std::max(156,std::min(370,f.width-26));
    std::string action=fit(v.actionLabel, cap-48,1.65);
    const std::string info=detail.empty()?title:title+"  /  "+detail;
    const int boxW=std::min(cap,std::max(120,std::max(width(info,1.4)+20,width(action,1.65)+42)));
    const int boxH=action.empty()?28:(v.moreActions?71:52);
    const int ax=int(std::lround(anchor.x)),ay=int(std::lround(anchor.y));
    // The orbit keeps the walking figure at the horizontal centre. Let a
    // caption beside it grow outward first, so the neighbour's label leaves
    // hands, feet and the tool visible at overview scale.
    const bool roomRight=ax+boxW+22<=f.width-10,roomLeft=ax-boxW-22>=10;
    const bool right=roomRight && (ax>=f.width/2 || !roomLeft);
    const int x=std::clamp(right?ax+19:ax-boxW-19,8,std::max(8,f.width-boxW-8));
    const int y=std::clamp(ay+7,10,std::max(10,f.height-boxH-60));
    const int ex=right?x:x+boxW-1,ey=y+10;
    line(f,ax,ay,ex,ey,0x4c4e40);line(f,ax,ay-1,ex,ey-1,0xc3b483);
    f.rect(ax-1,ay-1,3,3,gold);
    wash(f,{x,y,boxW,boxH},0x1a251f,229);
    f.rect(x,y,boxW,1,0x857d62);
    text(f,x+9,y+7,fit(info,boxW-18,1.4),1.4,bone);
    if(!action.empty()){
        f.rect(x+9,y+26,17,15,0x776f53);
        text(f,x+14,y+28,"E",1.15,linen);
        text(f,x+32,y+26,action,1.65,linen);
        if(v.moreActions)text(f,x+10,y+49,"Tab  Other actions",1.3,gold);
    }
}
std::string timeName(const bw::World& w){return "Day "+std::to_string(1+w.turn/32);}
void worldHUD(Frame& f,const bw::World& w,const State& v,MapPoint anchor){
    const auto& actor=w.actors.at(bw::SETTLER);
    const int margin=std::max(13,f.width/100);
    const int bottom=f.height-42;
    const int energy=std::clamp(int(std::lround(actor.player.energy)),0,100);
    targetPrompt(f,w,v,anchor);
    const auto stamp=timeName(w);
    wash(f,{margin,margin,87+width(stamp,1.45),25},0x1d2a23,198);
    text(f,margin+9,margin+6,"Alderbank",1.45,linen);
    f.rect(margin+77,margin+7,1,10,0x788273);
    text(f,margin+86,margin+6,stamp,1.45,bone);
    wash(f,{margin,bottom,128,29},0x202c24,208);
    text(f,margin+9,bottom+6,"Stamina",1.4,linen);
    text(f,margin+84,bottom+6,std::to_string(energy),1.4,bone);
    f.rect(margin+9,bottom+22,109,2,0x4a5547);
    f.rect(margin+9,bottom+22,109*energy/100,2,energy<23?0xcf996f:0xa0b088);
    const std::string keys="I  Satchel    F1  Controls";
    const int kWidth=width(keys,1.4)+20;
    wash(f,{f.width-margin-kWidth,bottom+4,kWidth,25},0x202c24,206);
    text(f,f.width-margin-kWidth+10,bottom+10,keys,1.4,linen);
    std::string note=v.feedback;
    if(!v.routeLabel.empty())note=v.routeLabel;
    if(!v.saveStatus.empty() && (v.saveStatus.find("Cannot")!=std::string::npos || v.saveStatus.find("Could not")!=std::string::npos))note=v.saveStatus;
    if(!note.empty()){
        note=fit(plain(note),f.width-2*margin-24,1.65);
        const int ww=width(note,1.65)+24;
        wash(f,{margin,bottom-36,ww,28},0x202c24,222);
        text(f,margin+12,bottom-30,note,1.65,linen);
    }
}
Rect card(const Frame& f,int naturalW,int naturalH){
    const int w=std::min(naturalW,f.width-32),h=std::min(naturalH,f.height-32);
    return {(f.width-w)/2,(f.height-h)/2,w,h};
}
void itemMark(Frame& f,int x,int y,const std::string& item){
    // Eight-pixel marks distinguish materials even in a long satchel list.
    const bool wood=item=="branch"||item=="log"||item=="pole";
    C c=wood?0xbea078:item=="fish"||item=="cookedFish"?0xaab9ac:item=="reed"?0xb2ad78:item=="berry"?0xc78265:0xb5b7a0;
    if(wood||item=="reed"){line(f,x-4,y+4,x+3,y-4,c);line(f,x-2,y+4,x+5,y-4,c);}
    else if(item=="fish"||item=="cookedFish"){f.rect(x-3,y-2,6,4,c);line(f,x+2,y,x+5,y-3,c);line(f,x+2,y,x+5,y+3,c);}
    else if(item=="berry"){f.rect(x-5,y-2,3,4,c);f.rect(x,y-4,4,5,c);f.rect(x-1,y+1,4,4,c);}
    else{f.rect(x-3,y-3,6,6,c);f.rect(x-1,y-4,3,2,c);}
}
void sheet(Frame& f,Rect r,const std::string& title,std::vector<Button>& buttons){
    wash(f,{0,0,f.width,f.height},0x1a241f,80);
    wash(f,{r.x+3,r.y+4,r.w,r.h},0x111b17,125);
    wash(f,r,0x232e27,247);
    f.rect(r.x,r.y,r.w,2,0xb4a57f);
    text(f,r.x+22,r.y+19,title,2.65,linen);
    Rect close{r.x+r.w-56,r.y+17,38,23};
    text(f,close.x+5,close.y+5,"Esc",1.5,bone);
    buttons.push_back({close,"close"});
    f.rect(r.x+20,r.y+54,r.w-40,1,0x5a6354);
}
void help(Frame& f,std::vector<Button>& buttons){
    const std::array<std::pair<const char*,const char*>,12> rows{{
        {"W A S D","Move relative to the view"},{"Left click","Select what you see"},
        {"Double left click","Walk to that ground"},{"E / right click","Use the selected object or approach it"},
        {"Tab","Choose another way to use the object"},{"Right / middle drag","Orbit and tilt the view"},
        {"Wheel","Move the camera nearer or farther"},{"X / period","Rest / pass one tick"},
        {"Q R / [ ]","Turn / tilt the view"},{"0 / M","Reset view / toggle walking motion"},
        {"I","Open your satchel"},{"F5 / F9","Save / restore a checkpoint"}
    }};
    auto r=card(f,552,414);sheet(f,r,"Controls",buttons);
    int y=r.y+72;
    for(const auto& [key,meaning]:rows){
        text(f,r.x+22,y,key,1.55,gold);
        text(f,r.x+190,y,meaning,1.5,linen);y+=27;
    }
}
void pack(Frame& f,const bw::Actor& a,std::vector<Button>& buttons,int mx,int my){
    int count=0;for(const auto& [k,values]:a.bag)if(!values.empty())++count;
    auto r=card(f,420,std::max(145,84+count*36));sheet(f,r,"Satchel",buttons);
    int y=r.y+69;
    if(!count){text(f,r.x+22,y,"Empty",1.7,bone);return;}
    for(const auto& [item,values]:a.bag){
        if(values.empty())continue;
        itemMark(f,r.x+28,y+9,item);
        const auto entry=bw::names.find(item);
        text(f,r.x+46,y+1,entry==bw::names.end()?item:entry->second,1.65,linen);
        const std::string n=std::to_string(values.size());
        text(f,r.x+198,y+1,n,1.58,bone);
        const auto extremes=std::minmax_element(values.begin(),values.end(),[](const bw::Item& a,const bw::Item& b){return a.quality<b.quality;});
        const int low=int(std::lround(extremes.first->quality)),high=int(std::lround(extremes.second->quality));
        text(f,r.x+229,y+1,"q"+std::to_string(low)+(low==high?"":"-"+std::to_string(high)),1.45,bone);
        if(item=="berry"||item=="crop"||item=="cookedFish"){
            Rect hit{r.x+r.w-63,y-3,43,22};if(hit.contains(mx,my))wash(f,hit,fern,105);
            text(f,hit.x+6,hit.y+5,"Eat",1.45,gold);
            buttons.push_back({hit,"eat:"+item});
        }
        y+=36;
    }
}
}
Rect mapRect(int width,int height){return {0,0,width,height};}
void loadAssets(const std::string& folder){lettering::load(folder+"/field.font");}
std::string Hud::hit(int x,int y)const{
    for(const auto& button:buttons)if(button.bounds.contains(x,y))return button.id;
    return {};
}
std::optional<bw::Point> Hud::center(const std::string& id)const{
    for(const auto& b:buttons)if(b.id==id)return bw::Point{b.bounds.x+b.bounds.w/2,b.bounds.y+b.bounds.h/2};
    return {};
}
bool Hud::local(const std::string& id){
    if(id=="close"){page="world";return true;}
    if(id=="pack"||id=="help"){page=page==id?"world":id;return true;}
    return false;
}
void Hud::draw(Frame& f,const bw::World& w,const State& v,MapPoint anchor){
    buttons.clear();
    if(page=="help")help(f,buttons);
    else if(page=="pack")pack(f,w.actors.at(bw::SETTLER),buttons,mouseX,mouseY);
    else worldHUD(f,w,v,anchor);
}
} // namespace ui
