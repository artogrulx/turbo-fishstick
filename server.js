'use strict';
// RIDGELINE ARENA 3.0 — 3D clients + backward compatible 2D legacy rooms.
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
// Building and big-map rules. The server and the game keep identical copies.
const CELL=120,WALL_T=12,WALL_COST=10,MATS_START=100,MATS_MAX=200,MATS_REGEN=5;
// The big map is the classic arena mirrored into four quarters, with a few landmarks between them.
function bigMap(blocks,points){const out={world:{w:3600,h:2400},obstacles:[],spawns:[]};for(const[qx,qy,fx,fy]of[[0,0,false,false],[1800,0,true,false],[0,1300,false,true],[1800,1300,true,true]]){for(const o of blocks)out.obstacles.push({x:qx+(fx?1800-o.x-o.w:o.x),y:qy+(fy?1100-o.y-o.h:o.y),w:o.w,h:o.h});for(const[x,y]of points)out.spawns.push([qx+(fx?1800-x:x),qy+(fy?1100-y:y)])}out.obstacles.push({x:1720,y:1120,w:160,h:160},{x:560,y:1170,w:260,h:60},{x:2780,y:1170,w:260,h:60});return out}
// A wall goes on the next grid line in the direction you face.
function buildSpot(x,y,angle){const dx=Math.cos(angle),dy=Math.sin(angle),upright=Math.abs(dx)>=Math.abs(dy),along=upright?x:y,sign=(upright?dx:dy)>0?1:-1;let line=sign>0?Math.floor(along/CELL)+1:Math.ceil(along/CELL)-1;if(Math.abs(line*CELL-along)<30)line+=sign;const cell=Math.floor((upright?y:x)/CELL)*CELL,at=line*CELL-WALL_T/2,s=upright?{x:at,y:cell,w:WALL_T,h:CELL}:{x:cell,y:at,w:CELL,h:WALL_T};s.id=s.x+','+s.y+','+s.w;return s}
function canPlace(world,solid,spot,builds,actors){const cx=spot.x+spot.w/2,cy=spot.y+spot.h/2;return cx>0&&cy>0&&cx<world.w&&cy<world.h&&!builds.some(b=>b.id===spot.id)&&!solid.some(o=>cx>o.x&&cx<o.x+o.w&&cy>o.y&&cy<o.y+o.h)&&!actors.some(a=>(a.x-Math.max(spot.x,Math.min(a.x,spot.x+spot.w)))**2+(a.y-Math.max(spot.y,Math.min(a.y,spot.y+spot.h)))**2<19*19)}
const CLASSIC={world:WORLD,obstacles:OBSTACLES,spawns:SPAWNS}, BIG=bigMap(OBSTACLES,SPAWNS);
const ROOM_WALLS=240, PLAYER_WALLS=40, SHOT_DAMAGE=27;
const rooms=new Map(), since=Date.now();
const VERSION='3.0.0';
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const now=()=>Date.now();
function send(ws,data){if(ws.readyState===WebSocket.OPEN)try{ws.send(JSON.stringify(data))}catch{}}
// Client values are untrusted: converting a crafted object with String() or Number() throws.
function textOf(v){return typeof v==='string'?v:''}
function nameOf(v){return textOf(v).replace(/[\x00-\x1f<>]/g,'').trim().slice(0,16)||'RANGER'}
function codeOf(v){return textOf(v).trim().toUpperCase().replace(/[^A-Z0-9_-]/g,'').slice(0,16)}
function rectHit(x,y,r,o){let px=clamp(x,o.x,o.x+o.w),py=clamp(y,o.y,o.y+o.h);return(x-px)**2+(y-py)**2<r*r}
function wallAt(room,x,y,r){for(const b of room.builds.values())if(rectHit(x,y,r,b))return b}
function blocked(room,x,y,r=RADIUS){const{world,obstacles}=room.map;return x<r||y<r||x>world.w-r||y>world.h-r||obstacles.some(o=>rectHit(x,y,r,o))||!!wallAt(room,x,y,r)}
function spawn(room){for(let i=0;i<60;i++){const{world,spawns}=room.map,s=spawns[Math.floor(Math.random()*spawns.length)];let x=clamp(s[0]+(Math.random()-.5)*130,RADIUS,world.w-RADIUS),y=clamp(s[1]+(Math.random()-.5)*130,RADIUS,world.h-RADIUS);if(!blocked(room,x,y)&&![...room.players.values()].some(p=>p.alive&&Math.hypot(p.x-x,p.y-y)<90))return{x,y}}return{x:110,y:130}}
function playerFor(room,ws,name){const s=spawn(room);return{id:randomUUID().slice(0,12),name,x:s.x,y:s.y,angle:0,hp:100,k:0,d:0,alive:true,inv:now()+1400,respawn:0,shotAt:0,dashAt:0,dashUntil:0,dx:0,dy:0,fire:false,dash:false,inputAt:0,ready:false,lobbyAware:false,mats:MATS_START,buildAt:0,ws}}
function publicPlayer(p){return{id:p.id,name:p.name,x:Math.round(p.x),y:Math.round(p.y),angle:p.angle,hp:p.hp,k:p.k,d:p.d,alive:p.alive,inv:p.inv,ready:p.ready,mats:Math.floor(p.mats)}}
function publicRoom(room){return{code:room.code,host:room.hostName,players:room.players.size,maxPlayers:MAX_PLAYERS,locked:!room.legacy,legacy:room.legacy,status:room.status,build:room.building,createdAt:room.born}}
function roomList(){return[...rooms.values()].filter(r=>!r.legacy).map(publicRoom).sort((a,b)=>b.players-a.players||a.code.localeCompare(b.code))}
function broadcast(room,data){const payload=JSON.stringify(data);for(const p of room.players.values())if(p.ws.readyState===WebSocket.OPEN&&p.ws.bufferedAmount<65536)try{p.ws.send(payload)}catch{}}
function snapshot(room){broadcast(room,{type:'snapshot',status:room.status,hostId:room.hostId,elapsed:(now()-room.born)/1000,players:[...room.players.values()].map(publicPlayer),bullets:room.bullets.map(b=>({x:Math.round(b.x),y:Math.round(b.y),owner:b.owner}))})}
function leave(ws){if(!ws.player)return;const room=rooms.get(ws.room),p=ws.player;ws.player=null;ws.room=null;if(!room)return;room.players.delete(p.id);if(room.players.size===0){rooms.delete(room.code)}else{let abandoned=false;if(room.hostId===p.id){const others=[...room.players.values()],next=others.find(o=>o.lobbyAware)||others[0];room.hostId=next.id;room.hostName=next.name;abandoned=room.status==='lobby'&&!next.lobbyAware}broadcast(room,{type:'feed',text:p.name+' LEFT THE ARENA'});
 // Older clients have no Start button, so don't leave them waiting forever.
 if(abandoned)startMatch(room);else snapshot(room)}}
function enter(ws,room,name,lobbyAware){const p=playerFor(room,ws,name);p.lobbyAware=lobbyAware;ws.room=room.code;ws.player=p;room.players.set(p.id,p);if(!room.hostId){room.hostId=p.id;room.hostName=name}send(ws,{type:'welcome',id:p.id,room:room.code,world:room.map.world,obstacles:room.map.obstacles,build:room.building,version:VERSION,legacy:room.legacy,status:room.status,isHost:p.id===room.hostId});if(room.building)send(ws,{type:'builds',all:[...room.builds.values()].map(publicWall)});broadcast(room,{type:'feed',text:p.name+' ENTERED THE ARENA'});if(room.status==='lobby'&&!lobbyAware)send(ws,{type:'feed',text:'WAITING FOR THE HOST TO START THE MATCH'});snapshot(room)}
const publicWall=b=>({id:b.id,x:b.x,y:b.y,w:b.w,h:b.h,hp:b.hp});
// Wall updates are sent directly, never skipped, so every player keeps the same walls.
function flushWalls(room){if(!room.changed.size)return;const set=[],gone=[];for(const id of room.changed){const b=room.builds.get(id);if(b)set.push(publicWall(b));else gone.push(id)}room.changed.clear();for(const p of room.players.values())send(p.ws,{type:'builds',set,gone})}
function removeWall(room,id){room.builds.delete(id);room.changed.add(id)}
function damageWall(room,wall){wall.hp-=SHOT_DAMAGE;if(wall.hp<=0)removeWall(room,wall.id);else room.changed.add(wall.id)}
function build(ws,data){const p=ws.player,room=p&&rooms.get(ws.room),at=now();if(!room||!room.building||room.status!=='playing'||!p.alive||at<p.buildAt||!Number.isFinite(data.angle))return;p.buildAt=at+150;
 const spot=buildSpot(p.x,p.y,data.angle),walls=[...room.builds.values()];
 if(p.mats<WALL_COST||!canPlace(room.map.world,room.map.obstacles,spot,walls,[...room.players.values()].filter(o=>o.alive)))return;
 const own=walls.filter(b=>b.owner===p.id);if(own.length>=PLAYER_WALLS)removeWall(room,own[0].id);else if(walls.length>=ROOM_WALLS)removeWall(room,walls[0].id);
 p.mats-=WALL_COST;room.builds.set(spot.id,{...spot,hp:100,owner:p.id});room.changed.add(spot.id)}
function startMatch(room){room.status='playing';room.bullets=[];room.builds.clear();room.changed.clear();for(const p of room.players.values())send(p.ws,{type:'builds',all:[]});for(const p of room.players.values()){const s=spawn(room);Object.assign(p,{x:s.x,y:s.y,hp:100,k:0,d:0,alive:true,inv:now()+1400,respawn:0,shotAt:0,dashAt:0,dashUntil:0,dx:0,dy:0,fire:false,dash:false,ready:false,mats:MATS_START,buildAt:0})}broadcast(room,{type:'feed',text:'MATCH STARTED'});snapshot(room)}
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
 const building=data.build===true;
 const room={code,salt,hash,status,building,map:building?BIG:CLASSIC,builds:new Map(),changed:new Set(),legacy:false,hostName:name,hostId:null,players:new Map(),bullets:[],born:now()};rooms.set(code,room);enter(ws,room,name,data.lobby===true);
}
function joinRoom(ws,data){
 if(ws.player)return send(ws,{type:'error',message:'Leave your current match first.'});
 const code=codeOf(data.room),password=textOf(data.password),name=nameOf(data.name);
 let room=rooms.get(code);
 // 2.0.0 and newer clients use password rooms; only the 2D releases create legacy ones.
 const legacyRequest=!['2.0.0',VERSION].includes(data.clientVersion)&&data.password===undefined;
 if(!room&&legacyRequest&&code){
   if(rooms.size>=MAX_ROOMS)return send(ws,{type:'error',message:'Room limit reached.'});
   room={code,status:'playing',building:false,map:CLASSIC,builds:new Map(),changed:new Set(),legacy:true,hostName:name,hostId:null,players:new Map(),bullets:[],born:now()};rooms.set(code,room);
 }
 if(!room)return send(ws,{type:'error',message:'Room not found. Open the room list to choose one.'});
 if(room.players.size>=MAX_PLAYERS)return send(ws,{type:'error',message:'Room full. Choose another room.'});
 if(!room.legacy){
  if(password.length>72)return send(ws,{type:'error',message:'Incorrect room password.'});
  if(ws.badPasswords>=8)return send(ws,{type:'error',message:'Too many incorrect attempts. Reconnect later.'});
  const attempt=scryptSync(password,room.salt,32);
  if(!timingSafeEqual(room.hash,attempt)){ws.badPasswords++;return send(ws,{type:'error',message:'Incorrect room password.'})}
 }
 if(room.building&&data.build!==true)return send(ws,{type:'error',message:'This room has building. Reload or download the latest game to join.'});
 enter(ws,room,name,data.lobby===true);
}
function input(ws,data){const p=ws.player;if(!p||!p.alive||rooms.get(ws.room)?.status==='lobby'||!ws.bucket.consume())return;let{dx,dy,angle:a}=data;if(!Number.isFinite(dx)||!Number.isFinite(dy)||!Number.isFinite(a))return;dx=clamp(dx,-1,1);dy=clamp(dy,-1,1);const length=Math.hypot(dx,dy);if(length>1){dx/=length;dy/=length}p.dx=dx;p.dy=dy;p.angle=((a%(2*Math.PI))+2*Math.PI)%(2*Math.PI);p.fire=data.fire===true;p.dash=p.dash||data.dash===true;p.inputAt=now()}
// Bullets move in short steps so they can't skip through a thin wall. Returns true when the bullet is used up.
function flyBullet(room,b,distance,at){const steps=Math.ceil(distance/6),sx=b.vx/SHOT_SPEED*distance/steps,sy=b.vy/SHOT_SPEED*distance/steps;
 for(let n=0;n<steps;n++){b.x+=sx;b.y+=sy;const wall=wallAt(room,b.x,b.y,4);if(wall){damageWall(room,wall);return true}if(blocked(room,b.x,b.y,4))return true;
  let victim;for(const p of room.players.values()){if(p.id!==b.owner&&p.alive&&at>p.inv&&Math.hypot(p.x-b.x,p.y-b.y)<RADIUS+5){victim=p;break}}
  if(victim){victim.hp=Math.max(0,victim.hp-SHOT_DAMAGE);if(victim.hp===0){victim.alive=false;victim.respawn=at+1800;victim.d++;const killer=room.players.get(b.owner);if(killer){killer.k++;killer.mats=Math.min(MATS_MAX,killer.mats+30)}broadcast(room,{type:'feed',text:(killer?killer.name:'UNKNOWN')+' ELIMINATED '+victim.name})}return true}}
 return false}
function tickRoom(room,dt,at){
 for(const p of room.players.values()){
  if(!p.alive){if(at>=p.respawn){const s=spawn(room);p.x=s.x;p.y=s.y;p.hp=100;p.alive=true;p.inv=at+1300;p.fire=false;p.dash=false}continue}
  p.mats=Math.min(MATS_MAX,p.mats+MATS_REGEN*dt);
  // A hidden tab or locked phone stops sending: don't keep applying its last input.
  if(at-p.inputAt>INPUT_TIMEOUT){p.dx=0;p.dy=0;p.fire=false;p.dash=false}
  if(p.dash&&at>=p.dashAt&&Math.hypot(p.dx,p.dy)>.1){p.dashAt=at+3000;p.dashUntil=at+135}p.dash=false;
  const speed=at<p.dashUntil?760:SPEED,steps=Math.ceil(speed*dt/8),dx=p.dx*speed*dt/steps,dy=p.dy*speed*dt/steps;
  for(let n=0;n<steps;n++){if(!blocked(room,p.x+dx,p.y))p.x+=dx;if(!blocked(room,p.x,p.y+dy))p.y+=dy}
  if(p.fire&&at>=p.shotAt){p.shotAt=at+165;const b={x:p.x,y:p.y,vx:Math.cos(p.angle)*SHOT_SPEED,vy:Math.sin(p.angle)*SHOT_SPEED,owner:p.id,ttl:.95};if(!flyBullet(room,b,29,at))room.bullets.push(b)}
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
 if(target==='/play'||target==='/game.html')return reply(res,200,gameHtml(req),'text/html; charset=utf-8');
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
let ticks=0,prev=now();const ticker=setInterval(()=>{const t=now(),dt=clamp((t-prev)/1000,.001,.06);prev=t;ticks++;for(const r of rooms.values()){if(r.status!=='lobby'){tickRoom(r,dt,t);flushWalls(r)}if(ticks%2===0)snapshot(r)}if(ticks>1e9)ticks=0},1000/30);
const heartbeat=setInterval(()=>{for(const ws of wss.clients){if(!ws.isAlive||(!ws.player&&now()-ws.joinedAt>60000)){ws.terminate();continue}ws.isAlive=false;ws.ping()}},30000);
function graceful(){clearInterval(ticker);clearInterval(heartbeat);for(const ws of wss.clients)ws.close(1001,'Server restarting');server.close(()=>process.exit(0));setTimeout(()=>process.exit(0),2000).unref()}
process.on('SIGTERM',graceful);process.on('SIGINT',graceful);
server.listen(PORT,'0.0.0.0',()=>console.log(`RIDGELINE ARENA v${VERSION} listening on ${PORT}`));
