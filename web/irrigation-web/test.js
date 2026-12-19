import assert from 'node:assert/strict'
import {randomBytes} from 'node:crypto'
import {Device,command,parse} from './protocol.js'
import {spawn} from 'node:child_process'
import {mkdtempSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {setTimeout as wait} from 'node:timers/promises'
const d=new Device(),key=randomBytes(32)
const r=d.report(key,0)
const legacy={soil:null,temp:14,humi:48,n:2}
const locked={...legacy,pump:0,lo:30,hi:45,ack:0,mode:4}
assert.deepEqual(parse(null,JSON.stringify(locked)),locked)
assert.equal(parse(null,JSON.stringify(legacy)).pump,null)
assert.equal(parse(null,JSON.stringify({...locked,pump:'0'})).pump,null)
assert.equal(parse(null,JSON.stringify({...locked,soil:0})).soil,0)
assert(!parse(key,JSON.stringify(locked)))
assert.equal(parse(key,r).pump,0)
assert(!parse(key,r.replace('"soil":39','"soil":30')))
const c=command(key,1,'on',30,45)
assert(!d.accept(key,c+'0',1))
assert(!d.accept(key,c,16000))
assert(d.accept(key,c,2));assert(!d.accept(key,c,3))
assert.equal(d.pump,1);d.soil=null;d.update(50);assert.equal(d.pump,0)
d.soil=29;d.update(100);assert.equal(d.pump,1)
d.soil=38;d.update(60100);assert.equal(d.pump,0);assert.equal(d.mode,3)
d.soil=26;d.update(65100);assert.equal(d.pump,1)
d.soil=45;d.update(65101);assert.equal(d.pump,0)
const origin='http://127.0.0.1:18976',password=randomBytes(16).toString('hex')
const child=spawn(process.execPath,['server.js'],{env:{...process.env,DEMO_ONLY:'1',PORT:'18976',ORIGIN:origin,DATA_DIR:mkdtempSync(join(tmpdir(),'irrig-')),ADMIN_PASSWORD:password},stdio:'inherit'})
let cookie=''
async function api(url,b,code=200,from=origin){
 const res=await fetch(origin+url,{headers:{cookie,origin:from,'Content-Type':'application/json'},method:b?'POST':'GET',body:b?JSON.stringify(b):undefined})
 if(res.headers.has('set-cookie'))cookie=res.headers.get('set-cookie').split(';')[0]
 const data=await res.json();assert.equal(res.status,code,JSON.stringify(data));return data
}
try{
 await wait(2500)
 const state=()=>api('/state?src=demo')
 await api('/state',null,401);await api('/login',{user:'admin',password:'bad'},401)
 await api('/login',{user:'admin',password})
 const cmd=async(op,code=200,lo=30,hi=45)=>api('/command',{src:'demo',op,lo,hi,n:(await state()).d.n},code)
 assert((await state()).valid)
 await api('/command',{},403,'https://other.invalid')
 await cmd('set',400,50,40)
 await cmd('on');await wait(900);assert.equal((await state()).d.pump,1)
 await cmd('off');await wait(900);assert.equal((await state()).d.pump,0)
 await cmd('set',200,28,51);await wait(900);assert.equal((await state()).d.lo,28)
 await api('/simulate',{src:'demo',value:'fault'});await wait(850);await cmd('on',409)
 await api('/simulate',{src:'demo',value:'offline'});await wait(700);await cmd('on',409)
 await api('/logout',{});await api('/state',null,401)
 console.log('PASS: local limits, HMAC, login, CSRF, MQTT command + device confirmation, SQLite, fault, offline, logout')
}finally{child.kill()}

