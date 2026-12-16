import test from 'node:test';
import assert from 'node:assert/strict';
import {createHash,pbkdf2Sync,randomBytes} from 'node:crypto';
import {createRelay} from './pocsag-relay.mjs';
const hash=x=>createHash('sha256').update(x).digest('hex');
const key=(code,id)=>pbkdf2Sync(code,'POCSAG-Remote-v2:'+id,600000,32,'sha256').toString('hex');
test('nom/code, authentification, messages complets et absence de persistance du contenu',async()=>{
 const server=createRelay({jobMs:1500,leaseMs:3000});await new Promise(r=>server.listen(0,'127.0.0.1',r));
 try{
  const base='http://127.0.0.1:'+server.address().port+'/pocsag/v2';
  const owner=randomBytes(32).toString('hex'),id=hash(owner),code='synthetic-code-2026',access=key(code,id),generation=randomBytes(32).toString('hex'),startedAt=Date.now();
  const auth=t=>({'X-Pocsag-Session':hash('test-session'),Authorization:'Bearer '+t});
  const host=async answer=>fetch(base+'/'+id+'/host',{method:'POST',headers:{...auth(owner),'Content-Type':'application/json'},body:JSON.stringify({name:'PC-DEMO',readHash:hash(access),generation,startedAt,answer})});
  assert.equal((await host()).status,200);
  assert.equal((await (await fetch(base+'/lookup?name=pc-demo')).json()).id,id);
  assert.equal((await fetch(base+'/'+id+'/status',{headers:auth(key('wrong-synthetic-code',id))})).status,403);
  assert.equal((await fetch(base+'/'+id+'/status',{headers:auth(access)})).status,200);
  assert.equal((await fetch(base+'/'+id+'/messages',{headers:auth('a'.repeat(64))})).status,403);
  const request=fetch(base+'/'+id+'/messages?after=7',{headers:auth(access)});
  let job;for(let i=0;i<20&&!job;i++){await new Promise(r=>setTimeout(r,20));job=(await (await host()).json()).job;}
  assert.ok(job);assert.equal(job.after,'7');
  const text='DEMONSTRATION\n'+'X'.repeat(5000)+'\nFIN';
  const body={schema:1,messages:[{id:'8',ric:11,text}],next:'8',oldest:'8',more:false};
  assert.equal((await host({id:job.id,status:200,body})).status,200);
  const response=await request;assert.equal(response.status,200);assert.equal((await response.json()).messages[0].text,text);
  const owner2=randomBytes(32).toString('hex');
  assert.equal((await fetch(base+'/'+hash(owner2)+'/host',{method:'POST',headers:auth(owner2),body:JSON.stringify({name:'pc-demo',readHash:hash(access),generation,startedAt})})).status,409);
  const id2=hash(owner2),access2=key('second-synthetic-code',id2);
  assert.equal((await fetch(base+'/'+id2+'/host',{method:'POST',headers:auth(owner2),body:JSON.stringify({name:'PC-DEMO-2',readHash:hash(access2),generation,startedAt})})).status,200);
  assert.equal((await fetch(base+'/'+id2+'/status',{headers:auth(key(code,id2))})).status,403);
  assert.equal((await fetch(base+'/'+id2+'/status',{headers:auth(access2)})).status,200);
  assert.equal((await fetch(base+'/'+id+'/stop',{method:'POST',headers:auth(access)})).status,403);
  assert.equal((await fetch(base+'/'+id+'/stop',{method:'POST',headers:auth(owner),body:JSON.stringify({generation})})).status,200);
  assert.equal((await fetch(base+'/lookup?name=pc-demo')).status,404);
  assert.equal((await host()).status,409); // a delayed heartbeat cannot undo a stop
 }finally{server.closeAllConnections();await new Promise(r=>server.close(r));}
});

test('deux PC simultanés, historique, file en attente et redémarrage sans rejeu',async()=>{
 const accounts=['PC-A','PC-B'].map(name=>{
  const owner=randomBytes(32).toString('hex'),access=randomBytes(32).toString('hex');
  return {owner,id:hash(owner),access,hello:{name,readHash:hash(access),generation:randomBytes(32).toString('hex'),startedAt:Date.now()}};
 });
 const [a,b]=accounts;
 for(const restart of [false,true]){
  const server=createRelay({jobMs:4000});
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  try{
   const url='http://127.0.0.1:'+server.address().port+'/pocsag/v2/';
   const get=(pc,route,token=pc.access)=>fetch(url+pc.id+'/'+route,{headers:{'X-Pocsag-Session':hash(pc.owner+'device'),Authorization:'Bearer '+token}});
   const host=async(pc,answer)=>{
    const res=await fetch(url+pc.id+'/host',{method:'POST',headers:{Authorization:'Bearer '+pc.owner,'Content-Type':'application/json'},body:JSON.stringify({...pc.hello,answer})});
    assert.equal(res.status,200);return (await res.json()).job;
   };
   const take=async pc=>{
    for(let i=0;i<60;i++){
     const job=await host(pc);if(job)return job;
     await new Promise(r=>setTimeout(r,15));
    }
    assert.fail('délai de demande');
   };
   assert.equal((await get(a,'status')).status,503);
   assert.equal((await fetch(url+'lookup?name=PC-B')).status,404);
   assert.deepEqual(await Promise.all(accounts.map(pc=>host(pc))),[null,null]);
   assert.equal((await get(a,'messages',b.access)).status,403);
   assert.equal((await get(b,'messages',a.access)).status,403);
   assert.equal((await get(a,'messages?before=0')).status,400);
   const one=get(a,'messages?before=9007199254740993'),two=get(b,'messages?after=17');
   const [ja,jb]=await Promise.all(accounts.map(take));
   assert.equal(ja.before,'9007199254740993');assert.equal(jb.after,'17');
   const answer=(job,text)=>({id:job.id,status:200,body:{schema:1,messages:[{id:'18',ric:42,text}]}});
   const long='Début\n'+'Été 🟢\n'.repeat(25000)+'FIN';
   await host(b,answer(ja,'INTERDIT'));
   await host(a,answer(jb,'INTERDIT'));
   await Promise.all([host(a,answer(ja,long)),host(b,answer(jb,'B uniquement'))]);
   assert.equal((await (await one).json()).messages[0].text,long);
   assert.equal((await (await two).json()).messages[0].text,'B uniquement');
   if(restart){
    const waiting=get(a,'messages?after=18');
    const stale=await take(a);
    const previous=a.access;
    a.access=randomBytes(32).toString('hex');
    Object.assign(a.hello,{readHash:hash(a.access),generation:randomBytes(32).toString('hex'),startedAt:a.hello.startedAt+1});
    await host(a);
    assert.equal((await waiting).status,403);
    assert.equal((await get(a,'status',previous)).status,403);
    assert.equal((await get(b,'status')).status,200);
    assert.equal(await host(a,answer(stale,'INTERDIT')),null);
   }
  }finally{server.closeAllConnections();await new Promise(r=>server.close(r));}
 }
});

test('révoquer un appareil interrompt sa page sans déconnecter le second',async()=>{
 const server=createRelay();
 await new Promise(r=>server.listen(0,'127.0.0.1',r));
 try{
  const owner=randomBytes(32).toString('hex'),access=randomBytes(32).toString('hex');
  const base='http://127.0.0.1:'+server.address().port+'/pocsag/v2/'+hash(owner);
  const hello={name:'PC-DEV',generation:hash('generation'),startedAt:Date.now(),readHash:hash(access)};
  const poll=async extra=>(await fetch(base+'/host',{method:'POST',headers:{Authorization:'Bearer '+owner},body:JSON.stringify({...hello,...extra})})).json();
  const read=session=>fetch(base+'/messages',{headers:{Authorization:'Bearer '+access,'X-Pocsag-Session':session}});
  await poll({});
  const session=hash('first'), pending=read(session);
  let page;
  for(let i=0;i<50&&!page?.job;i++){await new Promise(r=>setTimeout(r,15));page=await poll({});}
  assert.equal(page.devices[0].id,hash(session));
  assert.equal((await poll({disconnect:[hash(session)]})).devices.length,0);
  assert.equal((await pending).status,403);
  assert.equal((await read(session)).status,403);
  const second=read(hash('second'));page=null;
  for(let i=0;i<50&&!page?.job;i++){await new Promise(r=>setTimeout(r,15));page=await poll({});}
  await poll({answer:{id:page.job.id,status:200,body:{schema:1,messages:[]}}});
  assert.equal((await second).status,200);
 }finally{server.closeAllConnections();await new Promise(r=>server.close(r));}
});
