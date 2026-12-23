#pragma once
#include "world.hpp"
#include <string>
#include <vector>

namespace earthmire {
// An offer describes how to attempt work. The world remains authoritative about
// reach, materials, stock, heat, fatigue, time and the result at arrival.
enum class Reach { hands, edge, stand };
struct Action {
    std::string id, label;
    Reach reach = Reach::edge;
};
inline std::vector<Action> actionsAt(const bw::World& world, const bw::Actor& actor,
                                     bw::Point location, bool self) {
    const auto& t=bw::get(world,location.x,location.y);
    const auto carried=[&](const std::string& item){return bw::count(actor.bag,item);};
    std::vector<Action> offers;
    auto add=[&](std::string id,std::string label,Reach reach=Reach::edge){
        offers.push_back({std::move(id),std::move(label),reach});
    };
    const bool axeStock=carried("branch") && carried("stone");
    const bool poleStock=carried("branch") && carried("reed")>=2;
    if(self){
        for(const char* item:{"berry","cookedFish","crop"})
            if(carried(item))add("eat:"+std::string(item),"Eat "+bw::names.at(item),Reach::hands);
        if(axeStock)add("craft:axe","Knap stone axe",Reach::hands);
        if(poleStock)add("craft:pole","Bind fishing pole",Reach::hands);
        add("rest","Catch breath",Reach::hands);
        return offers;
    }
    if(t.kind=="boulder"){
        if(axeStock && !carried("axe"))add("craft:axe","Knap stone axe");
        if(bw::available(world,t))add("gather","Chip stone");
        if(axeStock && carried("axe"))add("craft:axe","Knap another axe");
    }else if(t.kind=="tree"){
        if(bw::available(world,t))add("gather","Take branch",Reach::stand);
        if(carried("axe"))add("chop","Fell with stone axe",Reach::stand);
    }else if(t.kind=="bush"){
        if(bw::available(world,t))add("gather","Pick berries");
    }else if(t.kind=="reeds"){
        if(poleStock && !carried("pole"))add("craft:pole","Bind fishing pole");
        if(bw::available(world,t))add("gather","Cut reeds");
        if(poleStock && carried("pole"))add("craft:pole","Bind another pole");
    }else if(t.kind=="water" || t.kind=="ford"){
        if(carried("pole"))add("fish","Cast line");
    }else if(t.kind=="fire"){
        const int fuel=bw::fuelLeft(world,t);
        if(t.fish)add("liftfish",bw::roasted(*t.fish)?"Lift roasted fish":"Lift raw fish");
        else if(carried("fish"))add("layfish","Set fish on stones");
        if(fuel<=32 && bw::firewood(world,actor,t,"branch"))
            add("stoke:branch",fuel?"Feed a branch":"Rekindle with a branch");
        if(fuel && fuel<=32 && bw::firewood(world,actor,t,"log"))add("stoke:log","Feed a log");
        add("rest","Rest beside hearth");
    }else if(t.kind=="furrow"){
        if(t.ripe>=0 && world.turn>=t.ripe)add("harvest","Pull ripe turnip");
    }else if(t.kind=="cabin"){
        add("rest","Rest under roof",Reach::stand);
        for(const auto& [item,stack]:t.stores)
            if(!stack.empty())add("withdraw:"+item,"Take "+bw::names.at(item));
        if(bw::storeSize(t)<bw::STORE_CAPACITY){
            for(const auto& [item,stack]:actor.bag)
                if(!stack.empty())add("deposit:"+item,"Store "+bw::names.at(item));
        }
    }else if(t.kind=="grass"){
        if(carried("branch")>=5)add("craft:fire","Build campfire");
        if(carried("branch")>=3 && carried("log")>=5)add("craft:cabin","Build cabin");
        if(carried("seed"))add("plant","Plant a seed");
    }
    // Double-click walks independently of the work offered at that location.
    // An empty patch of ground remains a useful destination.
    if(offers.empty() && (t.kind=="grass"||t.kind=="ford"))add("walk","Walk here",Reach::stand);
    return offers;
}
inline std::string inspect(const bw::World& world,const bw::Tile& t) {
    if(t.kind=="water"||t.kind=="ford")return "A line here needs a pole made from two reeds and a branch.";
    if(t.kind=="furrow")return "The planted seed needs more time.";
    if(t.kind=="boulder")return "The exposed stone has been worked out.";
    if(t.kind=="tree")return "No loose branches within reach.";
    if(t.kind=="reeds"||t.kind=="bush"){
        if(t.readyAt>world.turn)return t.kind=="reeds"?"Cut stubble at the waterline.":"The stripped stems are bare.";
    }
    return "Nothing to take here.";
}
}
