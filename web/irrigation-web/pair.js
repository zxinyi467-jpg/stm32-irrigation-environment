import {randomBytes} from 'node:crypto'
import {mkdirSync,writeFileSync,readFileSync,copyFileSync,existsSync} from 'node:fs'
import {fileURLToPath} from 'node:url'
process.chdir(fileURLToPath(new URL('.',import.meta.url)))
if(process.argv[2]!=='--prepare')throw Error('Read README first and use node pair.js --prepare')
const dir='private/paired'
if(existsSync(dir)||existsSync('private/device.key'))throw Error('Already provisioned. Do not reuse a key after erasing Flash.')
mkdirSync(dir,{recursive:true,mode:0o700})
const key=randomBytes(32)
for(const f of ['main.c','auth.h','gate.h'])copyFileSync('firmware/'+f,dir+'/'+f)
const config=readFileSync('firmware/config.h','utf8').replace('PAIRED 0','PAIRED 1').replace('{0}', '{'+[...key].join(',')+'}')
writeFileSync(dir+'/config.h',config,{mode:0o600})
writeFileSync('private/pending.key',key.toString('hex'),{mode:0o600})
console.log('Prepared private/paired. Relay locked. No deployment or key activation.')
