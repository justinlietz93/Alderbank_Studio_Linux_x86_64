#include "world.hpp"
#include "tree_scale.hpp"
#include "world_scale.hpp"
#include "../engine/heat.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <set>
#include <stdexcept>

namespace bw {
const std::map<std::string,std::string> names{
    {"branch","Branch"},{"stone","Stone"},{"axe","Stone axe"},{"log","Log"},{"berry","Berry"},
    {"fish","Fish"},{"cookedFish","Roasted fish"},{"reed","Reed"},{"pole","Fishing pole"},
    {"seed","Wild seed"},{"crop","Turnip"}
};
const std::map<std::string,std::string> features{
    {"tree","Birch stand"},{"boulder","Boulder"},{"bush","Berry thicket"},{"reeds","Reed bed"},
    {"water","River"},{"grass","Meadow"},{"fire","Campfire"},{"cabin","Cabin"},
    {"furrow","Planted plot"},{"ford","Shallow ford"}
};
const std::map<std::string,Recipe> recipes{
    {"axe",{{{"branch",1},{"stone",1}},"axe","",""}},
    {"pole",{{{"branch",1},{"reed",2}},"pole","",""}},
    {"fire",{{{"branch",5}},"","fire",""}},
    {"cabin",{{{"log",5},{"branch",3}},"","cabin",""}},
    {"cook",{{{"fish",1}},"cookedFish","","fire"}}
};

double noise(int seed,int x,int y,int k){
    auto n=std::uint32_t(seed)^(std::uint32_t(x)+11u)*1597334677u
         ^(std::uint32_t(y)+31u)*3812015801u^(std::uint32_t(k)+1u)*122949829u;
    n=(n^(n>>16))*0x45d9f3bu;
    return double(n^(n>>16))/4294967296.0;
}
bool inBounds(int x,int y){return x>=0&&x<W&&y>=0&&y<H;}
const Tile& get(const World& w,int x,int y){
    static const Tile outside;
    return inBounds(x,y)?w.tiles[y*W+x]:outside;
}
int range(int x,int y,int xx,int yy){return std::abs(x-xx)+std::abs(y-yy);}
int count(const Inventory& bag,const std::string& item){
    const auto it=bag.find(item);
    return it==bag.end()?0:static_cast<int>(it->second.size());
}
int storeSize(const Tile& t){
    int n=0;
    for(const auto& [item,stack]:t.stores)n+=static_cast<int>(stack.size());
    return n;
}
namespace {
constexpr std::array<Point,4> neighbors{{{1,0},{-1,0},{0,1},{0,-1}}};
constexpr std::array<Point,4> shelfOrder{{{0,-1},{-1,0},{1,0},{0,1}}};
const std::map<std::string,int> stocks{{"tree",7},{"boulder",9},{"bush",3},{"reeds",3}};
std::string terrain(int seed,int x,int y){
    const int river=14+static_cast<int>(std::floor(2.5*std::sin(y*.23)+1.4*std::cos(y*.41)));
    const double v=noise(seed,x,y);
    if(x==river||x==river+1)return (y==7||y==23)?"ford":"water";
    if(x==river-1||x==river+2)return v<.6?"reeds":"grass";
    if(v<.23)return "tree";
    if(v<.30)return "bush";
    return v<.355?"boulder":"grass";
}
bool walkable(const Tile& t){return !t.kind.empty()&&t.kind!="water"&&t.kind!="boulder";}
std::string lower(std::string s){if(s[0]>='A'&&s[0]<='Z')s[0]=char(s[0]-'A'+'a');return s;}
}
// Keep every preexisting passage connected. Open ground is one component;
// an ordinary house needs one edge into it. A legacy house on an isthmus
// needs a second opening into the other component, visible in the same wall.
void refreshDoorways(World& w){
    namespace sc=earthmire::scale;
    w.doors.fill(0);
    std::array<int,W*H> components;
    for(int i=0;i<W*H;i++)components[i]=i;
    auto root=[&](int i){
        while(components[i]!=i){components[i]=components[components[i]];i=components[i];}
        return i;
    };
    auto join=[&](int a,int b){
        a=root(a);b=root(b);
        if(a==b)return false;
        components[b]=a;return true;
    };
    for(const auto& a:w.tiles){
        if(a.kind=="cabin" || !walkable(a))continue;
        for(int side:{1,2}){
            const auto d=sc::directions[side];const auto& b=get(w,a.x+d.x,a.y+d.y);
            if(walkable(b) && b.kind!="cabin")join(a.y*W+a.x,b.y*W+b.x);
        }
    }
    // Preserve built doors before resolving unrecorded legacy buildings.
    for(const auto& a:w.tiles)if(a.kind=="cabin" && a.entrances){
        const int i=a.y*W+a.x;
        for(int side=0;side<4;side++)if(a.entrances&(1<<side)){
            const auto d=sc::directions[side];const auto& b=get(w,a.x+d.x,a.y+d.y);
            if(!walkable(b))continue;
            const int j=b.y*W+b.x;join(i,j);w.doors[i]|=1<<side;
            if(b.kind=="cabin")w.doors[j]|=1<<((side+2)%4);
        }
    }
    // Choose a safe yard before a garden or hearth. Use the latter only
    // when an old map has no other connection into that component.
    for(int tier=0;tier<3;tier++)for(int side:sc::preferredDoor)for(const auto& a:w.tiles){
        if(a.kind!="cabin")continue;
        const int i=a.y*W+a.x;const auto d=sc::directions[side];
        const auto& b=get(w,a.x+d.x,a.y+d.y);
        const int quality=b.kind=="cabin"?2:b.kind=="fire"||b.kind=="furrow"?1:0;
        if(!walkable(b) || tier!=quality)continue;
        const int j=b.y*W+b.x;
        if(join(i,j)){w.doors[i]|=1<<side;if(b.kind=="cabin")w.doors[j]|=1<<((side+2)%4);}
    }
}
namespace {
bool clearWall(const World& w,Point from,Point to){
    namespace sc=earthmire::scale;
    if(from.x==to.x && from.y==to.y)return true;
    const int side=sc::sideOf(to.x-from.x,to.y-from.y);
    if(side<0)return false;
    const auto& a=get(w,from.x,from.y);const auto& b=get(w,to.x,to.y);
    return (a.kind!="cabin" || sc::doorwayFits(sc::cabinShape(w,a),side,0.,sc::bodyRadiusM)) &&
           (b.kind!="cabin" || sc::doorwayFits(sc::cabinShape(w,b),(side+2)%4,0.,sc::bodyRadiusM));
}
}
bool canStep(const World& w,Point from,Point to){
    namespace sc=earthmire::scale;
    const int side=sc::sideOf(to.x-from.x,to.y-from.y);
    const auto& a=get(w,from.x,from.y);const auto& b=get(w,to.x,to.y);
    if(side<0 || !walkable(a) || !walkable(b))return false;
    if(!clearWall(w,from,to))return false;
    // Swept body against the actual root, allowing the centre lane beside
    // the tree to remain walkable in old forests. Canopies are overhead.
    for(const auto* tree:{&a,&b})if(tree->kind=="tree" || tree->stump){
        const auto shape=sc::treeShape(w,*tree);
        const double x=tree->x+shape.offsetX,y=tree->y+shape.offsetY;
        const double dx=x-std::clamp(x,double(std::min(from.x,to.x)),double(std::max(from.x,to.x)));
        const double dy=y-std::clamp(y,double(std::min(from.y,to.y)),double(std::max(from.y,to.y)));
        if(std::hypot(dx,dy)*sc::tileM<sc::bodyRadiusM+shape.rootRadiusM)return false;
    }
    return true;
}
namespace {
bool roomFor(const World& w,const Tile& site,const std::string& kind){
    namespace sc=earthmire::scale;
    for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
        if(!dx&&!dy)continue;
        const auto& adjacent=get(w,site.x+dx,site.y+dy);
        if(adjacent.kind!="cabin")continue;
        if(kind=="cabin")return false;
        const auto s=sc::cabinShape(w,adjacent);
        const int side=sc::sideOf(-dx,-dy);
        if(side>=0 && (s.doorMask&(1<<side)))return false;
        const double radius=kind=="fire"?.28:.45;
        if(-dx+radius>s.xMin && -dx-radius<s.xMax &&
           -dy+radius>s.yMin && -dy-radius<s.yMax)return false;
    }
    return true;
}
}
World baseTerrain(int seed){
    if(seed<0)throw std::runtime_error("Invalid seed.");
    World w;
    w.seed=seed;
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        auto& t=w.tiles[y*W+x];t.x=x;t.y=y;t.kind=terrain(seed,x,y);
    }
    return w;
}
World fresh(int seed){
    World w=baseTerrain(seed);
    static constexpr const char* bank[]={
        "    T.l...g","   TT.ll..s","  TTllO..gr","  lTTOO...r"," TlTll...gs",
        "  l.lO...gg"," lT.T.b.ggg","  Tll....gg"," llb....gs","  T...b.gr","   Tll.sr","   lT.sr"
    };
    static const std::map<char,std::pair<std::string,std::string>> cover{
        {'T',{"tree","loam"}},{'l',{"grass","loam"}},{'O',{"boulder","gravel"}},
        {'b',{"bush",""}},{'.',{"grass",""}},{'g',{"grass","gravel"}},
        {'s',{"grass","sedge"}},{'r',{"reeds","sedge"}}
    };
    for(int row=0;row<12;row++)for(int col=0;bank[row][col];col++){
        const auto it=cover.find(bank[row][col]);
        auto& t=w.tiles[(7+row)*W+4+col];
        if(it==cover.end()||t.kind=="water"||t.kind=="ford")continue;
        t.kind=it->second.first;t.ground=it->second.second;t.changed=true;
    }
    w.actors[SETTLER].log={"At Alderbank the birches give way to an open shelf above the river."};
    return w;
}
int available(const World& w,const Tile& t){
    const auto found=stocks.find(t.kind);
    const int maximum=found==stocks.end()?0:found->second;
    if(t.readyAt>=0)return w.turn>=t.readyAt?maximum:0;
    return t.left>=0?t.left:maximum;
}
int fuelLeft(const World& w,const Tile& t){
    if(t.kind!="fire"||t.burnUntil<=w.turn)return 0;
    return static_cast<int>(std::min<Tick>(t.burnUntil-w.turn,std::numeric_limits<int>::max()));
}
namespace {
int emission(const Tile& tile,Tick now){
    return tile.kind=="fire" && tile.burnUntil>now ? 3 : 0;
}
engine::HeatReceiver stoneHeat(const World& w,const Tile& stones,Tick now){
    engine::HeatReceiver heat{2};
    if(stones.kind!="fire")return heat;
    heat.contact(emission(stones,now),2);
    for(auto d:neighbors)heat.contact(emission(get(w,stones.x+d.x,stones.y+d.y),now),1);
    return heat;
}
// Turning a fish by hand holds it directly over a flame within arm's reach.
engine::HeatReceiver handHeat(const World& w,const Actor& actor,Tick now){
    engine::HeatReceiver heat{3};
    const auto& p=actor.player;
    heat.contact(emission(get(w,p.x,p.y),now),3);
    for(auto d:neighbors)heat.contact(emission(get(w,p.x+d.x,p.y+d.y),now),3);
    return heat;
}
void exposeFood(World& w,int elapsed){
    for(auto& t:w.tiles){
        if(!t.fish || roasted(*t.fish))continue;
        for(Tick tick=w.turn;tick<w.turn+elapsed;++tick){
            t.fish->exposure=engine::exposedForTick(t.fish->exposure,stoneHeat(w,t,tick),ROAST_DOSE);
        }
    }
}
} // namespace
int cookingHeat(const World& w,const Tile& stones){return stoneHeat(w,stones,w.turn).received;}
int firewood(const World& w,const Actor& a,const Tile& fire,const std::string& item){
    int n=count(a.bag,item);
    if(fire.kind=="fire")for(auto d:shelfOrder){
        const auto& t=get(w,fire.x+d.x,fire.y+d.y);
        if(t.kind=="cabin")n+=count(t.stores,item);
    }
    return n;
}
bool validActorId(const std::string& id){
    if(id.empty()||id.size()>40||id=="__proto__"||id=="constructor"||id=="prototype")return false;
    return std::all_of(id.begin(),id.end(),[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-';});
}
void addActor(World& w,const std::string& id,int x,int y){
    if(!validActorId(id)||w.actors.count(id)||!walkable(get(w,x,y)))throw std::runtime_error("Invalid actor or location.");
    for(const auto& [other,a]:w.actors)if(a.player.x==x&&a.player.y==y)throw std::runtime_error("Invalid actor or location.");
    Actor a;a.player.x=x;a.player.y=y;
    w.actors.emplace(id,std::move(a));++w.revision;
}
namespace {
struct Turn {
    World& world;
    Actor& actor;
    Result fail(const std::string& line)const{return {false,line,world.revision};}
    Result finish(const std::string& line,int delay=1,int energy=1){
        exposeFood(world,delay);
        world.turn+=delay;
        actor.player.energy=std::max(0.0,actor.player.energy-energy);
        ++world.revision;
        if(!line.empty()){
            actor.log.push_back(line);
            if(actor.log.size()>50)actor.log.erase(actor.log.begin());
        }
        return {true,line,world.revision};
    }
    bool byFire(int fuel)const{
        const auto& p=actor.player;
        if(fuelLeft(world,get(world,p.x,p.y))>=fuel)return true;
        for(auto d:neighbors)if(fuelLeft(world,get(world,p.x+d.x,p.y+d.y))>=fuel)return true;
        return false;
    }
    bool reachable(const Tile* t)const{
        return t&&range(t->x,t->y,actor.player.x,actor.player.y)<=1 &&
               clearWall(world,{actor.player.x,actor.player.y},{t->x,t->y});
    }
    Result rest(){
        const auto& p=actor.player;
        const bool shelter=get(world,p.x,p.y).kind=="cabin",warm=byFire(4);
        actor.player.energy=std::min(100.0,p.energy+(shelter?9:3)+(warm?10:0));
        return finish(warm?"A rest by the fire restores your strength.":shelter?"You rest under the roof.":"You stop to catch your breath.",4,0);
    }
    Result shelve(Tile* t,const std::string& item,bool deposit){
        if(!reachable(t)||t->kind!="cabin" || ((t->x!=actor.player.x || t->y!=actor.player.y) &&
           !canStep(world,{actor.player.x,actor.player.y},{t->x,t->y})))return fail("Stand in the cabin or at its door.");
        if(!names.count(item))return fail("Choose a supply for the cabin shelves.");
        const int carried=count(actor.bag,item);
        const int amount=deposit?std::min(carried,STORE_CAPACITY-storeSize(*t)):count(t->stores,item);
        if(amount<=0){
            if(deposit&&carried)return fail("The cabin shelves are full.");
            return fail(deposit?"Your pack holds none of that supply.":"There is none of that supply on these shelves.");
        }
        auto& source=deposit?actor.bag[item]:t->stores[item];
        auto& dest=deposit?t->stores[item]:actor.bag[item];
        dest.insert(dest.end(),source.begin(),source.begin()+amount);
        source.erase(source.begin(),source.begin()+amount);
        if(!deposit)t->stores.erase(item);
        t->changed=true;
        return finish(std::string(deposit?"Set on the cabin shelves":"Taken from the cabin shelves")+" · "+
                      std::to_string(amount)+" × "+lower(names.at(item))+".",1,0);
    }
    Result stoke(Tile* t,const std::string& requested){
        if(!reachable(t)||t->kind!="fire")return fail("Stand beside a campfire.");
        const std::string item=requested.empty()?"branch":requested;
        const int burn=fuelLeft(world,*t);
        if(item!="branch"&&item!="log")return fail("Use a branch or a log for fuel.");
        if(item=="log"&&!burn)return fail("The stones are cold. Light a branch before laying on a log.");
        if(burn>32)return fail("The fire is already well stocked.");
        std::string source="your pack";
        if(count(actor.bag,item))actor.bag[item].erase(actor.bag[item].begin());
        else{
            Tile* cabin=nullptr;
            for(auto d:shelfOrder){
                const int x=t->x+d.x,y=t->y+d.y;
                const auto& other=get(world,x,y);
                if(other.kind=="cabin"&&count(other.stores,item)){cabin=&world.tiles[y*W+x];break;}
            }
            if(!cabin)return fail("You need one "+item+" in your pack or in a cabin beside the fire.");
            auto& stock=cabin->stores[item];stock.erase(stock.begin());
            if(stock.empty())cabin->stores.erase(item);
            cabin->changed=true;source="the cabin shelves";
        }
        t->burnUntil=world.turn+burn+(item=="log"?40:17);t->changed=true;
        return finish(std::string(burn?"You feed the fire":"You light the fire")+" with a "+item+" from "+source+".",1,0);
    }
    Result craft(Tile* t,const std::string& item){
        const auto it=recipes.find(item);
        if(it==recipes.end())return fail("Unknown recipe.");
        const auto& r=it->second;
        if(item=="cook"){
            int dose=count(actor.bag,"fish") ? actor.bag.at("fish").front().exposure : 0;
            for(int i=0;i<2;++i)dose=engine::exposedForTick(dose,handHeat(world,actor,world.turn+i),ROAST_DOSE);
            if(dose<ROAST_DOSE)return fail("Cooking needs a lit fire with fuel for two ticks.");
        }
        if(!r.build.empty()&&(!reachable(t)||t->kind!="grass"))return fail("Choose a nearby clear meadow tile.");
        if(!r.build.empty() && !roomFor(world,*t,r.build))return fail("Leave room for the dwelling and its approach.");
        if(item=="cabin"){
            // A new site cannot appropriate the settlement's only passage.
            // Old homes on a chokepoint retain the openings needed to leave.
            auto trial=world;
            for(auto& old:trial.tiles)if(old.kind=="cabin")old.entrances=world.doors[old.y*W+old.x];
            const int site=t->y*W+t->x;
            trial.tiles[site].kind="cabin";
            refreshDoorways(trial);
            const int mask=trial.doors[site];
            if(!mask || (mask&(mask-1)))return fail("Leave a clear passage around the dwelling.");
            for(int i=0;i<W*H;i++)if(world.tiles[i].kind=="cabin" && trial.doors[i]!=world.doors[i])
                return fail("Leave a clear passage around the dwelling.");
            for(int side=0;side<4;side++)if(mask&(1<<side)){
                auto d=earthmire::scale::directions[side];
                const auto& entry=get(world,t->x+d.x,t->y+d.y);
                if(entry.kind=="fire" || entry.kind=="furrow")return fail("The dwelling needs a clear doorstep.");
            }
        }
        for(const auto& [input,n]:r.cost)if(count(actor.bag,input)<n)return fail("Need "+std::to_string(n)+" × "+lower(names.at(input))+".");
        if(actor.player.energy<3)return fail("Eat or rest before working.");
        double q=0;int pieces=0;
        for(const auto& [input,n]:r.cost){
            auto& stack=actor.bag[input];
            for(int i=0;i<n;i++){q+=stack[i].quality;++pieces;}
            stack.erase(stack.begin(),stack.begin()+n);
        }
        if(!r.build.empty()){
            t->kind=r.build;t->stump=false;t->changed=true;
            if(r.build=="cabin"){
                // Establish the as-built passages before a second house can
                // alter the connectivity of an unconstrained legacy yard.
                for(auto& old:world.tiles)if(old.kind=="cabin" && &old!=t && !old.entrances){
                    old.entrances=world.doors[old.y*W+old.x];old.changed=true;
                }
                refreshDoorways(world);
                t->entrances=world.doors[t->y*W+t->x];
                t->floorPlan=earthmire::scale::packPlan(earthmire::scale::fittedCabin(world,*t));
            }
            if(r.build=="fire")t->burnUntil=world.turn+20;
            actor.marks[r.build]=true;
            return finish("Built "+features.at(r.build)+".",2,3);
        }
        q=std::round(q/pieces);actor.bag[r.made].push_back(q);
        if(r.made=="axe")actor.marks["axe"]=true;
        const auto value=std::to_string(q);
        return finish("Made "+names.at(r.made)+" · q"+value.substr(0,value.find('.'))+".",2,3);
    }
    Result placeOrLift(Tile* stones,bool lay){
        if(!reachable(stones)||stones->kind!="fire")return fail("Stand beside the hearth stones.");
        if(lay){
            if(stones->fish)return fail("There is already a fish on the stones.");
            if(!count(actor.bag,"fish"))return fail("There is no raw fish in your pack.");
            auto& stack=actor.bag.at("fish");
            stones->fish=stack.front();
            stack.erase(stack.begin());
            stones->changed=true;
            return finish("You lay a fish across the hearth stones.",1,0);
        }
        if(!stones->fish)return fail("The stones are empty.");
        const auto fish=*stones->fish;
        const bool done=roasted(fish);
        actor.bag[done?"cookedFish":"fish"].emplace_back(fish.quality,done?0:fish.exposure);
        stones->fish.reset();
        stones->changed=true;
        return finish(done?"You lift the roasted fish from the stones.":"You lift the uncooked fish from the stones.",1,0);
    }
    Result run(const Command& c,Tile* t){
        const auto& k=c.kind;auto& p=actor.player;
        if(k=="wait")return finish("You wait and listen.",1,0);
        if(k=="rest")return rest();
        if(k=="deposit"||k=="withdraw")return shelve(t,c.item,k=="deposit");
        if(k=="stoke")return stoke(t,c.item);
        if(k=="layfish"||k=="liftfish")return placeOrLift(t,k=="layfish");
        if(k=="eat"){
            static const std::map<std::string,int> meals{{"berry",13},{"crop",28},{"cookedFish",36}};
            if(!meals.count(c.item)||!count(actor.bag,c.item))return fail("No food of that kind.");
            auto& stack=actor.bag[c.item];stack.erase(stack.begin());
            p.energy=std::min(100.0,p.energy+meals.at(c.item));
            return finish("You eat "+lower(names.at(c.item))+".",1,0);
        }
        if(k=="craft")return craft(t,c.item);
        if(!t || range(t->x,t->y,p.x,p.y)>1 || (k!="walk" && !reachable(t)))return fail("Move closer first.");
        if(k=="walk"){
            if(t->x==p.x&&t->y==p.y)return fail("You are already there.");
            if(t->kind=="water")return fail("The river is too deep. Follow the bank to a ford.");
            if(t->kind=="boulder")return fail("The boulder blocks the way.");
            if(!canStep(world,{p.x,p.y},{t->x,t->y}))return fail("Use the doorway around the wall.");
            p.x=t->x;p.y=t->y;p.stride=(p.stride+1)%4;
            if(t->kind=="grass"){t->traffic=std::min(6,t->traffic+1);t->changed=true;}
            return finish("",1,p.stride==0?(count(actor.bag,"log")>=3?2:1):0);
        }
        if(p.energy<3)return fail("Eat or rest before working.");
        if(t->kind=="tree" && (k=="gather" || k=="chop") && (t->x!=p.x || t->y!=p.y))
            return fail("Stand beside the trunk.");
        if(k=="plant"){
            if(!roomFor(world,*t,"furrow"))return fail("Leave room for the dwelling and its approach.");
            if(t->kind!="grass"||!count(actor.bag,"seed"))return fail("Plant a wild seed on a clear meadow tile.");
            auto& seeds=actor.bag["seed"];seeds.erase(seeds.begin());
            t->stump=false;t->kind="furrow";t->ripe=world.turn+10;t->changed=true;
            return finish("A seed goes into the earth.",1,2);
        }
        if(k=="harvest"){
            if(t->kind!="furrow"||world.turn<t->ripe)return fail("The crop needs more time.");
            actor.bag["crop"].push_back(10);actor.bag["seed"].push_back(10);
            t->ripe=-1;t->kind="grass";t->changed=true;actor.marks["harvest"]=true;
            return finish("Pulled a turnip and saved seed.",1,2);
        }
        if(k=="fish"){
            if((t->kind!="water"&&t->kind!="ford")||!count(actor.bag,"pole"))return fail("A fishing pole and nearby water are needed.");
            actor.bag["fish"].push_back(10+std::floor(5*noise(world.seed,t->x,t->y,7)));
            return finish("A fish takes the line.",3,3);
        }
        if(k=="chop"){
            if(t->kind!="tree"||!count(actor.bag,"axe"))return fail("An axe and adjacent standing tree are needed.");
            actor.bag["log"].insert(actor.bag["log"].end(),2,10);
            t->kind="grass";t->stump=true;t->left=-1;t->readyAt=-1;t->traffic=0;t->changed=true;
            if(t->ground.empty())t->ground="loam";
            return finish("The birch falls. Two logs are yours.",3,3);
        }
        static const std::map<std::string,std::string> products{{"tree","branch"},{"boulder","stone"},{"bush","berry"},{"reeds","reed"}};
        const int left=available(world,*t);
        if(!products.count(t->kind)||!left)return fail("Nothing to gather here right now.");
        const auto& item=products.at(t->kind);
        const int q=item=="branch"?10:10+static_cast<int>(5*noise(world.seed,t->x,t->y,2));
        actor.bag[item].push_back(q);
        if(item=="berry"&&!actor.marks["firstSeed"]){actor.bag["seed"].push_back(10);actor.marks["firstSeed"]=true;}
        t->left=left-1;t->readyAt=left==1&&t->kind!="boulder"?world.turn+20:-1;t->changed=true;
        return finish("Gathered "+lower(names.at(item))+" · q"+std::to_string(q)+".");
    }
};
}
Result apply(World& w,const std::string& id,const Command& c,Tick expectedRevision){
    if(w.revision!=expectedRevision)return {false,"World changed; refresh before acting.",w.revision};
    if(!validActorId(id)||!w.actors.count(id))return {false,"Unknown actor.",w.revision};
    static const std::set<std::string> actions{"wait","rest","stoke","deposit","withdraw","eat","craft","walk","plant","harvest","fish","chop","gather","layfish","liftfish"};
    if(!actions.count(c.kind)||(!c.item.empty()&&!names.count(c.item)&&!recipes.count(c.item)))return {false,"Invalid command.",w.revision};
    auto& a=w.actors.at(id);
    const int x=c.x==NO_COORD?a.player.x:c.x,y=c.y==NO_COORD?a.player.y:c.y;
    if(c.kind=="walk")for(const auto& [other,b]:w.actors)if(other!=id&&b.player.x==x&&b.player.y==y)return {false,"Someone is standing there.",w.revision};
    // Record the fitted outline only when a change to neighboring ground
    // would otherwise resize a standing legacy house on its next load.
    std::vector<std::pair<Tile*,int>> oldPlans;
    if(inBounds(x,y) && (c.kind=="plant" || c.kind=="harvest" || c.kind=="chop" ||
        (c.kind=="craft" && (c.item=="fire" || c.item=="cabin")))){
        for(int j=std::max(0,y-1);j<=std::min(H-1,y+1);j++)for(int i=std::max(0,x-1);i<=std::min(W-1,x+1);i++){
            auto& neighbor=w.tiles[j*W+i];
            if(neighbor.kind=="cabin" && !neighbor.floorPlan)
                oldPlans.emplace_back(&neighbor,earthmire::scale::packPlan(earthmire::scale::fittedCabin(w,neighbor)));
        }
    }
    auto result=Turn{w,a}.run(c,inBounds(x,y)?&w.tiles[y*W+x]:nullptr);
    if(result.ok)for(auto [house,plan]:oldPlans){
        if(!house->entrances){house->entrances=w.doors[house->y*W+house->x];house->changed=true;}
        if(plan!=earthmire::scale::packPlan(earthmire::scale::fittedCabin(w,*house))){house->floorPlan=plan;house->changed=true;}
    }
    return result;
}
std::vector<Point> travel(const World& w,const Actor& a,int x,int y){
    if(!walkable(get(w,x,y)))return {};
    const int start=a.player.y*W+a.player.x,end=y*W+x;
    std::array<int,W*H> parent;parent.fill(-1);parent[start]=start;
    std::queue<int> todo;todo.push(start);
    while(!todo.empty()){
        const int i=todo.front();todo.pop();
        if(i==end){
            std::vector<Point> path;
            for(int j=i;j!=start;j=parent[j])path.push_back({j%W,j/W});
            std::reverse(path.begin(),path.end());return path;
        }
        for(auto d:neighbors){
            const int xx=i%W+d.x,yy=i/W+d.y;
            if(!canStep(w,{i%W,i/W},{xx,yy}))continue;
            const int j=yy*W+xx;
            if(parent[j]!=-1)continue;
            parent[j]=i;todo.push(j);
        }
    }
    return {};
}
std::optional<std::vector<Point>> approach(const World& w,const Actor& a,int x,int y){
    if(!inBounds(x,y))return std::nullopt;
    const auto& tile=get(w,x,y);
    if(tile.kind=="tree" || tile.kind=="cabin"){
        if(a.player.x==x && a.player.y==y)return std::vector<Point>{};
        if(tile.kind=="cabin" && canStep(w,{a.player.x,a.player.y},{x,y}))return std::vector<Point>{};
        auto route=travel(w,a,x,y);
        if(route.empty())return {};
        if(tile.kind=="cabin")route.pop_back(); // Stop at its open threshold for shelf work.
        return route;
    }
    if(range(x,y,a.player.x,a.player.y)<=1 && clearWall(w,{a.player.x,a.player.y},{x,y}))return std::vector<Point>{};
    std::optional<std::vector<Point>> best;
    for(auto d:neighbors){
        if(!clearWall(w,{x+d.x,y+d.y},{x,y}))continue;
        auto path=travel(w,a,x+d.x,y+d.y);
        if(!path.empty()&&(!best||path.size()<best->size()))best=std::move(path);
    }
    return best;
}
} // namespace bw
