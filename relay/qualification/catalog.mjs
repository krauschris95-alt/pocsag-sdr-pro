import {createRelay} from '../pocsag-relay.mjs';
import {createHash} from 'node:crypto';
import {readFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import assert from 'node:assert/strict';
const dir=process.argv[2];
const server=createRelay({catalogDir:dir});
await new Promise(ok=>server.listen(0,'127.0.0.1',ok));
try{
 const base='http://127.0.0.1:'+server.address().port+'/pocsag/updates/';
 const response=await fetch(base+'catalog.json');
 assert.equal(response.status,200);
 const catalog=await response.json();
 assert.deepEqual(catalog,JSON.parse(await readFile(resolve(dir,'catalog.json'),'utf8')));
 assert.equal((await fetch(base+'catalog.json',{method:'POST'})).status,404);
 assert.equal((await fetch(base+'publication.pem')).status,404);
 for(const entry of catalog){
  const hash=entry.body.split(' ').at(-2);
  const asset=entry.assets[0].name;
  assert.equal((await fetch(base+hash+'/other')).status,404);
  const download=await fetch(base+hash+'/'+asset);
  assert.equal(download.status,200);
  const checksum=createHash('sha256');
  for await(const bytes of download.body)checksum.update(bytes);
  assert.equal(checksum.digest('hex'),hash);
  console.log('OK',asset,hash);
 }
}finally{server.close();}
