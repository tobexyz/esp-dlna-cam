// The parts of the web page that are the camera's own: the tabs Live and Camera, the Device card of the System tab and the script of them. The rest of the page (styles, header, Wi-Fi tab,
// Maintenance card, the common script) is in esp-device-kit (web_page.h there).
#pragma once
#ifdef ARDUINO
#include <Arduino.h>
#endif

#include "web_page.h"

static const char kCamNav[] PROGMEM = R"HTML(<button data-t="live" class="on">Live</button><button data-t="camera">Camera</button>)HTML";
static const char kCamSections[] PROGMEM = R"HTML(<section id="live" class="on">
 <div class="card"><h2>Picture</h2>
  <img id="pic" alt="the camera" style="width:100%;max-width:640px;background:#000;border-radius:6px">
  <div class="row"><label></label><button class="b" id="go">Live</button><button class="b alt" id="snap">One picture</button></div>
  <small id="picnote"></small>
 </div>
 <div class="card"><h2>DLNA</h2><div id="dlna"></div>
  <small>Open the list of media servers in a DLNA app or player (a phone, a TV, VLC, Kodi) and choose <b>Live camera</b> (or <b>Camera snapshot</b> for one picture). The stream is Motion-JPEG: a player that cannot show it can take the address below.</small>
 </div>
 <div class="card"><h2>Camera</h2><div id="cam"></div></div>
 <div class="card"><h2>Device</h2><div id="dev"></div></div>
</section>
<section id="camera">
 <div class="card"><h2>Picture</h2>
  <div class="row"><label for="size">Size</label><select id="size"></select></div>
  <div class="row"><label for="quality">Quality (4 best, 63 smallest)</label><input id="quality" type="range" min="4" max="63"><output></output></div>
  <div class="row"><label for="fps">Pictures a second (at most)</label><input id="fps" type="range" min="1" max="25"><output></output></div>
  <div class="row"><label for="hmirror">Mirror</label><input id="hmirror" type="checkbox"></div>
  <div class="row"><label for="vflip">Flip</label><input id="vflip" type="checkbox"></div>
  <small>A larger size or a better quality needs more of the Wi-Fi: if the stream stutters, take a smaller size or a lower quality (a larger number).</small>
  <div class="msg" id="smsg"></div>
 </div>
</section>
)HTML";
static const char kCamDeviceCard[] PROGMEM = R"HTML(<div class="card"><h2>Device</h2>
  <div class="row"><label for="deviceName">Name</label><input id="deviceName" type="text" maxlength="40"></div>
  <div class="row"><label for="webPassword">Web password</label><input id="webPassword" type="password" maxlength="64" placeholder="unchanged" autocomplete="new-password"></div>
  <small>The user name is <b>admin</b>. The password protects this page and its settings; the stream and the DLNA list are open on the network.</small>
  <div class="row"><label></label><button class="b" id="dsave">Save</button><button class="b alt" id="dclear">Remove password</button></div>
  <div class="msg" id="dmsg"></div>
  <small>A new name applies to the DLNA list at once and to the host name after a restart.</small></div>
 )HTML";
static const char kCamScript[] PROGMEM = R"HTML(let S={},live=false,pend={},timer=null;
function fill(s){S=s;const z=$('size');if(!z.options.length)s.sizes.forEach(n=>z.add(new Option(n,n)));['size','quality','fps','hmirror','vflip','deviceName'].forEach(k=>{const e=$(k);if(!e||document.activeElement===e)return;if(e.type==='checkbox')e.checked=!!s[k];else e.value=s[k];const o=e.nextElementSibling;if(o&&o.tagName==='OUTPUT')o.textContent=s[k]});$('title').textContent=s.deviceName}
['size','quality','fps','hmirror','vflip'].forEach(k=>{const e=$(k);e.oninput=e.onchange=()=>{const v=e.type==='checkbox'?e.checked:(e.type==='range')?+e.value:e.value;const o=e.nextElementSibling;if(o&&o.tagName==='OUTPUT')o.textContent=v;pend[k]=v;clearTimeout(timer);timer=setTimeout(save,500)}});
async function save(){const p=pend;pend={};const r=await jpost('/api/settings',p);if(r.ok){msg('smsg','Saved','ok');fill(r.data.settings)}else msg('smsg',r.data.error||'Not saved','err')}
$('dsave').onclick=async()=>{const p={deviceName:$('deviceName').value};if($('webPassword').value)p.webPassword=$('webPassword').value;const r=await jpost('/api/settings',p);if(r.ok){msg('dmsg',r.data.needsRestart?'Saved. The host name changes after a restart.':'Saved','ok');$('webPassword').value='';fill(r.data.settings)}else msg('dmsg',r.data.error||'Not saved','err')};
$('dclear').onclick=async()=>{const r=await jpost('/api/settings',{webPassword:''});msg('dmsg',r.ok?'The web UI is open now':(r.data.error||'Not saved'),r.ok?'ok':'err');if(r.ok)fill(r.data.settings)};
function one(){$('pic').src='/api/snapshot.jpg?t='+Date.now()}
$('snap').onclick=()=>{setLive(false);one()};
function setLive(on){live=on;$('go').textContent=on?'Stop':'Live';if(on)$('pic').src='http://'+location.hostname+':81/stream';else $('pic').removeAttribute('src')}
$('go').onclick=()=>setLive(!live);
async function status(){try{const s=await jget('/api/status');const c=s.camera,d=s.dlna;
 $('dot').className='dot'+(c.found?' ok':'');$('connText').textContent=c.found?(c.viewers?c.viewers+' watching':'ready'):'no camera';
 kv('dlna',[['Name in the list',s.name+' (Live camera, Camera snapshot)'],['Announced',d.announced?'yes':'not yet'],['Stream (Motion-JPEG)',d.stream],['One picture',d.snapshot],['Description',d.location],['Control points','searches seen '+d.seen+', answered '+d.searches+', actions '+d.actions+', subscribed '+d.subscribers]]);
 kv('cam',[['Sensor',c.sensor||'–'],['State',c.error?c.error:c.running?'running':'asleep (nobody watches)'],['Size',c.width?c.width+'x'+c.height:'–'],['Pictures a second',c.fps],['Viewers',c.viewers+' of '+c.maxViewers],['Pictures taken',c.frames],['Dropped',c.dropped]]);
 kv('dev',[['Name',s.name],['Firmware',s.fw],['Network',s.wifi.ssid?s.wifi.ssid+' ('+s.wifi.rssi+' dBm)':(s.wifi.ap?'setup network '+s.wifi.ap:'–')],['Access point',s.wifi.bssid||'–'],['Address',s.wifi.ip],['Host name',s.wifi.host+'.local'],['Free memory',s.heap+' bytes'],['Free PSRAM',s.psram+' bytes'],['Uptime',Math.floor(s.uptime/60)+' min']]);
 $('wnow').textContent=s.wifi.ssid?'Connected to '+s.wifi.ssid:(s.wifi.ap?'Not connected. Setup network: '+s.wifi.ap:'Not connected');$('hostline').textContent=s.wifi.host+'.local'}catch(e){$('connText').textContent='no answer'}}
jget('/api/settings').then(fill);status();setInterval(status,2000);one();
)HTML";

static const kit::PageParts kCamPage = {"ESP DLNA Cam", kCamNav, kCamSections, kCamDeviceCard, kCamScript};
