#pragma once
#include "ui.hpp"
#include "study.hpp"
#include "interaction.hpp"
#include "local_files.hpp"
#include <chrono>
#include <optional>
#include <string>

class Play {
    using Clock=std::chrono::steady_clock;
    local::Slot& slot;
    std::optional<bw::Command> onArrival;
    Clock::time_point nextStep{}, stepStart{}, feedbackUntil{};
    size_t actionIndex=0;
    double startX=0,startY=0;
    double headingX=0,headingY=1;
    bool moving=false;
    const studio::Study& study;
    double stepSeconds=.14, ease=1;
    void autosave(){
        try { local::write(slot.dir/"world.json",bw::save(world)); view.saveStatus="Saved locally"; }
        catch(const std::exception& e){ view.saveStatus=e.what(); }
    }
    void act(const bw::Command& cmd) {
        auto old=pose();
        const auto canMake=[&](const char* item){
            for(const auto& [part,n]:bw::recipes.at(item).cost)if(bw::count(actor().bag,part)<n)return false;
            return !bw::count(actor().bag,item);
        };
        const bool couldKnap=canMake("axe"),couldBind=canMake("pole");
        const int x=actor().player.x,y=actor().player.y;
        auto result=bw::apply(world,bw::SETTLER,cmd,world.revision);
        if(!result.ok){ cancel(); say(result.line); return; }
        if(bw::inBounds(cmd.x,cmd.y) && std::abs(cmd.x-x)+std::abs(cmd.y-y)==1){
            headingX=cmd.x-x;headingY=cmd.y-y;
        }
        if(cmd.kind=="walk" && view.motion){
            stepSeconds=study.rhythm().duration/1000.;ease=study.rhythm().easing;
            startX=old.x;startY=old.y;stepStart=Clock::now();moving=true;
        }
        if(cmd.kind=="gather" && !couldKnap && canMake("axe"))
            say(result.line+" Select your hands to knap an axe.");
        else if(cmd.kind=="gather" && !couldBind && canMake("pole"))
            say(result.line+" Select your hands to bind a pole.");
        else if(!result.line.empty())say(result.line);
        autosave();
    }
public:
    ui::State view;
    bw::World world;
    Camera camera;
    std::vector<bw::Point> route;
    bool dirty=true;
    Play(local::Slot& files,const studio::Study& lab):slot(files),study(lab),world(files.openWorld(view.saveStatus)){
        const auto& p=actor().player;
        view.selected={p.x,p.y};
        local::loadView(slot.dir/"settings.ini",camera,view.motion);
        camera.focusX=p.x;camera.focusY=p.y;

    }
    const bw::Actor& actor() const {return world.actors.at(bw::SETTLER);}
    Gait pose() const{
        const auto& p=actor().player;
        if(!moving||!view.motion) return {double(p.x),double(p.y),0,headingX,headingY};
        const double t=std::clamp(std::chrono::duration<double>(Clock::now()-stepStart).count()/stepSeconds,0.0,1.0);
        const double u=ease==1?t*t*(3.0-2.0*t):t*(1-ease)+ease*t*t*(3.-2.*t);
        return {startX+(p.x-startX)*u,startY+(p.y-startY)*u,t,headingX,headingY};
    }
    bool busy() const {return moving || !route.empty() || onArrival.has_value();}
    void cancel() { route.clear();onArrival.reset();view.remainingSteps=0;view.routeLabel.clear();dirty=true; }
    void interruptWalk(){
        const bool walking=busy()||!view.routeLabel.empty();
        cancel();moving=false;
        if(walking)say("Walking stopped when the window lost focus.");
    }
    void say(std::string message){
        view.feedback=std::move(message);
        feedbackUntil=Clock::now()+std::chrono::seconds(4);
        dirty=true;
    }
    void select(bw::Point p,bool self=false) {
        if(!bw::inBounds(p.x,p.y))return;
        if(!view.hasSelection || view.selfTarget!=self || p.x!=view.selected.x || p.y!=view.selected.y)actionIndex=0;
        cancel();view.selected=p;view.hasSelection=true;view.selfTarget=self;view.feedback.clear();
    }
    void deselect(){cancel();view.hasSelection=false;view.selfTarget=false;actionIndex=0;}
    bw::Point target()const{
        if(!view.selfTarget)return view.selected;
        const auto& p=actor().player;
        return {p.x,p.y};
    }
    std::vector<earthmire::Action> offers()const{
        if(!view.hasSelection)return {};
        return earthmire::actionsAt(world,actor(),target(),view.selfTarget);
    }
    void describe(){
        if(view.selfTarget)view.selected=target();
        const auto actions=offers();
        if(actionIndex>=actions.size())actionIndex=0;
        view.actionLabel=actions.empty()?"Inspect":actions[actionIndex].label;
        view.moreActions=actions.size()>1;
    }
    void cycle(){
        const auto actions=offers();
        if(!actions.empty())actionIndex=(actionIndex+1)%actions.size();
        dirty=true;
    }
    void use(){
        if(!view.hasSelection)return;
        const auto p=target();
        const auto actions=offers();
        if(actions.empty()){say(earthmire::inspect(world,bw::get(world,p.x,p.y)));return;}
        if(actionIndex>=actions.size())actionIndex=0;
        perform(actions[actionIndex],p);
        actionIndex=0;
    }
    void advance(){
        if(!view.feedback.empty() && Clock::now()>=feedbackUntil){view.feedback.clear();dirty=true;}
        if(moving){
            dirty=true;
            if(std::chrono::duration<double>(Clock::now()-stepStart).count()>=stepSeconds) moving=false;
        }
        if(Clock::now()<nextStep) return;
        if(!route.empty()){
            const auto p=route.front(); route.erase(route.begin());
            act({"walk",p.x,p.y,{}});
            view.remainingSteps=static_cast<int>(route.size());
            nextStep=Clock::now()+std::chrono::milliseconds(study.rhythm().interval);dirty=true;
        } else if(onArrival && !moving){
            auto cmd=*onArrival;cancel();act(cmd);dirty=true;
        } else if(!moving&&!view.routeLabel.empty()){
            view.routeLabel.clear();dirty=true;
        }
    }
    void manual(int dx,int dy){
        cancel();const auto& p=actor().player; act({"walk",p.x+dx,p.y+dy,{}});
    }
    void perform(const earthmire::Action& action,bw::Point p){
        cancel();
        const auto split=action.id.find(':');
        const std::string item=split==std::string::npos ? "" : action.id.substr(split+1);
        bw::Command cmd{action.id.substr(0,split),p.x,p.y,item};
        if(action.reach==earthmire::Reach::hands){act(cmd);return;}
        const auto& body=actor().player;
        if(action.reach==earthmire::Reach::stand){
            if(body.x==p.x && body.y==p.y){
                if(cmd.kind!="walk")act(cmd);
                return;
            }
            route=bw::travel(world,actor(),p.x,p.y);
            if(route.empty()){say("No clear path there.");return;}
        }else{
            auto path=bw::approach(world,actor(),p.x,p.y);
            if(!path){say("There is no open edge to work from.");return;}
            if(path->empty()){act(cmd);return;}
            route=std::move(*path);
        }
        if(cmd.kind!="walk")onArrival=cmd;
        view.routeLabel=action.label;view.remainingSteps=static_cast<int>(route.size());
        nextStep=Clock::now();dirty=true;
    }
    void walk(bw::Point p){perform({"walk","Walking",earthmire::Reach::stand},p);}
    void inHand(const std::string& id){
        const auto& body=actor().player;
        perform({id,"",earthmire::Reach::hands},{body.x,body.y});
    }
    void checkpoint(){
        try {local::write(slot.dir/"checkpoint.json",bw::save(world));say("Checkpoint saved.");view.saveStatus="Checkpoint saved";}
        catch(const std::exception& e){say(e.what());}
        dirty=true;
    }
    void loadCheckpoint(){
        if(!std::filesystem::exists(slot.dir/"checkpoint.json")){say("Save a checkpoint first.");dirty=true;return;}
        try {
            auto restored=bw::restore(local::read(slot.dir/"checkpoint.json"));
            local::write(slot.dir/"before-restore.json",bw::save(world));
            local::write(slot.dir/"world.json",bw::save(restored));
            cancel();world=std::move(restored);moving=false;view.selected={actor().player.x,actor().player.y};
            view.hasSelection=false;view.selfTarget=false;say("Checkpoint restored.");view.saveStatus="Saved locally";
        }catch(const std::exception& e){say(e.what());}
        dirty=true;
    }
    void viewChanged(){dirty=true;}
    void persistView(){
        try {local::saveView(slot.dir/"settings.ini",camera,view.motion);}
        catch(const std::exception& e){view.saveStatus=e.what();dirty=true;}
    }
};
