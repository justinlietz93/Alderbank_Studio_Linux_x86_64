'use strict';
const B=require('./world.js');
function visit(s,start,blocked=new Set(['water','boulder'])) {
 const queue=[start], seen=new Set([start.y*B.W+start.x]);
 for(let i=0;i<queue.length;i++) {
   const t=queue[i];
   for(const [x,y] of [[t.x+1,t.y],[t.x-1,t.y],[t.x,t.y+1],[t.x,t.y-1]]) {
    const u=B.get(s,x,y), id=y*B.W+x;
    if(u&&!blocked.has(u.kind)&&!seen.has(id)){seen.add(id);queue.push(u)}
   }
 }
 return queue;
}
const n=Number(process.argv[2]??1024);
if(!Number.isInteger(n)||n<1||n>10000)throw Error('Pass a bounded seed count between 1 and 10000.');
let isolated=0,unavailableFishing=0,minEast=Infinity,firstBlocked=null;
let inaccessibleHomesteads=0;
for(let seed=0;seed<n;seed++){
 const s=B.fresh(seed),q=visit(s,{x:B.view(s).player.x,y:B.view(s).player.y});
 const east=q.filter(t=>t.x>=21).length;
 minEast=Math.min(minEast,east);
 if(!east){isolated++;firstBlocked??=seed}
 const bank=q.filter(t=>['water','ford'].includes(B.get(s,t.x+1,t.y)?.kind));
 if(!bank.length||q.filter(t=>t.kind==='reeds').length<2)unavailableFishing++;
 const start=B.view(s).player;
 const near=q.filter(t=>B.range(start,t)<=8);
 const hasStone=near.some(t=>[[1,0],[-1,0],[0,1],[0,-1]].some(([dx,dy])=>B.get(s,t.x+dx,t.y+dy)?.kind==='boulder'));
 const canSettle=near.filter(t=>t.kind==='tree').length>=3&&near.some(t=>t.kind==='bush')&&
  near.some(t=>t.kind==='reeds')&&near.some(t=>t.kind==='grass'&&t.ground==='gravel'&&B.get(s,t.x+1,t.y)?.kind==='water')&&hasStone;
 if(!canSettle)inaccessibleHomesteads++;
}
console.log(JSON.stringify({tested:n,isolated,unavailableFishing,inaccessibleHomesteads,minEast,firstBlocked},null,2));
if(isolated||unavailableFishing||inaccessibleHomesteads)process.exitCode=1;
