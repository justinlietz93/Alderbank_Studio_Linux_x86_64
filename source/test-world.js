'use strict';
const {test}=require('node:test'),a=require('node:assert/strict'),B=require('./world.js');
const act=(s,kind,extra={})=>{const r=B.apply(s,B.SPAWN_ACTOR,{...extra,kind});a.equal(r.ok,true,r.line);return r};
const go=(s,x,y)=>{const p=B.travel(B.view(s),x,y);a.ok(p.length||B.view(s).player.x===x&&B.view(s).player.y===y);for(const q of p)act(s,'walk',q);a.deepEqual([B.view(s).player.x,B.view(s).player.y],[x,y]);};
const get=(s,k,x,y)=>{for(const q of B.approach(B.view(s),x,y))act(s,'walk',q);return act(s,'gather',{x,y})};
test('empty-handed to a settled cabin through normal actions',()=>{
 const s=B.fresh();a.equal(B.apply(s,B.SPAWN_ACTOR,{kind:'craft',item:'axe'}).ok,false);
 get(s,'branch',8,13);get(s,'stone',9,12);act(s,'craft',{item:'axe'});
 for(let i=0;i<6;i++)get(s,'branch',8,13);
 go(s,9,13);act(s,'craft',{item:'fire',x:9,y:14});
 for(let y=0;y<B.H&&B.count(B.view(s),'log')<6;y++)for(let x=0;x<B.W&&B.count(B.view(s),'log')<6;x++){
  if(B.get(s,x,y).kind!=='tree')continue;
  const path=B.travel(B.view(s),x,y);if(!path.length)continue;
  go(s,x,y)
  act(s,'chop',{x,y});
 }
 go(s,9,13);for(let i=0;i<20;i++)act(s,'wait');for(let i=0;i<2;i++)get(s,'branch',8,13);
 act(s,'craft',{item:'cabin',x:9,y:13});
 a.equal(B.get(s,9,13).kind,'cabin');a.equal(B.count(B.view(s),'log'),1);
 a.deepEqual(B.restore(JSON.stringify(s)),s);act(s,'rest');
});
test('seed remains planted across save and cannot yield early',()=>{
 let s=B.fresh();get(s,'berry',10,13);act(s,'plant',{x:9,y:14});
 a.equal(B.apply(s,B.SPAWN_ACTOR,{kind:'harvest',x:9,y:14}).ok,false);
 s=B.restore(JSON.stringify(s));
 while(s.turn<B.get(s,9,14).ripe)act(s,'wait');
 act(s,'harvest',{x:9,y:14});a.equal(B.count(B.view(s),'crop'),1);a.equal(B.count(B.view(s),'seed'),1);
});
test('quality follows materials; exhausted trees regrow without a reload',()=>{
 const s=B.fresh();get(s,'branch',8,13);get(s,'stone',9,12);
 const q=Math.round((B.view(s).bag.branch[0]+B.view(s).bag.stone[0])/2);
 act(s,'craft',{item:'axe'});a.equal(B.view(s).bag.axe[0],q);
 for(let i=0;i<6;i++)get(s,'branch',8,13);
 a.equal(B.available(s,B.get(s,8,13)),0);
 for(let i=0;i<20;i++)act(s,'wait');
 a.equal(B.available(s,B.get(s,8,13)),7);
});
test('paths cross a real ford and refuse deep river destinations',()=>{
 const s=B.fresh();const route=B.travel(B.view(s),28,13);a.ok(route.some(t=>t.kind==='ford'));
 a.ok(route.every(t=>t.kind!=='water'));go(s,28,13);
 for(let y=0;y<B.H;y++)for(let x=0;x<B.W;x++)if(B.get(s,x,y).kind==='water')a.deepEqual(B.travel(B.view(s),x,y),[]);
});
test('save rejects invalid terrain and disallows an incomplete version',()=>{
 const s=B.fresh();s.patch['1,2']={kind:'weird'};a.throws(()=>B.restore(s));
 a.throws(()=>B.restore({version:0}));a.throws(()=>B.fresh(-1));
});
test('two actors share depletion and cannot consume another actor’s inventory',()=>{
 const s=B.fresh();
 B.addActor(s,'visitor',8,12);
 get(s,'branch',8,13);
 go(s,9,13);B.apply(s,'visitor',{kind:'walk',x:8,y:13});
 const n=s.revision;
 a.equal(B.apply(s,'visitor',{kind:'gather',x:8,y:13},n).ok,true);
 a.equal(B.apply(s,B.SPAWN_ACTOR,{kind:'gather',x:8,y:13},n).ok,false);
 a.equal(B.available(s,B.get(s,8,13)),5);
 a.equal(B.count(B.view(s,'visitor'),'branch'),1);a.equal(B.count(B.view(s),'branch'),1);
 get(s,'stone',9,12);
 a.equal(B.apply(s,'visitor',{kind:'craft',item:'axe'}).ok,false);
 act(s,'craft',{item:'axe'});
 a.equal(B.count(B.view(s,'visitor'),'axe'),0);
 a.equal(B.count(B.view(s),'axe'),1);
 a.deepEqual(B.restore(JSON.stringify(s)),s);
});
test('a local interface only sees copies, and its action cannot substitute an actor',()=>{
 const local=B.localSession(),state=local.current();state.player.energy=0;state.bag.stone=[99];
 a.equal(local.current().player.energy,100);
 a.equal(local.dispatch({kind:'craft',item:'axe'},state.revision).ok,false);
 a.equal(local.dispatch({kind:'walk',x:8,y:13},state.revision).ok,true);
 a.equal(local.dispatch({kind:'gather',x:8,y:13,actor:'nobody'},local.current().revision).ok,true);
 a.equal(local.dispatch({kind:'gather',x:8,y:13},state.revision).ok,false);
 a.equal(B.count(local.current(),'branch'),1);
});
test('same initial state and command order reproduce the same saved state',()=>{
 function run(){
  const s=B.fresh(18431);B.addActor(s,'other',8,12);
  const operations=[['settler',{kind:'walk',x:8,y:13}],['settler',{kind:'gather',x:8,y:13}],['settler',{kind:'walk',x:9,y:13}],['other',{kind:'walk',x:8,y:13}],['other',{kind:'gather',x:8,y:13}]];
  for(const [id,cmd] of operations)a.equal(B.apply(s,id,cmd,s.revision).ok,true);
  return JSON.stringify(s);
 }
 a.equal(run(),run());
});

test('a cold campfire survives the save; one branch relights it and enables cooking',()=>{
 let s=B.fresh();
 const x=9,y=14;
 for(let i=0;i<7;i++)get(s,'branch',8,13);
 go(s,9,13);act(s,'craft',{item:'fire',x,y});
 a.equal(B.fuelLeft(s,B.get(s,x,y)),18);
 const v=B.view(s);
 let shore;
 for(let j=0;j<B.H&&!shore;j++)for(let i=0;i<B.W&&!shore;i++){
  const q=B.get(v,i,j),p=B.travel(v,i,j);
  if(q.kind==='reeds'&&p.length)shore=q;
 }
 a.ok(shore);go(s,shore.x,shore.y);get(s,'reed',shore.x,shore.y);get(s,'reed',shore.x,shore.y);
 act(s,'craft',{item:'pole'});
 const wet=[];
 for(let j=0;j<B.H;j++)for(let i=0;i<B.W;i++){
  const q=B.get(s,i,j),p=B.approach(B.view(s),i,j);
  if(q.kind==='water'&&p!==null)wet.push([q,p]);
 }
 wet.sort((a,b)=>a[1].length-b[1].length);
 for(const t of wet[0][1])act(s,'walk',t);
 act(s,'fish',wet[0][0]);go(s,x,y);
 while(B.fuelLeft(s,B.get(s,x,y)))act(s,'wait');
 s=B.restore(JSON.stringify(s));
 const rev=s.revision;
 const fish=B.count(B.view(s),'fish');
 a.match(B.apply(s,B.SPAWN_ACTOR,{kind:'craft',item:'cook'}).line,/lit fire/);
 a.equal(s.revision,rev);a.equal(B.count(B.view(s),'fish'),fish);
 act(s,'stoke',{x,y});a.equal(B.count(B.view(s),'branch'),0);
 a.equal(B.fuelLeft(s,B.get(s,x,y)),16);
 act(s,'craft',{item:'cook'});a.equal(B.count(B.view(s),'cookedFish'),1);
 const before=B.view(s).player.energy;act(s,'eat',{item:'cookedFish'});
 a.ok(B.view(s).player.energy>before);
});
test('an exhausted settler can rest outdoors, build habits into the ground, and reload them',()=>{
 let s=B.fresh();
 B.view(s).player.energy=0;
 a.equal(B.apply(s,B.SPAWN_ACTOR,{kind:'gather',x:8,y:13}).ok,false);
 act(s,'rest');a.equal(B.view(s).player.energy,3);
 get(s,'branch',8,13);go(s,9,13);
 for(let i=0;i<2;i++){act(s,'walk',{x:9,y:14});act(s,'walk',{x:9,y:13});}
 a.equal(B.get(s,9,14).traffic,2);
 a.equal(B.view(s).player.energy,1);
 s=B.restore(JSON.stringify(s));
 a.equal(B.get(s,9,14).traffic,2);a.equal(B.view(s).player.stride,2);
});

test('Alderbank is applied only at world creation; old v2 saves keep their entire country',()=>{
 const s=B.fresh(18431), site=B.view(s);
 for(const [x,y] of [[8,13],[6,13],[6,14]])a.equal(B.get(site,x,y).kind,'tree');
 a.equal(B.get(site,14,10).kind,'reeds');
 a.equal(B.get(site,14,12).ground,'gravel');
 a.equal(B.get(site,15,12).kind,'water');
 s.patch={'9,13':{kind:'grass'},'8,13':{kind:'tree'},'9,12':{kind:'boulder'},'10,13':{kind:'bush'},'9,14':{kind:'grass'}};
 const restored=B.restore(JSON.stringify(s));
 const original=[];
 for(let y=0;y<B.H;y++)for(let x=0;x<B.W;x++)original.push(B.get(restored,x,y).kind);
 const digest=require('node:crypto').createHash('sha256').update(original.join(',')).digest('hex');
 a.equal(digest,'9babeb4a69203cd9b6e9c3de8064890043d70e9b76353b339ee53342d17a6f19');
 a.deepEqual(restored,s);
});

test('a built cabin supplies its neighboring hearth through its shared shelves',()=>{
 let s=B.fresh(),v=()=>B.view(s);
 function work(kind,x,y){
  const path=B.approach(v(),x,y);a.notEqual(path,null);
  for(const step of path)act(s,'walk',step);
  act(s,kind,{x,y});
 }
 for(let i=0;i<7;i++)get(s,'branch',8,13);
 get(s,'stone',9,12);act(s,'craft',{item:'axe'});
 go(s,9,13);act(s,'craft',{item:'fire',x:9,y:14});
 for(let i=0;i<4;i++)work('gather',6,13);
 for(const [x,y] of [[8,13],[6,13],[6,14]])work('chop',x,y);
 a.equal(B.get(s,6,13).stump,true);
 go(s,9,13);act(s,'craft',{item:'cabin',x:9,y:13});
 act(s,'deposit',{x:9,y:13,item:'branch'});act(s,'deposit',{x:9,y:13,item:'log'});
 const stored=B.get(s,9,13).stores;
 a.deepEqual(stored,{branch:[10,10],log:[10]});
 s=B.restore(JSON.stringify(s));B.addActor(s,'neighbor',9,14);
 while(B.fuelLeft(v(),B.get(s,9,14)))act(s,'wait');
 const command=item=>({kind:'stoke',item,x:9,y:14});
 const revision=s.revision;
 a.equal(B.apply(s,'neighbor',command('log')).ok,false);a.equal(s.revision,revision);
 a.equal(B.firewood(B.view(s,'neighbor'),B.get(s,9,14),'branch'),2);
 a.equal(B.apply(s,'neighbor',command('branch')).ok,true);
 a.equal(B.fuelLeft(v(),B.get(s,9,14)),16);
 a.equal(B.apply(s,'neighbor',command('log'),revision).ok,false);
 a.equal(B.apply(s,'neighbor',command('log')).ok,true);
 a.equal(B.fuelLeft(v(),B.get(s,9,14)),55);
 a.deepEqual(B.get(s,9,13).stores,{branch:[10]});
 a.equal(B.apply(s,'neighbor',{kind:'withdraw',item:'branch',x:9,y:13}).ok,false);
 const door=B.approach(B.view(s,'neighbor'),9,13);
 for(const step of door)a.equal(B.apply(s,'neighbor',{kind:'walk',x:step.x,y:step.y}).ok,true);
 a.equal(B.apply(s,'neighbor',{kind:'withdraw',item:'branch',x:9,y:13}).ok,true);
 a.equal(B.count(B.view(s,'neighbor'),'branch'),1);
 a.deepEqual(B.get(s,9,13).stores,{});
});

test('shelf capacity, material quality and rejected transfers survive serialization',()=>{
 const s=B.fresh(),v=B.view(s);
 s.patch['9,14']={kind:'cabin',stores:{stone:Array(22).fill(11)}};
 go(s,9,14);v.bag.berry=[12,14,13];
 act(s,'deposit',{x:9,y:14,item:'berry'});
 a.deepEqual(B.get(s,9,14).stores.berry,[12,14]);a.deepEqual(v.bag.berry,[13]);
 const full=JSON.stringify(s);
 a.equal(B.apply(s,B.SPAWN_ACTOR,{kind:'deposit',x:9,y:14,item:'berry'}).ok,false);
 a.equal(JSON.stringify(s),full);
 act(s,'withdraw',{x:9,y:14,item:'berry'});a.deepEqual(v.bag.berry,[13,12,14]);
 const bad=B.restore(full);bad.patch['9,14'].stores.stone.push(10);
 a.throws(()=>B.restore(bad),/cabin supplies/);
 bad.patch['9,14'].stores={berry:[0]};a.throws(()=>B.restore(bad),/cabin supplies/);
 bad.patch['9,14']={kind:'grass',stores:{log:[10]}};a.throws(()=>B.restore(bad),/cabin supplies/);
});

test('walking with timber costs extra effort once per four strides',()=>{
 const s=B.fresh(),v=B.view(s);v.bag.log=[10,10,10];
 for(let i=0;i<2;i++){act(s,'walk',{x:9,y:14});act(s,'walk',{x:9,y:13});}
 a.equal(v.player.energy,98);
});
