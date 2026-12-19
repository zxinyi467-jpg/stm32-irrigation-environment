import http from 'node:http'
import net from 'node:net'
import {randomBytes,scryptSync,timingSafeEqual} from 'node:crypto'
import {DatabaseSync} from 'node:sqlite'
import {existsSync,mkdirSync,readFileSync,writeFileSync,unlinkSync} from 'node:fs'
import {fileURLToPath} from 'node:url'
import mqtt from 'mqtt'
import Aedes from 'aedes'
import {up,down,parse,levels,command,Device} from './protocol.js'
process.chdir(fileURLToPath(new URL('.',import.meta.url)))
const env=process.env,port=Number(env.PORT||8787),origin=env.ORIGIN||'http://127.0.0.1:'+port
const secure=origin.startsWith('https://')
if(!secure&&origin!=='http://127.0.0.1:'+port)throw Error('External origin requires HTTPS')
const dir=env.DATA_DIR||'private'
mkdirSync(dir,{recursive:true,mode:0o700})
const rand=()=>randomBytes(24).toString('hex'),auth=dir+'/account.json',note=dir+'/登录.txt'
const hash=(p,s)=>scryptSync(p,s,64,{N:131072,r:8,p:1,maxmem:256*1024*1024})
if(!existsSync(auth)||process.argv.includes('--reset')){
 const p=env.ADMIN_PASSWORD||randomBytes(15).toString('base64url'),salt=rand()
 if(p.length<14||p.length>128)throw Error('Use 14–128 characters')
 writeFileSync(auth,JSON.stringify({salt,digest:hash(p,salt).toString('hex')}),{mode:0o600})
 if(existsSync(note))unlinkSync(note)
 if(!env.ADMIN_PASSWORD)writeFileSync(note,'青畦 · 仅本机保存\n'+origin+'\n账号 admin\n密码 '+p+'\n请保存到密码管理器后删除本文。请勿分享 private 文件夹。',{mode:0o600})
 console.log('Created admin. See private folder or supplied password.')
 if(process.argv.includes('--reset'))process.exit()
}
const account=JSON.parse(readFileSync(auth))
const db=new DatabaseSync(dir+'/history.db')
db.exec('PRAGMA journal_mode=WAL;CREATE TABLE IF NOT EXISTS data(src TEXT,t INTEGER,n INTEGER,soil INTEGER,temp INTEGER,humi INTEGER,pump INTEGER,lo INTEGER,hi INTEGER,ack INTEGER,mode INTEGER);CREATE INDEX IF NOT EXISTS ix ON data(src,t);CREATE TABLE IF NOT EXISTS actions(src TEXT,t INTEGER,n INTEGER,op TEXT,lo INTEGER,hi INTEGER,result TEXT);')
const insert=db.prepare('INSERT INTO data VALUES(?,?,?,?,?,?,?,?,?,?,?)')
const latest=s=>db.prepare('SELECT * FROM data WHERE src=? ORDER BY t DESC,rowid DESC LIMIT 1').get(s)
const meta={},demo=new Device(),now=Date.now
let scenario='normal',deviceClient
function ingest(s,d,t=now()){insert.run(s,t,d.n,d.soil,d.temp,d.humi,d.pump,d.lo,d.hi,d.ack,d.mode)}
function signal(t){
 const x=t/60000
 return {soil:Math.round(39+4*Math.sin(x/12)+1.4*Math.sin(x/3)),temp:Math.round(22+2*Math.cos(x/24)),humi:Math.round(64+5*Math.sin(x/15))}
}
if(!latest('demo')){
 db.exec('BEGIN')
 const end=now()
 for(let i=720;i>0;i--)ingest('demo',{...signal(end-i*60000),n:721-i,lo:30,hi:45,pump:0,mode:0,ack:0},end-i*60000)
 db.exec('COMMIT')
}
demo.n=latest('demo').n
function report(){
 if(scenario==='offline'||!deviceClient?.connected)return
 Object.assign(demo,signal(now()))
 if(scenario==='fault')demo.soil=null
 if(scenario==='dry')demo.soil=21
 deviceClient.publish(up,demo.report(meta.demo.key,now()),{qos:1,retain:false})
}
function bridge(src,url,key,opts={}){
 const m=meta[src]={key,connected:false,seen:0,pending:null,error:'',invalid:0}
 const options={reconnectPeriod:5000,connectTimeout:12000,queueQoSZero:false,clean:true,protocolVersion:4,resubscribe:false, ...opts}
 const client=m.client=mqtt.connect(url,options)
 client.on('error',e=>{m.error=e.code||'连接失败';console.warn(src,m.error)})
 client.on('close',()=>{m.connected=false;m.seen=0})
 client.on('connect',()=>client.subscribe(up,{qos:1},(e,g)=>{
  m.connected=!e&&g?.[0]?.qos<128;m.error=m.connected?'':'订阅失败'
  console.log(src,'subscribed',m.connected)
  if(src==='demo')report()
 }))
 client.on('message',(topic,b,p)=>{
  if(topic!==up||p.retain||(!key&&now()-m.seen<300))return
  const d=parse(key,b)
  if(!d||key&&d.n<=(latest(src)?.n||0)){m.invalid++;return}
  m.seen=now();ingest(src,d,m.seen)
  if(m.pending&&d.ack===m.pending.n)finish(src,'设备已确认')
 })
 return options
}
function finish(src,msg){
 const m=meta[src]
 db.prepare('UPDATE actions SET result=? WHERE rowid=?').run(msg,m.pending.id)
 m.pending=null
}
const broker=Aedes(),secret=rand()
broker.authenticate=(c,u,p,cb)=>cb(null,u==='lab'&&p?.toString()===secret)
const lab=net.createServer(broker.handle)
lab.listen(0,'127.0.0.1',()=>{
 const url='mqtt://127.0.0.1:'+lab.address().port
 const options=bridge('demo',url,randomBytes(32),{username:'lab',password:secret})
 deviceClient=mqtt.connect(url,options)
 deviceClient.on('connect',()=>deviceClient.subscribe(down,{qos:0},()=>setTimeout(report,500)))
 deviceClient.on('message',(topic,b,p)=>{
  if(!p.retain&&scenario!=='offline'&&demo.accept(meta.demo.key,b.toString(),now()))setTimeout(report,550)
 })
 setInterval(report,10000)
 setInterval(()=>demo.update(now()),100)
})
const pairing=dir+'/device.key'
const paired=existsSync(pairing)
const key=paired?Buffer.from(readFileSync(pairing,'utf8').trim(),'hex'):null
if(key&&key.length!==32)throw Error('Invalid device key')
const live=paired?'signed-'+(await import('node:crypto')).createHash('sha256').update(key).digest('hex').slice(0,16):'live'
if(!env.DEMO_ONLY){
 const url=env.BROKER||'wss://broker.emqx.io:8084/mqtt'
 if(!/^(mqtts|wss):\/\//.test(url))throw Error('TLS required')
 bridge(live,url,key)
}
db.prepare("UPDATE actions SET result='服务重启，未确认' WHERE result='等待回执'").run()
setInterval(()=>{
 for(const s of Object.keys(meta))if(meta[s].pending&&now()-meta[s].pending.at>23000)finish(s,'回执超时')
},1000)
const sessions=new Map(),attempts=[]
const online=m=>!!m.connected&&now()-m.seen<35000
const files={'/':'index.html','/app.js':'app.js','/style.css':'style.css','/garden.svg':'garden.svg'}
const types={html:'text/html',css:'text/css',js:'text/javascript',svg:'image/svg+xml'}
http.createServer(async(req,res)=>{
 const send=(code,d)=>{res.writeHead(code,{'Content-Type':'application/json; charset=utf-8'});res.end(JSON.stringify(d))}
 res.setHeader('Cache-Control','no-store')
 res.setHeader('X-Content-Type-Options','nosniff')
 res.setHeader('Content-Security-Policy',"default-src 'self'; style-src 'self' 'unsafe-inline'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'")
 try{
 if(req.headers.host!==new URL(origin).host)return send(403,'请使用配置的访问地址')
 const u=new URL(req.url,origin),path=u.pathname,post=req.method==='POST'
 if(req.method==='GET'&&Object.hasOwn(files,path)){
  const f=files[path];res.writeHead(200,{'Content-Type':types[f.split('.')[1]]+'; charset=utf-8'})
  return res.end(readFileSync('public/'+f))
 }
 if(!post&&req.method!=='GET')return send(405,'请求方式错误')
 let body={}
 if(post){
  if(req.headers.origin!==origin||req.headers['content-type']!=='application/json')return send(403,'来源不符')
  let b='';req.setEncoding('utf8')
  for await(const chunk of req){b+=chunk;if(b.length>1500)return send(413,'请求过长')}
  body=JSON.parse(b)
 }
 const token=req.headers.cookie?.match(/(?:^|; )sid=([a-f0-9]{48})(?:;|$)/)?.[1]
 const cookie=(s,age)=>res.setHeader('Set-Cookie','sid='+s+'; Path=/; HttpOnly; SameSite=Strict; Max-Age='+age+(secure?'; Secure':''))
 if(post&&path==='/login'){
  while(attempts.length&&now()-attempts[0]>60000)attempts.shift()
  if(attempts.length>=6)return send(429,'尝试过多，一分钟后再试')
  attempts.push(now())
  if(typeof body.password!=='string'||!timingSafeEqual(hash(body.password,account.salt),Buffer.from(account.digest,'hex'))||body.user!=='admin')return send(401,'账号或密码有误')
  attempts.pop()
  for(const [id,v] of sessions)if(v<now())sessions.delete(id)
  const id=rand();sessions.delete(token);sessions.set(id,now()+28800000);cookie(id,28800)
  return send(200,true)
 }
 if(!(sessions.get(token)>now()))return send(401,'请登录')
 if(post&&path==='/logout'){sessions.delete(token);cookie('',0);return send(200,true)}
 if(post&&!['live','demo'].includes(body.src))return send(400,'请选择数据源')
 const src=(post?body.src:u.searchParams.get('src'))==='demo'?'demo':live
 const m=meta[src]
 if(!m)return send(409,'当前仅模拟模式')
 const d=latest(src),valid=online(m)
 if(!post&&path==='/state'){
  const minutes=Number(u.searchParams.get('mins')),span=[15,60,360,1440,10080].includes(minutes)?minutes:60
  const bucket=Math.max(1,Math.floor(span*60000/600))
  const rows=db.prepare('SELECT max(t) t, count(*) total, count(soil) good, round(avg(soil),1) soil, round(avg(temp),1) temp,round(avg(humi),1) humi FROM data WHERE src=? AND t>=? GROUP BY cast(t/? as integer) ORDER BY t').all(src,now()-span*60000,bucket)
  const history=db.prepare('SELECT * FROM data WHERE src=? ORDER BY t DESC,rowid DESC LIMIT 12').all(src)
  const actions=db.prepare('SELECT * FROM actions WHERE src=? ORDER BY t DESC LIMIT 8').all(src)
  const health=db.prepare('SELECT count(*) total,count(soil) good FROM data WHERE src=? AND t>=?').get(src,now()-3600000)
  return send(200,{src,valid,connected:m.connected,error:m.error,paired:!!m.key,can:!!m.key&&valid&&!m.pending&&now()-m.seen<14000,d,rows,history,actions,health,scenario,now:now(),demoOnly:!!env.DEMO_ONLY})
 }
 if(post&&path==='/simulate'&&src==='demo'&&['normal','fault','offline','dry'].includes(body.value)){
  scenario=body.value
  if(scenario==='offline'){m.seen=0;demo.mode=0}
  setTimeout(report,400);return send(200,true)
 }
 if(post&&path==='/command'){
  const {op,lo,hi,n}=body
  if(!m.key||!valid||!m.client.connected||now()-m.seen>=14000||m.pending||n!==d.n)return send(409,'只读、状态过期或仍在等待设备确认')
  if(!['on','off','set','auto'].includes(op)||!levels(lo,hi))return send(400,'阈值须为 1–99 的整数，启动值小于停止值')
  if(d.mode===4&&op!=='set')return send(409,'继电器已锁定')
  if(op==='on'&&(d.soil===null||d.soil>=d.hi||d.mode===3||d.pump))return send(409,'本地保护生效或水泵已运行')
  const at=now()
  const id=db.prepare('INSERT INTO actions VALUES(?,?,?,?,?,?,?)').run(src,at,n,op,lo,hi,'等待回执').lastInsertRowid
  m.pending={id,n,at}
  m.client.publish(down,command(m.key,n,op,lo,hi),{qos:0,retain:false},e=>{if(e&&m.pending?.id===id)finish(src,'发送失败')})
  return send(200,true)
 }
 return send(404,'无此接口')
 }catch{if(!res.headersSent)send(400,'请求处理失败')}
}).listen(port,'127.0.0.1',()=>console.log(origin))

