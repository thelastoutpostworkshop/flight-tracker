#pragma once

namespace tracker::portal {
constexpr char form[] = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Flight Tracker</title>
<style>
:root{color-scheme:dark;--bg:#071625;--panel:#112739;--muted:#abc4d8;--mint:#69e6ce;--edge:#304759}
*{box-sizing:border-box}body{margin:auto;max-width:37rem;padding:1rem;font:16px/1.4 system-ui,sans-serif;background:var(--bg);color:#f3f9ff}
header,nav,.row,.stats{display:flex;align-items:center;gap:.6rem}header{padding:.65rem 0 1rem}h1{font-size:1.45rem;margin:0}
header span{margin-left:auto}header span,small,p{color:var(--muted);font-size:.9rem}p{margin:.4rem 0 .8rem}
nav{border-bottom:1px solid var(--edge);margin-bottom:1rem}nav button{background:none;border:0;border-radius:0}
nav [aria-pressed=true]{color:var(--mint);border-bottom:3px solid}button,input,select{min-width:0;border-radius:.5rem;border:1px solid var(--edge);padding:.65rem;font:inherit;color:inherit;background:var(--bg);width:100%}
input,select{margin-top:.2rem}button{font-weight:650;cursor:pointer}
article,details{background:var(--panel);padding:1rem;margin-bottom:.75rem;border-radius:.8rem}
summary{cursor:pointer;font-weight:700}details[open] summary{margin-bottom:.75rem}
.row>*{flex:1;min-width:0}label{display:block;margin:.45rem 0}
input[type=checkbox]{margin:0 .35rem 0 0;width:1.1rem;height:1.1rem;vertical-align:text-bottom;accent-color:var(--mint)}
.check{padding:.4rem 0}.go{background:var(--mint);border:0;color:#052432}.go:disabled{opacity:.55}
footer{position:sticky;bottom:0;background:var(--bg);padding:.5rem 0}output{display:block;color:#ffd083;padding:.35rem 0}
[hidden]{display:none!important}a{color:var(--mint)}h2{font-size:1.1rem;margin:0 0 .5rem}
button:focus-visible,input:focus-visible,summary:focus-visible,select:focus-visible{outline:2px solid #ffbe60}
button[data-pos]{padding:.65rem .2rem;color:var(--mint)}progress{width:100%;accent-color:var(--mint)}
</style>
<header><svg width="32" height="32" viewBox="0 0 32 32" fill="none" stroke="#69e6ce" stroke-width="2"><circle cx="16" cy="16" r="14"/><circle cx="16" cy="16" r="8"/><path d="M16 16L26 6"/></svg>
<h1>Flight Tracker</h1><span>v0.6.0</span></header>
<nav><button aria-pressed="true" id="settingsTab">Settings</button><button aria-pressed="false" id="firmwareTab">Firmware</button></nav>
<form id="setup" method="post" action="/save" autocomplete="off">
<input type="hidden" name="token" value="@token">
<details open>
<summary>Wi-Fi</summary>
<label class="check"><input type="checkbox" name="keep">@keep</label>
<div id="wifi">
<p>Use a secured 2.4 GHz network.</p>
<label>Network name<input name="ssid" required maxlength="32" autocapitalize="none" spellcheck="false"></label>
<label>Password<input name="pass" type="password" required minlength="8" maxlength="64" autocomplete="new-password"></label>
</div></details>
<details open id="location">
<summary>Tracking location</summary>
<p>Pick an airport or enter decimal degrees. Use a minus sign for south or west.</p>
<div class="row">
<button type="button" data-pos="45.4706,-73.7408">YUL</button>
<button type="button" data-pos="43.6777,-79.6248">YYZ</button>
<button type="button" data-pos="51.4700,-0.4543">LHR</button>
<button type="button" data-pos="40.6413,-73.7781">JFK</button>
</div><div class="row">
<label>Latitude<input name="lat" type="number" step="any" min="-90" max="90" value="@lat" required></label>
<label>Longitude<input name="lon" type="number" step="any" min="-180" max="180" value="@lon" required></label>
</div>
<label>Display name<input name="label" maxlength="8" pattern="[A-Za-z0-9 \-]*" value="@label" placeholder="LOCAL"></label>
<small>Up to 8 letters, digits, spaces or hyphens. Live tracking sends these coordinates to <a href="https://adsb.fi/">adsb.fi</a>.</small>
</details>
<details><summary>Radar &amp; flights</summary>
<div class="row"><label>Start range<select name="zoom"></select></label>
<label>Auto cycle<select name="cycle"></select></label></div>
<label>Altitude filter<select name="altitude"></select></label>
<div id="radar"></div></details>
<details><summary>Display &amp; sleep</summary>
<div class="row"><label>Theme<select name="theme"></select></label>
<label>Brightness<select name="brightness"></select></label></div>
<div id="display"></div>
<label>Sleep<select name="sleep"></select></label>
<label>UTC offset<select name="utcOffset"></select></label>
<div class="row"><label>Night starts<select name="nightStart"></select></label>
<label>Night ends<select name="nightEnd"></select></label></div>
<p>Times use a fixed UTC offset. Adjust it for daylight saving time.</p>
</details>
<details><summary>Spotting alerts</summary><div id="spotting"></div>
<p>Sound needs a compatible speaker on the board.</p></details>
<footer><output role="status" id="saved"></output><button class="go">Save and restart</button></footer></form>
<article hidden id="updates">
<h2>Wireless update</h2>
<p>JC4827W543C &middot; 4 MB flash &middot; @slot</p>
<p>Choose <strong>flight-tracker.ino.bin</strong> from your own v0.6-compatible build. The tracker checks file integrity and compatibility. Only install files from a trusted source.</p>
<p>Keep the tracker powered. This restarts the device. Unsaved settings will be lost.</p>
<form id="update">
<label>Application file<input type="file" required name="image" accept=".bin"></label>
<label class="check"><input type="checkbox" required>I trust this firmware and want to install it.</label>
<progress hidden max="100" value="0"></progress>
<output role="status" id="state"></output><button class="go" @disabled>Install firmware</button>
</form></article>
<script>
const $=id=>document.getElementById(id), setup=$('setup'), f=setup.elements;
const cfg=@options, paired=@paired;
function menu(name,labels,min=0){
  labels.forEach((label,i)=>f[name].add(new Option(label,i+min)));
  f[name].value=cfg[name];
}
function check(section,name,label){
  const el=document.createElement('label'), input=document.createElement('input');
  el.className='check'; input.type='checkbox'; input.name=name; input.checked=!!cfg[name];
  el.append(input,label); $(section).append(el);
}
menu('zoom',['10 NM','25 NM','50 NM']);
menu('cycle',['Off','10 sec','20 sec','30 sec']);
menu('altitude',['All aircraft','Below 10,000 ft','10,000 to 25,000 ft','Above 25,000 ft']);
menu('theme',['Night','Day','Automatic']);
menu('brightness',['20%','40%','60%','80%','100%']);
menu('sleep',['Never','After 5 minutes','After 15 minutes','At night']);
menu('utcOffset',Array.from({length:27},(_,i)=>'UTC'+(i>=12?'+':'')+(i-12)),-12);
for(const field of ['nightStart','nightEnd']) menu(field,Array.from({length:24},(_,i)=>String(i).padStart(2,'0')+':00'));
check('radar','map','Geographical map');
check('radar','labels','Flight labels');
check('radar','trails','Flight trails');
check('radar','estimate','Estimate motion between reports');
check('display','metric','Metric units');
check('display','autoDim','Dim automatically at night');
check('spotting','alerts','Aircraft alerts');
check('spotting','sound','Audible alerts');
function setNetwork(){
  $('wifi').hidden=f.ssid.disabled=f.pass.disabled=f.keep.checked;
  $('location').hidden=!paired && f.keep.checked;
}
f.keep.checked=paired; f.keep.onchange=setNetwork; setNetwork();
for(const b of document.querySelectorAll('[data-pos]')) b.onclick=()=>{
  [f.lat.value,f.lon.value]=b.dataset.pos.split(',');
  f.label.value=b.textContent;
};
f.lat.oninput=f.lon.oninput=()=>{if(['YUL','YYZ','LHR','JFK'].includes(f.label.value)) f.label.value=''};
setup.addEventListener('invalid',e=>{const section=e.target.closest('details');if(section)section.open=true},true);
function tab(firmware){
  setup.hidden=firmware; $('updates').hidden=!firmware;
  $('settingsTab').setAttribute('aria-pressed',!firmware); $('firmwareTab').setAttribute('aria-pressed',firmware);
}
$('settingsTab').onclick=()=>tab(false); $('firmwareTab').onclick=()=>tab(true);
setup.onsubmit=async e=>{
  e.preventDefault();
  const button=setup.querySelector('.go');
  button.disabled=true; $('saved').value='Saving…';
  try{
    const res=await fetch('/save',{method:'POST',body:new URLSearchParams(new FormData(setup))});
    $('saved').value=await res.text();
    button.disabled=res.ok;
  }catch{$('saved').value='Connection lost. Check the tracker.';button.disabled=false}
};
const form=$('update'), state=$('state'), meter=form.querySelector('progress');
function progress(n){
  meter.hidden=false;meter.value=n;
  state.value=n===100?'Installed. Restarting…':(n<50?'Uploading… ':'Installing… ')+n+'%';
}
form.onsubmit=async e=>{
  e.preventDefault();
  const file=form.elements.image.files[0], button=form.querySelector('.go');
  if(!file || file.size<4096 || file.size>@capacity || file.size%16) {state.value='Check the application file size.';return}
  button.disabled=$('settingsTab').disabled=true;
  try{
    for(let i=0;i<file.size;i+=65536){
      progress(Math.floor(50*i/file.size));
      const res=await fetch('/update',{method:'POST',
        headers:{'Content-Type':'application/octet-stream','X-Session':f.token.value,'X-Offset':i,'X-Size':file.size},
        body:file.slice(i,i+65536)});
      if(!res.ok) throw new Error(await res.text());
    }
    progress(50);
    while(meter.value<100){
      await new Promise(done=>setTimeout(done,400));
      const res=await fetch('/progress',{cache:'no-store'}), data=await res.text();
      if(!res.ok) throw new Error(data);
      progress(Number(data));
    }
  }catch(error){state.value=error.message+' Check the tracker.';button.disabled=$('settingsTab').disabled=false}
};
</script></html>)HTML";
} // namespace tracker::portal
