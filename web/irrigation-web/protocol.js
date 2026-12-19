import {createHmac,timingSafeEqual} from 'node:crypto'
export const up='zxy/stm32/irrigation',down='zxy/stm32/cmd'
export const mac=(key,s)=>createHmac('sha256',key).update(s).digest('hex').slice(0,32)
const same=(a,b)=>typeof b==='string'&&/^[a-f0-9]{32}$/.test(b)&&timingSafeEqual(Buffer.from(a),Buffer.from(b))
const int=(x,l,h)=>Number.isInteger(x)&&x>=l&&x<=h
export const levels=(l,h)=>int(l,1,98)&&int(h,l+1,99)
export function signature(k,d){
 return mac(k,['S',d.n,d.soil??-1,d.temp??-1,d.humi??-1,d.pump,d.lo,d.hi,d.ack,d.mode].join(','))
}
export function parse(k,b){
 if(b.length>400)return
 let d;try{d=JSON.parse(b.toString())}catch{return}
 if(!d||!int(d.n,1,4294967295)||!['soil','temp','humi'].every(x=>d[x]===null||int(d[x],0,100)))return
 const {n,soil,temp,humi}=d
 const {pump,lo,hi,ack,mode}=d
 const complete=int(pump,0,1)&&levels(lo,hi)&&int(mode,0,4)&&int(ack,0,n)
 if(!k&&!complete)return {n,soil,temp,humi,pump:null,lo:null,hi:null,ack:null,mode:null}
 if(k&&(!complete||!same(signature(k,d),d.mac)))return
 return {n,soil,temp,humi,pump,lo,hi,ack,mode}
}
export function command(k,n,op,l,h){
 const s=['C',n,op,l,h].join(',')
 return s+','+mac(k,s)
}
export class Device{
 constructor(){Object.assign(this,{n:0,lo:30,hi:45,pump:0,mode:0,ack:0,soil:39,temp:22,humi:63,until:0,started:0})}
 update(t){
  if(this.pump&&t-this.started>=60000){this.mode=3;this.until=t+5000}
  if(this.mode&&t>=this.until)this.mode=0
  if(this.soil===null||this.soil>=this.hi||this.mode>=2){
   this.pump=0;if(this.mode===1)this.mode=0
  }else if(!this.pump&&(this.mode===1||this.soil<=this.lo)){
   this.pump=1;this.started=t
  }
 }
 accept(key,b,t){
  const [c,n,op,l,h]=b.split(',')
  if(c!=='C'||!this.n||this.ack===this.n||+n!==this.n||t-this.at>15000||!levels(+l,+h)||
   !['on','off','set','auto'].includes(op)||command(key,this.n,op,+l,+h)!==b)return false
  this.update(t)
  if(op==='on'&&(this.soil===null||this.soil>=this.hi||this.mode===3||this.pump))return false
  this.ack=this.n
  if(op==='set'){this.lo=+l;this.hi=+h}
  else if(this.mode!==3){this.mode={on:1,off:2,auto:0}[op];this.until=t+60000}
  this.update(t);return true
 }
 report(key,t){
  this.update(t);this.n++;this.at=t
  const {n,soil,temp,humi,pump,lo,hi,ack,mode}=this
  return JSON.stringify({n,soil,temp,humi,pump,lo,hi,ack,mode,mac:signature(key,this)})
 }
}

