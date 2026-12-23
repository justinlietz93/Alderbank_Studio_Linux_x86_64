#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace bw {
constexpr int W=36,H=30,STORE_CAPACITY=24,NO_COORD=-10000;
inline constexpr char SETTLER[]="settler";
using Tick=std::int64_t;
struct Item {
    double quality;
    int exposure;
    Item(double quality=10,int exposure=0):quality(quality),exposure(exposure){}
    // Older quality-only clients can still compare, display or average a stack.
    operator double()const{return quality;}
};
using Inventory=std::map<std::string,std::vector<Item>>;
using PlacedFish=Item;
constexpr int ROAST_DOSE=6;
inline bool roasted(const PlacedFish& fish){return fish.exposure>=ROAST_DOSE;}
struct Point { int x=0,y=0; };
struct Player { int x=9,y=13; double energy=100; int stride=0; };
struct Actor {
    Player player;
    Inventory bag;
    std::map<std::string,bool> marks;
    std::vector<std::string> log;
};
struct Tile {
    int x=-1,y=-1;
    std::string kind,ground;
    bool stump=false,changed=false;
    int left=-1,traffic=0;
    int entrances=0; // Established sides, or zero for an unconstrained legacy outline.
    int floorPlan=0; // Optional fitted wall distances, packed in hundredths of a navigation cell.
    Tick readyAt=-1,burnUntil=-1,ripe=-1;
    Inventory stores;
    std::optional<PlacedFish> fish;
};
struct World {
    int seed=18431;
    Tick turn=0,revision=0;
    std::map<std::string,Actor> actors;
    std::array<Tile,W*H> tiles;
    std::array<unsigned char,W*H> doors{}; // Derived from walkable ground and walls on load/build.
};
struct Recipe {
    std::vector<std::pair<std::string,int>> cost;
    std::string made,build,near;
};
struct Command {
    std::string kind;
    int x=NO_COORD,y=NO_COORD;
    std::string item;
};
struct Result { bool ok; std::string line; Tick revision; };
extern const std::map<std::string,std::string> names,features;
extern const std::map<std::string,Recipe> recipes;
double noise(int seed,int x,int y,int k=0);
World fresh(int seed=18431);
void refreshDoorways(World&);
bool canStep(const World&, Point from, Point to);
World baseTerrain(int seed); // Authored patches are loaded from the save.
const Tile& get(const World&,int x,int y); // Out of bounds returns an empty kind.
bool inBounds(int x,int y);
bool validActorId(const std::string&);
int range(int x,int y,int otherX,int otherY);
int count(const Inventory&,const std::string& item);
int available(const World&,const Tile&);
int fuelLeft(const World&,const Tile&);
int cookingHeat(const World&,const Tile& stones);
int firewood(const World&,const Actor&,const Tile& fire,const std::string& item);
int storeSize(const Tile&);
void addActor(World&,const std::string& id,int x,int y);
Result apply(World&,const std::string& actor,const Command&,Tick expectedRevision);
std::vector<Point> travel(const World&,const Actor&,int x,int y);
std::optional<std::vector<Point>> approach(const World&,const Actor&,int x,int y);
std::string save(const World&);
World restore(const std::string&);
} // namespace bw
