'use strict';
// The archived oracle is the exact world.js entry of the 2026-12-08 development baseline.
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {spawnSync}=require('node:child_process');
const driver=process.argv[2];
if(!driver)throw Error('Pass the compiled native roundtrip executable path.');
const native=path.resolve(driver);
const original=path.join(__dirname,'fixtures','baseline-world.js');
assert.equal(crypto.createHash('sha256').update(fs.readFileSync(original)).digest('hex'),
             'b884b42c40eb75a85471784f0a6884e25220ea9a637366160664215a8ae1af18','Archived world.js fixture differs from the verified baseline.');
const previous=require(original),next=require('../world.js');
function run(input,grid=false){
 const result=spawnSync(native,grid?['grid']:[],{input,encoding:'utf8',maxBuffer:10_000_000});
 if(result.error)throw result.error;
 return result;
}
let roundtrips=0, rejected=0;
function normalize(s){
 const copy=structuredClone(s);
 for(const a of Object.values(copy.actors))if(!a.player.stride)delete a.player.stride;
 for(const t of Object.values(copy.patch)){
  if(t.readyAt==null)delete t.readyAt;
  if(!t.traffic) delete t.traffic;
  if(t.stores&&!Object.keys(t.stores).length)delete t.stores;
 }
 return copy;
}
function check(B,s){
 const js=JSON.stringify(s),nativeResult=run(js+'\n');
 assert.equal(nativeResult.status,0,nativeResult.stderr);
 const nativeSave=B.restore(nativeResult.stdout);
 assert.deepEqual(normalize(nativeSave),normalize(s));
 const grid=run(js,true);
 assert.equal(grid.status,0,grid.stderr);
 const kinds=Array.from({length:B.W*B.H},(_,i)=>B.get(s,i%B.W,Math.floor(i/B.W)).kind);
 assert.deepEqual(grid.stdout.trimEnd().split('\n'),kinds);
 roundtrips++;
}
for(const B of [previous,next])for(const seed of [0,1,17,997,18431,2147483647]){
 const s=B.fresh(seed);
 B.addActor(s,'traveller',8,12);
 for(const [actor,kind,item,x,y] of [
  ...(B===next?
   [['settler','walk','',8,13],['settler','gather','',8,13],['settler','walk','',9,13],['traveller','walk','',8,13],['traveller','gather','',8,13]]:
   [['settler','gather','',8,13],['traveller','gather','',8,13]]),['settler','gather','',9,12],
  ['settler','craft','axe'],['settler','gather','',10,13],['settler','plant','',9,14],['traveller','walk','',8,B===next?12:13],
  ['settler','rest'],['settler','eat','berry'],['settler','wait']]){
   const cmd={kind}; if(item)cmd.item=item;if(x!==undefined)Object.assign(cmd,{x,y});
   assert.equal(B.apply(s,actor,cmd,s.revision).ok,true,JSON.stringify(cmd));
 }
 check(B,s);
}
const special=next.fresh();
Object.assign(special.patch,{
 '11,12':{kind:'cabin',stores:{fish:[14.125],log:[10,10]},ground:'loam'},
 '9,14':{kind:'fire',burnUntil:87,traffic:3,ground:'gravel'},
 '5,14':{kind:'grass',stump:true,traffic:6,ground:'loam'},
 '13,12':{kind:'furrow',ripe:62},
 '12,12':{kind:'tree',left:0,readyAt:63}
});
special.turn=58;special.revision=40;
special.actors.settler.log.push('Coal, clay & birch. “Alderbank” — ½.');
special.actors.settler.player.energy=10.5;
check(next,special);
for(const mutate of [
 s=>s.actors={},
 s=>s.actors.traveller=structuredClone(s.actors.settler),
 s=>s.actors.traveller={...structuredClone(s.actors.settler),player:{x:9,y:12,energy:65}},
 s=>s.actors.settler.player.stride=4,s=>s.actors.settler.bag={unknown:[10]},
 s=>s.actors.settler.bag={fish:[-1]},s=>s.actors.settler.player.energy=101,
 s=>s.patch['9,13'].stores={log:[10]},s=>s.patch['9,14'].burnUntil=s.turn+2**32,
 s=>s.patch['11,12'].stores.branch=Array(25).fill(10),
 s=>s.patch['5,14'].ground='unknown',
 s=>s.patch['99,14']={kind:'tree'},s=>s.version=99
]){
 const s=structuredClone(special); mutate(s);assert.equal(run(JSON.stringify(s)).status,3);rejected++;
}
for(const raw of ['{}','[]',JSON.stringify(special)+' **','',JSON.stringify(special).slice(0,-1)]){
 assert.equal(run(raw).status,3);rejected++;
}
assert.equal(roundtrips,13);assert.equal(rejected,18);
console.log('Native ⇄ JS legacy/current v2 payloads, complete '+(next.W*next.H)+'-tile grids, stable native re-encode: '+roundtrips+' passed. Malformed input rejections: '+rejected+' passed.');
