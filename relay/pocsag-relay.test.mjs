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
  const auth=t=>({Authorization:'Bearer '+t});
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
