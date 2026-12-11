'use strict';
// RIDGELINE ARENA 3.6 — 3D clients + backward compatible 2D legacy rooms.
// Server-authoritative movement and shooting; private rooms require hashed passwords.
const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');
const { randomUUID, randomBytes, scryptSync, timingSafeEqual } = require('node:crypto');
const { WebSocketServer, WebSocket } = require('ws');
const PORT = Number(process.env.PORT) || 10000;
const WORLD = {w:1800,h:1100};
const OBSTACLES = [
  {x:345,y:215,w:160,h:115}, {x:775,y:155,w:230,h:65},
  {x:1220,y:240,w:150,h:125}, {x:260,y:690,w:215,h:75},
  {x:815,y:480,w:150,h:130}, {x:1360,y:695,w:190,h:70},
  {x:700,y:870,w:180,h:65}, {x:1070,y:785,w:150,h:80}
];
const SPAWNS=[[110,130],[1690,980],[1650,130],[125,955],[910,345],[895,1020],[200,500],[1630,550],[580,560],[1110,570]];
const MAX_PLAYERS=12, MAX_ROOMS=50, RADIUS=19, SPEED=265, SHOT_SPEED=760;
const INPUT_TIMEOUT=500; // ms; clients send input about every 50 ms
// Building, height and big-map rules. The server and the game keep identical copies.
const CELL=120,WALL_T=12,FLOOR_T=12,WALL_COST=10,MATS_START=100,MATS_MAX=300,MATS_REGEN=5;
// Heights: a fighter is BODY tall, walls and ramps rise one LEVEL, map buildings are SOLID tall.
const BODY=104,MUZZLE=58,LEVEL=130,SOLID=145,EDGE=176,STEP=34,GRAVITY=900,JUMP_SPEED=390,MAX_BASE=LEVEL*2;
// The sniper rifle: slow, instant and far. A hit at headAt or higher above the feet is a headshot.
const SNIPER={wait:1300,damage:70,head:150,headAt:80,range:2900,wall:60};
// The big map is the classic arena mirrored into four quarters, with a few landmarks between them.
function bigMap(blocks,points){const out={world:{w:3600,h:2400},obstacles:[],spawns:[]};for(const[qx,qy,fx,fy]of[[0,0,false,false],[1800,0,true,false],[0,1300,false,true],[1800,1300,true,true]]){for(const o of blocks)out.obstacles.push({x:qx+(fx?1800-o.x-o.w:o.x),y:qy+(fy?1100-o.y-o.h:o.y),w:o.w,h:o.h});for(const[x,y]of points)out.spawns.push([qx+(fx?1800-x:x),qy+(fy?1100-y:y)])}out.obstacles.push({x:1720,y:1120,w:160,h:160},{x:560,y:1170,w:260,h:60},{x:2780,y:1170,w:260,h:60});return out}
const baseOf=o=>o.z||0;
// Surface height of a piece above a point. Ramps climb towards dir: 0 +x, 1 +y, 2 -x, 3 -y.
function topAt(o,x,y){if(o.kind==='ramp'){const u=o.dir%2?(y-o.y)/o.h:(x-o.x)/o.w,p=Math.max(0,Math.min(1,o.dir>1?1-u:u));return o.z+p*LEVEL}if(o.top!==undefined)return o.top;return o.kind==='wall'?o.z+LEVEL:o.edge?EDGE:SOLID}
function gapTo(o,x,y){return Math.hypot(x-Math.max(o.x,Math.min(x,o.x+o.w)),y-Math.max(o.y,Math.min(y,o.y+o.h)))}
function surfaceNear(o,x,y){return topAt(o,Math.max(o.x,Math.min(x,o.x+o.w)),Math.max(o.y,Math.min(y,o.y+o.h)))}
// Would a body of radius r, feet at height z, run into this piece?
function bumps(o,x,y,z,r){return gapTo(o,x,y)<r&&surfaceNear(o,x,y)>z+STEP&&baseOf(o)<z+BODY}
// The highest thing to stand on that is no more than a step above the feet.
function floorUnder(pieces,x,y,z,r){let floor=0;for(const o of pieces){if(gapTo(o,x,y)>=r-2)continue;const top=surfaceNear(o,x,y);if(top<=z+STEP&&top>floor)floor=top}return floor}
// Moves a body in short steps: pieces block it, small rises are climbed and gravity pulls it down. Returns true on the ground.
function moveBody(body,vx,vy,dt,pieces,world,r,jump){const steps=Math.max(1,Math.ceil(Math.max(Math.hypot(vx,vy),Math.abs(body.vz),JUMP_SPEED)*dt/8)),t=dt/steps;
 let grounded=body.vz<=0&&body.z<=floorUnder(pieces,body.x,body.y,body.z,r)+.5;if(jump&&grounded){body.vz=JUMP_SPEED;grounded=false}
 // Something already overlapping can always be moved away from, so nobody gets stuck.
 const free=(x,y)=>onLand(world,x,y,r)&&!pieces.some(o=>bumps(o,x,y,body.z,r)&&!(gapTo(o,x,y)>gapTo(o,body.x,body.y)));
 for(let n=0;n<steps;n++){const x=body.x+vx*t;if(free(x,body.y))body.x=x;const y=body.y+vy*t;if(free(body.x,y))body.y=y;
  const floor=floorUnder(pieces,body.x,body.y,body.z,r);
  if(grounded&&body.z-floor<=STEP){body.z=floor;body.vz=0;continue}
  grounded=false;body.vz-=GRAVITY*t;let z=body.z+body.vz*t;
  if(body.vz>0)for(const o of pieces){const base=baseOf(o);if(base>=body.z+BODY-1&&base<z+BODY&&gapTo(o,body.x,body.y)<r-2){z=base-BODY;body.vz=0}}
  if(body.vz<=0&&z<=floor){z=floor;body.vz=0;grounded=true}body.z=z}
 return grounded}
// Where a line crosses a piece's footprint, as distances along it.
function rectSpan(x,y,dx,dy,o){const ix=1/(Math.abs(dx)<1e-9?1e-9:dx),iy=1/(Math.abs(dy)<1e-9?1e-9:dy),a=(o.x-x)*ix,b=(o.x+o.w-x)*ix,c=(o.y-y)*iy,d=(o.y+o.h-y)*iy,t0=Math.max(Math.min(a,b),Math.min(c,d)),t1=Math.min(Math.max(a,b),Math.max(c,d));return t1<0||t0>t1?null:[t0,t1]}
// The first piece hit by a line from (x,y,z) heading along angle and rising slope per unit travelled.
function rayHit(pieces,x,y,z,angle,slope,max){const dx=Math.cos(angle),dy=Math.sin(angle);let dist=max,piece=null;
 for(const o of pieces){const span=rectSpan(x,y,dx,dy,o);if(!span)continue;let lo=Math.max(0,span[0]),hi=Math.min(span[1],dist);if(lo>=hi)continue;
  // Both limits change evenly across the footprint: below the surface and above the base.
  const keep=(v0,v1)=>{if(v0>0&&v1>0){hi=lo-1;return}const cut=lo+(hi-lo)*v0/(v0-v1);if(v0>0)lo=cut;else if(v1>0)hi=cut};
  keep(z+slope*lo-topAt(o,x+dx*lo,y+dy*lo),z+slope*hi-topAt(o,x+dx*hi,y+dy*hi));if(lo>hi)continue;keep(baseOf(o)-z-slope*lo,baseOf(o)-z-slope*hi);if(lo>hi)continue;
  if(lo<dist){dist=lo;piece=o}}
 return{dist,piece}}
// Where a new piece goes: walls on the next grid line ahead, ramps and floors in the next square ahead, a roof over the square you stand in. A floor or roof is a thin slab whose top is lv.
function buildSpot(x,y,z,angle,kind,builds){const dx=Math.cos(angle),dy=Math.sin(angle),upright=Math.abs(dx)>=Math.abs(dy),sign=(upright?dx:dy)>0?1:-1,dir=upright?(sign>0?0:2):(sign>0?1:3),along=upright?x:y;
 // Standing on a ramp and facing up it, the next piece starts where that ramp ends.
 const under=builds.find(b=>b.kind==='ramp'&&b.dir===dir&&gapTo(b,x,y)===0&&Math.abs(topAt(b,x,y)-z)<STEP),base=under?under.z+LEVEL:Math.max(0,Math.floor((z+30)/LEVEL)*LEVEL);
 let s;if(kind==='floor'||kind==='roof'){const stand=builds.find(b=>b.lv!==undefined&&gapTo(b,x,y)===0&&Math.abs(b.top-z)<STEP),lv=kind==='roof'?(stand?stand.lv:base)+LEVEL:stand?stand.lv:under?base:base+LEVEL,cx=Math.floor(x/CELL)+(kind==='floor'&&upright?sign:0),cy=Math.floor(y/CELL)+(kind==='floor'&&!upright?sign:0);s={kind,x:cx*CELL,y:cy*CELL,w:CELL,h:CELL,z:lv-FLOOR_T,top:lv,lv,sup:lv-LEVEL}}
 else if(kind==='ramp'){const cx=Math.floor(x/CELL)+(upright?sign:0),cy=Math.floor(y/CELL)+(upright?0:sign);s={kind:'ramp',dir,x:cx*CELL,y:cy*CELL,w:CELL,h:CELL,z:base}}
 else{let line=sign>0?Math.floor(along/CELL)+1:Math.ceil(along/CELL)-1;if(Math.abs(line*CELL-along)<30)line+=sign;const cell=Math.floor((upright?y:x)/CELL)*CELL,at=line*CELL-WALL_T/2;s=upright?{kind:'wall',x:at,y:cell,w:WALL_T,h:CELL,z:base}:{kind:'wall',x:cell,y:at,w:CELL,h:WALL_T,z:base}}
 s.id=s.kind+':'+s.x+','+s.y+','+s.w+','+s.z;return s}
// A piece must be in the arena, not already there, clear of fighters, and resting on the ground or on something.
function canPlace(world,solid,spot,builds,actors){const cx=spot.x+spot.w/2,cy=spot.y+spot.h/2,base=spot.sup??spot.z;
 const touching=o=>o.x<=spot.x+spot.w+8&&o.x+o.w>=spot.x-8&&o.y<=spot.y+spot.h+8&&o.y+o.h>=spot.y-8;
 return cx>0&&cy>0&&cx<world.w&&cy<world.h&&base<=MAX_BASE&&!builds.some(b=>b.id===spot.id)&&!(base<SOLID-STEP&&solid.some(o=>cx>o.x&&cx<o.x+o.w&&cy>o.y&&cy<o.y+o.h))
  &&(base===0||solid.some(o=>touching(o)&&(o.top??SOLID)>=base-1&&(baseOf(o)<base||o.roof))||builds.some(b=>b.z<base&&(b.top??b.z+LEVEL)>=base-1&&touching(b))||spot.lv!==undefined&&builds.some(b=>touching(b)&&(b.lv===spot.lv||b.kind==='ramp'&&b.z+LEVEL===spot.lv)))&&!actors.some(a=>bumps(spot,a.x,a.y,a.z||0,19))}
// ---- Island map: a very big map surrounded by sea, with towns, towers and chests ----
function mulberry32(seed){let a=seed>>>0;return()=>{a=(a+0x6D2B79F5)|0;let t=Math.imul(a^(a>>>15),1|a);t=(t+Math.imul(t^(t>>>7),61|t))^t;return((t^(t>>>14))>>>0)/4294967296}}
// How far inside the shore a point is (negative = on land). The island is a rounded rectangle.
function landDepth(world,x,y){const i=world.island,qx=Math.abs(x-i.cx)-(i.hw-i.rad),qy=Math.abs(y-i.cy)-(i.hh-i.rad);return Math.hypot(Math.max(qx,0),Math.max(qy,0))+Math.min(Math.max(qx,qy),0)-i.rad}
const onLand=(world,x,y,r)=>world.island?landDepth(world,x,y)<=-r:x>=r&&y>=r&&x<=world.w-r&&y<=world.h-r;
function islandMap(seed){const rnd=mulberry32(seed),R=(a,b)=>a+rnd()*(b-a),world={w:12000,h:8000,island:{cx:6000,cy:4000,hw:5000,hh:3000,rad:1500}},obstacles=[],chests=[],towns=[],spawns=[];
 const add=(x,y,w,h,o)=>obstacles.push({x:Math.round(x),y:Math.round(y),w:Math.round(w),h:Math.round(h),...o});
 // A building: four walls with doorways, and a roof you can stand on.
 const house=(x,y,w,h,doors,c)=>{const T=14,D=100,wall=(a,b,d,e)=>add(a,b,d,e,{z:0,top:LEVEL,c});
  const horizontal=(yy,door)=>{if(door){const half=(w-D)/2;wall(x,yy,half,T);wall(x+half+D,yy,half,T)}else wall(x,yy,w,T)},vertical=(xx,door)=>{const len=h-2*T;if(door){const half=(len-D)/2;wall(xx,y+T,T,half);wall(xx,y+T+half+D,T,half)}else wall(xx,y+T,T,len)};
  horizontal(y,doors.includes(0));horizontal(y+h-T,doors.includes(1));vertical(x,doors.includes(2));vertical(x+w-T,doors.includes(3));add(x,y,w,h,{z:LEVEL,top:LEVEL+12,c,roof:true})};
 const spots=[];for(let gx=0;gx<4;gx++)for(let gy=0;gy<3;gy++){const x=world.island.cx+(gx-1.5)*2400+R(-450,450),y=world.island.cy+(gy-1)*1900+R(-350,350);if(rnd()<.88&&landDepth(world,x,y)<-950)spots.push([x,y])}
 for(const[cx,cy]of spots){towns.push({x:cx,y:cy,r:760});const cells=[];for(let gx=0;gx<4;gx++)for(let gy=0;gy<3;gy++)cells.push([gx,gy]);for(let i=cells.length-1;i>0;i--){const j=Math.floor(rnd()*(i+1));[cells[i],cells[j]]=[cells[j],cells[i]]}
  const count=Math.floor(R(7,11));for(let k=0;k<count;k++){const[gx,gy]=cells[k],big=k===0,w=big?R(280,320):R(150,220),h=big?R(180,210):R(130,190),x=cx+(gx-1.5)*330-w/2+R(-18,18),y=cy+(gy-1)*300-h/2+R(-18,18),c=Math.floor(rnd()*6);
   house(x,y,w,h,big?[1,Math.floor(2+rnd()*2)]:[Math.floor(rnd()*4)],c);chests.push({x:x+w/2,y:y+h/2,z:0,tier:big?2:1});if(big)chests.push({x:x+w/2+(rnd()<.5?-1:1)*50,y:y+h/2,z:0,tier:1})}
  // A tower with treasure on the roof: build ramps to reach it.
  if(rnd()<.6){const x=cx+2*330+110,y=cy-75;add(x,y,150,150,{z:0,top:320,c:2,tower:true});chests.push({x:x+75,y:y+75,z:320,tier:3})}}
 // Rocks and crates in the open.
 for(let tries=0;tries<380;tries++){const x=R(world.island.cx-world.island.hw,world.island.cx+world.island.hw),y=R(world.island.cy-world.island.hh,world.island.cy+world.island.hh);if(landDepth(world,x,y)>-160||towns.some(t=>Math.hypot(t.x-x,t.y-y)<t.r+90))continue;const w=R(40,95),h=R(40,95);add(x-w/2,y-h/2,w,h,{z:0,top:Math.round(R(48,98)),c:rnd()<.5?6:7})}
 for(let tries=0,found=0;tries<900&&found<60;tries++){const x=R(world.island.cx-world.island.hw,world.island.cx+world.island.hw),y=R(world.island.cy-world.island.hh,world.island.cy+world.island.hh);if(landDepth(world,x,y)>-250||towns.some(t=>Math.hypot(t.x-x,t.y-y)<t.r)||obstacles.some(o=>x>o.x-40&&x<o.x+o.w+40&&y>o.y-40&&y<o.y+o.h+40))continue;chests.push({x,y,z:0,tier:1});found++}
 for(let tries=0;tries<2000&&spawns.length<64;tries++){const x=R(world.island.cx-world.island.hw,world.island.cx+world.island.hw),y=R(world.island.cy-world.island.hh,world.island.cy+world.island.hh);if(landDepth(world,x,y)>-400||obstacles.some(o=>x>o.x-50&&x<o.x+o.w+50&&y>o.y-50&&y<o.y+o.h+50))continue;spawns.push([Math.round(x),Math.round(y)])}
 chests.forEach((c,i)=>{c.id=i;c.x=Math.round(c.x);c.y=Math.round(c.y)});
 return{world,obstacles,chests,spawns,towns,seed}}
// What a chest holds: wood, health, or both. Better chests hold more.
function rollLoot(rnd,tier){const r=rnd(),scale=tier>=3?2.2:tier===2?1.5:1,wood=Math.round((60+rnd()*80)*scale),heal=Math.round((35+rnd()*30)*(tier>=3?1.4:1));return r<.45?{wood,heal:0}:r<.8?{wood:0,heal}:{wood:Math.round(wood*.7),heal:Math.round(heal*.8)}}
// ---- The storm: a safe circle that closes in; outside it hurts ----
const STORM_PHASES=[{r:3700,wait:60,shrink:60,dps:1},{r:2400,wait:40,shrink:50,dps:2},{r:1500,wait:30,shrink:40,dps:4},{r:850,wait:25,shrink:30,dps:7},{r:420,wait:20,shrink:25,dps:12},{r:110,wait:15,shrink:20,dps:20}],STORM_HOLD=45;
function stormPlan(world,seed){const rnd=mulberry32(seed^0x9e3779b9),i=world.island;let circle={x:i.cx,y:i.cy,r:Math.hypot(i.hw,i.hh)+120},t=0;const steps=[];
 for(const ph of STORM_PHASES){let to=null;for(let k=0;k<60&&!to;k++){const a=rnd()*Math.PI*2,d=Math.sqrt(rnd())*(circle.r-ph.r)*.92,x=circle.x+Math.cos(a)*d,y=circle.y+Math.sin(a)*d;if(landDepth(world,x,y)<-ph.r*.35)to={x,y,r:ph.r}}to=to||{x:circle.x,y:circle.y,r:ph.r};
  steps.push({from:circle,to,t0:t,wait:ph.wait,shrink:ph.shrink,dps:ph.dps});t+=ph.wait+ph.shrink;circle=to}
 return{steps,length:t+STORM_HOLD}}
// The safe circle at a moment (seconds since the storm began), and the next one it will shrink to.
function stormAt(plan,age){const last=plan.steps[plan.steps.length-1];for(let n=0;n<plan.steps.length;n++){const s=plan.steps[n],into=age-s.t0;if(into<s.wait+s.shrink){if(into<=s.wait)return{...s.from,phase:n+1,state:'waiting',left:s.wait-into,next:s.to,dps:s.dps};const p=(into-s.wait)/s.shrink;return{x:s.from.x+(s.to.x-s.from.x)*p,y:s.from.y+(s.to.y-s.from.y)*p,r:s.from.r+(s.to.r-s.from.r)*p,phase:n+1,state:'shrinking',left:s.shrink-(into-s.wait),next:s.to,dps:s.dps}}}
 return{...last.to,phase:plan.steps.length,state:'final',left:Math.max(0,plan.length-age),next:last.to,dps:last.dps}}
// Grid lookup so a huge map only checks what is close.
function indexPieces(pieces,cell=500){const grid=new Map();for(const o of pieces)for(let gx=Math.floor(o.x/cell),ex=Math.floor((o.x+o.w)/cell);gx<=ex;gx++)for(let gy=Math.floor(o.y/cell),ey=Math.floor((o.y+o.h)/cell);gy<=ey;gy++){const k=gx*100003+gy,l=grid.get(k);if(l)l.push(o);else grid.set(k,[o])}return{cell,grid}}
function piecesNear(index,x,y,r){const c=index.cell,out=[],seen=new Set();for(let gx=Math.floor((x-r)/c),ex=Math.floor((x+r)/c);gx<=ex;gx++)for(let gy=Math.floor((y-r)/c),ey=Math.floor((y+r)/c);gy<=ey;gy++){const l=index.grid.get(gx*100003+gy);if(l)for(const o of l)if(!seen.has(o)){seen.add(o);if(o.x<x+r&&o.x+o.w>x-r&&o.y<y+r&&o.y+o.h>y-r)out.push(o)}}return out}
const CLASSIC={world:WORLD,obstacles:OBSTACLES,spawns:SPAWNS}, BIG=bigMap(OBSTACLES,SPAWNS);
const ROOM_WALLS=240, PLAYER_WALLS=40, SHOT_DAMAGE=27;
const rooms=new Map(), since=Date.now();
const VERSION='3.10.0';
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const now=()=>Date.now();
function send(ws,data){if(ws.readyState===WebSocket.OPEN)try{ws.send(JSON.stringify(data))}catch{}}
// Client values are untrusted: converting a crafted object with String() or Number() throws.
function textOf(v){return typeof v==='string'?v:''}
function nameOf(v){return textOf(v).replace(/[\x00-\x1f<>]/g,'').trim().slice(0,16)||'RANGER'}
function codeOf(v){return textOf(v).trim().toUpperCase().replace(/[^A-Z0-9_-]/g,'').slice(0,16)}
// Pieces close to a point: the map's own (looked up in a grid) plus whatever players have built.
function indexOf(map){return map.index||(map.index=indexPieces(map.obstacles))}
function nearbyPieces(room,x,y,r){const list=piecesNear(indexOf(room.map),x,y,r);for(const b of room.builds.values())if(b.x<x+r&&b.x+b.w>x-r&&b.y<y+r&&b.y+b.h>y-r)list.push(b);return list}
function stormNow(room){return room.storm?stormAt(room.storm.plan,(now()-room.storm.start)/1000):null}
function startStorm(room){const seed=Math.floor(Math.random()*2147483647);room.storm={seed,start:now(),plan:stormPlan(room.map.world,seed)};for(const p of room.players.values())send(p.ws,{type:'storm',seed,age:0})}
// New fighters appear on open land, and once the storm is small, inside it.
function spawn(room){const{world,spawns}=room.map,circle=stormNow(room),apart=world.island?500:90,clear=(x,y)=>onLand(world,x,y,RADIUS)&&!nearbyPieces(room,x,y,60).some(o=>bumps(o,x,y,0,RADIUS))&&![...room.players.values()].some(p=>p.alive&&Math.hypot(p.x-x,p.y-y)<apart);
 if(circle&&circle.r<2000)for(let i=0;i<60;i++){const a=Math.random()*Math.PI*2,d=Math.sqrt(Math.random())*circle.r*.9,x=circle.x+Math.cos(a)*d,y=circle.y+Math.sin(a)*d;if(clear(x,y))return{x,y}}
 for(let i=0;i<60;i++){const s=spawns[Math.floor(Math.random()*spawns.length)],spread=world.island?60:130,x=s[0]+(Math.random()-.5)*spread,y=s[1]+(Math.random()-.5)*spread;if(clear(x,y))return{x:clamp(x,RADIUS,world.w-RADIUS),y:clamp(y,RADIUS,world.h-RADIUS)}}
 return{x:spawns[0][0],y:spawns[0][1]}}
function playerFor(room,ws,name){const s=spawn(room);return{id:randomUUID().slice(0,12),name,x:s.x,y:s.y,z:0,vz:0,jump:false,slope:0,angle:0,hp:100,k:0,d:0,alive:true,inv:now()+1400,respawn:0,shotAt:0,dashAt:0,dashUntil:0,dx:0,dy:0,fire:false,dash:false,inputAt:0,ready:false,weapon:'rifle',snipeAt:0,snipeWanted:false,lobbyAware:false,mats:MATS_START,buildAt:0,ws}}
function publicPlayer(p){return{id:p.id,name:p.name,x:Math.round(p.x),y:Math.round(p.y),z:Math.round(p.z),air:p.vz!==0,angle:p.angle,hp:p.hp,k:p.k,d:p.d,alive:p.alive,inv:p.inv,ready:p.ready,weapon:p.weapon,mats:Math.floor(p.mats)}}
function publicRoom(room){return{code:room.code,host:room.hostName,players:room.players.size,maxPlayers:MAX_PLAYERS,locked:!room.legacy,legacy:room.legacy,status:room.status,build:room.building,jump:room.heights,island:room.island,createdAt:room.born}}
function roomList(){return[...rooms.values()].filter(r=>!r.legacy).map(publicRoom).sort((a,b)=>b.players-a.players||a.code.localeCompare(b.code))}
function broadcast(room,data){const payload=JSON.stringify(data);for(const p of room.players.values())if(p.ws.readyState===WebSocket.OPEN&&p.ws.bufferedAmount<65536)try{p.ws.send(payload)}catch{}}
function snapshot(room){broadcast(room,{type:'snapshot',status:room.status,hostId:room.hostId,elapsed:(now()-room.born)/1000,players:[...room.players.values()].map(publicPlayer),bullets:room.bullets.map(b=>({x:Math.round(b.x),y:Math.round(b.y),z:Math.round(b.z),owner:b.owner}))})}
function leave(ws){if(!ws.player)return;const room=rooms.get(ws.room),p=ws.player;ws.player=null;ws.room=null;if(!room)return;room.players.delete(p.id);if(room.players.size===0){rooms.delete(room.code)}else{let abandoned=false;if(room.hostId===p.id){const others=[...room.players.values()],next=others.find(o=>o.lobbyAware)||others[0];room.hostId=next.id;room.hostName=next.name;abandoned=room.status==='lobby'&&!next.lobbyAware}broadcast(room,{type:'feed',text:p.name+' LEFT THE ARENA'});
 // Older clients have no Start button, so don't leave them waiting forever.
 if(abandoned)startMatch(room);else snapshot(room)}}
function enter(ws,room,name,lobbyAware){const p=playerFor(room,ws,name);p.lobbyAware=lobbyAware;ws.room=room.code;ws.player=p;room.players.set(p.id,p);if(!room.hostId){room.hostId=p.id;room.hostName=name}send(ws,{type:'welcome',id:p.id,room:room.code,world:room.map.world,obstacles:room.island?undefined:room.map.obstacles,mapSeed:room.island?room.map.seed:undefined,island:room.island,build:room.building,jump:room.heights,version:VERSION,snipe:true,legacy:room.legacy,status:room.status,isHost:p.id===room.hostId});if(room.building)send(ws,{type:'builds',all:[...room.builds.values()].map(publicWall)});if(room.island){send(ws,{type:'chests',open:[...room.chestOpen.keys()]});if(room.storm)send(ws,{type:'storm',seed:room.storm.seed,age:(now()-room.storm.start)/1000})}broadcast(room,{type:'feed',text:p.name+' ENTERED THE ARENA'});if(room.status==='lobby'&&!lobbyAware)send(ws,{type:'feed',text:'WAITING FOR THE HOST TO START THE MATCH'});snapshot(room)}
const publicWall=b=>({id:b.id,kind:b.kind,dir:b.dir,x:b.x,y:b.y,z:b.z,w:b.w,h:b.h,top:b.top,lv:b.lv,hp:b.hp});
// Wall updates are sent directly, never skipped, so every player keeps the same walls.
function flushWalls(room){if(!room.changed.size)return;const set=[],gone=[];for(const id of room.changed){const b=room.builds.get(id);if(b)set.push(publicWall(b));else gone.push(id)}room.changed.clear();for(const p of room.players.values())send(p.ws,{type:'builds',set,gone})}
function removeWall(room,id){room.builds.delete(id);room.changed.add(id)}
function damageWall(room,wall,amount=SHOT_DAMAGE){wall.hp-=amount;if(wall.hp<=0)removeWall(room,wall.id);else room.changed.add(wall.id)}
function build(ws,data){const p=ws.player,room=p&&rooms.get(ws.room),at=now();if(!room||!room.building||room.status!=='playing'||!p.alive||at<p.buildAt||!Number.isFinite(data.angle))return;p.buildAt=at+150;
 const pieces=[...room.builds.values()],kind=['ramp','floor','roof'].includes(data.piece)&&room.heights?data.piece:'wall',spot=buildSpot(p.x,p.y,p.z,data.angle,kind,pieces);
 if(p.mats<WALL_COST||!canPlace(room.map.world,piecesNear(indexOf(room.map),spot.x+spot.w/2,spot.y+spot.h/2,320),spot,pieces,[...room.players.values()].filter(o=>o.alive)))return;
 const own=pieces.filter(b=>b.owner===p.id);if(own.length>=PLAYER_WALLS)removeWall(room,own[0].id);else if(pieces.length>=ROOM_WALLS)removeWall(room,pieces[0].id);
 p.mats-=WALL_COST;room.builds.set(spot.id,{...spot,hp:100,owner:p.id});room.changed.add(spot.id)}
function startMatch(room){room.status='playing';room.bullets=[];room.builds.clear();room.changed.clear();for(const p of room.players.values())send(p.ws,{type:'builds',all:[]});if(room.island){room.chestOpen.clear();startStorm(room);for(const p of room.players.values())send(p.ws,{type:'chests',open:[]})}for(const p of room.players.values()){const s=spawn(room);Object.assign(p,{x:s.x,y:s.y,z:0,vz:0,jump:false,hp:100,k:0,d:0,alive:true,inv:now()+1400,respawn:0,shotAt:0,snipeAt:0,snipeWanted:false,dashAt:0,dashUntil:0,dx:0,dy:0,fire:false,dash:false,ready:false,mats:MATS_START,buildAt:0})}broadcast(room,{type:'feed',text:'MATCH STARTED'});snapshot(room)}
function ready(ws,data){const p=ws.player,room=p&&rooms.get(ws.room);if(!room||room.status!=='lobby'||!ws.bucket.consume())return;p.ready=data.ready===true;snapshot(room)}
function start(ws){const p=ws.player,room=p&&rooms.get(ws.room);if(!room||room.status!=='lobby')return;if(room.hostId!==p.id)return send(ws,{type:'error',message:'Only the host can start the match.'});startMatch(room)}
function createRoom(ws,data){
 if(ws.player)return send(ws,{type:'error',message:'Leave your current match first.'});
 const code=codeOf(data.room),password=textOf(data.password),name=nameOf(data.name);
 if(code.length<3)return send(ws,{type:'error',message:'Room name must have at least 3 letters or numbers.'});
 if(password.length<4||password.length>72)return send(ws,{type:'error',message:'Create a password with 4–72 characters.'});
 if(rooms.has(code))return send(ws,{type:'error',message:'That room name is already in use.'});
 if(rooms.size>=MAX_ROOMS)return send(ws,{type:'error',message:'The server has reached its room limit.'});
 // Store a salted hash only. A room name alone cannot bypass the password.
 const salt=randomBytes(16),hash=scryptSync(password,salt,32);
 // Only clients that can show a waiting room ask for one.
 const status=data.lobby===true?'lobby':'playing';
 const building=data.build===true,heights=building&&data.jump===true,island=heights&&data.island===true,map=island?islandMap(Math.floor(Math.random()*2147483647)):building?BIG:CLASSIC;
 const room={code,salt,hash,status,building,heights,island,map,chestOpen:new Map(),storm:null,builds:new Map(),changed:new Set(),legacy:false,hostName:name,hostId:null,players:new Map(),bullets:[],born:now()};if(island&&status==='playing')startStorm(room);rooms.set(code,room);enter(ws,room,name,data.lobby===true);
}
function joinRoom(ws,data){
 if(ws.player)return send(ws,{type:'error',message:'Leave your current match first.'});
 const code=codeOf(data.room),password=textOf(data.password),name=nameOf(data.name);
 let room=rooms.get(code);
 // 2.0.0 and newer clients use password rooms; only the 2D releases create legacy ones.
 const legacyRequest=!['2.0.0','3.0.0','3.1.0','3.2.0','3.3.0','3.4.0','3.5.0','3.6.0','3.7.0','3.7.1','3.8.0','3.8.1','3.9.0','3.9.1',VERSION].includes(data.clientVersion)&&data.password===undefined;
 if(!room&&legacyRequest&&code){
   if(rooms.size>=MAX_ROOMS)return send(ws,{type:'error',message:'Room limit reached.'});
   room={code,status:'playing',building:false,heights:false,island:false,map:CLASSIC,chestOpen:new Map(),storm:null,builds:new Map(),changed:new Set(),legacy:true,hostName:name,hostId:null,players:new Map(),bullets:[],born:now()};rooms.set(code,room);
 }
 if(!room)return send(ws,{type:'error',message:'Room not found. Open the room list to choose one.'});
 if(room.players.size>=MAX_PLAYERS)return send(ws,{type:'error',message:'Room full. Choose another room.'});
 if(!room.legacy){
  if(password.length>72)return send(ws,{type:'error',message:'Incorrect room password.'});
  if(ws.badPasswords>=8)return send(ws,{type:'error',message:'Too many incorrect attempts. Reconnect later.'});
  const attempt=scryptSync(password,room.salt,32);
  if(!timingSafeEqual(room.hash,attempt)){ws.badPasswords++;return send(ws,{type:'error',message:'Incorrect room password.'})}
 }
 if(room.island&&data.island!==true)return send(ws,{type:'error',message:'This room has the island, storm and chests. Reload or download the latest game to join.'});
 if(room.heights&&data.jump!==true)return send(ws,{type:'error',message:'This room has ramps and jumping. Reload or download the latest game to join.'});
 if(room.building&&data.build!==true)return send(ws,{type:'error',message:'This room has building. Reload or download the latest game to join.'});
 enter(ws,room,name,data.lobby===true);
}
function input(ws,data){const p=ws.player;if(!p||!p.alive||rooms.get(ws.room)?.status==='lobby'||!ws.bucket.consume())return;let{dx,dy,angle:a}=data;if(!Number.isFinite(dx)||!Number.isFinite(dy)||!Number.isFinite(a))return;dx=clamp(dx,-1,1);dy=clamp(dy,-1,1);const length=Math.hypot(dx,dy);if(length>1){dx/=length;dy/=length}p.dx=dx;p.dy=dy;p.angle=((a%(2*Math.PI))+2*Math.PI)%(2*Math.PI);p.fire=data.fire===true;p.weapon=data.weapon==='sniper'?'sniper':'rifle';if(p.weapon==='sniper'&&p.fire)p.snipeWanted=true;p.dash=p.dash||data.dash===true;p.jump=p.jump||data.jump===true;p.slope=Number.isFinite(data.slope)&&rooms.get(ws.room).heights?clamp(data.slope,-1,1):0;p.inputAt=now()}
// Bullets move in short steps so they can't skip through a thin wall. Returns true when the bullet is used up.
function flyBullet(room,b,distance,at){const steps=Math.ceil(distance/6),sx=b.vx/SHOT_SPEED*distance/steps,sy=b.vy/SHOT_SPEED*distance/steps,sz=b.vz/SHOT_SPEED*distance/steps,{world}=room.map,close=nearbyPieces(room,b.x+sx*steps/2,b.y+sy*steps/2,distance/2+14);
 for(let n=0;n<steps;n++){b.x+=sx;b.y+=sy;b.z+=sz;if(b.z<0||b.x<4||b.y<4||b.x>world.w-4||b.y>world.h-4)return true;
  const piece=close.find(o=>gapTo(o,b.x,b.y)<4&&b.z>=baseOf(o)-3&&b.z<=surfaceNear(o,b.x,b.y)+3);if(piece){if(piece.hp!==undefined)damageWall(room,piece,b.sniper?SNIPER.wall:SHOT_DAMAGE);return true}
  let victim;for(const p of room.players.values()){if(p.id!==b.owner&&p.alive&&at>p.inv&&Math.hypot(p.x-b.x,p.y-b.y)<RADIUS+5&&b.z>=p.z-4&&b.z<=p.z+BODY){victim=p;break}}
  if(victim){const head=!!b.sniper&&b.z>=victim.z+SNIPER.headAt;victim.hp=Math.max(0,victim.hp-(b.sniper?head?SNIPER.head:SNIPER.damage:SHOT_DAMAGE));if(victim.hp===0){victim.alive=false;victim.respawn=at+1800;victim.d++;const killer=room.players.get(b.owner);if(killer){killer.k++;killer.mats=Math.min(MATS_MAX,killer.mats+30)}broadcast(room,{type:'feed',text:(killer?killer.name:'UNKNOWN')+(head?' HEADSHOT ':b.sniper?' SNIPED ':' ELIMINATED ')+victim.name})}return true}}
 return false}
// A sniper shot lands the moment it is fired; everyone is told its path so they can see the streak.
function snipe(room,p,at){p.snipeAt=at+SNIPER.wait;const b={x:p.x,y:p.y,z:p.z+MUZZLE,vx:Math.cos(p.angle)*SHOT_SPEED,vy:Math.sin(p.angle)*SHOT_SPEED,vz:p.slope*SHOT_SPEED,owner:p.id,sniper:true},from=[Math.round(b.x),Math.round(b.y),Math.round(b.z)];flyBullet(room,b,SNIPER.range,at);broadcast(room,{type:'tracer',owner:p.id,from,to:[Math.round(b.x),Math.round(b.y),Math.round(b.z)]})}
// Anyone outside the safe circle is hurt; touching a chest opens it, and it restocks after a while.
function islandRules(room,dt,at){
 let age=(at-room.storm.start)/1000;if(age>=room.storm.plan.length){startStorm(room);age=0}
 const circle=stormAt(room.storm.plan,age);
 for(const p of room.players.values()){if(!p.alive)continue;if(Math.hypot(p.x-circle.x,p.y-circle.y)>circle.r){p.hp-=circle.dps*dt;if(p.hp<=0){p.hp=0;p.alive=false;p.respawn=at+1800;p.d++;broadcast(room,{type:'feed',text:'THE STORM ELIMINATED '+p.name})}}}
 for(const[id,until]of room.chestOpen)if(at>=until){room.chestOpen.delete(id);broadcast(room,{type:'chest',id,open:false})}
 for(const p of room.players.values()){if(!p.alive)continue;for(const c of room.map.chests){if(room.chestOpen.has(c.id)||Math.abs(p.z-c.z)>70||Math.hypot(p.x-c.x,p.y-c.y)>75)continue;
  room.chestOpen.set(c.id,at+150000);const loot=rollLoot(Math.random,c.tier);p.mats=Math.min(MATS_MAX,p.mats+loot.wood);p.hp=Math.min(100,p.hp+loot.heal);broadcast(room,{type:'chest',id:c.id,open:true});send(p.ws,{type:'loot',wood:loot.wood,heal:loot.heal})}}}
function tickRoom(room,dt,at){
 if(room.island&&room.storm)islandRules(room,dt,at);
 for(const p of room.players.values()){
  if(!p.alive){if(at>=p.respawn){const s=spawn(room);p.x=s.x;p.y=s.y;p.z=0;p.vz=0;p.hp=100;p.alive=true;p.inv=at+1300;p.fire=false;p.dash=false;p.jump=false}continue}
  p.mats=Math.min(MATS_MAX,p.mats+MATS_REGEN*dt);
  // A hidden tab or locked phone stops sending: don't keep applying its last input.
  if(at-p.inputAt>INPUT_TIMEOUT){p.dx=0;p.dy=0;p.fire=false;p.dash=false;p.jump=false}
  if(p.dash&&at>=p.dashAt&&Math.hypot(p.dx,p.dy)>.1){p.dashAt=at+3000;p.dashUntil=at+135}p.dash=false;
  const speed=at<p.dashUntil?760:SPEED;moveBody(p,p.dx*speed,p.dy*speed,dt,nearbyPieces(room,p.x,p.y,speed*dt+90),room.map.world,RADIUS,room.heights&&p.jump);p.jump=false;
  if(p.weapon==='sniper'){if((p.fire||p.snipeWanted)&&at>=p.snipeAt)snipe(room,p,at);p.snipeWanted=false}
  else if(p.fire&&at>=p.shotAt){p.shotAt=at+165;const b={x:p.x,y:p.y,z:p.z+MUZZLE,vx:Math.cos(p.angle)*SHOT_SPEED,vy:Math.sin(p.angle)*SHOT_SPEED,vz:p.slope*SHOT_SPEED,owner:p.id,ttl:.95};if(!flyBullet(room,b,29,at))room.bullets.push(b)}
 }
 for(let i=room.bullets.length-1;i>=0;i--){const b=room.bullets[i];b.ttl-=dt;if(b.ttl<=0||flyBullet(room,b,SHOT_SPEED*dt,at))room.bullets.splice(i,1)}
 if(room.bullets.length>550)room.bullets.splice(0,room.bullets.length-550)
}
const publicDir=path.join(__dirname,'public');
const html=filename=>fs.readFileSync(path.join(publicDir,filename),'utf8');
function origin(req){if(process.env.PUBLIC_URL){try{const u=new URL(process.env.PUBLIC_URL);if(['https:','http:'].includes(u.protocol))return u.origin}catch{}}const host=String(req.headers.host||'');if(!/^[A-Za-z0-9.-]+(?::\d{1,5})?$/.test(host))return '';const secure=req.headers['x-forwarded-proto']==='https'||host.endsWith('.onrender.com');return(secure?'https':'http')+'://'+host}
function gameHtml(req){return html('game.html').replace(/__RIDGELINE_SERVER_URL__/g,origin(req).replace(/[<>&'"\\]/g,''))}
function archivedHtml(req,v){
 const address=origin(req).replace(/[<>&'"\\]/g,'');
 if(v==='2.0.0'||v==='1.1.0')return html('versions/v'+v+'.html').replace(/__RIDGELINE_SERVER_URL__/g,address);
 // Original 1.0.0 did not have an embedded-default variable: fill its optional URL field on load.
 const script='<script>document.addEventListener("DOMContentLoaded",()=>{const input=document.getElementById("serverUrl");if(input)input.value='+JSON.stringify(address)+'})<\/script>';
 return html('versions/v1.0.0.html').replace('</body>',script+'</body>');
}
function reply(res,status,body,type='text/plain; charset=utf-8',headers={}){res.writeHead(status,{'Content-Type':type,...headers});res.end(body)}
const jsonType='application/json; charset=utf-8';
const server=http.createServer((req,res)=>{
 res.setHeader('X-Content-Type-Options','nosniff');res.setHeader('Referrer-Policy','no-referrer');res.setHeader('Cache-Control','no-store');
 const target=(req.url||'/').split('?')[0];
 if(req.method!=='GET')return reply(res,405,'Method not allowed');
 if(target==='/api/stats'||target==='/health'||target==='/api/rooms'){
  res.setHeader('Access-Control-Allow-Origin','*');
  const data=target==='/api/rooms'?{ok:true,rooms:roomList(),version:VERSION}:{ok:true,version:VERSION,onlinePlayers:[...rooms.values()].reduce((n,r)=>n+r.players.size,0),roomCount:rooms.size,publicRoomCount:roomList().length,maxPlayersPerRoom:MAX_PLAYERS,uptimeSeconds:Math.round((now()-since)/1000)};
  if(target==='/health'){data.players=data.onlinePlayers;data.rooms=data.roomCount}return reply(res,200,JSON.stringify(data),jsonType)
 }
 if(target==='/'||target==='/index.html')return reply(res,200,html('index.html'),'text/html; charset=utf-8');
 // launcher.html fetches the game from a file on the player's computer, so this public page allows any origin.
 if(target==='/play'||target==='/game.html')return reply(res,200,gameHtml(req),'text/html; charset=utf-8',{'Access-Control-Allow-Origin':'*'});
 if(target==='/download')return reply(res,200,gameHtml(req),'text/html; charset=utf-8',{'Content-Disposition':'attachment; filename="ridgeline-arena-v'+VERSION+'.html"'});
 if(target==='/versions/v2.0.0.html'||target==='/download/2.0.0')return reply(res,200,archivedHtml(req,'2.0.0'),'text/html; charset=utf-8',target.startsWith('/download')?{'Content-Disposition':'attachment; filename="ridgeline-arena-v2.0.0.html"'}:{});
 if(target==='/versions/v1.1.0.html'||target==='/download/1.1.0')return reply(res,200,archivedHtml(req,'1.1.0'),'text/html; charset=utf-8',target.startsWith('/download')?{'Content-Disposition':'attachment; filename="ridgeline-arena-v1.1.0.html"'}:{});
 if(target==='/versions/v1.0.0.html'||target==='/download/1.0.0')return reply(res,200,archivedHtml(req,'1.0.0'),'text/html; charset=utf-8',target.startsWith('/download')?{'Content-Disposition':'attachment; filename="neon-strike-v1.0.0.html"'}:{});
 if(target==='/favicon.ico')return reply(res,204,'');
 return reply(res,404,'Not found');
});
const wss=new WebSocketServer({noServer:true,maxPayload:4096,perMessageDeflate:false});
server.on('upgrade',(req,socket,head)=>{if((req.url||'').split('?')[0]!=='/ws'){socket.destroy();return}wss.handleUpgrade(req,socket,head,ws=>wss.emit('connection',ws,req))});
wss.on('connection',ws=>{
 ws.isAlive=true;ws.joinedAt=now();ws.badPasswords=0;ws.bucket={tokens:50,at:now(),consume(){const t=now();this.tokens=Math.min(50,this.tokens+(t-this.at)*.035);this.at=t;if(this.tokens<1)return false;this.tokens-=1;return true}};
 ws.on('pong',()=>ws.isAlive=true);
 ws.on('message',raw=>{let data;try{data=JSON.parse(raw.toString('utf8'))}catch{return}if(!data||typeof data!=='object'||Array.isArray(data))return;
  // One bad message must never take down every room.
  try{
   if(data.type==='rooms')send(ws,{type:'rooms',rooms:roomList()});
   else if(data.type==='create')createRoom(ws,data);
   else if(data.type==='join')joinRoom(ws,data);
   else if(data.type==='input')input(ws,data);
   else if(data.type==='build')build(ws,data);
   else if(data.type==='ready')ready(ws,data);
   else if(data.type==='start')start(ws);
   else if(data.type==='ping')send(ws,{type:'pong'});
  }catch(e){console.error('Message handling failed:',e.message)}
 });
 ws.on('close',()=>leave(ws));ws.on('error',()=>leave(ws));
});
let ticks=0,prev=now();const ticker=setInterval(()=>{const t=now(),dt=clamp((t-prev)/1000,.001,.06);prev=t;ticks++;for(const r of rooms.values()){if(r.status!=='lobby'){tickRoom(r,dt,t);flushWalls(r)}if(r.heights||ticks%2===0)snapshot(r)}if(ticks>1e9)ticks=0},1000/30);
const heartbeat=setInterval(()=>{for(const ws of wss.clients){if(!ws.isAlive||(!ws.player&&now()-ws.joinedAt>60000)){ws.terminate();continue}ws.isAlive=false;ws.ping()}},30000);
function graceful(){clearInterval(ticker);clearInterval(heartbeat);for(const ws of wss.clients)ws.close(1001,'Server restarting');server.close(()=>process.exit(0));setTimeout(()=>process.exit(0),2000).unref()}
process.on('SIGTERM',graceful);process.on('SIGINT',graceful);
server.listen(PORT,'0.0.0.0',()=>console.log(`RIDGELINE ARENA v${VERSION} listening on ${PORT}`));
