#include "replay.hpp"
#include "sdl.hpp"
#include <array>
#include <cctype>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>

namespace {
std::string trimmed(std::string text) {
    const auto first=text.find_first_not_of(" \t\r\n");
    if(first==std::string::npos)return {};
    return text.substr(first,text.find_last_not_of(" \t\r\n")-first+1);
}

template<size_t N>
std::array<int,N> numbers(const std::string& args) {
    std::istringstream input(args);
    std::array<int,N> values{};
    for(auto& value:values)
        if(!(input>>value))throw std::runtime_error("expected " + std::to_string(N) + " integer arguments");
    if(!(input>>std::ws).eof())throw std::runtime_error("unexpected trailing argument");
    return values;
}

void post(SDL_Event& event) {
    if(SDL_PushEvent(&event)!=1)throw std::runtime_error("SDL rejected a replay event");
}

void motion(int x,int y,int dx=0,int dy=0,unsigned buttons=0) {
    SDL_Event e{};
    e.type=SDL_MOUSEMOTION;
    e.motion.x=x;e.motion.y=y;e.motion.xrel=dx;e.motion.yrel=dy;e.motion.state=buttons;
    post(e);
}
void button(int x,int y,unsigned number,bool down,int clicks=1) {
    SDL_Event e{};
    e.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP;
    e.button.button=number;e.button.state=down?1:0;e.button.clicks=clicks;
    e.button.x=x;e.button.y=y;
    post(e);
}
void click(int x,int y,int clicks=1) {
    motion(x,y);
    button(x,y,1,true,clicks);
    button(x,y,1,false,clicks);
    std::cout << " -> (" << x << ',' << y << ')';
}
int keycode(std::string name) {
    for(auto& ch:name)ch=char(std::tolower(static_cast<unsigned char>(ch)));
    if(name.size()==1)return static_cast<unsigned char>(name.front());
    // SDL2 uses ASCII for printing keys and sets bit 30 on direction scancodes.
    static const std::map<std::string,int> named={
        {"enter",13},{"escape",27},{"space",32},{"tab",9},
        {"left",(1<<30)|80},{"right",(1<<30)|79},{"up",(1<<30)|82},{"down",(1<<30)|81},
        {"f2",(1<<30)|59},{"f3",(1<<30)|60},{"f4",(1<<30)|61},{"f5",(1<<30)|62},{"f9",(1<<30)|66}
    };
    const auto it=named.find(name);
    if(it==named.end())throw std::runtime_error("unknown key " + name);
    return it->second;
}
}

Replay::Replay(const std::string& path) {
    std::ifstream file(path);
    if(!file)throw std::runtime_error("Cannot open replay file " + path);
    int number=0;
    for(std::string text;std::getline(file,text);) {
        ++number;
        text=trimmed(text);
        if(text.empty()||text.front()=='#')continue;
        std::istringstream row(text);
        std::string op,arguments;
        row>>op;std::getline(row,arguments);
        if(!lines.empty() && lines.back().op=="quit")
            throw std::runtime_error("Replay input follows quit at line " + std::to_string(number));
        lines.push_back({number,op,trimmed(arguments)});
    }
    if(file.bad()||lines.empty()||lines.back().op!="quit")
        throw std::runtime_error("Replay must finish with quit");
}

void Replay::tick(bool busy,const ReplayBindings& b) {
    if(next>=lines.size())return;
    if(waitFrames) { --waitFrames;return; }
    const auto& line=lines[next];
    const auto& op=line.op;
    const auto& args=line.arguments;
    try {
        // This observation only releases subsequent input. Movement is still driven
        // by real held SDL keys and the normal native event loop.
        bool pending=op=="settle" && busy;
        if(op=="until-turn"){
            const int goal=numbers<1>(args)[0];
            if(!b.turn||goal<0)throw std::runtime_error("invalid turn observation");
            pending=b.turn()<goal;
        }
        if(pending) {
            const auto now=std::chrono::steady_clock::now();
            if(settleSince==std::chrono::steady_clock::time_point{})settleSince=now;
            if(now-settleSince>std::chrono::seconds(30))throw std::runtime_error("expected native state was not reached");
            return;
        }
        settleSince={};
        ++next;
        std::cout << "Replay " << line.number << "  " << op << ' ' << args;
        if(op=="click") {
            const auto p=b.hit(args);
            if(!p)throw std::runtime_error("control is outside the visible layout");
            click(p->first,p->second);
        } else if(op=="tile" || op=="double-tile") {
            const auto xy=numbers<2>(args);
            const auto p=b.tile(xy[0],xy[1]);
            if(!p)throw std::runtime_error("tile center is outside the map viewport");
            click(p->first,p->second,op=="double-tile"?2:1);
        } else if(op=="point" || op=="double-point") {
            const auto xy=numbers<2>(args);
            click(xy[0],xy[1]);
            if(op=="double-point")click(xy[0],xy[1],2);
        } else if(op=="resize"){
            const auto wh=numbers<2>(args);
            if(!b.resize||wh[0]<900||wh[1]<640||wh[0]>4096||wh[1]>2160)
                throw std::runtime_error("unsupported test window size");
            b.resize(wh[0],wh[1]);
        } else if(op=="keys-down" || op=="keys-up"){
            if(args.empty()||args.find_first_not_of("wasd")!=std::string::npos)
                throw std::runtime_error("expected a movement chord, e.g. wd");
            for(char key:args){
                SDL_Event e{};
                bool down=op=="keys-down";e.type=down?SDL_KEYDOWN:SDL_KEYUP;
                e.key.state=down?1:0;e.key.keysym.sym=key;post(e);
            }
        } else if(op=="until-turn"){
            // read above, never submitted as a world command
        } else if(op=="drag") {
            const auto xy=numbers<4>(args);
            motion(xy[0],xy[1]);
            button(xy[0],xy[1],3,true);
            motion(xy[2],xy[3],xy[2]-xy[0],xy[3]-xy[1],4);
            button(xy[2],xy[3],3,false);
        } else if(op=="wheel") {
            SDL_Event e{};
            e.type=SDL_MOUSEWHEEL;e.wheel.y=numbers<1>(args)[0];post(e);
        } else if(op=="focus") {
            if(args!="lost"&&args!="gained")throw std::runtime_error("focus expects lost or gained");
            SDL_Event e{};e.type=SDL_WINDOWEVENT;
            e.window.event=args=="lost"?SDL_WINDOWEVENT_FOCUS_LOST:SDL_WINDOWEVENT_FOCUS_GAINED;
            post(e);
        } else if(op=="move-pointer"){
            const auto xy=numbers<2>(args);motion(xy[0],xy[1]);
        } else if(op=="mouse-down"||op=="mouse-up"){
            const auto bxy=numbers<3>(args);
            if(bxy[0]<1||bxy[0]>3)throw std::runtime_error("expected button 1 through 3, x and y");
            button(bxy[1],bxy[2],unsigned(bxy[0]),op=="mouse-down");
        } else if(op=="key"||op=="key-down"||op=="key-up"||op=="repeat") {
            SDL_Event e{};e.key.keysym.sym=keycode(args);
            if(op!="key-up"){
                e.type=SDL_KEYDOWN;e.key.state=1;e.key.repeat=op=="repeat";post(e);
            }
            if(op=="key"||op=="key-up"){
                e.type=SDL_KEYUP;e.key.state=0;e.key.repeat=0;post(e);
            }
        } else if(op=="wait") {
            const int count=numbers<1>(args)[0];
            if(count<0||count>10000)throw std::runtime_error("frame wait must be 0 through 10000");
            waitFrames=static_cast<unsigned>(count);
        } else if(op=="capture") {
            if(args.empty() || !b.capture(args))throw std::runtime_error("could not capture the native frame");
        } else if(op=="settle" || op=="quit") {
            numbers<0>(args);
            if(op=="quit") { SDL_Event e{};e.type=SDL_QUIT;post(e); }
        } else throw std::runtime_error("unknown replay operation");
        std::cout << '\n' << std::flush;
    } catch(const std::exception& e) {
        std::cout << '\n';
        throw std::runtime_error("Replay line " + std::to_string(line.number) + " (" + op + " " + args + "): " + e.what());
    }
}
