'use strict';
// RIDGELINE ARENA 2.0 — 3D clients + backward compatible 2D legacy rooms.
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
const rooms=new Map(), since=Date.now();
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const now=()=>Date.now();
function send(ws,data){if(ws.readyState===WebSocket.OPEN)try{ws.send(JSON.stringify(data))}catch{}}
// Client values are untrusted: converting a crafted object with String() or Number() throws.
function textOf(v){return typeof v==='string'?v:''}
function nameOf(v){return textOf(v).replace(/[\x00-\x1f<>]/g,'').trim().slice(0,16)||'RANGER'}
function codeOf(v){return textOf(v).trim().toUpperCase().replace(/[^A-Z0-9_-]/g,'').slice(0,16)}
function rectHit(x,y,r,o){let px=clamp(x,o.x,o.x+o.w),py=clamp(y,o.y,o.y+o.h);return(x-px)**2+(y-py)**2<r*r}
function blocked(x,y,r=RADIUS){return x<r||y<r||x>WORLD.w-r||y>WORLD.h-r||OBSTACLES.some(o=>rectHit(x,y,r,o))}
function spawn(room){for(let i=0;i<60;i++){const s=SPAWNS[Math.floor(Math.random()*SPAWNS.length)];let x=clamp(s[0]+(Math.random()-.5)*130,RADIUS,WORLD.w-RADIUS),y=clamp(s[1]+(Math.random()-.5)*130,RADIUS,WORLD.h-RADIUS);if(!blocked(x,y)&&![...room.players.values()].some(p=>p.alive&&Math.hypot(p.x-x,p.y-y)<90))return{x,y}}return{x:110,y:130}}
function playerFor(room,ws,name){const s=spawn(room);return{id:randomUUID().slice(0,12),name,x:s.x,y:s.y,angle:0,hp:100,k:0,d:0,alive:true,inv:now()+1400,respawn:0,shotAt:0,dashAt:0,dashUntil:0,dx:0,dy:0,fire:false,dash:false,inputAt:0,ready:false,lobbyAware:false,ws}}
function publicPlayer(p){return{id:p.id,name:p.name,x:Math.round(p.x),y:Math.round(p.y),angle:p.angle,hp:p.hp,k:p.k,d:p.d,alive:p.alive,inv:p.inv,ready:p.ready}}
function publicRoom(room){return{code:room.code,host:room.hostName,players:room.players.size,maxPlayers:MAX_PLAYERS,locked:!room.legacy,legacy:room.legacy,status:room.status,createdAt:room.born}}
function roomList(){return[...rooms.values()].filter(r=>!r.legacy).map(publicRoom).sort((a,b)=>b.players-a.players||a.code.localeCompare(b.code))}
function broadcast(room,data){const payload=JSON.stringify(data);for(const p of room.players.values())if(p.ws.readyState===WebSocket.OPEN&&p.ws.bufferedAmount<65536)try{p.ws.send(payload)}catch{}}
function snapshot(room){broadcast(room,{type:'snapshot',status:room.status,hostId:room.hostId,elapsed:(now()-room.born)/1000,players:[...room.players.values()].map(publicPlayer),bullets:room.bullets.map(b=>({x:Math.round(b.x),y:Math.round(b.y),owner:b.owner}))})}
function leave(ws){if(!ws.player)return;const room=rooms.get(ws.room),p=ws.player;ws.player=null;ws.room=null;if(!room)return;room.players.delete(p.id);if(room.players.size===0){rooms.delete(room.code)}else{let abandoned=false;if(room.hostId===p.id){const others=[...room.players.values()],next=others.find(o=>o.lobbyAware)||others[0];room.hostId=next.id;room.hostName=next.name;abandoned=room.status==='lobby'&&!next.lobbyAware}broadcast(room,{type:'feed',text:p.name+' LEFT THE ARENA'});
 // Older clients have no Start button, so don't leave them waiting forever.
 if(abandoned)startMatch(room);else snapshot(room)}}
function enter(ws,room,name,lobbyAware){const p=playerFor(room,ws,name);p.lobbyAware=lobbyAware;ws.room=room.code;ws.player=p;room.players.set(p.id,p);if(!room.hostId){room.hostId=p.id;room.hostName=name}send(ws,{type:'welcome',id:p.id,room:room.code,world:WORLD,obstacles:OBSTACLES,version:'2.0.0',legacy:room.legacy,status:room.status,isHost:p.id===room.hostId});broadcast(room,{type:'feed',text:p.name+' ENTERED THE ARENA'});if(room.status==='lobby'&&!lobbyAware)send(ws,{type:'feed',text:'WAITING FOR THE HOST TO START THE MATCH'});snapshot(room)}
function startMatch(room){room.status='playing';room.bullets=[];for(const p of room.players.values()){const s=spawn(room);Object.assign(p,{x:s.x,y:s.y,hp:100,k:0,d:0,alive:true,inv:now()+1400,respawn:0,shotAt:0,dashAt:0,dashUntil:0,dx:0,dy:0,fire:false,dash:false,ready:false})}broadcast(room,{type:'feed',text:'MATCH STARTED'});snapshot(room)}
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
 const room={code,salt,hash,status,legacy:false,hostName:name,hostId:null,players:new Map(),bullets:[],born:now()};rooms.set(code,room);enter(ws,room,name,data.lobby===true);
}
function joinRoom(ws,data){
 if(ws.player)return send(ws,{type:'error',message:'Leave your current match first.'});
 const code=codeOf(data.room),password=textOf(data.password),name=nameOf(data.name);
 let room=rooms.get(code);
 const legacyRequest=data.clientVersion!=='2.0.0'&&data.password===undefined;
 if(!room&&legacyRequest&&code){
   if(rooms.size>=MAX_ROOMS)return send(ws,{type:'error',message:'Room limit reached.'});
   room={code,status:'playing',legacy:true,hostName:name,hostId:null,players:new Map(),bullets:[],born:now()};rooms.set(code,room);
 }
 if(!room)return send(ws,{type:'error',message:'Room not found. Open the room list to choose one.'});
 if(room.players.size>=MAX_PLAYERS)return send(ws,{type:'error',message:'Room full. Choose another room.'});
 if(!room.legacy){
  if(password.length>72)return send(ws,{type:'error',message:'Incorrect room password.'});
  if(ws.badPasswords>=8)return send(ws,{type:'error',message:'Too many incorrect attempts. Reconnect later.'});
  const attempt=scryptSync(password,room.salt,32);
  if(!timingSafeEqual(room.hash,attempt)){ws.badPasswords++;return send(ws,{type:'error',message:'Incorrect room password.'})}
 }
 enter(ws,room,name,data.lobby===true);
}
function input(ws,data){const p=ws.player;if(!p||!p.alive||rooms.get(ws.room)?.status==='lobby'||!ws.bucket.consume())return;let{dx,dy,angle:a}=data;if(!Number.isFinite(dx)||!Number.isFinite(dy)||!Number.isFinite(a))return;dx=clamp(dx,-1,1);dy=clamp(dy,-1,1);const length=Math.hypot(dx,dy);if(length>1){dx/=length;dy/=length}p.dx=dx;p.dy=dy;p.angle=((a%(2*Math.PI))+2*Math.PI)%(2*Math.PI);p.fire=data.fire===true;p.dash=p.dash||data.dash===true;p.inputAt=now()}
function tickRoom(room,dt,at){
 for(const p of room.players.values()){
  if(!p.alive){if(at>=p.respawn){const s=spawn(room);p.x=s.x;p.y=s.y;p.hp=100;p.alive=true;p.inv=at+1300;p.fire=false;p.dash=false}continue}
  // A hidden tab or locked phone stops sending: don't keep applying its last input.
  if(at-p.inputAt>INPUT_TIMEOUT){p.dx=0;p.dy=0;p.fire=false;p.dash=false}
  if(p.dash&&at>=p.dashAt&&Math.hypot(p.dx,p.dy)>.1){p.dashAt=at+3000;p.dashUntil=at+135}p.dash=false;
  const speed=at<p.dashUntil?760:SPEED;const dx=p.dx*speed*dt,dy=p.dy*speed*dt;
  if(!blocked(p.x+dx,p.y))p.x+=dx;if(!blocked(p.x,p.y+dy))p.y+=dy;
  if(p.fire&&at>=p.shotAt){p.shotAt=at+165;room.bullets.push({x:p.x+Math.cos(p.angle)*29,y:p.y+Math.sin(p.angle)*29,vx:Math.cos(p.angle)*SHOT_SPEED,vy:Math.sin(p.angle)*SHOT_SPEED,owner:p.id,ttl:.95})}
 }
 for(let i=room.bullets.length-1;i>=0;i--){const b=room.bullets[i];b.x+=b.vx*dt;b.y+=b.vy*dt;b.ttl-=dt;if(b.ttl<=0||blocked(b.x,b.y,4)){room.bullets.splice(i,1);continue}let victim;for(const p of room.players.values()){if(p.id!==b.owner&&p.alive&&at>p.inv&&Math.hypot(p.x-b.x,p.y-b.y)<RADIUS+5){victim=p;break}}if(victim){victim.hp=Math.max(0,victim.hp-27);room.bullets.splice(i,1);if(victim.hp===0){victim.alive=false;victim.respawn=at+1800;victim.d++;const killer=room.players.get(b.owner);if(killer)killer.k++;broadcast(room,{type:'feed',text:(killer?killer.name:'UNKNOWN')+' ELIMINATED '+victim.name})}}}
 if(room.bullets.length>550)room.bullets.splice(0,room.bullets.length-550)
}
const publicDir=path.join(__dirname,'public');
const html=filename=>fs.readFileSync(path.join(publicDir,filename),'utf8');
function origin(req){if(process.env.PUBLIC_URL){try{const u=new URL(process.env.PUBLIC_URL);if(['https:','http:'].includes(u.protocol))return u.origin}catch{}}const host=String(req.headers.host||'');if(!/^[A-Za-z0-9.-]+(?::\d{1,5})?$/.test(host))return '';const secure=req.headers['x-forwarded-proto']==='https'||host.endsWith('.onrender.com');return(secure?'https':'http')+'://'+host}
function gameHtml(req){return html('game.html').replace(/__RIDGELINE_SERVER_URL__/g,origin(req).replace(/[<>&'"\\]/g,''))}
function archivedHtml(req,v){
 const address=origin(req).replace(/[<>&'"\\]/g,'');
 if(v==='1.1.0')return html('versions/v1.1.0.html').replace(/__RIDGELINE_SERVER_URL__/g,address);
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
  const data=target==='/api/rooms'?{ok:true,rooms:roomList(),version:'2.0.0'}:{ok:true,version:'2.0.0',onlinePlayers:[...rooms.values()].reduce((n,r)=>n+r.players.size,0),roomCount:rooms.size,publicRoomCount:roomList().length,maxPlayersPerRoom:MAX_PLAYERS,uptimeSeconds:Math.round((now()-since)/1000)};
  if(target==='/health'){data.players=data.onlinePlayers;data.rooms=data.roomCount}return reply(res,200,JSON.stringify(data),jsonType)
 }
 if(target==='/'||target==='/index.html')return reply(res,200,html('index.html'),'text/html; charset=utf-8');
 if(target==='/play'||target==='/game.html')return reply(res,200,gameHtml(req),'text/html; charset=utf-8');
 if(target==='/download')return reply(res,200,gameHtml(req),'text/html; charset=utf-8',{'Content-Disposition':'attachment; filename="ridgeline-arena-v2.0.0.html"'});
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
   else if(data.type==='ready')ready(ws,data);
   else if(data.type==='start')start(ws);
   else if(data.type==='ping')send(ws,{type:'pong'});
  }catch(e){console.error('Message handling failed:',e.message)}
 });
 ws.on('close',()=>leave(ws));ws.on('error',()=>leave(ws));
});
let ticks=0,prev=now();const ticker=setInterval(()=>{const t=now(),dt=clamp((t-prev)/1000,.001,.06);prev=t;ticks++;for(const r of rooms.values()){if(r.status!=='lobby')tickRoom(r,dt,t);if(ticks%2===0)snapshot(r)}if(ticks>1e9)ticks=0},1000/30);
const heartbeat=setInterval(()=>{for(const ws of wss.clients){if(!ws.isAlive||(!ws.player&&now()-ws.joinedAt>60000)){ws.terminate();continue}ws.isAlive=false;ws.ping()}},30000);
function graceful(){clearInterval(ticker);clearInterval(heartbeat);for(const ws of wss.clients)ws.close(1001,'Server restarting');server.close(()=>process.exit(0));setTimeout(()=>process.exit(0),2000).unref()}
process.on('SIGTERM',graceful);process.on('SIGINT',graceful);
server.listen(PORT,'0.0.0.0',()=>console.log(`RIDGELINE ARENA v2.0.0 listening on ${PORT}`));
