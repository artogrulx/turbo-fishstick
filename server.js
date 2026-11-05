'use strict';
// RIDGELINE ARENA v1.1.0 — single-instance, server-authoritative arena.
// Only dependency: ws. No analytics, cookies, accounts, or databases.
const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');
const { randomUUID } = require('node:crypto');
const { WebSocketServer, WebSocket } = require('ws');

const PORT = Number(process.env.PORT) || 10000;
const WORLD = { w: 1800, h: 1100 };
const OBSTACLES = [
  {x:345,y:215,w:160,h:115}, {x:775,y:155,w:230,h:65},
  {x:1220,y:240,w:150,h:125}, {x:260,y:690,w:215,h:75},
  {x:815,y:480,w:150,h:130}, {x:1360,y:695,w:190,h:70},
  {x:700,y:870,w:180,h:65}, {x:1070,y:785,w:150,h:80}
];
const SPAWNS = [[110,130],[1690,980],[1650,130],[125,955],[910,345],[895,1020],[200,500],[1630,550],[580,560],[1110,570]];
const MAX_PLAYERS = 12, MAX_ROOMS = 50, RADIUS = 19, SPEED = 265, SHOT_SPEED = 760;
const rooms = new Map(), since = Date.now();
const clamp = (v,a,b) => Math.max(a,Math.min(b,v));
const now = () => Date.now();
const toJSON = (ws, obj) => { if (ws.readyState === WebSocket.OPEN) try {ws.send(JSON.stringify(obj))} catch {} };
const rectHit = (x,y,r,o) => { const px=clamp(x,o.x,o.x+o.w),py=clamp(y,o.y,o.y+o.h); return (x-px)**2+(y-py)**2 < r*r };
function blocked(x,y,r=RADIUS) { return x<r||y<r||x>WORLD.w-r||y>WORLD.h-r||OBSTACLES.some(o=>rectHit(x,y,r,o)); }
function spawn(room) {
  for(let i=0;i<50;i++) {
    const s=SPAWNS[Math.floor(Math.random()*SPAWNS.length)];
    const x=clamp(s[0]+(Math.random()-.5)*130,RADIUS,WORLD.w-RADIUS);
    const y=clamp(s[1]+(Math.random()-.5)*130,RADIUS,WORLD.h-RADIUS);
    if(!blocked(x,y) && !Array.from(room.players.values()).some(p=>p.alive&&Math.hypot(p.x-x,p.y-y)<90)) return {x,y};
  }
  return {x:110,y:130};
}
function startPlayer(room,ws,name) {
  const {x,y}=spawn(room);
  return {id:randomUUID().slice(0,12),name,x,y,angle:0,hp:100,k:0,d:0,alive:true,inv:now()+1400,
    respawn:0,shotAt:0,dashAt:0,dashUntil:0,dx:0,dy:0,fire:false,dash:false,ws};
}
function getRoom(code) {
  if(!rooms.has(code))rooms.set(code,{code,players:new Map(),bullets:[],born:now(),lastTick:now()});
  return rooms.get(code);
}
function publicPlayer(p) {return {id:p.id,name:p.name,x:Math.round(p.x),y:Math.round(p.y),angle:p.angle,hp:p.hp,k:p.k,d:p.d,alive:p.alive,inv:p.inv};}
function broadcast(room,payload) {
  const msg=JSON.stringify(payload);
  for(const p of room.players.values()) if(p.ws.readyState===WebSocket.OPEN && p.ws.bufferedAmount<64_000) try {p.ws.send(msg)} catch {}
}
function snapshot(room) {
  broadcast(room,{type:'snapshot',elapsed:(now()-room.born)/1000,players:Array.from(room.players.values(),publicPlayer),
    bullets:room.bullets.map(b=>({x:Math.round(b.x),y:Math.round(b.y),owner:b.owner}))});
}
function removePlayer(ws) {
  const p=ws.player;
  if(!p)return;
  const room=rooms.get(ws.room);
  if(room){room.players.delete(p.id);if(room.players.size===0)rooms.delete(room.code);else broadcast(room,{type:'feed',text:p.name+' LEFT THE ARENA'});}
  ws.player=null;ws.room=null;
}
function sanitizeName(v){const s=String(v??'').replace(/[\u0000-\u001f<>]/g,'').trim().slice(0,16);return s||'RANGER'}
function sanitizeRoom(v){return String(v??'ARENA').toUpperCase().replace(/[^A-Z0-9_-]/g,'').slice(0,16)||'ARENA'}
function join(ws,data) {
  if(ws.player) return;
  const code=sanitizeRoom(data.room), name=sanitizeName(data.name);
  if(!rooms.has(code)&&rooms.size>=MAX_ROOMS){toJSON(ws,{type:'error',message:'Server has reached its room limit.'});ws.close(1008);return}
  const room=getRoom(code);
  if(room.players.size>=MAX_PLAYERS){toJSON(ws,{type:'error',message:'Room is full (12 players). Choose another code.'});ws.close(1008);return}
  const player=startPlayer(room,ws,name);ws.player=player;ws.room=code;room.players.set(player.id,player);
  toJSON(ws,{type:'welcome',id:player.id,room:code,world:WORLD,obstacles:OBSTACLES,version:'1.1.0'});
  broadcast(room,{type:'feed',text:player.name+' ENTERED THE ARENA'});
  snapshot(room);
}
function input(ws,data){
  const p=ws.player;if(!p||!p.alive)return;
  if(!ws.bucket.consume())return;
  let dx=Number(data.dx),dy=Number(data.dy),a=Number(data.angle);
  if(!Number.isFinite(dx)||!Number.isFinite(dy)||!Number.isFinite(a))return;
  dx=clamp(dx,-1,1);dy=clamp(dy,-1,1);const l=Math.hypot(dx,dy);
  if(l>1){dx/=l;dy/=l}
  p.dx=dx;p.dy=dy;p.angle=((a%(2*Math.PI))+2*Math.PI)%(2*Math.PI);
  p.fire=data.fire===true;p.dash=data.dash===true;
}
function move(p,dt,speed){const dx=p.dx*speed*dt,dy=p.dy*speed*dt;if(!blocked(p.x+dx,p.y))p.x+=dx;if(!blocked(p.x,p.y+dy))p.y+=dy}
function tickRoom(room,dt,at){
  for(const p of room.players.values()){
    if(!p.alive){if(at>=p.respawn){const spawnpoint=spawn(room);p.x=spawnpoint.x;p.y=spawnpoint.y;p.hp=100;p.alive=true;p.inv=at+1300;p.fire=false;p.dash=false;}continue}
    if(p.dash && at>=p.dashAt && Math.hypot(p.dx,p.dy)>.1){p.dashAt=at+3000;p.dashUntil=at+135}
    p.dash=false;
    move(p,dt,at<p.dashUntil?760:SPEED);
    if(p.fire&&at>=p.shotAt){p.shotAt=at+165;const a=p.angle;room.bullets.push({x:p.x+Math.cos(a)*29,y:p.y+Math.sin(a)*29,vx:Math.cos(a)*SHOT_SPEED,vy:Math.sin(a)*SHOT_SPEED,owner:p.id,ttl:.95});}
  }
  for(let i=room.bullets.length-1;i>=0;i--){
    const b=room.bullets[i];b.x+=b.vx*dt;b.y+=b.vy*dt;b.ttl-=dt;
    if(b.ttl<=0||blocked(b.x,b.y,4)){room.bullets.splice(i,1);continue}
    let victim;
    for(const p of room.players.values())if(p.id!==b.owner&&p.alive&&at>p.inv&&Math.hypot(p.x-b.x,p.y-b.y)<RADIUS+5){victim=p;break}
    if(victim){victim.hp=Math.max(0,victim.hp-27);room.bullets.splice(i,1);
      if(victim.hp===0){victim.alive=false;victim.respawn=at+1800;victim.d++;const killer=room.players.get(b.owner);if(killer)killer.k++;broadcast(room,{type:'feed',text:(killer?killer.name:'UNKNOWN')+' ELIMINATED '+victim.name});}}
  }
  // Prevent runaway bullets from consuming server resources.
  if(room.bullets.length>550)room.bullets.splice(0,room.bullets.length-550);
}
const homePage=path.join(__dirname,'public','index.html');
const gamePage=path.join(__dirname,'public','game.html');
const countPlayers=()=>Array.from(rooms.values()).reduce((n,room)=>n+room.players.size,0);
function serveHtml(res,filename){
 res.writeHead(200,{'Content-Type':'text/html; charset=utf-8'});
 const stream=fs.createReadStream(filename);
 stream.on('error',()=>{if(!res.writableEnded)res.end('File unavailable')});stream.pipe(res);
}
function publicOrigin(req){
 const configured=process.env.PUBLIC_URL;
 if(configured){try{const u=new URL(configured);if(['https:','http:'].includes(u.protocol))return u.origin}catch{}}
 const host=String(req.headers.host||'');
 if(!/^[A-Za-z0-9.-]+(?::\d{1,5})?$/.test(host))return '';
 const secure=req.headers['x-forwarded-proto']==='https'||host.endsWith('.onrender.com');
 return `${secure?'https':'http'}://${host}`;
}
const server=http.createServer((req,res)=>{
 res.setHeader('X-Content-Type-Options','nosniff');
 res.setHeader('Referrer-Policy','no-referrer');
 res.setHeader('Cache-Control','no-store');
 const target=(req.url||'/').split('?')[0];
 if(req.method!=='GET'){res.writeHead(405,{'Content-Type':'text/plain'});res.end('Method not allowed');return}
 if(target==='/health'||target==='/api/stats'){
  res.setHeader('Access-Control-Allow-Origin','*');
  const stats={ok:true,version:'1.1.0',onlinePlayers:countPlayers(),roomCount:rooms.size,maxPlayersPerRoom:MAX_PLAYERS,uptimeSeconds:Math.round((now()-since)/1000)};
  if(target==='/health')stats.rooms=stats.roomCount,stats.players=stats.onlinePlayers;
  res.writeHead(200,{'Content-Type':'application/json; charset=utf-8'});res.end(JSON.stringify(stats));return;
 }
 if(target==='/'||target==='/index.html'){serveHtml(res,homePage);return}
 if(target==='/play'||target==='/game.html'){serveHtml(res,gamePage);return}
 if(target==='/download'){
  const source=fs.readFileSync(gamePage,'utf8');
  const origin=publicOrigin(req);
  const downloadable=source.replace('__RIDGELINE_SERVER_URL__',origin.replace(/[<>&'"\\]/g,''));
  res.writeHead(200,{'Content-Type':'text/html; charset=utf-8','Content-Disposition':'attachment; filename="ridgeline-arena-v1.1.0.html"'});
  res.end(downloadable);return;
 }
 if(target==='/favicon.ico'){res.writeHead(204);res.end();return}
 res.writeHead(404,{'Content-Type':'text/plain; charset=utf-8'});res.end('Not found');
});
const wss=new WebSocketServer({noServer:true,maxPayload:4096,perMessageDeflate:false});
server.on('upgrade',(req,socket,head)=>{
  if((req.url||'').split('?')[0]!=='/ws'){socket.destroy();return}
  wss.handleUpgrade(req,socket,head,ws=>wss.emit('connection',ws,req));
});
wss.on('connection',ws=>{
  ws.isAlive=true;ws.joinedAt=now();
  ws.bucket={tokens:50,at:now(),consume(){const t=now();this.tokens=Math.min(50,this.tokens+(t-this.at)*.035);this.at=t;if(this.tokens<1)return false;this.tokens-=1;return true}};
  ws.on('pong',()=>{ws.isAlive=true});
  ws.on('message',raw=>{
    let data;try{data=JSON.parse(raw.toString('utf8'))}catch{return}
    if(!data||typeof data!=='object'||Array.isArray(data))return;
    if(data.type==='join')join(ws,data);
    else if(data.type==='input')input(ws,data);
    else if(data.type==='ping'&&ws.player)toJSON(ws,{type:'pong'});
  });
  ws.on('close',()=>removePlayer(ws));ws.on('error',()=>removePlayer(ws));
});
let count=0,previous=now();const gameInterval=setInterval(()=>{
  const t=now(),dt=clamp((t-previous)/1000,.001,.06);previous=t;count++;
  for(const room of rooms.values()){tickRoom(room,dt,t);if(count%2===0)snapshot(room)}
  if(count>=1e9)count=0;
},1000/30);
const heartbeat=setInterval(()=>{for(const ws of wss.clients){if(!ws.isAlive || (!ws.player&&now()-ws.joinedAt>15000)){ws.terminate();continue}ws.isAlive=false;ws.ping()}},30000);
function closeGracefully(){clearInterval(gameInterval);clearInterval(heartbeat);for(const ws of wss.clients)ws.close(1001,'Server restarting');server.close(()=>process.exit(0));setTimeout(()=>process.exit(0),2000).unref()}
process.on('SIGTERM',closeGracefully);process.on('SIGINT',closeGracefully);
server.listen(PORT,'0.0.0.0',()=>console.log('RIDGELINE ARENA v1.1.0 listening on port '+PORT));
