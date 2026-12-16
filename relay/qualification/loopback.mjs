import {createRelay} from '../pocsag-relay.mjs';
import https from 'node:https';
import {readFileSync} from 'node:fs';
const relay=createRelay();
https.createServer({key:readFileSync('test.key'),cert:readFileSync('test.crt')},
 (req,res)=>relay.emit('request',req,res)).listen(28446,'127.0.0.1');
