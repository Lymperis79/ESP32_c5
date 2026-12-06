#ifndef ESP32C5_WEB_UI_H
#define ESP32C5_WEB_UI_H

// Generic dashboard: builds one card per sensor from /api/state.
// Measurements with unit "%" get a bar; settings become editable inputs.
const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Station</title>
<style>
body{font-family:sans-serif;background:#111;color:#eee;margin:0;padding:16px}
h2{margin:0 0 4px}
#dev{color:#999;font-size:13px;margin-bottom:14px}
.card{background:#1c1c1c;border:1px solid #333;border-radius:10px;padding:12px;margin-bottom:12px;max-width:520px}
.card h3{margin:0 0 2px;font-size:17px}
.loc{color:#999;font-size:13px}
.st{float:right;font-size:12px;padding:2px 8px;border-radius:10px}
.good{background:#1b5e20}.bad{background:#b71c1c}
.row{display:flex;justify-content:space-between;padding:5px 0;border-bottom:1px solid #2a2a2a}
.row b{font-size:18px}
.bar{height:10px;background:#333;border-radius:5px;overflow:hidden;margin:4px 0}
.bar div{height:100%;background:#4caf50;transition:width .5s}
.set{margin-top:10px;font-size:13px;color:#bbb}
.set input{width:70px;margin:0 8px 0 4px}
a{color:#8ab4f8;font-size:13px}
#conn{color:#999;font-size:12px}
</style></head><body>
<h2>Station</h2>
<div id="dev">connecting...</div>
<div id="cards"></div>
<p id="conn"></p>
<p><a href="/api/state">/api/state</a> &nbsp; <a href="/api/health">/api/health</a> &nbsp;
<a href="/config" id="cfg">Settings</a> &nbsp;
<a href="#" onclick="restart();return false">Reboot</a></p>
<script>
const T=new URLSearchParams(location.search).get('token')||'';
const Q=T?('&token='+encodeURIComponent(T)):'';
document.getElementById('cfg').href='/config'+(T?('?token='+encodeURIComponent(T)):'');
const cards={};
function el(t,c,x){const e=document.createElement(t);if(c)e.className=c;if(x!==undefined)e.textContent=x;return e}

function build(s){
  const root=el('div','card');
  const st=el('span','st','--');
  const h=el('h3',null,s.id+' ('+s.type+')');
  root.appendChild(st);root.appendChild(h);
  if(s.location)root.appendChild(el('div','loc',s.location));
  const rows={};
  s.measurements.forEach(m=>{
    const r=el('div','row');
    r.appendChild(el('span',null,m.key));
    const v=el('b',null,'--');r.appendChild(v);
    root.appendChild(r);
    let bar=null;
    if(m.unit==='%'){const b=el('div','bar');bar=el('div');b.appendChild(bar);root.appendChild(b)}
    rows[m.key]={v:v,bar:bar};
  });
  const inputs={};
  const keys=Object.keys(s.settings||{});
  if(keys.length){
    const d=el('div','set');
    keys.forEach(k=>{
      d.appendChild(document.createTextNode(k));
      const i=el('input');i.type='number';i.value=s.settings[k];d.appendChild(i);inputs[k]=i;
    });
    const b=el('button',null,'Save');
    b.onclick=()=>{
      let u='/api/set?sensor='+encodeURIComponent(s.id)+Q;
      keys.forEach(k=>u+='&'+k+'='+encodeURIComponent(inputs[k].value));
      fetch(u).then(r=>r.json()).then(j=>{if(j.error)alert(j.error)}).then(upd);
    };
    d.appendChild(b);root.appendChild(d);
  }
  return {root:root,st:st,rows:rows};
}

function refresh(c,s){
  c.st.textContent=s.ok?'OK':'NO DATA';
  c.st.className='st '+(s.ok?'good':'bad');
  s.measurements.forEach(m=>{
    const r=c.rows[m.key];if(!r)return;
    r.v.textContent=(m.value===null)?'--':(m.value+(m.unit?' '+m.unit:''));
    if(r.bar)r.bar.style.width=(m.value===null?0:m.value)+'%';
  });
}

async function upd(){
  try{
    const j=await(await fetch('/api/state')).json();
    document.getElementById('dev').textContent=
      j.device+' | '+j.net_mode+' '+j.ip+' | mqtt '+j.mqtt+' | up '+j.uptime_s+' s | boots '+j.boots+' | reset '+j.reset_reason+' | heap '+j.free_heap;
    const root=document.getElementById('cards');
    j.sensors.forEach(s=>{
      let c=cards[s.id];
      if(!c){c=build(s);cards[s.id]=c;root.appendChild(c.root)}
      refresh(c,s);
    });
    document.getElementById('conn').textContent='';
  }catch(e){document.getElementById('conn').textContent='no connection'}
}
function restart(){if(confirm('Reboot device?'))fetch('/api/restart?x=1'+Q)}
setInterval(upd,1000);upd();
</script></body></html>
)HTML";

#endif  // ESP32C5_WEB_UI_H
