import test from 'node:test';
import assert from 'node:assert/strict';
import {createRelay} from './pocsag-relay.mjs';
import {createHash,randomBytes} from 'node:crypto';
import {setTimeout as wait} from 'node:timers/promises';

test('live cursor only, silence, immediate authorization, no replay after outage',async t=>{
 const server=createRelay({jobMs:5000});
 await new Promise(ok=>server.listen(0,'127.0.0.1',ok));
 t.after(()=>server.close());
 const owner=randomBytes(32).toString('hex'),id=createHash('sha256').update(owner).digest('hex');
 const call=async(path,key,body)=>{
  const response=await fetch('http://127.0.0.1:'+server.address().port+'/pocsag/v3/'+path,{
    method:body?'POST':'GET',headers:key?{Authorization:'Bearer '+key}:{},body:body?JSON.stringify(body):undefined});
  assert.equal(response.status,200);return response.json();
 };
 const name='lab-direct',pin='synthetic';
 const host=answer=>call(id+'/host',owner,{name,pin,generation:'b'.repeat(64),startedAt:1,answer});
 await host();
 const access=await call('login',null,{name,pin,platform:'Android'});
 assert.equal(access.headOnly,true);
 const page=async(query,next,text)=>{
  const response=call(id+'/messages?'+query,access.token);
  let job;
  for(let i=0;i<20&&!job;i++){await wait(15);job=(await host()).job;}
  assert.ok(job);
  assert.equal(job.after,query.startsWith('after=')?query.slice(6):'');
  await host({id:job.id,status:200,body:{schema:1,messages:text?[{id:next,text,frequency:169625000,ric:42}]:[],next,more:false}});
  return response;
 };
 assert.deepEqual(await page('head=1','51','old'),{schema:1,next:'51',messages:[],lastFrequency:169625000,more:false});
 assert.equal((await page('after=51','51')).messages.length,0);
 const long='ALPHA'+'é'.repeat(12000)+'FIN';
 assert.equal((await page('after=51','52',long)).messages[0].text,long);
 const restart=await page('head=1','55','offline');
 assert.equal(restart.messages.length,0);
 assert.equal((await page('after=55','56','new')).messages[0].text,'new');
});