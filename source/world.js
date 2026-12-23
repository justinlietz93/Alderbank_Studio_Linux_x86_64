(function (root) {
'use strict';
const W=36, H=30, SPAWN=[9,13], VERSION=2;
const names={branch:'Branch',stone:'Stone',axe:'Stone axe',log:'Log',berry:'Berry',fish:'Fish',cookedFish:'Roasted fish',reed:'Reed',pole:'Fishing pole',seed:'Wild seed',crop:'Turnip'};
const recipes={axe:{cost:{branch:1,stone:1},made:'axe'},pole:{cost:{branch:1,reed:2},made:'pole'},fire:{cost:{branch:5},build:'fire'},cabin:{cost:{log:5,branch:3},build:'cabin'},cook:{cost:{fish:1},made:'cookedFish',near:'fire'}};
const features={tree:'Birch stand',boulder:'Boulder',bush:'Berry thicket',reeds:'Reed bed',water:'River',grass:'Meadow',fire:'Campfire',cabin:'Cabin',furrow:'Planted plot'};
const range=(a,b)=>Math.abs(a.x-b.x)+Math.abs(a.y-b.y);
function noise(seed,x,y,k=0){let n=seed^Math.imul(x+11,1597334677)^Math.imul(y+31,3812015801)^Math.imul(k+1,122949829);n=Math.imul(n^(n>>>16),0x45d9f3b);return ((n^(n>>>16))>>>0)/4294967296}
function terrain(seed,x,y){const r=14+Math.floor(2.5*Math.sin(y*.23)+1.4*Math.cos(y*.41));if(x===r||x===r+1)return y===7||y===23?'ford':'water';if(x===r-1||x===r+2)return noise(seed,x,y)<.6?'reeds':'grass';const v=noise(seed,x,y);return v<.23?'tree':v<.30?'bush':v<.355?'boulder':'grass'}
// The western bank is the same recognizable starting place in every new world.
// Blank cells blend into the seeded country. Deep water and fords keep their course.
const alderbankRows = [
 '    T.l...g', // north ford approach, y=7
 '   TT.ll..s',
 '  TTllO..gr',
 '  lTTOO...r',
 ' TlTll...gs',
 '  l.lO...gg',
 ' lT.T.b.ggg', // spawn, y=13
 '  Tll....gg',
 ' llb....gs',
 '  T...b.gr',
 '   Tll.sr',
 '   lT.sr'
];
const bankCover = {
 T:{kind:'tree',ground:'loam'}, l:{kind:'grass',ground:'loam'},
 O:{kind:'boulder',ground:'gravel'},
 b:{kind:'bush'}, '.':{kind:'grass'}, g:{kind:'grass',ground:'gravel'},
 s:{kind:'grass',ground:'sedge'}, r:{kind:'reeds',ground:'sedge'}
};
function openingBank(seed){
 const patch={};
 for(const [row,line] of alderbankRows.entries()){
  const y=7+row;
  for(let col=0;col<line.length;col++){
   const cover=bankCover[line[col]];
   if(!cover)continue;
   const x=4+col,existing=terrain(seed,x,y);
   if(existing!=='water'&&existing!=='ford')patch[x+','+y]={...cover};
  }
 }
 return patch;
}
function seedWorld(seed=18431){
 if(!Number.isInteger(seed)||seed<0||seed>2147483647)throw Error('Invalid seed');
 return {version:VERSION,seed,turn:0,player:{x:SPAWN[0],y:SPAWN[1],energy:100},
  patch:openingBank(seed),bag:{},marks:{},
  log:['At Alderbank the birches give way to an open shelf above the river.']};
}
function get(s,x,y){if(x<0||x>=W||y<0||y>=H)return null;const b=s.patch[x+','+y];return {x,y,kind:terrain(s.seed,x,y),...b}}
function put(s,t){const {x,y,...values}=t;s.patch[x+','+y]=values}
const stock={tree:7,boulder:9,bush:3,reeds:3};
function available(s,t){return t.readyAt==null?(t.left??stock[t.kind]??0):s.turn>=t.readyAt?(stock[t.kind]??0):0}
function count(s,item){return (s.bag[item]||[]).length}
function add(s,item,q=10){(s.bag[item]??=[]).push(q)}
function note(s,line){s.log.push(line);if(s.log.length>50)s.log.shift();return line}
function done(s,line,delay=1,energy=1){s.turn+=delay;s.player.energy=Math.max(0,s.player.energy-energy);return {ok:true,line:line?note(s,line):''}}
function fail(line){return {ok:false,line}}
function fuelLeft(s,t){return t?.kind==='fire'?Math.max(0,(t.burnUntil??0)-s.turn):0}
function adjacent(s,kind,predicate=()=>true){for(let y=s.player.y-1;y<=s.player.y+1;y++)for(let x=s.player.x-1;x<=s.player.x+1;x++){const t=get(s,x,y);if(t?.kind===kind&&range(t,s.player)<=1&&predicate(t))return t}return null}
const STORE_CAPACITY=24;
const storedCount=(tile,item)=>tile?.stores?.[item]?.length??0;
const storeSize=tile=>Object.values(tile.stores??{}).reduce((n,stack)=>n+stack.length,0);
function cabinShelves(s,fire){
 if(fire?.kind!=='fire')return [];
 return [[0,-1],[-1,0],[1,0],[0,1]].map(([dx,dy])=>get(s,fire.x+dx,fire.y+dy)).filter(t=>t?.kind==='cabin');
}
function firewood(s,fire,item='branch'){
 return count(s,item)+cabinShelves(s,fire).reduce((n,t)=>n+storedCount(t,item),0);
}
const sides=[[0,-1],[1,0],[0,1],[-1,0]],doorOrder=[2,1,0,3];
function doors(s){
 const tiles=Array.from({length:W*H},(_,i)=>get(s,i%W,Math.floor(i/W)));
 const groups=tiles.map((_,i)=>i),open=new Map();
 function join(i,j){
  function root(k){while(groups[k]!==k){groups[k]=groups[groups[k]];k=groups[k]}return k}
  i=root(i);j=root(j);if(i===j)return false;groups[j]=i;return true;
 }
 function adjacent(t,side){
  const x=t.x+sides[side][0],y=t.y+sides[side][1];
  if(x>=0&&x<W&&y>=0&&y<H){const a=tiles[y*W+x];if(a.kind!=='water'&&a.kind!=='boulder')return a}
 }
 const idx=t=>t.y*W+t.x;
 for(const t of tiles)if(!['water','boulder','cabin'].includes(t.kind))
  for(const side of [1,2]){const a=adjacent(t,side);if(a&&a.kind!=='cabin')join(idx(t),idx(a))}
 for(const t of tiles)if(t.kind==='cabin'&&t.entrances)for(let side=0;side<4;side++){
  if(!(t.entrances&(1<<side)))continue;
  const a=adjacent(t,side);if(!a)continue;
  join(idx(t),idx(a));open.set(idx(t),(open.get(idx(t))||0)|(1<<side));
  if(a.kind==='cabin')open.set(idx(a),(open.get(idx(a))||0)|(1<<((side+2)%4)));
 }
 for(const tier of [0,1,2])for(const side of doorOrder)for(const t of tiles){
  if(t.kind!=='cabin')continue;
  const a=adjacent(t,side);
  const quality=a?.kind==='cabin'?2:['fire','furrow'].includes(a?.kind)?1:0;
  if(a&&quality===tier&&join(idx(t),idx(a))){
   open.set(idx(t),(open.get(idx(t))||0)|(1<<side));
   if(a.kind==='cabin')open.set(idx(a),(open.get(idx(a))||0)|(1<<((side+2)%4)));
  }
 }
 return open;
}
function openSide(s,from,to,mask=undefined){
 if(from.x===to.x&&from.y===to.y)return true;
 const a=get(s,from.x,from.y),b=get(s,to.x,to.y);
 if(!a||!b)return false;
 if(a.kind!=='cabin'&&b.kind!=='cabin')return true;
 const side=sides.findIndex(([dx,dy])=>dx===to.x-from.x&&dy===to.y-from.y);
 if(side<0)return false;
 const map=mask||doors(s);
 return (a.kind!=='cabin'||!!(map.get(a.y*W+a.x)&(1<<side))) &&
        (b.kind!=='cabin'||!!(map.get(b.y*W+b.x)&(1<<((side+2)%4))));
}
function plan(s,t){
 const dimensions=sides.map(([dx,dy])=>{
  const a=get(s,t.x+dx,t.y+dy);
  if(!a||['water','ford'].includes(a.kind))return 47;
  if(a.kind==='cabin')return 44;
  if(a.kind==='boulder')return 55;
  if(a.kind==='fire'||a.kind==='furrow')return 54;
  if(a.kind==='tree'||a.stump)return 57;
  return dx===0?76:70;
 });
 for(const sign of [-1,1])for(const dx of [-1,1]){
  const q=get(s,t.x+dx,t.y+sign),i=sign<0?0:2;
  if(q?.kind==='cabin')dimensions[i]=44;
  if(q?.kind==='tree'||q?.stump)dimensions[i]=Math.min(dimensions[i],57);
  if(q?.kind==='furrow')dimensions[i]=Math.min(dimensions[i],54);
 }
 return dimensions.reduce((n,v)=>100*n+v,0);
}
function roomFor(s,t,kind){
 for(let dy=-1;dy<=1;dy++)for(let dx=-1;dx<=1;dx++){
  if(!dx&&!dy)continue;
  const adj=get(s,t.x+dx,t.y+dy);if(adj?.kind!=='cabin')continue;
  if(kind==='cabin')return false;
  const side=sides.findIndex(([x,y])=>x===-dx&&y===-dy);
  if(side>=0&&(doors(s).get(adj.y*W+adj.x)&(1<<side)))return false;
  const raw=adj.floorPlan||plan(s,adj),n=Math.floor(raw/1e6)/100,e=Math.floor(raw/1e4)%100/100;
  const south=Math.floor(raw/100)%100/100,west=raw%100/100,r=kind==='fire'?.28:.45;
  if(-dx+r>-west&&-dx-r<e&&-dy+r>-n&&-dy-r<south)return false;
 }
 return true;
}
function shelve(s,t,item,deposit){
 if(t?.kind!=='cabin'||range(t,s.player)>1||(range(t,s.player)===1&&!openSide(s,s.player,t)))return fail('Stand in the cabin or at its door.');
 if(!Object.hasOwn(names,item))return fail('Choose a supply for the cabin shelves.');
 const carried=count(s,item),stored=storedCount(t,item);
 const amount=deposit?Math.min(carried,STORE_CAPACITY-storeSize(t)):stored;
 if(!amount){
  if(deposit&&carried)return fail('The cabin shelves are full.');
  return fail(deposit?'Your pack holds none of that supply.':'There is none of that supply on these shelves.');
 }
 const stores={...t.stores};
 if(deposit)stores[item]=[...(stores[item]??[]),...s.bag[item].splice(0,amount)];
 else{
  (s.bag[item]??=[]).push(...stores[item]);
  delete stores[item];
 }
 put(s,{...t,stores});
 return done(s,(deposit?'Set on the cabin shelves':'Taken from the cabin shelves')+' · '+amount+' × '+names[item].toLowerCase()+'.',1,0);
}
function actActor(s,cmd){const p=s.player;const t=get(s,cmd.x??p.x,cmd.y??p.y);const k=cmd.kind;
 if(k==='wait')return done(s,'You wait and listen.',1,0);
 if(k==='rest'){
  const sheltered=get(s,p.x,p.y).kind==='cabin';
  const warm=!!adjacent(s,'fire',q=>fuelLeft(s,q)>=4);
  const gain=(sheltered?9:3)+(warm?10:0);
  p.energy=Math.min(100,p.energy+gain);
  return done(s,warm?'A rest by the fire restores your strength.':sheltered?'You rest under the roof.':'You stop to catch your breath.',4,0)
 }
 if(k==='deposit'||k==='withdraw')return shelve(s,t,cmd.item,k==='deposit');
 if(k==='stoke'){
  if(t?.kind!=='fire'||range(t,p)>1||!openSide(s,p,t))return fail('Stand beside a campfire.');
  const item=cmd.item??'branch',burn=fuelLeft(s,t);
  if(!['branch','log'].includes(item))return fail('Use a branch or a log for fuel.');
  if(item==='log'&&!burn)return fail('The stones are cold. Light a branch before laying on a log.');
  if(burn>32)return fail('The fire is already well stocked.');
  let source='your pack';
  if(count(s,item))s.bag[item].shift();
  else{
   const cabin=cabinShelves(s,t).find(tile=>storedCount(tile,item)>0);
   if(!cabin)return fail('You need one '+item+' in your pack or in a cabin beside the fire.');
   const stores={...cabin.stores,[item]:cabin.stores[item].slice(1)};
   if(!stores[item].length)delete stores[item];
   put(s,{...cabin,stores});source='the cabin shelves';
  }
  put(s,{...t,burnUntil:s.turn+burn+(item==='log'?40:17)});
  return done(s,(burn?'You feed the fire':'You light the fire')+' with a '+item+' from '+source+'.',1,0)
 }
 if(k==='eat'){const food=cmd.item;if(!['berry','crop','cookedFish'].includes(food)||!count(s,food))return fail('No food of that kind.');s.bag[food].shift();p.energy=Math.min(100,p.energy+({berry:13,crop:28,cookedFish:36}[food]));return done(s,'You eat '+names[food].toLowerCase()+'.',1,0)}
 if(k==='craft'){const r=recipes[cmd.item];if(!r)return fail('Unknown recipe.');if(r.near&&!adjacent(s,r.near,q=>fuelLeft(s,q)>=2))return fail('Cooking needs a lit fire with fuel for two ticks.');
  if(r.build&&(!t||range(t,p)>1||t.kind!=='grass'||!openSide(s,p,t)))return fail('Choose a nearby clear meadow tile.');
  if(r.build&&!roomFor(s,t,r.build))return fail('Leave room for the dwelling and its approach.');
  if(r.build==='cabin'){
   const trial={...s,patch:{...s.patch}},before=doors(s);
   for(const [i,mask] of before){const q=get(trial,i%W,Math.floor(i/W));put(trial,{...q,entrances:mask})}
   put(trial,{...t,kind:'cabin'});
   const next=doors(trial),mask=next.get(t.y*W+t.x);
   if(!mask||(mask&(mask-1))||[...before].some(([i,m])=>next.get(i)!==m))return fail('Leave a clear passage around the dwelling.');
   const [dx,dy]=sides[Math.log2(mask)];if(['fire','furrow'].includes(get(s,t.x+dx,t.y+dy).kind))return fail('The dwelling needs a clear doorstep.');
  }
  for(const [i,n] of Object.entries(r.cost))if(count(s,i)<n)return fail('Need '+n+' × '+names[i].toLowerCase()+'.');
  if(p.energy<3)return fail('Eat or rest before working.');
  const used=Object.entries(r.cost).flatMap(([i,n])=>s.bag[i].splice(0,n));
  const q=Math.round(used.reduce((x,y)=>x+y,0)/used.length);
  if(r.build){const {stump,...ground}=t;put(s,{...ground,kind:r.build,...(r.build==='fire'?{burnUntil:s.turn+20}:{floorPlan:plan(s,t)})});s.marks[r.build]=true}
  if(r.made)add(s,r.made,q);if(r.made==='axe')s.marks.axe=true;
  return done(s,(r.build?'Built '+features[r.build]:'Made '+names[r.made]+' · q'+q)+'.',2,3);
 }
 if(!t||range(t,p)>1||(k!=='walk'&&!openSide(s,p,t)))return fail('Move closer first.');
 if(k==='walk'){if(range(t,p)===0)return fail('You are already there.');if(t.kind==='water')return fail('The river is too deep. Follow the bank to a ford.');if(t.kind==='boulder')return fail('The boulder blocks the way.');if(!openSide(s,p,t))return fail('Use the doorway around the wall.');p.x=t.x;p.y=t.y; const stride=((p.stride??0)+1)%4;p.stride=stride;if(t.kind==='grass')put(s,{...t,traffic:Math.min(6,(t.traffic??0)+1)});return done(s,'',1,stride===0?(count(s,'log')>=3?2:1):0)}
 if(p.energy<3)return fail('Eat or rest before working.');
 if(t.kind==='tree'&&(k==='gather'||k==='chop')&&range(t,p)!==0)return fail('Stand beside the trunk.');
 if(k==='plant'){if(!roomFor(s,t,'furrow'))return fail('Leave room for the dwelling and its approach.');if(t.kind!=='grass'||!count(s,'seed'))return fail('Plant a wild seed on a clear meadow tile.');s.bag.seed.shift();const {stump,...ground}=t;put(s,{...ground,kind:'furrow',ripe:s.turn+10});return done(s,'A seed goes into the earth.',1,2)}
 if(k==='harvest'){if(t.kind!=='furrow'||s.turn<t.ripe)return fail('The crop needs more time.');add(s,'crop');add(s,'seed');const {ripe,...ground}=t;put(s,{...ground,kind:'grass'});s.marks.harvest=true;return done(s,'Pulled a turnip and saved seed.',1,2)}
 if(k==='fish'){if(!['water','ford'].includes(t.kind)||!count(s,'pole'))return fail('A fishing pole and nearby water are needed.');add(s,'fish',10+Math.floor(5*noise(s.seed,t.x,t.y,7)));return done(s,'A fish takes the line.',3,3)}
 if(k==='chop'){if(t.kind!=='tree'||!count(s,'axe'))return fail('An axe and adjacent standing tree are needed.');add(s,'log',10);add(s,'log',10);put(s,{x:t.x,y:t.y,kind:'grass',ground:t.ground??'loam',stump:true});return done(s,'The birch falls. Two logs are yours.',3,3)}
 if(k==='gather'){const item={tree:'branch',boulder:'stone',bush:'berry',reeds:'reed'}[t.kind];const left=available(s,t);if(!item||!left)return fail('Nothing to gather here right now.');
   const q=item==='branch'?10:10+Math.floor(5*noise(s.seed,t.x,t.y,2));add(s,item,q);
   if(item==='berry'&&!s.marks.firstSeed){add(s,'seed');s.marks.firstSeed=true;}
   put(s,{...t,left:left-1,readyAt:left===1&&t.kind!=='boulder'?s.turn+20:null});
   return done(s,'Gathered '+names[item].toLowerCase()+' · q'+q+'.',1,1)
 }
 return fail('Unknown action.')
}
function validInventory(bag){
 return !!bag&&typeof bag==='object'&&!Array.isArray(bag)&&Object.entries(bag).every(([item,stack])=>
  Object.hasOwn(names,item)&&Array.isArray(stack)&&stack.every(q=>Number.isFinite(q)&&q>=1));
}
function validateSite(tile){
 if(tile.entrances!==undefined && (tile.kind!=='cabin'||!Number.isInteger(tile.entrances)||tile.entrances<1||tile.entrances>15))throw Error('Invalid entrances.');
 if(tile.floorPlan!==undefined && (tile.kind!=='cabin'||!Number.isInteger(tile.floorPlan)||!/^([4-7]\d){4}$/.test(String(tile.floorPlan))||String(tile.floorPlan).match(/../g).some(d=>+d<44||+d>76)))throw Error('Invalid cabin floor plan.');
 if(tile.ground!==undefined&&!['loam','gravel','sedge'].includes(tile.ground))throw Error('Invalid ground record.');
 if(tile.stump!==undefined&&(tile.kind!=='grass'||tile.stump!==true))throw Error('Invalid stump record.');
 if(tile.stores!==undefined&&(tile.kind!=='cabin'||!validInventory(tile.stores)||storeSize(tile)>STORE_CAPACITY))throw Error('Invalid cabin supplies.');
}
function restoreActor(raw){const v=typeof raw==='string'?JSON.parse(raw):raw;if(!v||v.version!==VERSION||!Number.isInteger(v.seed)||v.seed<0||v.seed>2147483647||!Number.isInteger(v.turn)||v.turn<0||!v.player||!Number.isInteger(v.player.x)||!Number.isInteger(v.player.y)||v.player.x<0||v.player.x>=W||v.player.y<0||v.player.y>=H||!Number.isFinite(v.player.energy)||v.player.energy<0||v.player.energy>100||(v.player.stride!==undefined&&(!Number.isInteger(v.player.stride)||v.player.stride<0||v.player.stride>3))||!v.patch||!v.bag||!v.marks||!Array.isArray(v.log)||v.log.some(x=>typeof x!=='string')) throw Error('Invalid or incompatible save.');
 if(!validInventory(v.bag))throw Error('Invalid inventory.');
 for(const [i,t] of Object.entries(v.patch)){const [x,y,...extra]=i.split(',').map(Number);if(extra.length||!Number.isInteger(x)||!Number.isInteger(y)||x<0||x>=W||y<0||y>=H||!t||!Object.hasOwn(features,t.kind)&&t.kind!=='ford')throw Error('Invalid terrain record.');if(t.burnUntil!==undefined&&(t.kind!=='fire'||!Number.isSafeInteger(t.burnUntil)||t.burnUntil<0))throw Error('Invalid fire timer.');if(t.traffic!==undefined&&(!Number.isInteger(t.traffic)||t.traffic<0||t.traffic>6))throw Error('Invalid trail record.');validateSite(t);}
 return JSON.parse(JSON.stringify(v))
}
function travel(s,x,y){let gates;const start=get(s,s.player.x,s.player.y), end=get(s,x,y);if(!end||['water','boulder'].includes(end.kind))return [];const key=t=>t.x+','+t.y, q=[start], prev=new Map([[key(start),null]]);for(let i=0;i<q.length;i++){const t=q[i];if(key(t)===key(end)){const out=[];let at=t;while(prev.get(key(at))){out.push(at);at=prev.get(key(at))}return out.reverse()}for(const [dx,dy] of [[1,0],[-1,0],[0,1],[0,-1]]){const u=get(s,t.x+dx,t.y+dy);if(!u||['water','boulder'].includes(u.kind)||prev.has(key(u)))continue;if((u.kind==='cabin'||t.kind==='cabin')&&!openSide(s,t,u,gates??=doors(s)))continue;prev.set(key(u),t);q.push(u)}}return []}
// Plan to a usable cardinal edge. The authority still checks every move and action.
function approach(s,x,y){
 const target=get(s,x,y);
 if(!target)return null;
 if(target.kind==='tree'||target.kind==='cabin'){
  const distance=range(s.player,target);
  if(!distance||(target.kind==='cabin'&&distance===1&&openSide(s,s.player,target)))return [];
  const p=travel(s,x,y);if(!p.length)return null;
  if(target.kind==='cabin')p.pop();return p;
 }
 if(range(s.player,target)<=1&&openSide(s,s.player,target))return [];
 return [[1,0],[-1,0],[0,1],[0,-1]]
  .filter(([dx,dy])=>openSide(s,{x:x+dx,y:y+dy},target))
  .map(([dx,dy])=>travel(s,x+dx,y+dy)).filter(p=>p.length)
  .sort((a,b)=>a.length-b.length)[0]??null;
}
const SPAWN_ACTOR='settler';
const isId=i=>typeof i==='string'&&/^[a-z0-9_-]{1,40}$/.test(i)&&!['__proto__','constructor','prototype'].includes(i);
function fresh(seed=18431){
 const {player,bag,marks,log,...world}=seedWorld(seed);
 return {...world,revision:0,actors:{[SPAWN_ACTOR]:{player,bag,marks,log}}};
}
function view(s,actor=SPAWN_ACTOR){
 if(!Object.hasOwn(s.actors,actor))throw Error('Unknown actor');
 const a=s.actors[actor];
 return {version:s.version,seed:s.seed,patch:s.patch,...a,get turn(){return s.turn},set turn(n){s.turn=n}};
}
function addActor(s,id,x,y){
 const t=get(s,x,y);if(!isId(id)||Object.hasOwn(s.actors,id)||!Number.isInteger(x)||!Number.isInteger(y)||!t||['water','boulder'].includes(t.kind)||Object.values(s.actors).some(a=>a.player.x===x&&a.player.y===y))throw Error('Invalid actor or location');
 s.actors[id]={player:{x,y,energy:100},bag:{},marks:{},log:[]};s.revision++;
}
const actions=new Set(['wait','rest','stoke','deposit','withdraw','eat','craft','walk','plant','harvest','fish','chop','gather']);
function apply(s, actor, cmd, expectedRevision=s.revision){
 if(s.revision!==expectedRevision)return fail('World changed; refresh before acting.');
 if(!isId(actor)||!Object.hasOwn(s.actors,actor))return fail('Unknown actor.');
 if(!cmd||!actions.has(cmd.kind)||('x'in cmd&&!Number.isInteger(cmd.x))||('y'in cmd&&!Number.isInteger(cmd.y))||('item'in cmd&&(typeof cmd.item!=='string'||!Object.hasOwn(names,cmd.item)&&!Object.hasOwn(recipes,cmd.item))))return fail('Invalid command.');
 if(cmd.kind==='walk'&&Object.entries(s.actors).some(([id,a])=>id!==actor&&a.player.x===cmd.x&&a.player.y===cmd.y))return fail('Someone is standing there.');
 const plans=[];
 const beforeGates=cmd.kind==='craft'&&cmd.item==='cabin'?doors(s):null;
 if(['plant','harvest','chop'].includes(cmd.kind)||(cmd.kind==='craft'&&['fire','cabin'].includes(cmd.item))){
  const x=cmd.x??s.actors[actor].player.x,y=cmd.y??s.actors[actor].player.y;
  for(let j=y-1;j<=y+1;j++)for(let i=x-1;i<=x+1;i++){const t=get(s,i,j);if(t?.kind==='cabin'&&!t.floorPlan)plans.push([t,plan(s,t),doors(s).get(j*W+i)])}
 }
 const result=actActor(view(s,actor),cmd);
 if(result.ok&&beforeGates){
  const x=cmd.x??s.actors[actor].player.x,y=cmd.y??s.actors[actor].player.y;
  for(const [i,mask] of beforeGates){const t=get(s,i%W,Math.floor(i/W));if(!t.entrances)put(s,{...t,entrances:mask})}
  const t=get(s,x,y);put(s,{...t,entrances:doors(s).get(y*W+x)});
 }
 if(result.ok)for(const [t,saved,mask] of plans){
  const q=get(s,t.x,t.y);
  if(!q.entrances&&mask)q.entrances=mask;
  if(plan(s,t)!==saved)q.floorPlan=saved;
  put(s,q);
 }
 if(result.ok)s.revision++;
 return {...result,revision:s.revision};
}
function restore(raw){
 const s=typeof raw==='string'?JSON.parse(raw):raw;
 if(!s||s.version!==VERSION||!Number.isInteger(s.revision)||s.revision<0||!s.actors||Array.isArray(s.actors)||!Object.hasOwn(s.actors,SPAWN_ACTOR))throw Error('Invalid or incompatible world save.');
 const locations=new Set();
 for(const [id,a] of Object.entries(s.actors)){
  if(!isId(id)||!a)throw Error('Invalid actor save.');
  restoreActor({version:s.version,seed:s.seed,patch:s.patch,turn:s.turn,player:a.player,bag:a.bag,marks:a.marks,log:a.log});
  const {x,y}=a.player,t=get(s,x,y),k=x+','+y;
  if(!t||['water','boulder'].includes(t.kind)||locations.has(k))throw Error('Invalid actor placement.');locations.add(k);
 }
 return JSON.parse(JSON.stringify(s));
}
// A UI/client receives a projection, never references to authoritative state.
// A future host can use apply() with a session-bound actor and its network adapter.
function localSession(seed){
 let s=fresh(seed);
 return Object.freeze({
  current:()=>{const {player,bag,marks,log}=view(s);return structuredClone({seed:s.seed,patch:s.patch,turn:s.turn,revision:s.revision,player,bag,marks,log});},
  dispatch:(cmd,revision)=>apply(s,SPAWN_ACTOR,cmd,revision),
  export:()=>JSON.stringify(s,null,2),
  import:raw=>{s=restore(raw);}
 });
}
root.Bellwether={W,H,SPAWN_ACTOR,names,features:{...features,ford:'Shallow ford'},recipes,noise,fresh,get,apply,restore,travel,approach,count,available,fuelLeft,firewood,storeSize,STORE_CAPACITY,range,addActor,view,localSession};
if(typeof module!=='undefined')module.exports=root.Bellwether;
})(globalThis);
