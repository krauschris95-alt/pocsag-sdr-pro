import test from 'node:test';
import assert from 'node:assert/strict';
import {createRelay,approved} from './pocsag-relay.mjs';
import {createHash,randomBytes,generateKeyPairSync,sign} from 'node:crypto';
import {setTimeout as wait} from 'node:timers/promises';

test('PIN 0012: lockout, concurrent readers, full Unicode, independent selection, revocation and expiry',async t=>{
 const server=createRelay({sessionMs:1500,lockMs:450,jobMs:3000});
 await new Promise(ok=>server.listen(0,'127.0.0.1',ok));
 t.after(()=>server.close());
 const hash=x=>createHash('sha256').update(x).digest('hex');
 const owner=randomBytes(32).toString('hex'),id=hash(owner);
 const data={name:'PC-test',pin:'0012',generation:'a'.repeat(64),startedAt:1};
 const call=async(path,key,body)=>{
  const r=await fetch('http://127.0.0.1:'+server.address().port+'/pocsag/'+path,{
   method:body?'POST':'GET',headers:key?{Authorization:'Bearer '+key,'X-Pocsag-Session':randomBytes(32).toString('hex')}:{},
   body:body?JSON.stringify(body):undefined});
  return {status:r.status,...await r.json()};
 };
 const host=extra=>call('v3/'+id+'/host',owner,{...data,...extra});
 const login=pin=>call('v3/login',null,{name:'pc-TEST',pin});
 const status=a=>call('v3/'+id+'/status',a.token);
 assert.equal((await host()).status,200);
 assert.equal((await call('v2/lookup?name=PC-test')).status,404);
 for(const bad of [12,'012','é🟢a',''])assert.equal((await login(bad)).status,400);
 for(let i=0;i<5;i++)assert.equal((await login('1234')).status,403);
 await host();assert.equal((await login('0012')).status,429);
 await wait(510);
 const users=await Promise.all([1,2,3].map(()=>login('0012')));
 assert.equal(new Set(users.map(x=>x.token)).size,3);
 for(const u of users)assert.deepEqual(Object.keys(u).sort(),['id','status','token']);
 assert.equal((await call('v2/'+id+'/status',users[0].token)).status,403);
 const long='Été 🟢\n'.repeat(5000)+'FIN';
 const messages=[{ric:42,text:long},{ric:43,text:'2'}];
 const pages=users.map(u=>call('v3/'+id+'/messages',u.token));
 let reply;
 for(let i=0;i<40;i++){
  const {job}=await host({answer:reply});
  reply=job?{id:job.id,status:200,body:{schema:1,messages}}:undefined;
  if(!job)await wait(10);
 }
 const rows=await Promise.all(pages);
 assert.deepEqual(rows.map((p,i)=>p.messages.filter(m=>i===2||m.ric===42+i).map(m=>m.text)),[[long],['2'],[long,'2']]);
 await host({disconnect:[hash(users[0].token)]});
 assert.equal((await status(users[0])).status,403);assert.equal((await status(users[1])).status,200);
 await wait(1550);
 assert.equal((await status(users[1])).status,401);
 const fresh=await login('0012');assert.equal((await status(fresh)).status,200);
 await host({pin:'0088'});assert.notEqual((await status(fresh)).status,200);
 assert.equal((await login('0012')).status,403);
 assert.equal((await login('0088')).status,200);
 for(const pin of ['00012','ABCD','é🟢a ',' #A9 !','a'.repeat(100000)]){
  assert.equal((await host({pin})).status,200);
  assert.equal((await login(pin)).status,200);
 }
 assert.equal((await login('a'.repeat(99999)+'b')).status,403);
});
test('catalogue verifies metadata and rejects substitution and untrusted keys',()=>{
 const {privateKey,publicKey}=generateKeyPairSync('rsa',{modulusLength:3072});
 for(const name of ['POCSAG-SDR-Pro-1.0.0-windows-x64.zip','POCSAG-SDR-Pro-1.0.0-windows-x64-setup.exe','POCSAG-SDR-Mobile-1.0.0.apk']){
  const tag_name=name.endsWith('.apk')?'mobile-v1.0.0':'v1.0.0',hash='0'.repeat(64);
  const bytes=Buffer.from(['POCSAG1',tag_name,name,hash,'Épreuve'].join('\n'));
  const entry={tag_name,assets:[{name}],body:'Épreuve\n\nPOCSAG1 '+hash+' '+sign('sha256',bytes,privateKey).toString('base64url')};
  assert.equal(approved(entry,publicKey),hash);assert.equal(approved(entry),false);
  assert.equal(approved({...entry,body:'X'+entry.body},publicKey),false);
 }
});

test('reject oversized declared and streamed requests before login; remain available',async t=>{
 const server=createRelay();
 await new Promise(ok=>server.listen(0,'127.0.0.1',ok));
 t.after(()=>server.close());
 const url='http://127.0.0.1:'+server.address().port+'/pocsag/v3/';
 const body=Buffer.alloc(4*1024*1024+8193,65);
 const {request}=await import('node:http');
 // A length over the ceiling must be rejected even before a body arrives.
 const declared=await new Promise((ok,fail)=>{
  const req=request(url+'login',{method:'POST',headers:{'Content-Length':body.length}},r=>{
   r.resume();ok(r.statusCode);req.destroy();
  });
  req.on('error',fail);req.flushHeaders();
 });
 assert.equal(declared,413);
 async function* chunks(){yield body.subarray(0,100);yield body.subarray(100)}
 const r=await fetch(url+'login',{method:'POST',body:chunks(),duplex:'half'});
 assert.equal(r.status,413);await r.text();
 assert.equal((await fetch(url+'capabilities')).status,200);
});
