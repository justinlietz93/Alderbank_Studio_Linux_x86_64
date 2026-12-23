#include "../native/world.hpp"
#include "../engine/heat.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace bw;
constexpr Point hearth{9,13};
void expect(bool value,const char* message){if(!value)throw std::runtime_error(message);}
Tile& ground(World& w,int x,int y){return w.tiles.at(y*W+x);}
Tile& setGround(World& w,int x,int y,std::string kind){
    auto& t=ground(w,x,y);
    t=Tile{};t.x=x;t.y=y;t.kind=std::move(kind);t.changed=true;
    return t;
}
World bank(){
    World w=fresh();
    for(int y=11;y<=15;++y)for(int x=7;x<=11;++x)setGround(w,x,y,"grass");
    setGround(w,hearth.x,hearth.y,"fire");
    auto& a=w.actors.at(SETTLER);
    a.bag["fish"]={Item{12.5},Item{9}};
    a.bag["branch"]={10};
    return w;
}
void act(World& w,std::string kind,int x=NO_COORD,int y=NO_COORD,const std::string& item={}){
    const auto prior=w.revision;
    auto r=apply(w,SETTLER,{kind,x,y,item},prior);
    if(!r.ok)throw std::runtime_error(kind+" failed: "+r.line);
    expect(w.revision==prior+1,"passive heat must add no extra revisions");
}
void reject(World& w,Command c,Tick revision){
    const auto before=save(w);
    expect(!apply(w,SETTLER,c,revision).ok,"expected rejected command");
    expect(save(w)==before,"rejected command advanced material or changed an inventory");
}
int dose(const World& w){return get(w,hearth.x,hearth.y).fish.value().exposure;}
void retained(const World& w,int expectedDose){
    const auto& f=get(w,hearth.x,hearth.y).fish.value();
    expect(f.quality==12.5 && f.exposure==expectedDose,"the stone-held fish lost its quality or exposure");
}
void invalid(const std::string& raw,const std::string& oldText,const std::string& newText){
    auto bytes=raw;const auto found=bytes.find(oldText);
    expect(found!=std::string::npos,"missing malformed save anchor");
    bytes.replace(found,oldText.size(),newText);
    try{restore(bytes);}catch(const std::runtime_error&){return;}
    throw std::runtime_error("invalid fish state accepted");
}
void contactAndResidue(){
    World w=bank();
    auto& hearthTile=ground(w,hearth.x,hearth.y);
    hearthTile.burnUntil=1;
    act(w,"layfish",hearth.x,hearth.y);
    retained(w,2);
    expect(count(w.actors.at(SETTLER).bag,"fish")==1,"laying did not transfer exactly one fish");
    reject(w,{"layfish",9,13,{}},w.revision);
    reject(w,{"liftfish",9,13,{}},w.revision-1);
    auto initial=save(w);auto copy=restore(initial);
    expect(save(copy)==initial,"partial dose did not roundtrip exactly");
    invalid(initial,"\"exposure\":2","\"exposure\":7");
    invalid(initial,"\"exposure\":2","\"exposure\":2.5");
    invalid(initial,"\"quality\":12.5","\"quality\":0");
    act(w,"rest");act(copy,"rest");
    retained(w,2);
    expect(save(w)==save(copy),"a restored cold exposure diverged");
    // A lit source two cells away cannot reach these stones.
    setGround(w,11,13,"fire").burnUntil=w.turn+10;
    act(w,"wait");retained(w,2);
    act(w,"stoke",9,13,"branch");retained(w,4);
    act(w,"walk",9,14);retained(w,6);
    expect(roasted(*hearthTile.fish),"fish should be roasted after receiving the remaining dose");
    act(w,"liftfish",9,13);expect(!hearthTile.fish,"lifting did not clear the stones");
    const auto& bag=w.actors.at(SETTLER).bag;
    expect(count(bag,"cookedFish")==1 && bag.at("cookedFish").front().quality==12.5,"roast quality or count changed");
    reject(w,{"liftfish",9,13,{}},w.revision);
    std::cout<<"Residual exposure after extinction and rest: 2/6. Relit stones: 4/6. Next stride: 6/6. Lifted one q12.5 roast.\n";
}
void equalSources(){
    World directly=bank(),one=bank(),pair=bank();
    ground(directly,9,13).burnUntil=8;
    setGround(one,8,13,"fire").burnUntil=8;
    setGround(pair,8,13,"fire").burnUntil=8;
    setGround(pair,10,13,"fire").burnUntil=8;
    for(World* w:{&directly,&one,&pair})act(*w,"layfish",9,13);
    expect(dose(directly)==2 && dose(pair)==2 && dose(one)==1,"contact, radiant and combined dose disagree");
    for(int i=0;i<2;++i)for(World* w:{&directly,&one,&pair})act(*w,"wait");
    retained(directly,6);retained(pair,6);retained(one,3);
    for(int i=0;i<3;++i)act(one,"wait");
    retained(one,6);
    // Multi-tick work must integrate a source only while it actually burns.
    World late=bank();ground(late,9,13).burnUntil=2;
    act(late,"layfish",9,13);
    World split=restore(save(late));
    act(late,"rest");
    for(int i=0;i<4;++i)act(split,"wait");
    retained(late,4);expect(dose(split)==dose(late),"single and split elapsed time absorbed different doses");
    std::cout<<"One direct contact and two weak contacts each roasted at tick 3. One weak contact roasted at tick 6. An expiring flame transferred the same dose across split and four-tick waits.\n";
}
void carryingAndShelves(){
    World w=bank();ground(w,9,13).burnUntil=45;
    setGround(w,10,12,"cabin");
    refreshDoorways(w);
    act(w,"layfish",9,13);
    act(w,"liftfish",9,13);
    act(w,"rest");
    expect(w.actors.at(SETTLER).bag.at("fish").back().exposure==2,"fish absorbed hearth heat while in the pack");
    act(w,"walk",10,13);
    act(w,"deposit",10,12,"fish");
    expect(ground(w,10,12).stores.at("fish").back().exposure==2,"deposit changed partial fish");
    w=restore(save(w));
    // Take the other raw fish off the stack by placing it, then retrieving it.
    act(w,"rest");act(w,"withdraw",10,12,"fish");
    const auto& bag=w.actors.at(SETTLER).bag;
    expect(bag.at("fish")[0].quality==9 && bag.at("fish")[1].quality==12.5 &&
           bag.at("fish")[1].exposure==2,"shelves cooked or reordered a stored fish");
    act(w,"layfish",9,13);act(w,"liftfish",9,13);
    act(w,"layfish",9,13);retained(w,4);
    std::cout<<"An early lift, pack, cabin deposit, save/reopen and withdrawal retained two distinct fish and q12.5 heat progress; returning it to contact resumed at 4/6.\n";
}
}
int main(){
    try{contactAndResidue();equalSources();carryingAndShelves();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
