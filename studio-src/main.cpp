#include "play.hpp"
#include "stride.hpp"
#include "tools.hpp"
#include "replay.hpp"
#include "sdl.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <tuple>

namespace fs=std::filesystem;
static void check(bool ok,const std::string& operation){
    if(!ok)throw std::runtime_error(operation+": "+SDL_GetError());
}
struct Video {
    SDL_Window* window=nullptr; SDL_Renderer* renderer=nullptr; SDL_Texture* texture=nullptr;
    void open(){
        // Some SDL display backends initialize Mesa even with the software
        // renderer. Keep its optional disk cache out of the user's profile.
        if(setenv("MESA_SHADER_CACHE_DISABLE","true",1)!=0)
            throw std::runtime_error("Cannot disable the display shader cache.");
        // Keep the click that activates the window out of the gameplay input queue.
        SDL_SetHint("SDL_MOUSE_FOCUS_CLICKTHROUGH","0");
        check(SDL_Init(SDL_INIT_VIDEO)==0,"Open desktop display");
        window=SDL_CreateWindow("Alderbank Studio  |  F2  Tools",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1100,720,SDL_WINDOW_SHOWN|SDL_WINDOW_RESIZABLE);
        check(window,"Create Earthmire window");SDL_SetWindowMinimumSize(window,640,400);
        renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
        check(renderer,"Open software renderer");
        std::cout<<"Earthmire · native Linux · SDL video driver "<<SDL_GetCurrentVideoDriver()<<"\n";
    }
    void size(int w,int h){
        if(texture)SDL_DestroyTexture(texture);
        texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
        check(texture,"Allocate window texture");
    }
    void compose(const Frame& f){
        check(SDL_UpdateTexture(texture,nullptr,f.pixels.data(),f.width*4)==0,"Upload frame");
        check(SDL_RenderClear(renderer)==0 && SDL_RenderCopy(renderer,texture,nullptr,nullptr)==0,"Draw window");
    }
    ~Video(){if(texture)SDL_DestroyTexture(texture);if(renderer)SDL_DestroyRenderer(renderer);if(window)SDL_DestroyWindow(window);SDL_Quit();}
};
struct App {
    using Direction=engine::Direction;
    using Clock=std::chrono::steady_clock;
    struct Target {bw::Point point; bool self=false;};
    Play& game;
    studio::Study& lab;
    const fs::path kit,profile;
    bool showTools=true,clean=false;
    Video video;
    ui::Hud hud;
    Frame frame,map;
    ObjectPicks picks;
    engine::Viewport viewport{1,1};
    engine::StrideInput stride;
    std::vector<int> columns;
    std::set<Sint32> pressedKeys;
    Camera presentedCamera;
    std::optional<bw::Point> surfaceAnchor;
    bool running=true,focused=true,dirty=true,settingsChanged=false,orbiting=false;
    Uint32 pressedButtons=0,ignoreHeldButtons=0;
    Uint8 cameraButton=0;
    int downX=0,downY=0,lastX=0,lastY=0;
    using Key=std::tuple<int,int,double,double,double,double,double,int,int,bw::Tick,size_t,double>;
    std::optional<Key> painted;
    App(Play& g,studio::Study& s,const fs::path& root,const fs::path& data)
        :game(g),lab(s),kit(root/"workshop"),profile(data){
        video.open();size();
        try{lab.reload(kit);lab.resume(profile);}
        catch(const std::exception& e){problem(e);}
    }
    void problem(const std::exception& e){
        clean=false;
        std::cerr<<"Studio: "<<e.what()<<"\n";
        game.say(e.what());
    }

    void size(){
        int w=0,h=0;SDL_GetWindowSize(video.window,&w,&h);
        if(w<=0 || h<=0 || (w==frame.width && h==frame.height))return;
        viewport=engine::Viewport(w,h);
        frame.resize(w,h);video.size(w,h);map.resize(viewport.width,viewport.height);
        columns.resize(w);
        for(int x=0;x<w;++x)columns[x]=viewport.sampleX(x);
        painted.reset();dirty=true;
    }
    void adjust(double yaw,double pitch,double scale){
        game.camera.turn(yaw,pitch,scale);
        settingsChanged=dirty=true;
    }
    std::optional<Target> targetAt(int x,int y,bool groundOnly=false) const{
        if(!painted || x<0 || y<0 || x>=frame.width || y>=frame.height)return {};
        const int mx=viewport.sampleX(x),my=viewport.sampleY(y);
        if(!groundOnly){
            if(picks.selfAt(mx,my)){const auto& p=game.actor().player;return Target{{p.x,p.y},true};}
            if(auto cell=picks.at(mx,my))return Target{*cell};
        }
        auto p=mapPick(presentedCamera,map.width,map.height,mx,my);
        if(!bw::inBounds(p.first,p.second))return {};
        const auto& cell=bw::get(game.world,p.first,p.second);
        if(!groundOnly && (cell.kind=="tree" || cell.kind=="cabin"))return {};
        return Target{{p.first,p.second}};
    }
    bool pin(int x,int y){
        const auto t=targetAt(x,y);
        if(!t){game.deselect();return false;}
        game.select(t->point,t->self);return true;
    }
    void pinCursorOrSelf(){
        if(!game.view.hasSelection && !pin(hud.mouseX,hud.mouseY)){
            const auto& p=game.actor().player;game.select({p.x,p.y},true);
        }
    }
    static std::optional<Direction> direction(Sint32 key){
        if(key=='w'||key==SDLK_UP)return Direction::Up;
        if(key=='s'||key==SDLK_DOWN)return Direction::Down;
        if(key=='a'||key==SDLK_LEFT)return Direction::Left;
        if(key=='d'||key==SDLK_RIGHT)return Direction::Right;
        return {};
    }
    void releaseKey(Sint32 k){
        pressedKeys.erase(k);
        if(auto d=direction(k)){
            for(auto held:pressedKeys)if(direction(held)==d)return;
            stride.release(*d);
        }
    }
    void endDrag(){
        if(cameraButton)SDL_CaptureMouse(0);
        cameraButton=0;orbiting=false;
    }
    void overlay(const std::string& page){
        stride.clear();endDrag();game.cancel();
        hud.local(page);dirty=true;
    }
    bool studioKey(Sint32 k){
        constexpr int f2=(1<<30)|59, f3=f2+1, f4=f2+2;
        if(k==f2){showTools=clean||!showTools;clean=false;}
        else if(k=='h')clean=!clean;
        else if(k>='1'&&k<='3'){
            game.camera.yaw=Camera::circle/8-209*.008;
            game.camera.tilt=.62;
            game.camera.zoom=k=='1'?1.7:k=='2'?2.3650000000000002:11.5;
            settingsChanged=true;
        }else if(k==f3){
            try{
                lab.reload(kit);lab.trial=true;lab.saveOptions(profile);
                clean=false;game.say("Reloaded. C toggles paint. V compares with the original.");
                std::cout<<"Studio kit loaded: "<<lab.kit.prop.faces.size()<<" triangles.\n";
            }catch(const std::exception& e){problem(e);}
        }else if(k==f4){
            try{studio::compare(profile,lab,viewport,game);game.say("Saved A and B in studies.");}
            catch(const std::exception& e){problem(e);}
        }else if(k=='v'||k=='c'||k=='t'||k=='g'||k=='p'||k=='f'){
            if(!lab.ready()){game.say("Check workshop files and press F3.");clean=false;dirty=true;return true;}
            if(k=='f')lab.pace=(lab.pace+1)%3;
            if(k=='v')lab.trial=!lab.trial;
            if(k=='c'){lab.paint=!lab.paint;lab.trial=true;}
            if(k=='g'){lab.showProp=!lab.trial||!lab.showProp;lab.trial=true;}
            if(k=='t'){lab.rotation=(lab.rotation+1)%24;lab.trial=lab.showProp=true;}
            if(k=='p'){
                if(!painted)draw();
                auto chosen=targetAt(hud.mouseX,hud.mouseY,true);
                if(chosen){
                    const auto& tile=bw::get(game.world,chosen->point.x,chosen->point.y);
                    if(tile.kind=="grass"&&!tile.stump){
                        lab.spot=chosen->point;lab.trial=lab.showProp=true;
                        std::cout<<"Prop at "<<lab.spot.x<<" "<<lab.spot.y<<"\n";
                    }else {clean=false;game.say("Point at clear grass and press P.");}
                }else {clean=false;game.say("Point inside the clearing and press P.");}
            }
            try{lab.saveOptions(profile);}catch(const std::exception& e){problem(e);}
        }else return false;
        painted.reset();dirty=true;
        return true;
    }
    void key(Sint32 k){
        if(k==SDLK_ESCAPE){
            if(hud.page!="world")overlay("close");
            else{endDrag();stride.clear();game.deselect();}
            return;
        }
        if(hud.page=="world"&&studioKey(k))return;
        if(k=='i'){overlay(hud.page=="pack"?"close":"pack");return;}
        if(k==1073741882){overlay(hud.page=="help"?"close":"help");return;}
        if(hud.page!="world")return;
        if(auto d=direction(k)){stride.press(*d);return;}
        if(k=='q')adjust(-.13,0,1);
        else if(k=='r')adjust(.13,0,1);
        else if(k=='e'){stride.clear();pinCursorOrSelf();game.use();}
        else if(k==SDLK_TAB){pinCursorOrSelf();game.cycle();}
        else if(k=='x'){stride.clear();game.inHand("rest");}
        else if(k=='.'){stride.clear();game.inHand("wait");}
        else if(k=='+'||k=='=')adjust(0,0,1.12);
        else if(k=='-')adjust(0,0,1./1.12);
        else if(k=='[')adjust(0,-.04,1);
        else if(k==']')adjust(0,.04,1);
        else if(k=='0'){game.camera=Camera{};settingsChanged=true;}
        else if(k=='m'){game.view.motion=!game.view.motion;settingsChanged=true;}
        else if(k==1073741886)game.checkpoint();
        else if(k==1073741890){stride.clear();game.loadCheckpoint();painted.reset();}
        dirty=true;
    }
    void focus(bool gained){
        if(focused==gained)return;
        focused=gained;pressedKeys.clear();stride.clear();endDrag();
        hud.mouseX=hud.mouseY=-1;
        if(gained)ignoreHeldButtons|=SDL_GetMouseState(nullptr,nullptr);
        else{ignoreHeldButtons|=pressedButtons;game.interruptWalk();}
        pressedButtons=0;dirty=true;
    }
    void button(const SDL_MouseButtonEvent& e){
        const auto b=e.button;
        if(!b || b>32)return;
        const Uint32 bit=Uint32(1)<<(b-1);
        const int x=e.x,y=e.y;
        if(e.type==SDL_MOUSEBUTTONUP){
            const bool valid=focused && (pressedButtons&bit) && !(ignoreHeldButtons&bit);
            pressedButtons&=~bit;ignoreHeldButtons&=~bit;
            if(b!=cameraButton)return;
            const bool use=valid && b==SDL_BUTTON_RIGHT && !orbiting &&
                std::abs(x-downX)<=4 && std::abs(y-downY)<=4 && hud.page=="world";
            endDrag();
            if(use && pin(x,y)){stride.clear();game.use();}
            dirty=true;return;
        }
        if(!focused){ignoreHeldButtons|=bit;return;}
        if(ignoreHeldButtons&bit)return;
        pressedButtons|=bit;hud.mouseX=x;hud.mouseY=y;
        if(hud.page=="world"&&showTools&&!clean&&x>=frame.width-301&&
           x<frame.width-16&&y>=16&&y<248){dirty=true;return;}
        if(hud.page!="world"){
            if(b==SDL_BUTTON_LEFT){
                const auto id=hud.hit(x,y);
                if(id=="close")overlay("close");
                else if(id.rfind("eat:",0)==0)game.inHand(id);
            }
            dirty=true;return;
        }
        // SDL may deliver a resize immediately followed by a click. Bring the
        // color and ownership surfaces to the current window size together.
        if(!painted)draw();
        if(b==SDL_BUTTON_LEFT){
            stride.clear();
            if(e.clicks>=2){
                if(auto t=targetAt(x,y,true)){
                    const auto subject=targetAt(x,y);
                    if(subject && !subject->self && subject->point.x==t->point.x && subject->point.y==t->point.y)
                        game.select(t->point);
                    else game.deselect();
                    game.walk(t->point);
                }
            }else pin(x,y);
        }else if((b==SDL_BUTTON_RIGHT || b==SDL_BUTTON_MIDDLE) && !cameraButton){
            cameraButton=b;downX=lastX=x;downY=lastY=y;orbiting=false;SDL_CaptureMouse(1);
        }
        dirty=true;
    }
    void event(const SDL_Event& e){
        if(e.type==SDL_QUIT){running=false;return;}
        if(e.type==SDL_WINDOWEVENT){
            if(e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED)size();
            if(e.window.event==SDL_WINDOWEVENT_EXPOSED)dirty=true;
            if(e.window.event==SDL_WINDOWEVENT_LEAVE && !cameraButton){hud.mouseX=hud.mouseY=-1;dirty=true;}
            if(e.window.event==SDL_WINDOWEVENT_FOCUS_LOST)focus(false);
            if(e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED)focus(true);
            if(e.window.event==SDL_WINDOWEVENT_CLOSE)running=false;
            return;
        }
        if(e.type==SDL_KEYUP){releaseKey(e.key.keysym.sym);return;}
        if(e.type==SDL_MOUSEBUTTONDOWN || e.type==SDL_MOUSEBUTTONUP){button(e.button);return;}
        if(!focused)return;
        if(e.type==SDL_KEYDOWN){
            const auto k=e.key.keysym.sym;
            if(!e.key.repeat && pressedKeys.insert(k).second)key(k);
        }else if(e.type==SDL_MOUSEMOTION){
            const int x=e.motion.x,y=e.motion.y;
            if(cameraButton){
                if(std::abs(x-downX)>4 || std::abs(y-downY)>4)orbiting=true;
                if(orbiting){adjust((x-lastX)*.008*lab.rhythm().drag,(y-lastY)*.0016*lab.rhythm().drag,1);lastX=x;lastY=y;}
            }
            hud.mouseX=x;hud.mouseY=y;dirty=true;
        }else if(e.type==SDL_MOUSEWHEEL && hud.page=="world"){
            const int dy=e.wheel.direction==1?-e.wheel.y:e.wheel.y;
            if(dy)adjust(0,0,std::pow(lab.rhythm().wheel,std::clamp(dy,-6,6)));
        }
    }
    void draw(){
        const auto gait=game.pose();auto& c=game.camera;c.focusX=gait.x;c.focusY=gait.y;
        game.describe();
        const auto sel=game.view.hasSelection && !game.view.selfTarget?game.target():bw::Point{-1,-1};
        const Key now{map.width,map.height,c.focusX,c.focusY,c.yaw,c.tilt,c.zoom,sel.x,sel.y,game.world.revision,game.route.size(),gait.phase};
        if(!painted || now!=*painted){
            drawStudio(map,game.world,game.actor(),c,sel,game.route,&gait,&picks,lab);
            surfaceAnchor.reset();
            if(bw::inBounds(sel.x,sel.y)){
                const auto& subject=bw::get(game.world,sel.x,sel.y);
                if(subject.kind=="tree" || subject.kind=="cabin"){
                    const auto at=mapProject(c,map.width,map.height,sel.x,sel.y,16.);
                    surfaceAnchor=picks.nearestOwned(sel,int(std::lround(at.x)),int(std::lround(at.y)));
                }
            }
            painted=now;presentedCamera=c;
        }
        if(map.width==frame.width && map.height==frame.height)frame.pixels=map.pixels;
        else for(int y=0;y<frame.height;++y){
            const auto* row=map.pixels.data()+size_t(viewport.sampleY(y))*map.width;
            auto* dst=frame.pixels.data()+size_t(y)*frame.width;
            for(int x=0;x<frame.width;++x)dst[x]=row[columns[x]];
        }
        ui::State label=game.view;
        const bool inTools=showTools&&!clean&&hud.mouseX>=frame.width-301&&hud.mouseX<frame.width-16&&
                           hud.mouseY>=16&&hud.mouseY<248;
        if(!inTools && !label.hasSelection && hud.page=="world" && !cameraButton){
            auto t=targetAt(hud.mouseX,hud.mouseY);
            if(t && (t->self || bw::get(game.world,t->point.x,t->point.y).kind!="grass")){
                label.selected=t->point;label.hasSelection=true;label.selfTarget=t->self;
                const auto actions=earthmire::actionsAt(game.world,game.actor(),t->point,t->self);
                label.actionLabel=actions.empty()?"Inspect":actions.front().label;
                label.moreActions=actions.size()>1;
            }
        }
        const double x=label.selfTarget?gait.x:label.selected.x,y=label.selfTarget?gait.y:label.selected.y;
        const auto& feature=bw::get(game.world,label.selected.x,label.selected.y).kind;
        const double height=label.selfTarget?13:feature=="tree"?8:feature=="reeds"?6:
            feature=="boulder"||feature=="bush"||feature=="fire"?4:0;
        auto anchor=viewport.toDisplay(mapProject(c,map.width,map.height,x,y,height));
        if(label.hasSelection && !label.selfTarget && (feature=="tree" || feature=="cabin")){
            if(!game.view.hasSelection)anchor={double(hud.mouseX),double(hud.mouseY)};
            else if(surfaceAnchor)anchor=viewport.toDisplay({double(surfaceAnchor->x),double(surfaceAnchor->y)});
            else label.hasSelection=false;
        }else if(anchor.x<0 || anchor.y<0 || anchor.x>=frame.width || anchor.y>=frame.height){
            const auto hovered=targetAt(hud.mouseX,hud.mouseY);
            if(hovered && hovered->self==label.selfTarget && hovered->point.x==label.selected.x && hovered->point.y==label.selected.y)
                anchor={double(hud.mouseX),double(hud.mouseY)};
        }
        if(!clean||hud.page!="world")hud.draw(frame,game.world,label,anchor);
        if(showTools&&!clean&&hud.page=="world")studio::tools(frame,lab);
        video.compose(frame);SDL_RenderPresent(video.renderer);dirty=false;game.dirty=false;
    }
    bool capture(const std::string& path){
        // Read the final software window renderer before present and compare it to the
        // game's submitted frame. This catches a broken texture format or pitch.
        video.compose(frame);Frame presented(frame.width,frame.height);
        check(SDL_RenderReadPixels(video.renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,presented.pixels.data(),presented.width*4)==0,"Read renderer pixels");
        std::ofstream out(path,std::ios::binary);
        if(!out)return false;
        out<<"P6\n"<<frame.width<<" "<<frame.height<<"\n255\n";
        for(size_t i=0;i<presented.pixels.size();++i){
            auto pixel=presented.pixels[i];if(((pixel^frame.pixels[i])&0xffffff)!=0)throw std::runtime_error("Presented RGB differs from submitted frame.");
            const char rgb[]={char(pixel>>16),char(pixel>>8),char(pixel)};
            out.write(rgb,3);
        }
        out.close();SDL_RenderPresent(video.renderer);return !out.fail();
    }
    void run(Replay* replay){
        ReplayBindings bindings;
        bindings.hit=[&](const std::string& label)->ReplayBindings::Pixel{
            auto p=hud.center(label);if(!p)return {};return {{p->x,p->y}};
        };
        bindings.tile=[&](int x,int y)->ReplayBindings::Pixel{
            if(!bw::inBounds(x,y))return {};
            auto p=viewport.toDisplay(mapProject(presentedCamera,map.width,map.height,x,y));
            int i=int(std::lround(p.x)),j=int(std::lround(p.y));
            if(i<0||j<0||i>=frame.width||j>=frame.height)return {};
            return {{i,j}};
        };
        bindings.capture=[&](const std::string& path){return capture(path);};
        bindings.resize=[&](int w,int h){SDL_SetWindowSize(video.window,w,h);};
        bindings.turn=[&](){return game.world.turn;};
        while(running){
            SDL_Event e{};
            while(SDL_PollEvent(&e))event(e);
            if(!running)break;
            if(focused){
                if(auto step=stride.poll(game.camera.yaw,Clock::now(),std::chrono::milliseconds(lab.rhythm().interval)))game.manual(step->dx,step->dy);
                game.advance();
            }
            if(game.dirty||dirty)draw();
            if(settingsChanged&&!cameraButton){game.persistView();settingsChanged=false;}
            if(replay)replay->tick(game.busy(),bindings);
            const int timeout=replay?2:game.busy()||stride.active()?12:200;
            if(SDL_WaitEventTimeout(&e,timeout))event(e);
        }
        if(settingsChanged)game.persistView();
    }
};
int main(int argc,char** argv){
    try{
        fs::path data,assets,replayFile;
        for(int i=1;i<argc;i++){
            std::string arg=argv[i];
            if(arg=="--help"){std::cout<<"Alderbank-Studio [--data-dir DIR] [--assets DIR] [--replay FILE]\n";return 0;}
            if((arg=="--data-dir"||arg=="--assets"||arg=="--replay")&&i+1<argc){
                (arg=="--data-dir"?data:arg=="--assets"?assets:replayFile)=argv[++i];continue;
            }
            throw std::runtime_error("Unknown or incomplete option: "+arg);
        }
        const auto installation=local::installationDirectory();
        if(assets.empty()){
            auto folder=fs::canonical("/proc/self/exe").parent_path();
            assets=folder/"assets";
            if(!fs::is_directory(assets))assets=folder.parent_path()/"assets";
        }
        ui::loadAssets(assets.string());
        local::Slot files(data.empty()?installation/"studio-saves":data);
        studio::seed(installation,files);
        studio::Study lab;
        Play game(files,lab);
        std::unique_ptr<Replay> replay;
        if(!replayFile.empty())replay=std::make_unique<Replay>(replayFile.string());
        App app(game,lab,installation,files.dir);app.run(replay.get());return 0;
    }catch(const std::exception& e){std::cerr<<"Earthmire: "<<e.what()<<"\n";return 1;}
}

