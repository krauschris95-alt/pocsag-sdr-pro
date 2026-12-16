// Offline helper. Writes only the signed release notes to stdout. Never uploads.
import {createPrivateKey,createPublicKey,createHash,sign} from 'node:crypto';
import {createReadStream,readFileSync} from 'node:fs';
import {basename} from 'node:path';
const [keyFile,tag,asset,notesFile]=process.argv.slice(2);
if(!keyFile||!process.env.POCSAG_SIGN_PASSWORD)throw Error('Indiquer la clé chiffrée et POCSAG_SIGN_PASSWORD.');
const pem=readFileSync(keyFile,'utf8');
if(!pem.startsWith('-----BEGIN ENCRYPTED PRIVATE KEY-----'))throw Error('Clé PKCS#8 chiffrée requise.');
const key=createPrivateKey({key:pem,passphrase:process.env.POCSAG_SIGN_PASSWORD});
const {n,e,kty}=createPublicKey(key).export({format:'jwk'});
if(kty!=='RSA'||e!=='AQAB'||key.asymmetricKeyDetails.modulusLength!==3072)throw Error('RSA-3072 / 65537 requis.');
if(!tag){console.log(n);process.exit(0);}
const m=/^(mobile-)?v(\d{1,6}\.\d{1,6}\.\d{1,6})$/.exec(tag);
if(!m)throw Error('Tag invalide');
const file=m[1]?'POCSAG-SDR-Mobile-'+m[2]+'.apk':'POCSAG-SDR-Pro-'+m[2]+'-windows-x64-setup.exe';
if(file!==basename(asset))throw Error('Nom de fichier inattendu');
const notes=readFileSync(notesFile,'utf8').replace(/\r\n/g,'\n').trim();
if(!notes||notes.length>5000)throw Error('Notes requises, maximum 5000 caractères');
const hash=createHash('sha256');
for await(const data of createReadStream(asset))hash.update(data);
const digest=hash.digest('hex');
const signed=Buffer.from(['POCSAG1',tag,file,digest,notes].join('\n'));
console.log(notes+'\n\nPOCSAG1 '+digest+' '+sign('sha256',signed,key).toString('base64url'));
