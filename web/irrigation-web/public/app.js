const $=s=>document.querySelector(s),el=id=>$('#'+id)
document.querySelectorAll('.brandHere').forEach(e=>e.append(el('logo').content.cloneNode(true)))
let sending=false,src='live',state,dirty=false,audit=false,series=[],timer,hover=null,version=0
const labels={soil:'土壤湿度',temp:'空气温度',humi:'空气湿度',pump:'水泵状态'}
const colors=['#22966c','#de883d','#4384bc','#58699b'],units=['%','°C','%','']
const paths=['M12 2C10 6 5 10 5 14a7 7 0 0 0 14 0C19 10 14 6 12 2ZM8 14q0 3 3 3','M9 14V5a3 3 0 0 1 6 0v9a5 5 0 1 1-6 0M12 8v9M18 5h2M18 9h2','M3 9h12a3 3 0 1 0-3-3M4 13h15a2 2 0 1 0-2-2M6 17h7a2 2 0 1 1-2 2','M9 5a8 8 0 1 0 6 0M12 2v10']
const keys=Object.keys(labels),hidden=new Set(),ops={on:'启动水泵',off:'停泵 60 秒',auto:'恢复自动',set:'调整回差'}
const fmt=(t,date=false)=>t?new Date(t).toLocaleString('zh-CN',{...(date?{month:'2-digit',day:'2-digit'}:{}),hour:'2-digit',minute:'2-digit',second:'2-digit',hour12:false}):'—'
function toast(msg){clearTimeout(timer);el('toast').textContent=msg;el('toast').hidden=false;timer=setTimeout(()=>el('toast').hidden=true,3600)}
async function api(url,b){
 const res=await fetch(url,{signal:AbortSignal.timeout(6000),...(b?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)}:{})})
 const data=await res.json()
 if(!res.ok){
  if(res.status===401){el('dash').hidden=true;el('login').hidden=false;state=null;$('dialog').close()}
  throw Error(data)
 }
 return data
}
el('auth').onsubmit=async e=>{
 e.preventDefault()
 try{await api('/login',Object.fromEntries(new FormData(e.target)));e.target.reset();el('error').textContent='';await poll()}
 catch(e){el('error').textContent=e.message}
}
el('logout').onclick=async()=>{await api('/logout',{});location.reload()}
el('source').onchange=e=>{src=e.target.value;el('source').disabled=true;dirty=false;state=null;hover=null;el('on').disabled=el('off').disabled=el('apply').disabled=el('auto').disabled=true;poll()}
el('span').onchange=()=>{hover=null;poll()}
el('scenario').onchange=async e=>{try{await api('/simulate',{src,value:e.target.value});setTimeout(poll,750)}catch(e){toast(e.message)}}
async function poll(){
 const v=++version
 try{
  const a=await api('/state?src='+src+'&mins='+el('span').value)
  if(v!==version)return
  state=a;el('dash').hidden=false;el('login').hidden=true
  render()
 }catch(e){
  if(e.message==='当前仅模拟模式'&&src!=='demo'){src='demo';return poll()}
  if(!el('dash').hidden){el('source').disabled=false;
   if(state){state.valid=state.can=state.connected=false;render()}
   el('online').textContent='服务失联'
  }else if(e.message!=='请登录'){el('login').hidden=false;el('error').textContent=e.message}
 }
}
function render(){
 const {d,valid,connected,paired,history,health,scenario}=state;const can=state.can&&!sending
 const demo=src==='demo'
 el('source').value=src;el('source').disabled=state.demoOnly||sending
 el('lab').hidden=!demo;el('scenario').value=scenario
 el('online').textContent=valid?(demo?'模拟在线':'在线'):connected?'等待上报':'MQTT 断开'
 el('online').className=valid?'':'down'
 el('last').textContent=(d?'最后上报 '+fmt(d.t,true)+'　·　#'+d.n:'等待设备首次上报')+'　'+(demo?'模拟数据':paired?'签名验证':'公共主题 · 未认证')
 el('cards').innerHTML=keys.map((k,i)=>{
  const x=d?.[k],bad=k==='soil'&&x===null&&valid
  const txt=k==='pump'?(!valid?'状态未知':x==null?'未上报':!demo&&d.mode!==4?(x?'开泵信号':'停泵信号'):x?'运行中':'已停止'):bad?'读数无效':x==null?'—':x+'<span>'+units[i]+'</span>'
  const help=!valid?(!d?'暂无记录':k==='pump'?'等待新状态':'历史值 · 非实时'):bad?'设备保护中 · 请检查探头':k==='pump'?(x!=null?[demo?'自动回差':'本地自动 · 未测水流','手动运行','临时停泵',demo?'保护冷却':'超时保护','继电器锁定 · 设备自报'][d.mode]:'消息未提供泵状态'):x==null?'DHT11 本次读数无效':k==='soil'?(x<=d.lo&&paired?'低于启泵线':'相对湿度指数'):k==='temp'?'DHT11 · 温度':'DHT11 · 相对湿度'
  const vals=history.map(r=>r[k]).reverse()
  let spark=''
  if(i<3&&vals.length>1&&x!=null){
   const nums=vals.filter(n=>n!=null),min=Math.min(...nums),max=Math.max(...nums)
   const points=vals.map((n,j)=>n==null?'':(vals[j-1]==null?'M':'L')+(j*96/(vals.length-1))+','+(max===min?21:36-29*(n-min)/(max-min))).join(' ')
   spark='<svg viewBox="-2 0 100 42" class="spark"><path fill="none" stroke="'+colors[i]+'" stroke-width="2.1" stroke-linecap="round" stroke-linejoin="round" d="'+points+'"/></svg>'
  }
  return '<article class="card '+(bad?'warn':'')+'" style="--color:'+colors[i]+';--wash:'+colors[i]+'17"><div class="title"><svg viewBox="0 0 24 24"><path d="'+paths[i]+'"/></svg>'+labels[k]+'</div><div class="value '+(i===3||bad?'word':'')+'">'+txt+'</div><p>'+help+'</p>'+spark+'</article>'
 }).join('')
 el('lock').textContent=!paired?'仅监测':d?.mode===4?'锁泵调参':!valid?'离线':!can?'等待更新':demo?'模拟控制':'已配对'
 el('on').disabled=!can||d.soil===null||d.soil>=d.hi||!!d.pump||d.mode===3
 for(const id of ['auto','apply','off','lo','hi'])el(id).disabled=!can
 if(d?.mode===4)el('off').disabled=el('auto').disabled=true;
 if(!dirty){el('lo').value=d?.lo??30;el('hi').value=d?.hi??45}
 track()
 const action=state.actions[0]
 el('note').textContent=!valid?(connected?'已订阅 MQTT，等待设备上报。请检查设备供电和热点。':'网站尚未连上 MQTT，正在重连。')+ ' 当前禁止下发。':!paired?(d.mode===4?'继电器已锁定。':d.mode===3?'运行超时，检查水源和探头。正式版需冷却后检测到湿端才能解除保护。':d.lo==null?'阈值为默认参考值。':'')+(d.soil===null?'土壤读数无效，请检查探头位置与接线。':'')+(d.lo!=null?'阈值来自设备。':'')+'未配对，仅供查看。':(action?ops[action.op]+' · '+action.result+'。':'')+(d.soil===null?'故障保护，禁止启动。':d.mode===3?'连续运行已达上限，冷却中。':'达到停止线或探头异常即停泵。单次最长 60 秒。')
 el('health').textContent=!health.total?'近 1 小时无上报':'近 1 小时 · 土壤有效 '+health.good+' / '+health.total+' 次'
 series=state.rows;draw();table()
}
function track(){
 const t=el('track'),v=state?.d?.soil
 t.style.setProperty('--a',Math.min(100,Math.max(0,+el('lo').value))+'%')
 t.style.setProperty('--b',Math.min(100,Math.max(0,+el('hi').value))+'%')
 t.firstChild.hidden=v==null||!state?.valid;t.firstChild.style.left='calc('+(v??0)+'% - 2px)'
}
el('params').oninput=()=>{dirty=true;track()}
async function act(op){
 const a=state,d=a.d,selected=src,lo=op==='set'?+el('lo').value:d.lo,hi=op==='set'?+el('hi').value:d.hi
 if(!a.can||!d||sending)return
 if(lo>=hi)return toast('启动阈值必须小于停止阈值')
 const dialog=$('dialog')
 el('confirmText').textContent=(src==='demo'?'模拟温室 · ':'实机 · ')+ops[op]+(op==='set'?'至 '+lo+'% / '+hi+'%，可能立即改变泵状态。':op==='on'?'，最多 60 秒，达到停泵线会提前停止。':op==='off'?'，结束后恢复自动回差。':'，低于启动线时可能立即开泵。')
 dialog.returnValue='';dialog.showModal()
 dialog.onclose=async()=>{
  if(dialog.returnValue!=='yes')return
  if(src!==selected||!state?.can||state.d.lo!==d.lo||state.d.hi!==d.hi)return toast('设备状态变化，请重新确认');sending=true;render();try{await api('/command',{src,n:state.d.n,op,lo,hi});dirty=false;toast('已提交，等待设备回执');await poll();setTimeout(poll,1000)}catch(e){toast(e.message)}finally{sending=false;poll()}
 }
}
for(const op of ['on','off','auto'])el(op).onclick=()=>act(op)
el('params').onsubmit=e=>{e.preventDefault();act('set')}
function table(){
 const cols=audit?['时间','指令','阈值','结果']:['时间','序号','土壤湿度','温度','空气湿度','水泵']
 const rows=audit?state.actions.map(r=>[fmt(r.t,true),ops[r.op],r.lo+' / '+r.hi+'%',r.result]):state.history.map(r=>[fmt(r.t,true),'#'+r.n,...keys.slice(0,3).map((k,i)=>r[k]==null?(i?'缺测':'读数无效'):r[k]+units[i]),r.pump==null?'未上报':src==='live'&&r.mode!==4?(r.pump?'开泵信号':'停泵信号'):r.pump?'运行':'停止'])
 $('table').innerHTML='<thead><tr>'+cols.map(x=>'<th>'+x+'</th>').join('')+'</tr></thead><tbody>'+(rows.map(r=>'<tr>'+r.map(v=>'<td>'+v+'</td>').join('')+'</tr>').join('')||'<tr><td colspan="6">暂无记录</td></tr>')+'</tbody>'
}
for(const id of ['audit','records'])el(id).onclick=()=>{audit=id==='audit';el('audit').classList.toggle('active',audit);el('records').classList.toggle('active',!audit);table()}
const cv=el('chart'),tip=el('tip')
keys.slice(0,3).forEach((k,i)=>{
 const b=document.createElement('button');b.innerHTML='<i style="background:'+colors[i]+'"></i>'+labels[k]+(i===1?' °C':' %')
 b.onclick=()=>{if(hidden.size===2&&!hidden.has(k))return;hidden.has(k)?hidden.delete(k):hidden.add(k);b.classList.toggle('hide',hidden.has(k));draw()}
 el('legend').append(b)
})
function draw(){
 if(!state||!cv.clientWidth)return
 const w=cv.clientWidth,h=cv.clientHeight,ratio=devicePixelRatio||1,c=cv.getContext('2d')
 cv.width=w*ratio;cv.height=h*ratio;c.scale(ratio,ratio)
 const end=state.now,dur=el('span').value*60000,start=end-dur
 const X=t=>31+(t-start)/dur*(w-51),Y=v=>10+(100-v)/100*(h-39)
 c.font='11px Segoe UI, sans-serif';c.fillStyle='#74867d';c.textAlign='right'
 for(let v=0;v<=100;v+=25){c.fillText(v,24,Y(v)+4);c.strokeStyle='#e3ece5';c.beginPath();c.moveTo(31,Y(v));c.lineTo(w-20,Y(v));c.stroke()}
 const ticks=w>500?6:3;c.textAlign='center'
 for(let j=0;j<=ticks;j++){const t=start+dur*j/ticks;c.fillText(dur>86400000?fmt(t,true).split(' ')[0]:fmt(t).slice(0,5),X(t),h-6)}
 let any=false
 keys.slice(0,3).forEach((k,i)=>{
  if(hidden.has(k))return
  let prev=0;c.lineWidth=2;c.strokeStyle=c.fillStyle=colors[i];c.beginPath()
  for(const r of series){
   if(r[k]===null){prev=0;continue}
   any=true
   const x=X(r.t),y=Y(r[k])
   if(!prev||r.t-prev>Math.max(35000,dur/600*2.1,src==='demo'?70000:0)){c.moveTo(x,y);c.fillRect(x-1.6,y-1.6,3.2,3.2)}
   else c.lineTo(x,y)
   prev=r.t
  }
  c.stroke()
 })
 if(!any){c.fillStyle='#68796f';c.fillText(series.length?'所选指标没有有效读数':state.d?'此时段无上报，可扩大时间范围':'等待首次上报',w/2,h/2)}
 tip.hidden=true
 if(hover!=null&&series.length){
  const r=series.reduce((a,b)=>Math.abs(X(a.t)-hover)<Math.abs(X(b.t)-hover)?a:b)
  if(Math.abs(X(r.t)-hover)>38)return
  c.strokeStyle='#aac4b2';c.lineWidth=1;c.beginPath();c.moveTo(X(r.t),10);c.lineTo(X(r.t),h-29);c.stroke()
  tip.textContent=[fmt(r.t,true),...(r.total>1?['土壤有效 '+r.good+' / '+r.total+' · 仅有效值取平均']:[]),...keys.slice(0,3).map((k,i)=>labels[k]+'  '+(r[k]==null?'缺测':r[k]+units[i]))].join('\n')
  tip.hidden=false;tip.style.left=Math.max(0,Math.min(w-tip.offsetWidth,hover>w/2?hover-tip.offsetWidth-12:hover+12))+'px'
 }
}
cv.onpointermove=e=>{hover=e.offsetX;draw()};cv.onpointerleave=()=>{hover=null;draw()}
new ResizeObserver(draw).observe(cv)
el('csv').onclick=()=>{
 const a=document.createElement('a');a.download=src+'-'+Date.now()+'.csv'
 a.href=URL.createObjectURL(new Blob(['\uFEFF时间UTC,土壤%,温度°C,空气湿度%,土壤有效数,总数\n'+series.map(r=>[new Date(r.t).toISOString(),r.soil,r.temp,r.humi,r.good,r.total].join(',')).join('\n')]))
 a.click();setTimeout(()=>URL.revokeObjectURL(a.href),2000)
}
function nav(){document.querySelectorAll('nav a').forEach(a=>a.classList.toggle('active',a.hash===(location.hash||'#overview')))}
onhashchange=nav;nav();poll();setInterval(()=>{if(!el('dash').hidden)poll()},3000)



