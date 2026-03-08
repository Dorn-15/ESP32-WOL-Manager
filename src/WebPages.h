#pragma once

const char kDashboardHtml[] PROGMEM = R"rawliteral(
<!doctype html>
<html>
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width,initial-scale=1" />
  <title>ESP32 WOL Manager</title>
  <style>
    :root{--bg:#0f172a;--bg2:#1e293b;--card:#0b1220cc;--line:#ffffff24;--txt:#eef3fb;--muted:#9fb3c8;--ok:#34d399;--bad:#fb7185;--acc:#60a5fa}
    *{box-sizing:border-box}
    body{margin:0;color:var(--txt);font-family:"Trebuchet MS","Segoe UI",sans-serif;background:radial-gradient(circle at 20% 10%,#60a5fa33,transparent 35%),radial-gradient(circle at 80% 85%,#34d3992e,transparent 38%),linear-gradient(140deg,var(--bg),var(--bg2));min-height:100vh}
    main{width:min(1100px,94vw);margin:24px auto;display:grid;gap:14px}
    .head,.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:14px}
    .head h1{margin:0 0 4px;font-size:clamp(1.2rem,2.2vw,1.9rem)}
    .sub{color:var(--muted);font-size:.93rem}
    .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:14px}
    .card h2{margin:0 0 10px;font-size:1.04rem}
    .row{display:flex;flex-wrap:wrap;gap:8px}
    .pill{border:1px solid #ffffff35;border-radius:999px;padding:5px 10px;background:#ffffff0f;font-size:.84rem}
    .ok{border-color:#34d39999;background:#34d39926}.bad{border-color:#fb718599;background:#fb718526}
    .hist{display:grid;grid-template-columns:repeat(20,minmax(8px,1fr));gap:5px;margin-top:8px}.hist span{aspect-ratio:1;border-radius:4px;background:#ffffff1a;border:1px solid #ffffff22}.hist .up{background:#34d399}.hist .down{background:#fb7185}
    form{display:grid;gap:8px}.cols{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:8px}
    label{display:grid;gap:5px;color:var(--muted);font-size:.85rem}
    input{border-radius:9px;border:1px solid #ffffff35;background:#00000030;color:var(--txt);padding:8px 9px;outline:none}
    input:focus{border-color:var(--acc);box-shadow:0 0 0 2px #60a5fa44}
    input[type="checkbox"]{width:20px;height:20px;padding:0;accent-color:#60a5fa;border:0;background:transparent;box-shadow:none}
    button{border:0;border-radius:9px;padding:8px 11px;font-weight:700;cursor:pointer;background:linear-gradient(130deg,#60a5fa,#34d399);color:#071525}
    .alt{background:linear-gradient(130deg,#fbbf24,#fb7185);color:#fff}.danger{background:linear-gradient(130deg,#fb7185,#f43f5e);color:#fff}
    .actions{display:flex;flex-wrap:wrap;gap:8px}
    .device{border:1px solid var(--line);border-radius:11px;padding:9px;margin-bottom:8px;background:#ffffff06}
    .meta{color:var(--muted);font-size:.82rem;line-height:1.35;word-break:break-word}
    .msg{min-height:1.1rem;font-size:.86rem;color:var(--muted)}.msg.err{color:var(--bad)}.msg.ok{color:var(--ok)}
  </style>
</head>
<body>
<main>
  <section class="head">
    <h1>ESP32 Wake on LAN Manager</h1>
    <div class="sub">Configure ping policy, WOL devices and WiFi from one interface.</div>
  </section>

  <section class="grid">
    <article class="card">
      <h2>Runtime</h2>
      <div id="status" class="row"></div>
      <div id="hist" class="hist"></div>
      <div class="actions" style="margin-top:10px">
        <button id="wakeAll">Wake all</button>
        <button id="restart" class="alt">Restart</button>
      </div>
      <div id="runtimeMsg" class="msg"></div>
    </article>

    <article class="card">
      <h2>Network settings</h2>
      <form id="settingsForm">
        <div class="cols">
          <label>Ping target IP<input id="pingIp" required /></label>
          <label>Ping interval ms<input id="pingInterval" type="number" min="1000" max="600000" required /></label>
          <label>False pings before DOWN<input id="failThreshold" type="number" min="1" max="20" required /></label>
          <label>WOL retries<input id="wolRetry" type="number" min="1" max="20" required /></label>
          <label>WOL delay ms<input id="wolDelay" type="number" min="100" max="60000" required /></label>
          <label>Use static ESP IP (check)<input id="useStaticIp" type="checkbox" /></label>
          <label>ESP static IP<input id="espStaticIp" placeholder="192.168.1.50" /></label>
          <label>Gateway<input id="gatewayIp" placeholder="192.168.1.1" /></label>
          <label>Subnet mask<input id="subnetMask" placeholder="255.255.255.0" /></label>
        </div>
        <button type="submit">Save settings</button>
      </form>
      <div id="settingsMsg" class="msg"></div>
    </article>

    <article class="card">
      <h2>WOL devices</h2>
      <form id="deviceForm">
        <div class="cols">
          <label>Name<input id="devName" required /></label>
          <label>IP<input id="devIp" required /></label>
          <label>MAC<input id="devMac" required placeholder="AA:BB:CC:DD:EE:FF" /></label>
        </div>
        <button type="submit">Add device</button>
      </form>
      <div id="devices" style="margin-top:8px"></div>
      <div id="deviceMsg" class="msg"></div>
    </article>

    <article class="card">
      <h2>WiFi</h2>
      <form id="wifiForm">
        <div class="cols">
          <label>SSID<input id="wifiSsid" required /></label>
          <label>Password<input id="wifiPassword" type="password" /></label>
        </div>
        <button type="submit" class="alt">Save WiFi and restart</button>
      </form>
      <div id="wifiMsg" class="msg"></div>
    </article>
  </section>
</main>

<script>
const byId=id=>document.getElementById(id);
const msg=(id,t,cl="")=>{const e=byId(id);e.textContent=t||"";e.className="msg"+(cl?" "+cl:"");};
async function getJson(url){const r=await fetch(url,{cache:"no-store"});if(!r.ok)throw new Error(`HTTP ${r.status}`);return r.json();}
async function postForm(url,data){const body=new URLSearchParams(data);const r=await fetch(url,{method:"POST",headers:{"Content-Type":"application/x-www-form-urlencoded"},body});let p={};try{p=await r.json();}catch{}if(!r.ok||p.ok===false)throw new Error(p.message||`HTTP ${r.status}`);return p;}

function renderStatus(s){
  byId("status").innerHTML=[
    `<span class="pill ${s.networkState?"ok":"bad"}">${s.networkState?"Network UP":"Network DOWN"}</span>`,
    `<span class="pill">SSID: ${s.ssid||"-"}</span>`,
    `<span class="pill">IP: ${s.ip||"0.0.0.0"}</span>`,
    `<span class="pill">False count: ${s.consecutiveFails}</span>`,
    `<span class="pill">Target: ${s.targetIp}</span>`
  ].join("");
  const h=(Array.isArray(s.pingHistory)?s.pingHistory:[]).map(v=>`<span class="${v?"up":"down"}"></span>`).join("");
  byId("hist").innerHTML=h;
}

function renderDevices(items){
  if(!items.length){byId("devices").innerHTML="<div class='meta'>No device configured.</div>";return;}
  byId("devices").innerHTML=items.map(d=>`
    <div class="device">
      <div class="row" style="justify-content:space-between"><strong>${d.name}</strong><span class="pill ${d.state==="up"?"ok":"bad"}">${d.state}</span></div>
      <div class="meta">IP: ${d.ip}<br>MAC: ${d.mac}</div>
      <div class="actions" style="margin-top:7px">
        <button onclick="wakeOne(${d.id})">Wake</button>
        <button class="danger" onclick="removeDevice(${d.id})">Remove</button>
      </div>
    </div>
  `).join("");
}

async function loadConfig(){
  const c=await getJson('/api/config');
  byId('pingIp').value=c.settings.pingTargetIp||'';
  byId('pingInterval').value=c.settings.pingIntervalMs||5000;
  byId('failThreshold').value=c.settings.pingFailureThreshold||3;
  byId('wolRetry').value=c.settings.wolRetry||3;
  byId('wolDelay').value=c.settings.wolDelayMs||2000;
  byId('useStaticIp').checked=!!c.settings.useStaticIp;
  byId('espStaticIp').value=c.settings.staticIp||'';
  byId('gatewayIp').value=c.settings.gateway||'';
  byId('subnetMask').value=c.settings.subnet||'';
  byId('wifiSsid').value=(c.wifi&&c.wifi.ssid)?c.wifi.ssid:'';
}

async function loadRuntime(){
  const [s,d]=await Promise.all([getJson('/api/status'),getJson('/api/devices')]);
  renderStatus(s);renderDevices(d);
}

async function refreshAll(){await loadConfig();await loadRuntime();}

async function wakeOne(id){try{await postForm('/api/wake',{id:String(id)});msg('runtimeMsg','Wake packet sent','ok');}catch(e){msg('runtimeMsg',e.message,'err');}}
async function removeDevice(id){try{await postForm('/api/device/remove',{id:String(id)});msg('deviceMsg','Device removed','ok');await refreshAll();}catch(e){msg('deviceMsg',e.message,'err');}}

byId('settingsForm').addEventListener('submit',async e=>{
  e.preventDefault();msg('settingsMsg','');
  try{await postForm('/api/settings',{ping_ip:byId('pingIp').value.trim(),ping_interval:byId('pingInterval').value.trim(),fail_threshold:byId('failThreshold').value.trim(),wol_retry:byId('wolRetry').value.trim(),wol_delay:byId('wolDelay').value.trim(),use_static:byId('useStaticIp').checked?'1':'0',static_ip:byId('espStaticIp').value.trim(),gateway_ip:byId('gatewayIp').value.trim(),subnet_mask:byId('subnetMask').value.trim()});msg('settingsMsg','Settings saved','ok');await refreshAll();}catch(err){msg('settingsMsg',err.message,'err');}
});

byId('deviceForm').addEventListener('submit',async e=>{
  e.preventDefault();msg('deviceMsg','');
  try{await postForm('/api/device/add',{name:byId('devName').value.trim(),ip:byId('devIp').value.trim(),mac:byId('devMac').value.trim()});byId('devName').value='';byId('devIp').value='';byId('devMac').value='';msg('deviceMsg','Device added','ok');await refreshAll();}catch(err){msg('deviceMsg',err.message,'err');}
});

byId('wifiForm').addEventListener('submit',async e=>{
  e.preventDefault();msg('wifiMsg','');
  try{await postForm('/api/wifi',{ssid:byId('wifiSsid').value.trim(),password:byId('wifiPassword').value});msg('wifiMsg','WiFi saved. Restarting...','ok');}catch(err){msg('wifiMsg',err.message,'err');}
});

byId('wakeAll').addEventListener('click',async()=>{try{await postForm('/api/wake',{all:'1'});msg('runtimeMsg','Wake all sent','ok');}catch(e){msg('runtimeMsg',e.message,'err');}});
byId('restart').addEventListener('click',async()=>{try{await postForm('/api/restart',{});msg('runtimeMsg','Restart requested','ok');}catch(e){msg('runtimeMsg',e.message,'err');}});

refreshAll().catch(e=>msg('runtimeMsg',e.message,'err'));
setInterval(()=>loadRuntime().catch(e=>msg('runtimeMsg',e.message,'err')),3000);
</script>
</body>
</html>
)rawliteral";

const char kSetupHtml[] PROGMEM = R"rawliteral(
<!doctype html>
<html>
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width,initial-scale=1" />
  <title>ESP32 WiFi setup</title>
  <style>
    :root{--bg:#0f172a;--bg2:#1e293b;--card:#0b1220dd;--line:#ffffff26;--txt:#eef3fb;--muted:#9fb3c8;--ok:#34d399;--bad:#fb7185}
    *{box-sizing:border-box}
    body{margin:0;min-height:100vh;display:grid;place-items:center;padding:20px;color:var(--txt);font-family:"Trebuchet MS","Segoe UI",sans-serif;background:radial-gradient(circle at 20% 15%,#60a5fa33,transparent 40%),radial-gradient(circle at 75% 80%,#34d39933,transparent 35%),linear-gradient(145deg,var(--bg),var(--bg2))}
    .card{width:min(560px,95vw);background:var(--card);border:1px solid var(--line);border-radius:16px;padding:18px;display:grid;gap:10px}
    h1{margin:0;font-size:clamp(1.2rem,2.4vw,1.8rem)}
    p{margin:0;color:var(--muted);line-height:1.45}
    form{display:grid;gap:9px}
    label{display:grid;gap:5px;color:var(--muted);font-size:.88rem}
    input{border-radius:9px;border:1px solid #ffffff33;background:#00000030;color:var(--txt);padding:8px 9px;outline:none}
    button{border:0;border-radius:9px;padding:9px 11px;font-weight:700;background:linear-gradient(130deg,#60a5fa,#34d399);color:#071525;cursor:pointer}
    .msg{min-height:1.1rem;font-size:.88rem;color:var(--muted)}.msg.ok{color:var(--ok)}.msg.err{color:var(--bad)}
  </style>
</head>
<body>
  <section class="card">
    <h1>First WiFi configuration</h1>
    <p>Connect to this ESP32 access point, enter your WiFi credentials, then the board will restart and connect to your router.</p>
    <form id="setupForm">
      <label>SSID<input id="ssid" required /></label>
      <label>Password<input id="password" type="password" /></label>
      <button type="submit">Save and restart</button>
    </form>
    <div id="msg" class="msg"></div>
  </section>
  <script>
    const msg=(t,c="")=>{const e=document.getElementById('msg');e.textContent=t||'';e.className='msg'+(c?' '+c:'');};
    document.getElementById('setupForm').addEventListener('submit',async e=>{
      e.preventDefault();msg('');
      try{
        const body=new URLSearchParams({ssid:document.getElementById('ssid').value.trim(),password:document.getElementById('password').value});
        const r=await fetch('/api/wifi',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});
        const p=await r.json();if(!r.ok||p.ok===false)throw new Error(p.message||`HTTP ${r.status}`);
        msg('WiFi saved. Restarting...','ok');
      }catch(err){msg(err.message,'err');}
    });
  </script>
</body>
</html>
)rawliteral";
