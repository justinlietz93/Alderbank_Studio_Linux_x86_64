'use strict';
// A developer test only. The native executable does not embed or launch Node.
const fs=require('node:fs'),path=require('node:path'),os=require('node:os');
const assert=require('node:assert/strict'),{execFileSync}=require('node:child_process');
const B=require('../world.js'),driver=process.argv[2];
if(!driver)throw Error('Pass the compiled rules-driver path.');
const native=(args,input='')=>execFileSync(driver,args,{input,encoding:'utf8',maxBuffer:8*1024*1024});
function observation(state){
 const w=B.restore(state),tiles=[];
 for(let y=0;y<B.H;y++)for(let x=0;x<B.W;x++){
  const t=B.get(w,x,y);
  tiles.push([t.kind,t.ground??'',t.stump??false,t.traffic??0,t.left??-1,t.readyAt??-1,t.burnUntil??-1,t.ripe??-1,t.stores??{}]);
 }
 const actors=Object.fromEntries(Object.entries(w.actors).map(([id,a])=>[id,{...a,player:{stride:0,...a.player}}]));
 return {seed:w.seed,turn:w.turn,revision:w.revision,actors,tiles};
}
function replay(legacy,file){
 let w=B.fresh(),args=[];
 if(legacy){
  w.patch={'9,13':{kind:'grass'},'8,13':{kind:'tree'},'9,12':{kind:'boulder'},'10,13':{kind:'bush'},'9,14':{kind:'grass'}};
  w.actors.settler.log=['You wake beside the alder river. The east bank is unknown.'];
  fs.writeFileSync(file,JSON.stringify(w));args=['--import',file];
 }
 const input=[],lines=[];
 const view=()=>B.view(w);
 function act(kind,fields={},expected=true,id=B.SPAWN_ACTOR,rev=w.revision){
  const {x=-10000,y=-10000,item=''}=fields;
  input.push(`A ${id} ${rev} ${kind} ${x} ${y} ${item}`);
  const r=B.apply(w,id,{kind,...fields},rev);assert.equal(r.ok,expected,r.line);
  lines.push([r.ok?1:0,w.revision,r.line].join('\t'));
 }
 function pathTo(how,x,y){
  input.push(`P settler ${how} ${x} ${y}`);
  const p=B[how](view(),x,y);
  lines.push('path\t'+(p===null?'none':p.map(q=>q.x+','+q.y+' ').join('')));
  return p;
 }
 function go(x,y){for(const p of pathTo('travel',x,y))act('walk',{x:p.x,y:p.y});}
 function work(kind,x,y,fields={}){
  for(const p of pathTo('approach',x,y))act('walk',{x:p.x,y:p.y});
  act(kind,{x,y,...fields});
 }
 function reopen(){input.push('R');w=B.restore(w);}
 act('craft',{item:'axe'},false);
 act('gather',{x:-1,y:3},false);act('walk',{x:9,y:12},false);
 act('gather',{x:8,y:13},false);go(8,13);
 for(let i=0;i<7;i++)act('gather',{x:8,y:13});
 act('gather',{x:8,y:13},false);go(9,13);act('gather',{x:9,y:12});
 act('craft',{item:'axe'});act('craft',{x:9,y:14,item:'fire'});reopen();
 if(!legacy){
  for(let i=0;i<6;i++)work('gather',6,13);
  for(const [x,y] of [[8,13],[6,13],[6,14]])work('chop',x,y);
  go(9,13);act('craft',{x:9,y:13,item:'cabin'});
  for(const item of ['log','branch'])act('deposit',{x:9,y:13,item});
  reopen();
  input.push('N neighbor 9 14');B.addActor(w,'neighbor',9,14);
  act('walk',{x:9,y:14},false);
  while(B.fuelLeft(view(),B.get(w,9,14)))act('wait');
  const old=w.revision;
  act('stoke',{x:9,y:14,item:'log'},false,'neighbor');
  act('stoke',{x:9,y:14,item:'branch'},true,'neighbor');
  act('stoke',{x:9,y:14,item:'log'},false,'neighbor',old);
  act('stoke',{x:9,y:14,item:'log'},true,'neighbor');
  act('withdraw',{x:9,y:13,item:'branch'});
  act('walk',{x:9,y:15},true,'neighbor');
  work('gather',10,13);work('plant',11,12);act('harvest',{x:11,y:12},false);
  work('gather',14,10);work('gather',14,10);act('craft',{item:'pole'});
  work('fish',15,10);work('harvest',11,12);
  go(9,13);act('craft',{item:'cook'});act('eat',{item:'cookedFish'});
  act('rest');reopen();
 }
 const output=native(args,input.join('\n')+'\n'),cut=output.indexOf('STATE\n');
 assert.notEqual(cut,-1);
 const got=output.slice(0,cut).split('\n').slice(0,-1);
 assert.deepEqual(got,lines);
 assert.deepEqual(observation(JSON.parse(output.slice(cut+6))),observation(w));
 return {decisions:lines.length,turn:w.turn,revision:w.revision};
}
const folder=fs.mkdtempSync(path.join(os.tmpdir(),'bellwether-parity-'));
try{
 const full=replay(false),legacy=replay(true,path.join(folder,'legacy.json'));
 let digest=2166136261;
 function hash(s){for(const ch of s)digest=Math.imul(digest^ch.charCodeAt(0),16777619)>>>0;digest=Math.imul(digest,16777619)>>>0;}
 const n=1024;
 for(let seed=0;seed<n;seed++){
  const w=B.fresh(seed);
  for(let y=0;y<B.H;y++)for(let x=0;x<B.W;x++){const t=B.get(w,x,y);hash(t.kind);hash(t.ground??'');}
 }
 const maps=JSON.parse(native(['--audit',String(n)]));
 assert.equal(maps.terrainDigest,digest);assert.equal(maps.isolated+maps.unavailableFishing+maps.inaccessibleHomesteads,0);
 console.log(JSON.stringify({freshReplay:full,legacyReplay:legacy,seedAudit:maps},null,2));
}finally{fs.rmSync(folder,{recursive:true,force:true});}
