#ifndef ESP32C5_WEB_CONFIG_H
#define ESP32C5_WEB_CONFIG_H

// Settings page: Wi-Fi client, optional static IP, MQTT.
// Loads /api/netconfig, saves with POST /api/netconfig, then the board reboots.
const char CONFIG_PAGE[] PROGMEM = R"HTML(
<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Settings</title>
<style>
body{font-family:sans-serif;background:#111;color:#eee;margin:0;padding:16px;max-width:520px}
fieldset{border:1px solid #333;border-radius:10px;margin-bottom:14px;padding:10px 14px}
legend{color:#8ab4f8}
label{display:block;margin:8px 0 2px;font-size:13px;color:#bbb}
input[type=text],input[type=password],input[type=number]{width:100%;box-sizing:border-box;padding:8px;background:#1c1c1c;color:#eee;border:1px solid #444;border-radius:6px}
button{padding:10px 18px;font-size:16px}
.hint{color:#999;font-size:12px}
.warn{color:#ffb74d;font-size:13px}
#stat{background:#1c1c1c;border-radius:8px;padding:8px;margin-bottom:12px;font-size:13px}
a{color:#8ab4f8}
</style></head><body>
<h2>Network &amp; MQTT</h2>
<div id="stat">loading...</div>
<div id="tokwarn" class="warn" style="display:none">No admin token is set: anyone on the network can change these settings. Set ADMIN_TOKEN in config.h.</div>

<fieldset><legend>Wi-Fi client</legend>
<p class="hint">Leave SSID empty to run as its own hotspot (192.168.4.1). With an SSID the board joins that network and the hotspot is switched off. If the network is not reachable the hotspot comes back automatically.</p>
<label>Network name (SSID)</label><input type="text" id="wifi_ssid" autocapitalize="none">
<label>Password</label><input type="password" id="wifi_pass">
<details><summary class="hint">Static IP (optional, empty = DHCP)</summary>
<label>IP address</label><input type="text" id="ip" placeholder="192.168.1.50">
<label>Gateway</label><input type="text" id="gw" placeholder="192.168.1.1">
<label>Subnet mask</label><input type="text" id="mask" placeholder="255.255.255.0">
<label>DNS</label><input type="text" id="dns" placeholder="192.168.1.1">
</details>
</fieldset>

<fieldset><legend>MQTT</legend>
<label><input type="checkbox" id="mqtt_enabled"> Enable MQTT (needs Wi-Fi client)</label>
<label>Server host / IP</label><input type="text" id="mqtt_host" autocapitalize="none">
<label>Port</label><input type="number" id="mqtt_port">
<label>User (optional)</label><input type="text" id="mqtt_user" autocapitalize="none">
<label>Password</label><input type="password" id="mqtt_pass">
<label>Topic prefix</label><input type="text" id="mqtt_prefix" autocapitalize="none">
<label>Publish interval (seconds)</label><input type="number" id="mqtt_interval">
</fieldset>

<button onclick="save()">Save &amp; reboot</button>
<p><a href="/" id="back">Back to dashboard</a></p>

<script>
const $=id=>document.getElementById(id);
const T=new URLSearchParams(location.search).get('token')||'';
const Q=T?('?token='+encodeURIComponent(T)):'';
$('back').href='/'+Q;
const ids=['wifi_ssid','ip','gw','mask','dns','mqtt_host','mqtt_port','mqtt_user','mqtt_prefix','mqtt_interval'];

async function load(){
  try{
    const r=await fetch('/api/netconfig'+Q);
    if(r.status==401){$('stat').textContent='Unauthorized: open this page with ?token=YOUR_TOKEN';return}
    const c=await r.json();
    ids.forEach(k=>$(k).value=c[k]);
    $('mqtt_enabled').checked=c.mqtt_enabled;
    $('wifi_pass').placeholder=c.wifi_pass_set?'(unchanged)':'';
    $('mqtt_pass').placeholder=c.mqtt_pass_set?'(unchanged)':'';
    $('tokwarn').style.display=c.token_set?'none':'block';
    $('stat').textContent='Mode: '+c.net_mode+' | IP: '+c.current_ip+' | MQTT: '+c.mqtt_state;
  }catch(e){$('stat').textContent='no connection'}
}

async function save(){
  const b=new URLSearchParams();
  ids.forEach(k=>b.append(k,$(k).value));
  b.append('wifi_pass',$('wifi_pass').value);
  b.append('mqtt_pass',$('mqtt_pass').value);
  b.append('mqtt_enabled',$('mqtt_enabled').checked?'1':'0');
  try{
    const r=await fetch('/api/netconfig'+Q,{method:'POST',body:b});
    const j=await r.json();
    if(j.error){alert(j.error);return}
    $('stat').textContent='Saved. The board is rebooting. Reconnect to the new network in about 30 seconds.';
  }catch(e){$('stat').textContent='Saved (connection closed while rebooting).'}
}
load();
</script></body></html>
)HTML";

#endif  // ESP32C5_WEB_CONFIG_H
