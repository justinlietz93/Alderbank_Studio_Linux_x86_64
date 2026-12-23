(function (root) {
'use strict';
const W=36, H=30, SPAWN=[9,13], VERSION=2;
const names={branch:'Branch',stone:'Stone',axe:'Stone axe',log:'Log',berry:'Berry',fish:'Fish',cookedFish:'Roasted fish',reed:'Reed',pole:'Fishing pole',seed:'Wild seed',crop:'Turnip'};
const recipes={axe:{cost:{branch:1,stone:1},made:'axe'},pole:{cost:{branch:1,reed:2},made:'pole'},fire:{cost:{branch:5},build:'fire'},cabin:{cost:{log:5,branch:3},build:'cabin'},cook:{cost:{fish:1},made:'cookedFish',near:'fire'}};
const features={tree:'Birch stand',boulder:'Boulder',bush:'Berry thicket',reeds:'Reed bed',water:'River',grass:'Meadow',fire:'Campfire',cabin:'Cabin',furrow:'Planted plot'};
const range=(a,b)=>Math.abs(a.x-b.x)+Math.abs(a.y-b.y);
function noise(seed,x,y,k=0){let n=seed^Math.imul(x+11,1597334677)^Math.imul(y+31,3812015801)^Math.imul(k+1,122949829);n=Math.imul(n^(n>>>16),0x45d9f3b);return ((n^(n>>>16))>>>0)/4294967296}
function terrain(seed,x,y){const r=14+Math.floor(2.5*Math.sin(y*.23)+1.4*Math.cos(y*.41));if(x===r||x===r+1)return y===7||y===23?'ford':'water';if(x===r-1||x===r+2)return noise(seed,x,y)<.6?'reeds':'grass';const v=noise(seed,x,y);return v<.23?'tree':v<.30?'bush':v<.355?'boulder':'grass'}
function seedWorld(seed=18431){if(!Number.isInteger(seed)||seed<0||seed>2147483647)throw Error('Invalid seed');return {version:VERSION,seed,turn:0,player:{x:SPAWN[0],y:SPAWN[1],energy:100},patch:{'9,13':{kind:'grass'},'8,13':{kind:'tree'},'9,12':{kind:'boulder'},'10,13':{kind:'bush'},'9,14':{kind:'grass'}},bag:{},marks:{},log:['You wake beside the alder river. The east bank is unknown.']} }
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
function actActor(s,cmd){const p=s.player;const t=get(s,cmd.x??p.x,cmd.y??p.y);const k=cmd.kind;
 if(k==='wait')return done(s,'You wait and listen.',1,0);
 if(k==='rest'){
  const sheltered=get(s,p.x,p.y).kind==='cabin';
  const warm=!!adjacent(s,'fire',q=>fuelLeft(s,q)>=4);
  const gain=(sheltered?9:3)+(warm?10:0);
  p.energy=Math.min(100,p.energy+gain);
  return done(s,warm?'A rest by the fire restores your strength.':sheltered?'You rest under the roof.':'You stop to catch your breath.',4,0)
 }
 if(k==='stoke'){
  if(t?.kind!=='fire'||range(t,p)>1)return fail('Stand beside a campfire.');
  if(!count(s,'branch'))return fail('You need one branch for fuel.');
  if(fuelLeft(s,t)>32)return fail('The fire is already well stocked.');
  s.bag.branch.shift();put(s,{...t,burnUntil:Math.max(s.turn,t.burnUntil??0)+17});
  return done(s,'You feed a branch into the fire.',1,0)
 }
 if(k==='eat'){const food=cmd.item;if(!['berry','crop','cookedFish'].includes(food)||!count(s,food))return fail('No food of that kind.');s.bag[food].shift();p.energy=Math.min(100,p.energy+({berry:13,crop:28,cookedFish:36}[food]));return done(s,'You eat '+names[food].toLowerCase()+'.',1,0)}
 if(k==='craft'){const r=recipes[cmd.item];if(!r)return fail('Unknown recipe.');if(r.near&&!adjacent(s,r.near,q=>fuelLeft(s,q)>=2))return fail('Cooking needs a lit fire with fuel for two ticks.');
  if(r.build&&(!t||range(t,p)>1||t.kind!=='grass'))return fail('Choose a nearby clear meadow tile.');
  for(const [i,n] of Object.entries(r.cost))if(count(s,i)<n)return fail('Need '+n+' × '+names[i].toLowerCase()+'.');
  if(p.energy<3)return fail('Eat or rest before working.');
  const used=Object.entries(r.cost).flatMap(([i,n])=>s.bag[i].splice(0,n));
  const q=Math.round(used.reduce((x,y)=>x+y,0)/used.length);
  if(r.build){put(s,{...t,kind:r.build,...(r.build==='fire'?{burnUntil:s.turn+20}:{})});s.marks[r.build]=true}
  if(r.made)add(s,r.made,q);if(r.made==='axe')s.marks.axe=true;
  return done(s,(r.build?'Built '+features[r.build]:'Made '+names[r.made]+' · q'+q)+'.',2,3);
 }
 if(!t||range(t,p)>1)return fail('Move closer first.');
 if(k==='walk'){if(range(t,p)===0)return fail('You are already there.');if(t.kind==='water')return fail('The river is too deep. Follow the bank to a ford.');if(t.kind==='boulder')return fail('The boulder blocks the way.');p.x=t.x;p.y=t.y; const stride=((p.stride??0)+1)%4;p.stride=stride;if(t.kind==='grass')put(s,{...t,traffic:Math.min(6,(t.traffic??0)+1)});return done(s,'',1,stride===0?1:0)}
 if(p.energy<3)return fail('Eat or rest before working.');
 if(k==='plant'){if(t.kind!=='grass'||!count(s,'seed'))return fail('Plant a wild seed on a clear meadow tile.');s.bag.seed.shift();put(s,{...t,kind:'furrow',ripe:s.turn+10});return done(s,'A seed goes into the earth.',1,2)}
 if(k==='harvest'){if(t.kind!=='furrow'||s.turn<t.ripe)return fail('The crop needs more time.');add(s,'crop');add(s,'seed');put(s,{x:t.x,y:t.y,kind:'grass'});s.marks.harvest=true;return done(s,'Pulled a turnip and saved seed.',1,2)}
 if(k==='fish'){if(!['water','ford'].includes(t.kind)||!count(s,'pole'))return fail('A fishing pole and nearby water are needed.');add(s,'fish',10+Math.floor(5*noise(s.seed,t.x,t.y,7)));return done(s,'A fish takes the line.',3,3)}
 if(k==='chop'){if(t.kind!=='tree'||!count(s,'axe'))return fail('An axe and adjacent standing tree are needed.');add(s,'log',10);add(s,'log',10);put(s,{x:t.x,y:t.y,kind:'grass'});return done(s,'The birch falls. Two logs are yours.',3,3)}
 if(k==='gather'){const item={tree:'branch',boulder:'stone',bush:'berry',reeds:'reed'}[t.kind];const left=available(s,t);if(!item||!left)return fail('Nothing to gather here right now.');
   const q=item==='branch'?10:10+Math.floor(5*noise(s.seed,t.x,t.y,2));add(s,item,q);
   if(item==='berry'&&!s.marks.firstSeed){add(s,'seed');s.marks.firstSeed=true;}
   put(s,{...t,left:left-1,readyAt:left===1&&t.kind!=='boulder'?s.turn+20:null});
   return done(s,'Gathered '+names[item].toLowerCase()+' · q'+q+'.',1,1)
 }
 return fail('Unknown action.')
}
function restoreActor(raw){const v=typeof raw==='string'?JSON.parse(raw):raw;if(!v||v.version!==VERSION||!Number.isInteger(v.seed)||v.seed<0||v.seed>2147483647||!Number.isInteger(v.turn)||v.turn<0||!v.player||!Number.isInteger(v.player.x)||!Number.isInteger(v.player.y)||v.player.x<0||v.player.x>=W||v.player.y<0||v.player.y>=H||!Number.isFinite(v.player.energy)||v.player.energy<0||v.player.energy>100||(v.player.stride!==undefined&&(!Number.isInteger(v.player.stride)||v.player.stride<0||v.player.stride>3))||!v.patch||!v.bag||!v.marks||!Array.isArray(v.log)||v.log.some(x=>typeof x!=='string')) throw Error('Invalid or incompatible save.');
 for(const [i,q] of Object.entries(v.bag))if(!Object.hasOwn(names,i)||!Array.isArray(q)||q.some(x=>!Number.isFinite(x)||x<1))throw Error('Invalid inventory.');
 for(const [i,t] of Object.entries(v.patch)){const [x,y,...extra]=i.split(',').map(Number);if(extra.length||!Number.isInteger(x)||!Number.isInteger(y)||x<0||x>=W||y<0||y>=H||!t||!Object.hasOwn(features,t.kind)&&t.kind!=='ford')throw Error('Invalid terrain record.');if(t.burnUntil!==undefined&&(t.kind!=='fire'||!Number.isSafeInteger(t.burnUntil)||t.burnUntil<0))throw Error('Invalid fire timer.');if(t.traffic!==undefined&&(!Number.isInteger(t.traffic)||t.traffic<0||t.traffic>6))throw Error('Invalid trail record.');}
 return JSON.parse(JSON.stringify(v))
}
function travel(s,x,y){const start=get(s,s.player.x,s.player.y), end=get(s,x,y);if(!end||['water','boulder'].includes(end.kind))return [];const key=t=>t.x+','+t.y, q=[start], prev=new Map([[key(start),null]]);for(let i=0;i<q.length;i++){const t=q[i];if(key(t)===key(end)){const out=[];let at=t;while(prev.get(key(at))){out.push(at);at=prev.get(key(at))}return out.reverse()}for(const [dx,dy] of [[1,0],[-1,0],[0,1],[0,-1]]){const u=get(s,t.x+dx,t.y+dy);if(!u||['water','boulder'].includes(u.kind)||prev.has(key(u)))continue;prev.set(key(u),t);q.push(u)}}return []}
// Plan to a usable cardinal edge. The authority still checks every move and action.
function approach(s,x,y){
 const target=get(s,x,y);
 if(!target)return null;
 if(range(s.player,target)<=1)return [];
 return [[1,0],[-1,0],[0,1],[0,-1]]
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
const actions=new Set(['wait','rest','stoke','eat','craft','walk','plant','harvest','fish','chop','gather']);
function apply(s, actor, cmd, expectedRevision=s.revision){
 if(s.revision!==expectedRevision)return fail('World changed; refresh before acting.');
 if(!isId(actor)||!Object.hasOwn(s.actors,actor))return fail('Unknown actor.');
 if(!cmd||!actions.has(cmd.kind)||('x'in cmd&&!Number.isInteger(cmd.x))||('y'in cmd&&!Number.isInteger(cmd.y))||('item'in cmd&&(typeof cmd.item!=='string'||!Object.hasOwn(names,cmd.item)&&!Object.hasOwn(recipes,cmd.item))))return fail('Invalid command.');
 if(cmd.kind==='walk'&&Object.entries(s.actors).some(([id,a])=>id!==actor&&a.player.x===cmd.x&&a.player.y===cmd.y))return fail('Someone is standing there.');
 const result=actActor(view(s,actor),cmd);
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
root.Bellwether={W,H,SPAWN_ACTOR,names,features:{...features,ford:'Shallow ford'},recipes,noise,fresh,get,apply,restore,travel,approach,count,available,fuelLeft,range,addActor,view,localSession};
if(typeof module!=='undefined')module.exports=root.Bellwether;
})(globalThis);
