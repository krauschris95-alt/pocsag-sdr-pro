// Independent HTTPS-behind-Caddy POCSAG broker. No IQ and no database or disk spool.
// Listen ONLY on loopback; clients and hosts use the owner's TLS reverse proxy.
import http from 'node:http';
import {verify,createPublicKey,createHmac,createHash, randomBytes, timingSafeEqual} from 'node:crypto';
import {fileURLToPath} from 'node:url';
import {resolve} from 'node:path';

import {readFile,stat} from 'node:fs/promises';
import {createReadStream} from 'node:fs';
import {pipeline} from 'node:stream/promises';

const publisher=createPublicKey({format:'jwk',key:{kty:'RSA',e:'AQAB',n:'6nzK_nNXSn7Mwpj0X1S74Nr-dVBdaYRj1DToViVdH7WtrNY3Ui9FwX33oXtD7Q2koy8odkMaim5sKWwBZ8SIjSsrmdBeW43_5GTQnRjTGaQi0bUDf6zSdT4OesSUZb4jjfCMLkIpJ8skpMC35l0X9duEjU42EScD3ZZGvjCEtbnXC6WLwQYCc7bsD5zM4O28PqOX3f1dLuN3LvArc0bm0vG3VjmlFz901e9zRmAhbLduLfFmyyuYWxFNl6SPs3rjdavgoAWZN1Cs-p32oGlLOSQ4eWywtRLkfc0e0wrXb_-KewYtnxHn72Ontx7xcLzgXyABMa_6kbIw3SSMbKq8MqUvR0Eqn2Nd3KlzTxk3_aXAGxIZxr8B8GIwj-zUIgz1o2lWTpJXJr-ob2MRRoaGS0P36uFqnRpGpRQVfCYFAkVIkKuTLl4-YbGpbCnN0FxbqE7mHhdQ7KDFsDym_LNBH-qdrrBEwLVMTD9ShytK0mN8r510ZGRDHuZQ1wxzRby5'}});
export function approved(item,key=publisher){
 const tag=item?.tag_name, name=item?.assets?.[0]?.name;
 const match=/^(mobile-)?v(\d{1,6}\.\d{1,6}\.\d{1,6})$/.exec(tag);
 if(!match||item.assets?.length!==1||typeof item.body!=='string')return false;
 const version=match[2],base='POCSAG-SDR-Pro-'+version+'-windows-x64';
 if(match[1]?name!=='POCSAG-SDR-Mobile-'+version+'.apk':![base+'.zip',base+'-setup.exe'].includes(name))return false;
 const body=item.body.trim(),at=body.lastIndexOf('\n');
 const sig=/^POCSAG1 ([0-9a-f]{64}) ([A-Za-z0-9_-]{512})$/.exec(body.slice(at+1));
 if(at<=0||!sig)return false;
 const payload=['POCSAG1',tag,name,sig[1],body.slice(0,at).trim()].join('\n');
 return verify('sha256',Buffer.from(payload),key,Buffer.from(sig[2],'base64url'))?sig[1]:false;
}
async function updates(req,res,url,dir){
 if(req.method!=='GET'||url.search||!dir)return json(res,404,{});
 try{
  const path=resolve(dir,'catalog.json');
  if((await stat(path)).size>1024*1024)return json(res,503,{});
  const entries=JSON.parse(await readFile(path,'utf8'));
  if(!Array.isArray(entries)||entries.length>100||!entries.every(x=>approved(x)))return json(res,503,{});
  if(url.pathname==='/pocsag/updates/catalog.json')return json(res,200,entries);
  for(const entry of entries){
   const hash=approved(entry),file=entry.assets[0].name;
   if(url.pathname!=='/pocsag/updates/'+hash+'/'+file)continue;
   const source=resolve(dir,hash),info=await stat(source);
   if(!info.isFile())break;
   res.writeHead(200,{'Content-Type':'application/octet-stream','Content-Length':info.size,'X-Content-Type-Options':'nosniff','Cache-Control':'no-store'});
   return await pipeline(createReadStream(source),res);
  }
  json(res,404,{});
 }catch{if(!res.headersSent)json(res,503,{});else res.destroy();}
}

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
async function readJson(req,max=LIMIT){
 const chunks=[];let n=0;
 for await(const chunk of req.iterator({destroyOnReturn:false})){n+=chunk.length;if(n>max)throw new RangeError('size');chunks.push(chunk);}
 return JSON.parse(Buffer.concat(chunks).toString('utf8'));
}
export function createRelay({leaseMs=25000,jobMs=12000,sessionMs=86400000,lockMs=900000,catalogDir=process.env.POCSAG_CATALOG}={}){
 const rooms=new Map(), failures=new Map(), epochs=new Map();let totalJobs=0;
 // Never publish a PIN verifier. The pepper and session index are memory-only.
 const pepper=randomBytes(32),limits=new Map();
 const seal=(id,pin)=>createHmac('sha256',pepper).update(id+':'+pin).digest('hex');
 const validPin=p=>typeof p==='string'&&Array.from(p.slice(0,8)).length>=4&&p.isWellFormed();
 async function login(req,res){
  const msg=await readJson(req);expire();
  if(typeof msg?.name!=='string'||!NAME.test(msg.name)||!validPin(msg.pin))return json(res,400,{});
  const name=msg.name.toLowerCase(),now=Date.now();
  const ip=String(req.headers['x-forwarded-for']||req.socket.remoteAddress).split(',').at(-1).trim().slice(0,64);
  const keys=[['name:'+name,5],['ip:'+ip,15],['global',300]];
  for(const [key,max] of keys)if((limits.get(key)?.count||0)>=max||limits.size>8190)return json(res,429,{});
  const record=[...rooms].find(([,r])=>r.v3&&r.name.toLowerCase()===name);
  if(!record)return json(res,404,{});
  if(!equal(record[1].readHash,seal(record[0],msg.pin))){
   for(const [key] of keys){
    const a=limits.get(key)||{count:0,until:now+lockMs};a.count++;limits.set(key,a);
   }
   return json(res,403,{});
  }
  const [id,room]=record;
  if(room.devices.size>=32)return json(res,429,{});
  const token=randomBytes(32).toString('hex');
  room.devices.set(digest(token),{platform:msg.platform==='Android'?'Android':'Windows',last:now});
  return json(res,200,msg.platform==='Android'?{id,token,headOnly:true}:{id,token});
 }
 function finish(room,job,status,body){
  if(!room.jobs.delete(job.id))return;
  totalJobs--;clearTimeout(job.timer);
  if(job.head && status===200){
   const last=body.messages.at(-1);
   if(!CURSOR.test(String(body.next)) || (last && String(last.id)!==String(body.next)))return json(job.res,503,{error:'curseur invalide'});
   body={schema:1,next:String(body.next),messages:[],more:false,lastFrequency:Number.isSafeInteger(last?.frequency)?last.frequency:0};
  }
  json(job.res,status,body);
 }
 function closeRoom(id,status=503){
  const room=rooms.get(id);if(!room)return;
  for(const job of room.jobs.values())finish(room,job,status,{error:'source indisponible'});
  rooms.delete(id);
 }
 function expire(){
  const now=Date.now();
  for(const [id,room] of rooms)if(now-room.last>leaseMs)closeRoom(id);
  for(const [key,a] of limits)if(a.until<=now)limits.delete(key);
  for(const room of rooms.values())if(room.v3)for(const [key,d] of room.devices)if(now-d.last>sessionMs)room.devices.delete(key);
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
   if(Number(req.headers['content-length'])>LIMIT){
    res.setHeader('Connection','close');return json(res,413,{error:'requête trop volumineuse'});
   }
   expire();const url=new URL(req.url,'http://127.0.0.1');
   if(url.pathname.startsWith('/pocsag/updates/'))return await updates(req,res,url,catalogDir);
   if(url.pathname==='/pocsag/v3/login'&&req.method==='POST'&&!url.search)return await login(req,res);
   if(url.pathname==='/pocsag/v3/capabilities'&&req.method==='GET')return json(res,200,{protocol:3,pin:true,minPasswordCharacters:4});
   const v3=url.pathname.startsWith('/pocsag/v3/');
   if(url.pathname==='/pocsag/v2/capabilities'&&req.method==='GET')return json(res,200,{protocol:2,passwordLogin:true,ephemeralBroker:true});
   if(url.pathname==='/pocsag/v2/lookup'&&req.method==='GET'){
    const name=url.searchParams.get('name')||'';
    if(!NAME.test(name)||[...url.searchParams].length!==1)return json(res,400,{});
    const match=[...rooms].find(([,r])=>!r.v3&&r.name.toLowerCase()===name.toLowerCase());
    return match?json(res,200,{id:match[0]}):json(res,404,{error:'source indisponible'});
   }
   const match=/^\/pocsag\/v[23]\/([0-9a-f]{64})\/(host|stop|status|messages)$/.exec(url.pathname);
   const token=String(req.headers.authorization||'').replace(/^Bearer /,'');
   if(!match||!HEX.test(token))return json(res,403,{});
   const [,id,route]=match;
   if(route==='host'||route==='stop'){
    if(req.method!=='POST'||!equal(digest(token),id)||url.search)return json(res,403,{});
    if(route==='stop'){const msg=await readJson(req);const room=rooms.get(id),epoch=epochs.get(id);if(epoch&&msg?.generation!==epoch.generation)return json(res,409,{});if(epoch){epoch.revoked=true;epoch.last=Date.now();}closeRoom(id,403);return json(res,200,{});}
    const msg=await readJson(req);
    // Expire and re-check names *after* reading the body, which yields to other registrations.
    expire();
    const name=msg?.name, readHash=v3?(validPin(msg?.pin)?seal(id,msg.pin):null):msg?.readHash, generation=msg?.generation, startedAt=msg?.startedAt;
    if(typeof name!=='string'||!NAME.test(name)||typeof readHash!=='string'||!HEX.test(readHash)||typeof generation!=='string'||!HEX.test(generation)||!Number.isSafeInteger(startedAt)||startedAt<=0)return json(res,400,{});
    const epoch=epochs.get(id);
    if(epoch&&(startedAt<epoch.startedAt||(startedAt===epoch.startedAt&&(generation!==epoch.generation||epoch.revoked))))return json(res,409,{error:'session ancienne ou révoquée'});
    if([...rooms].some(([other,r])=>other!==id&&r.name.toLowerCase()===name.toLowerCase()))return json(res,409,{error:'nom déjà utilisé'});
    let room=rooms.get(id);
    if(!room&&(rooms.size>=128||(!epochs.has(id)&&epochs.size>=512)))return json(res,503,{error:'capacité'});
    epochs.set(id,{startedAt,generation,revoked:false,last:Date.now()});
    if(room&&(room.v3!==v3||room.readHash!==readHash||room.generation!==generation||room.name.toLowerCase()!==name.toLowerCase())){closeRoom(id,403);room=null;}
    if(!room){room={v3,name,readHash,generation,devices:new Map(),revoked:new Set(),jobs:new Map(),last:Date.now()};rooms.set(id,room);}
    room.last=Date.now();
    for(const [key,device] of room.devices)if(!v3&&Date.now()-device.last>45000)room.devices.delete(key);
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
   if(room.v3!==v3)return json(res,403,{});
   if(v3){
    const key=digest(token);
    if(room.revoked.has(key))return json(res,403,{});
    if(!room.devices.has(key))return json(res,401,{});
   }else if(!authorized(req,res,id,room,token))return;
   if(route==='status')return json(res,200,{name:room.name,protocol:v3?3:2,generation:room.generation});
   const entries=[...url.searchParams];
   const head=v3&&entries.length===1&&url.searchParams.get("head")==="1";
   if(!head&&(entries.length>1||entries.some(([k,v])=>!['after','before'].includes(k)||!CURSOR.test(v)||(k==='before'&&BigInt(v)===0n)||BigInt(v)>9223372036854775807n)))return json(res,400,{});
   if(room.jobs.size>=16||totalJobs>=256)return json(res,429,{error:'trop de consultations'});
   const session=v3?token:req.headers['x-pocsag-session'];
   if(typeof session!=='string'||!HEX.test(session))return json(res,400,{error:'session requise'});
   const device=digest(session);
   if(room.revoked.has(device))return json(res,403,{error:'déconnecté'});
   if(!room.devices.has(device)&&room.devices.size>=32)return json(res,429,{});
   const platform=req.headers['x-pocsag-platform']==='Android'?'Android':'Windows';
   room.devices.set(device,{platform,last:Date.now()});
   const job={device,head,id:randomBytes(16).toString('hex'),res,after:url.searchParams.get('after')||'',before:url.searchParams.get('before')||'',sent:false,timer:null};
   room.jobs.set(job.id,job);totalJobs++;
   job.timer=setTimeout(()=>finish(room,job,503,{error:'délai source'}),jobMs);
   res.on('close',()=>{if(room.jobs.delete(job.id)){totalJobs--;clearTimeout(job.timer);}});
  }catch(e){
   if(e instanceof RangeError&&e.message==='size'){
    res.setHeader('Connection','close');return json(res,413,{error:'requête trop volumineuse'});
   }
   json(res,400,{error:'requête invalide'});
  }
 });
 const expiry=setInterval(expire,1000);expiry.unref();
 server.on('close',()=>{clearInterval(expiry);for(const id of [...rooms.keys()])closeRoom(id);});
 return server;
}
if(process.argv[1]&&resolve(process.argv[1])===fileURLToPath(import.meta.url)){
 const port=Number(process.env.POCSAG_PORT||18446);
 createRelay().listen(port,'127.0.0.1',()=>console.log('Relais POCSAG local prêt — aucun journal de contenu'));
}
