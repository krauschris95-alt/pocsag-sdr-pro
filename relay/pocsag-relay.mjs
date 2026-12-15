// Independent HTTPS-behind-Caddy POCSAG broker. No IQ and no database or disk spool.
// Listen ONLY on loopback; clients and hosts use the owner's TLS reverse proxy.
import http from 'node:http';
import {createHash, randomBytes, timingSafeEqual} from 'node:crypto';
import {fileURLToPath} from 'node:url';
import {resolve} from 'node:path';

const HEX=/^[0-9a-f]{64}$/;
const NAME=/^[A-Za-z0-9][A-Za-z0-9_-]{2,63}$/;
const CURSOR=/^[0-9]{1,19}$/;
const LIMIT=4*1024*1024+8192;
const digest=value=>createHash('sha256').update(value,'utf8').digest('hex');
const equal=(a,b)=>HEX.test(a)&&HEX.test(b)&&timingSafeEqual(Buffer.from(a,'hex'),Buffer.from(b,'hex'));
function json(res,status,body){
 if(res.destroyed||res.writableEnded)return;
 const data=Buffer.from(JSON.stringify(body));
 res.writeHead(status,{'Content-Type':'application/json; charset=utf-8','Content-Length':data.length,'Cache-Control':'no-store','X-Content-Type-Options':'nosniff'});
 res.end(data);
}
async function readJson(req){
 const chunks=[];let n=0;
 for await(const chunk of req){n+=chunk.length;if(n>LIMIT)throw new Error('size');chunks.push(chunk);}
 return JSON.parse(Buffer.concat(chunks).toString('utf8'));
}
export function createRelay({leaseMs=25000,jobMs=12000}={}){
 const rooms=new Map(), failures=new Map(), epochs=new Map();let totalJobs=0;
 function finish(room,job,status,body){
  if(!room.jobs.delete(job.id))return;
  totalJobs--;clearTimeout(job.timer);json(job.res,status,body);
 }
 function closeRoom(id,status=503){
  const room=rooms.get(id);if(!room)return;
  for(const job of room.jobs.values())finish(room,job,status,{error:'source indisponible'});
  rooms.delete(id);
 }
 function expire(){
  const now=Date.now();
  for(const [id,room] of rooms)if(now-room.last>leaseMs)closeRoom(id);
  for(const [key,a] of failures)if(now-a.start>60000)failures.delete(key);
  for(const [id,e] of epochs)if(!rooms.has(id)&&now-e.last>120000)epochs.delete(id);
 }
 function failure(key){
  let a=failures.get(key);if(!a||Date.now()-a.start>60000){if(failures.size>=8192&&!failures.has(key))return false;a={start:Date.now(),count:0};failures.set(key,a);}
  return ++a.count<=8;
 }
 function authorized(req,res,id,room,token){
  if(equal(digest(token),room.readHash))return true;
  const ip=String(req.headers['x-forwarded-for']||req.socket.remoteAddress||'').split(',').at(-1).trim().slice(0,64);
  const a=failure(id+':'+ip), b=failure(id+':all');
  json(res,a&&b?403:429,{error:'nom ou code incorrect'});return false;
 }
 const server=http.createServer({requestTimeout:18000,headersTimeout:8000,maxHeaderSize:8192},async(req,res)=>{
  try{
   expire();const url=new URL(req.url,'http://127.0.0.1');
   if(url.pathname==='/pocsag/v2/capabilities'&&req.method==='GET')return json(res,200,{protocol:2,passwordLogin:true,ephemeralBroker:true});
   if(url.pathname==='/pocsag/v2/lookup'&&req.method==='GET'){
    const name=url.searchParams.get('name')||'';
    if(!NAME.test(name)||[...url.searchParams].length!==1)return json(res,400,{});
    const match=[...rooms].find(([,r])=>r.name.toLowerCase()===name.toLowerCase());
    return match?json(res,200,{id:match[0]}):json(res,404,{error:'source indisponible'});
   }
   const match=/^\/pocsag\/v2\/([0-9a-f]{64})\/(host|stop|status|messages)$/.exec(url.pathname);
   const token=String(req.headers.authorization||'').replace(/^Bearer /,'');
   if(!match||!HEX.test(token))return json(res,403,{});
   const [,id,route]=match;
   if(route==='host'||route==='stop'){
    if(req.method!=='POST'||!equal(digest(token),id)||url.search)return json(res,403,{});
    if(route==='stop'){const msg=await readJson(req);const room=rooms.get(id),epoch=epochs.get(id);if(epoch&&msg?.generation!==epoch.generation)return json(res,409,{});if(epoch){epoch.revoked=true;epoch.last=Date.now();}closeRoom(id,403);return json(res,200,{});}
    const msg=await readJson(req);
    // Expire and re-check names *after* reading the body, which yields to other registrations.
    expire();
    const name=msg?.name, readHash=msg?.readHash, generation=msg?.generation, startedAt=msg?.startedAt;
    if(typeof name!=='string'||!NAME.test(name)||typeof readHash!=='string'||!HEX.test(readHash)||typeof generation!=='string'||!HEX.test(generation)||!Number.isSafeInteger(startedAt)||startedAt<=0)return json(res,400,{});
    const epoch=epochs.get(id);
    if(epoch&&(startedAt<epoch.startedAt||(startedAt===epoch.startedAt&&(generation!==epoch.generation||epoch.revoked))))return json(res,409,{error:'session ancienne ou révoquée'});
    if([...rooms].some(([other,r])=>other!==id&&r.name.toLowerCase()===name.toLowerCase()))return json(res,409,{error:'nom déjà utilisé'});
    let room=rooms.get(id);
    if(!room&&(rooms.size>=128||(!epochs.has(id)&&epochs.size>=512)))return json(res,503,{error:'capacité'});
    epochs.set(id,{startedAt,generation,revoked:false,last:Date.now()});
    if(room&&(room.readHash!==readHash||room.generation!==generation||room.name.toLowerCase()!==name.toLowerCase())){closeRoom(id,403);room=null;}
    if(!room){room={name,readHash,generation,devices:new Map(),revoked:new Set(),jobs:new Map(),last:Date.now()};rooms.set(id,room);}
    room.last=Date.now();
    for(const [key,device] of room.devices)if(Date.now()-device.last>45000)room.devices.delete(key);
    if(Array.isArray(msg.disconnect)){
     for(const key of msg.disconnect.slice(0,32)){
      if(!room.devices.has(key))continue;
      if(room.revoked.size>=512){closeRoom(id,403);return json(res,409,{error:'renouveler la session'});}
      room.revoked.add(key);room.devices.delete(key);
      for(const pending of room.jobs.values())if(pending.device===key)finish(room,pending,403,{error:'déconnecté'});
     }
    }
    const devices=Array.from(room.devices,([id,d])=>({id,platform:d.platform}));
    const answer=msg.answer;
    if(answer&&typeof answer.id==='string'&&typeof answer.body==='object'&&answer.body!==null&&[200,400,403,413,503].includes(answer.status)){
     const job=room.jobs.get(answer.id);
     // A job is answered only once by the authenticated owner, after being assigned.
     if(job&&job.sent){
      if(answer.status===200&&(answer.body.schema!==1||!Array.isArray(answer.body.messages)||answer.body.messages.length>50))finish(room,job,503,{error:'page invalide'});
      else if(Buffer.byteLength(JSON.stringify(answer.body))>4*1024*1024)finish(room,job,413,{error:'page trop volumineuse'});
      else finish(room,job,answer.status,answer.body);
     }
    }
    const job=[...room.jobs.values()].find(x=>!x.sent);
    if(job){job.sent=true;return json(res,200,{devices,job:{id:job.id,after:job.after,before:job.before}});}
    return json(res,200,{devices,job:null});
   }
   if(req.method!=='GET')return json(res,405,{});
   const room=rooms.get(id);if(!room)return json(res,503,{error:'source indisponible'});
   if(!authorized(req,res,id,room,token))return;
   if(route==='status')return json(res,200,{name:room.name,protocol:2,generation:room.generation});
   const entries=[...url.searchParams];
   if(entries.length>1||entries.some(([k,v])=>!['after','before'].includes(k)||!CURSOR.test(v)||(k==='before'&&BigInt(v)===0n)||BigInt(v)>9223372036854775807n))return json(res,400,{});
   if(room.jobs.size>=16||totalJobs>=256)return json(res,429,{error:'trop de consultations'});
   const session=req.headers['x-pocsag-session'];
   if(typeof session!=='string'||!HEX.test(session))return json(res,400,{error:'session requise'});
   const device=digest(session);
   if(room.revoked.has(device))return json(res,403,{error:'déconnecté'});
   if(!room.devices.has(device)&&room.devices.size>=32)return json(res,429,{});
   const platform=req.headers['x-pocsag-platform']==='Android'?'Android':'Windows';
   room.devices.set(device,{platform,last:Date.now()});
   const job={device,id:randomBytes(16).toString('hex'),res,after:url.searchParams.get('after')||'',before:url.searchParams.get('before')||'',sent:false,timer:null};
   room.jobs.set(job.id,job);totalJobs++;
   job.timer=setTimeout(()=>finish(room,job,503,{error:'délai source'}),jobMs);
   res.on('close',()=>{if(room.jobs.delete(job.id)){totalJobs--;clearTimeout(job.timer);}});
  }catch{json(res,400,{error:'requête invalide'});}
 });
 const expiry=setInterval(expire,1000);expiry.unref();
 server.on('close',()=>{clearInterval(expiry);for(const id of [...rooms.keys()])closeRoom(id);});
 return server;
}
if(process.argv[1]&&resolve(process.argv[1])===fileURLToPath(import.meta.url)){
 const port=Number(process.env.POCSAG_PORT||18446);
 createRelay().listen(port,'127.0.0.1',()=>console.log('Relais POCSAG local prêt — aucun journal de contenu'));
}
