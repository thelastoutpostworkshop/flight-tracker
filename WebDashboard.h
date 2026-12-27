#pragma once
#include "Traffic.h"
#include <ArduinoJson.h>

namespace tracker::portal {
// Stream rows into a caller-owned buffer. The document holds just one row at
// a time, even in a busy airspace with 64 aircraft. No absolute coordinates
// or settings records are included. An expired scan contains no positions.
inline size_t liveSnapshot(const View& v, int seconds, char* out, size_t capacity) {
  if (!out || capacity<3 || seconds<=0 || v.demo) return 0;
  const bool stale=v.status || !v.traffic || v.age>=30;
  const int count=stale ? 0 : v.count();
  JsonDocument record;
  record["label"]=v.label;
  record["age"]=v.age;
  record["stale"]=stale;
  record["range"]=v.range();
  record["metric"]=v.options.metric;
  record["fr"]=v.options.french;
  record["expires"]=seconds;
  auto rows=record["planes"].to<JsonArray>();
  if (!rows || record.overflowed()) return 0;
  size_t used=serializeJson(record,out,capacity);
  if (used<2 || used>=capacity) return 0;
  used-=2; // replace the closing ]} with the individual rows below
  for (int i=0;i<count;++i) {
    auto& a=v.at(i);
    auto row=record.to<JsonArray>();
    row.add(a.hex);
    row.add(a.callsign);
    row.add(a.registration);
    row.add(a.type);
    row.add(a.east);
    row.add(a.north);
    row.add(a.altitude);
    row.add(a.speed);
    row.add(a.track);
    row.add(a.rate);
    row.add(a.distance);
    if (record.overflowed() || row.size()!=11) return 0;
    if (i) out[used++]=',';
    used+=serializeJson(record,out+used,capacity-used);
    if (used>capacity-3) return 0;
  }
  out[used++]=']';
  out[used++]='}';
  out[used]=0;
  return used;
}

constexpr char form[] = R"HTML(<!doctype html>
<html lang="@lang"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Flight Tracker</title>
<style>
:root{color-scheme:dark;--bg:#071625;--panel:#112739;--muted:#abc4d8;--mint:#69e6ce;--edge:#304759}
*{box-sizing:border-box}body{margin:auto;max-width:37rem;padding:1rem;font:16px/1.4 system-ui,sans-serif;background:var(--bg);color:#f3f9ff}
header,.row{display:flex;align-items:center;gap:.6rem}header{padding:.65rem 0 1rem}h1{font-size:1.45rem;margin:0}
header span{margin-left:auto}header span,small,p{color:var(--muted);font-size:.9rem}p{margin:.4rem 0 .8rem}
button,input,select{min-width:0;border-radius:.5rem;border:1px solid var(--edge);padding:.65rem;font:inherit;color:inherit;background:var(--bg);width:100%}
input,select{margin-top:.2rem}button{font-weight:650;cursor:pointer}
details{background:var(--panel);padding:1rem;margin-bottom:.75rem;border-radius:.8rem}
summary{cursor:pointer;font-weight:700}details[open] summary{margin-bottom:.75rem}
.row>*{flex:1;min-width:0}label{display:block;margin:.45rem 0}
input[type=checkbox]{margin:0 .35rem 0 0;width:1.1rem;height:1.1rem;vertical-align:text-bottom;accent-color:var(--mint)}
.check{padding:.4rem 0}.go{background:var(--mint);border:0;color:#052432}.go:disabled{opacity:.55}
footer{position:sticky;bottom:0;background:var(--bg);padding:.5rem 0}output{display:block;color:#ffd083;padding:.35rem 0}
#done{flex:0 0 auto;width:auto;min-width:5rem;color:var(--mint)}
[hidden]{display:none!important}a{color:var(--mint)}
button:focus-visible,input:focus-visible,summary:focus-visible,select:focus-visible{outline:2px solid #ffbe60}
#backupHelp{font-size:.85rem}#watch{text-transform:uppercase}summary{min-height:1.8rem}
#zones{gap:.25rem}#zones button{padding:.65rem .1rem;font-size:.82rem;min-height:44px}
#zones #world{flex:1.25}#zones #maps{flex:.8}
@media(max-width:380px){#zones{display:grid;grid-template-columns:1fr 1fr}}
#zones [aria-pressed=true]{color:var(--mint);border-color:var(--mint);background:#123b43}
#airport,#country{margin:.4rem 0 0}#airport::placeholder{color:var(--muted)}
#found,#airChange{font-size:.86rem;overflow-wrap:anywhere}#found{color:var(--muted)}
#matches>div{display:flex;gap:.2rem;margin:.25rem 0}
#matches .choose{display:grid;grid-template-columns:3.5rem 1fr;align-items:center;text-align:left;padding:.6rem;gap:.35rem}
#matches .star{width:44px;flex:none;color:var(--muted);padding:0;font-size:1.35rem}
#matches .star[aria-pressed=true]{color:#ffd083}
#matches b{color:var(--mint)}#matches small{display:block;font-weight:400;font-size:.82rem}
#matches span{min-width:0;overflow-wrap:anywhere}#pages button{padding:.55rem .3rem;font-size:.85rem}
#pages button:disabled{opacity:.45}#pages{gap:.25rem;margin:.4rem 0}
</style>
<header><svg width="32" height="32" viewBox="0 0 32 32" fill="none" stroke="#69e6ce" stroke-width="2"><circle cx="16" cy="16" r="14"/><circle cx="16" cy="16" r="8"/><path d="M16 16L26 6"/></svg>
<h1>Flight Tracker</h1><span>v1.5.0</span></header>
<p id="lanNote" hidden></p>
<form id="setup" method="post" action="/save" autocomplete="off">
<details open id="network">
<summary>Wi-Fi</summary>
<label class="check"><input type="checkbox" name="keep">@keep</label>
<div id="wifi">
<p>Use a secured 2.4 GHz network.</p>
<label>Network name<input name="ssid" required maxlength="32" autocapitalize="none" spellcheck="false"></label>
<label>Password<input name="pass" type="password" required minlength="8" maxlength="64" autocomplete="new-password"></label>
</div></details>
<details open id="location">
<summary>Tracking location</summary>
<p id="homeHint">This sets your saved Home. If you select an airport here, it replaces Home when you save.</p>
<div class="row" id="zones">
<button type="button" id="favorites" aria-pressed="false">Favorites</button>
<button type="button" id="recent" aria-pressed="false">Recent</button>
<button type="button" id="maps" aria-pressed="false">Maps</button>
<button type="button" id="world" aria-pressed="true">Worldwide</button>
</div>
<select id="country" hidden></select>
<input type="search" id="airport" maxlength="80" autocomplete="off" autocapitalize="none" spellcheck="false" enterkeyhint="search" aria-controls="matches">
<input type="hidden" name="airFavorites" disabled>
<output id="airChange" role="status" hidden></output>
<output id="found" role="status" hidden></output>
<div id="matches"></div>
<div id="pages" class="row" hidden>
<button type="button" id="prevAir">Previous</button>
<button type="button" id="nextAir">Next</button>
<button type="button" id="closeAir">Close</button>
</div>
<p>Or enter decimal degrees. Use a minus sign for south or west.</p>
<div class="row">
<label>Latitude<input name="lat" type="number" step="any" min="-90" max="90" value="@lat" required></label>
<label>Longitude<input name="lon" type="number" step="any" min="-180" max="180" value="@lon" required></label>
</div>
<label>Display name<input name="label" maxlength="8" pattern="[A-Za-z0-9 \-]*" value="@label" placeholder="LOCAL"></label>
<small>Up to 8 letters, digits, spaces or hyphens. Leave blank for LOCAL. Live tracking sends these coordinates to <a href="https://adsb.fi/">adsb.fi</a>.</small>
</details>
<details><summary>Radar &amp; flights</summary>
<label>Units<select name="metric"></select></label>
<div class="row"><label>Start range<select name="zoom"></select></label>
<label>Auto cycle<select name="cycle"></select></label></div>
<label>Altitude filter<select name="altitude"></select></label>
<label>Aircraft category<select name="category"></select></label>
<div id="radar"></div></details>
<details><summary>Display, clock &amp; sleep</summary>
<div class="row"><label>Theme<select name="theme"></select></label>
<label>Brightness<select name="brightness"></select></label></div>
<div id="display"></div>
<label>Sleep<select name="sleep"></select></label>
<label>Main clock<select name="clockMode" aria-describedby="clockHint"></select></label>
<label id="fixedOffset" hidden>UTC offset<select name="utcOffset"></select></label>
<p id="clockHint" aria-live="polite"></p>
<div class="row"><label>Night starts<select name="nightStart"></select></label>
<label>Night ends<select name="nightEnd"></select></label></div>
</details>
<details><summary>Spotting alerts</summary><div id="spotting"></div>
<label>Watch aircraft type<input id="watch" maxlength="6" pattern="[A-Za-z0-9]{0,6}" name="watch" placeholder="A388" spellcheck="false"></label>
<label>Keep sightings<select name="retention"></select></label></details>
<details id="audio"><summary>Sound</summary>
<label>Speaker volume<select name="volume"></select></label>
<div id="sounds"></div>
<p>Set the volume to 0% to mute the tracker without changing your sound choices.</p></details>
<details><summary>Backup &amp; restore</summary>
<p id="backupHelp">Save the current form, including coordinates, to a private JSON file. Wi-Fi credentials, favorites and history are excluded.</p>
<button type="button" id="export">Download backup</button>
<label>Restore from backup<input id="restore" type="file" accept=".json,application/json"></label>
<output role="status" id="result"></output>
</details>
<footer><output role="status" id="saved"></output><div class="row">
<button class="go">Save and restart</button><button id="done" type="button" hidden>Done</button>
</div></footer></form>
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
menu('metric',cfg.french?['Aviation · pi, kt, NM','Métrique · m, km/h, km','Impérial · pi, mph, mi']:['Aviation · ft, kt, NM','Metric · m, km/h, km','Imperial · ft, mph, mi']);
f.metric.value=Number(cfg.metric||0);
menu('zoom',['','','']);
menu('cycle',['Off','10 sec','20 sec','30 sec']);
menu('altitude',['All aircraft','','','']);
function rangeLabels(){
  const mode=+f.metric.value,m=mode===1;
  [10,25,50].forEach((n,i)=>f.zoom.options[i].text=(n*[1,1.852,1.150779][mode]).toFixed(mode?1:0)+[' NM',' km',' mi'][mode]);
  const a=m?'3 048':'10 000',b=m?'7 620':'25 000',u=m?' m':cfg.french?' pi':' ft';
  const labels=cfg.french?['Sous '+a,a+' à '+b,'Plus de '+b]:['Below '+a,a+' to '+b,'Above '+b];
  labels.forEach((s,i)=>f.altitude.options[i+1].text=s+u);
}
f.metric.onchange=rangeLabels;rangeLabels();
menu('category',['All aircraft','Commercial','Cargo','General aviation','Helicopters','Other']);
menu('retention',['Session only','1 day','7 days','30 days']);
f.watch.value=cfg.watch;
menu('theme',['Night','Day','Automatic']);
menu('brightness',['20%','40%','60%','80%','100%']);
menu('volume',Array.from({length:11},(_,i)=>i?i*10+'%':'0% · Muted'));
menu('sleep',['Never','After 5 minutes','After 15 minutes','At night']);
menu('clockMode',cfg.french?['Auto · point suivi','Heure du domicile','Décalage UTC fixe']:
                            ['Auto · tracking location','Home time','Fixed UTC offset']);
for(let m=-720;m<=840;m+=15){
  const two=n=>String(n).padStart(2,'0'),a=Math.abs(m);
  f.utcOffset.add(new Option('UTC'+(m<0?'-':'+')+two(Math.floor(a/60))+':'+two(a%60),m));
}
// A single signed picker avoids ambiguous negative fractions. The board
// and backups use a floor hour plus positive minutes, e.g. -03:30 = -4 + 30m.
function clockOffset(){
  const m=+f.utcOffset.value,utcOffset=Math.floor(m/60);
  return {utcOffset,utcMinute:m-utcOffset*60};
}
function clockHint(){
  const mode=+f.clockMode.value;
  $('fixedOffset').hidden=mode!==2;
  $('clockHint').textContent=(cfg.french?[
    'L’heure suit l’aéroport ou les coordonnées que vous suivez, y compris les changements d’heure.',
    'L’heure suit votre domicile enregistré et ses changements d’heure, même si vous suivez un autre aéroport.',
    'Ce décalage reste fixe quand vous changez d’aéroport ou lors du passage à l’heure d’été.'
  ]:[
    'The clock follows the airport or coordinates you track, including daylight saving changes.',
    'The clock follows your saved Home and its daylight saving changes, even when you track another airport.',
    'This offset stays the same when you switch airports or daylight saving time changes.'
  ])[mode];
}
f.utcOffset.value=cfg.utcOffset*60+cfg.utcMinute;
f.clockMode.onchange=clockHint;clockHint();
for(const field of ['nightStart','nightEnd']) menu(field,Array.from({length:24},(_,i)=>String(i).padStart(2,'0')+':00'));
check('radar','autoZoom','Automatic zoom');
check('radar','map','Geographical map');
check('radar','labels','Flight labels');
check('radar','trails','Flight trails');
check('radar','estimate','Estimate motion between reports');
check('display','french',cfg.french?'Interface en français':'French interface');
check('display','autoDim','Dim automatically at night');
check('spotting','alerts','Aircraft alerts');
check('sounds','introSound','Intro sound');
check('sounds','confirmSound','Confirmation sounds');
check('sounds','sound','Audible alerts');
function setNetwork(){
  if(cfg.lan){f.keep.checked=true;return}
  $('wifi').hidden=f.ssid.disabled=f.pass.disabled=f.keep.checked;
  $('location').hidden=!paired && f.keep.checked;
  if($('location').hidden)closeSearch();
}
f.keep.checked=paired; f.keep.onchange=setNetwork; setNetwork();
// Only transfer these specific controls. Never serialize the whole form.
const fields=['metric','theme','brightness','sleep','altitude','zoom','cycle','clockMode','nightStart','nightEnd','category','retention','volume'];
const flags=['map','autoZoom','labels','trails','estimate','autoDim','french','alerts','sound','introSound','confirmSound'];
const keys=['version','label','lat','lon','watch','utcOffset','utcMinute',...fields,...flags];
const say=(en,fr)=>cfg.french?fr:en;
// The board serves the directory once. Filtering stays entirely on the phone.
const query=$('airport'), matches=$('matches'), found=$('found'), country=$('country');
const zones=['favorites','recent','maps','world'].map($);
query.placeholder=say('City, airport, IATA or ICAO','Ville, aéroport, IATA ou OACI');
query.setAttribute('aria-label',query.placeholder);
country.setAttribute('aria-label',say('Country or territory','Pays ou territoire'));
const fold=s=>s.normalize('NFD').replace(/[\u0300-\u036f]/g,'').toUpperCase().replace(/[^A-Z0-9]+/g,' ').trim();
const codes=s=>(s||'').split(' ').filter(Boolean);
const favorites=codes(cfg.airFavorites);
let initial=favorites.join(' ');
const recent=codes(cfg.airRecent).slice(0,10), mapped=new Set(codes(cfg.airMaps));
const locale=say('en','fr'), compare=new Intl.Collator(locale,{sensitivity:'base'}).compare;
const pageSize=6;
const savedCode=cfg.airportLabel?f.label.value:'';
let zone='world', catalog, pending, opened=false, hits=[], offset=0, autoCode=savedCode;
function decode(text){
  const rows=new Map(), countries=new Map();
  const names=Intl.DisplayNames && new Intl.DisplayNames([locale],{type:'region'});
  for(const line of text.split(/\r?\n/)){
    const [iata,icao,iso,city,name,lat,lon]=line.split('\t'),code=iata||icao;
    if(!/^[A-Z0-9]{3,4}$/.test(code||'') || !/^[A-Z]{2}$/.test(iso||'') ||
       !/^-?\d+(\.\d+)?$/.test(lat) || !/^-?\d+(\.\d+)?$/.test(lon) ||
       Math.abs(+lat)>90 || Math.abs(+lon)>180 || rows.has(code))continue;
    if(!countries.has(iso))countries.set(iso,{iso,label:names?.of(iso)||iso,count:0});
    const entry=countries.get(iso);
    ++entry.count;
    rows.set(code,{code,iata,icao,iso,city,name,lat,lon,place:fold(city||name),title:fold(name),region:fold(entry.label)});
  }
  if(!rows.size)throw Error();
  country.add(new Option(say('All countries','Tous les pays')+' · '+countries.size,''));
  for(const c of [...countries.values()].sort((a,b)=>compare(a.label,b.label)))
    country.add(new Option(c.label+' · '+c.count,c.iso));
  return rows;
}
function rank(a,q){
  if(!q || a.iata===q || a.icao===q)return 0;
  if(a.place===q)return 1;
  if(a.iata.startsWith(q) || a.icao.startsWith(q))return 2;
  if(a.place.startsWith(q))return 3;
  if(a.title.startsWith(q))return 4;
  if(a.place.includes(q)||a.title.includes(q))return 5;
  return a.iso===q||a.region.includes(q)?6:-1;
}
function closeSearch(){
  opened=false;
  query.value='';
  query.setCustomValidity('');
  country.value='';
  matches.replaceChildren();
  country.hidden=$('pages').hidden=found.hidden=true;
}
function choose(a){
  edited();
  closeSearch();
  f.lat.value=a.lat; f.lon.value=a.lon;
  autoCode=f.label.value=a.code;
  found.hidden=false;
  found.value=say('Selected ','Sélection ')+a.code+' · '+(a.city||a.name||a.iso);
}
function mark(star,code){
  const active=favorites.includes(code);
  star.textContent=active?'★':'☆';
  star.setAttribute('aria-label',say('Favorite airport ','Aéroport favori ')+code);
  star.setAttribute('aria-pressed',String(active));
}
function updateStars(){
  f.airFavorites.value=favorites.join(' ');
  f.airFavorites.disabled=f.airFavorites.value===initial;
  const note=$('airChange');
  note.hidden=f.airFavorites.disabled;
  note.value=say('Save settings to update favorites. Home stays the same.','Enregistrez les réglages pour modifier les favoris. La base reste inchangée.');
}
function toggleStar(star,code){
  const index=favorites.indexOf(code), note=$('airChange');
  note.hidden=false;
  if(index>=0)favorites.splice(index,1);
  else if(favorites.length<32)favorites.push(code);
  else {
    note.value=say('Remove a favorite first. The limit is 32.','Retirez un favori pour en ajouter un autre. Limite de 32.');
    return;
  }
  edited();
  updateStars();
  // Starring an airport never selects it as Home. Allow saving just the stars.
  query.setCustomValidity('');
  if(zone==='favorites'){
    hits=hits.filter(a=>a.code!==code);
    if(offset>=hits.length)offset=Math.max(0,offset-pageSize);
    renderHits();
  }else mark(star,code);
}
function renderHits(){
  matches.replaceChildren();
  const visible=hits.slice(offset,offset+pageSize), end=offset+visible.length;
  let hint=say('No matches. Try a different search or tab.','Aucun résultat. Modifiez la recherche ou changez d’onglet.');
  if(zone==='favorites'&&!favorites.length)hint=say('Tap ☆ beside an airport to add a favorite.','Touchez ☆ pour ajouter un aéroport aux favoris.');
  if(zone==='recent'&&!recent.length)hint=say('Your last 10 tracked airports will appear here.','Vos 10 derniers aéroports suivis apparaîtront ici.');
  if(zone==='world'&&!country.value&&!fold(query.value))hint=say('Choose a country or search worldwide.','Choisissez un pays ou recherchez dans le monde entier.');
  found.value=hits.length?(offset+1)+'–'+end+say(' of ',' sur ')+hits.length:hint;
  for(const a of visible){
    const wrap=document.createElement('div'), star=document.createElement('button');
    const row=document.createElement('button'), id=document.createElement('b'), sub=document.createElement('small'), place=document.createElement('span');
    row.type=star.type='button';
    row.className='choose'; star.className='star';
    id.textContent=a.code;
    if(a.icao && a.icao!==a.code){
      const icao=document.createElement('small'); icao.textContent=a.icao; id.append(icao);
    }
    place.textContent=(a.city||a.name||a.code)+' · '+a.iso;
    sub.textContent=a.city?a.name:'';
    place.append(sub); row.append(id,place);
    row.onclick=()=>choose(a);
    mark(star,a.code);
    star.onclick=()=>toggleStar(star,a.code);
    wrap.append(row,star);matches.append(wrap);
  }
  $('prevAir').disabled=!offset;
  $('nextAir').disabled=end>=hits.length;
  $('prevAir').hidden=$('nextAir').hidden=hits.length<=pageSize;
}
function loadDirectory(){
  if(!pending)pending=fetch('/airports.tsv').then(async res=>{
    if(!res.ok)throw Error();
    catalog=decode(await res.text());
  }).finally(()=>pending=null);
  return pending;
}
async function restoredCode(label){
  const code=label.trim().toUpperCase();
  if(!/^[A-Z0-9]{3,4}$/.test(code))return '';
  if(code===savedCode)return label;
  // Backups contain a display name, not a flag indicating its origin.
  // Preserve custom labels unless the actual directory confirms the code.
  if(!catalog)try{await loadDirectory()}catch{return ''}
  if(catalog.has(code))return label;
  for(const a of catalog.values())if(a.icao===code)return label;
  return '';
}
async function searchAirports(){
  opened=true;
  query.setCustomValidity(query.value.trim()?say('Select an airport or clear the search.','Choisissez un aéroport ou effacez la recherche.'):'');
  found.hidden=$('pages').hidden=false;
  if(!catalog){
    $('prevAir').disabled=$('nextAir').disabled=true;
    found.value=say('Loading airports…','Chargement des aéroports…');
    try{
      await loadDirectory();
    }catch{
      if(opened)found.value=say('Directory unavailable. Try again or enter coordinates.','Liste indisponible. Réessayez ou entrez les coordonnées.');
      return;
    }
  }
  if(!opened)return;
  country.hidden=zone!=='world';
  const q=fold(query.value);
  const subset=zone==='favorites'?favorites:zone==='recent'?recent:null;
  hits=[];
  if(zone!=='world'||country.value||q){
    for(const a of subset?subset.map(code=>catalog.get(code)):catalog.values()){
      if(!a || zone==='maps'&&!mapped.has(a.code) || zone==='world'&&country.value&&a.iso!==country.value)continue;
      const score=rank(a,q);
      if(score<0)continue;
      a.score=score;
      hits.push(a);
    }
    hits.sort((a,b)=>a.score-b.score || (subset?0:compare(a.place,b.place)||compare(a.code,b.code)));
  }
  offset=0;
  renderHits();
}
for(const button of zones)button.onclick=()=>{
  zone=button.id;
  country.value='';
  for(const b of zones)b.setAttribute('aria-pressed',String(b===button));
  return searchAirports();
};
country.onchange=()=>{query.value='';return searchAirports()};
query.onfocus=query.oninput=searchAirports;
query.onkeydown=e=>{
  if(e.key==='Enter'){e.preventDefault();query.blur()}
  if(e.key==='Escape')closeSearch();
};
$('closeAir').onclick=closeSearch;
$('prevAir').onclick=()=>{offset-=pageSize;renderHits()};
$('nextAir').onclick=()=>{offset+=pageSize;renderHits()};
f.lat.oninput=f.lon.oninput=()=>{
  closeSearch();
  if(f.label.value===autoCode) f.label.value='';
  autoCode='';
};
f.label.oninput=()=>{closeSearch();autoCode=''};
const invalid=say('Invalid tracker settings.','Réglages non valides.');
function verify(b){
  // Old backups had a Montréal switch and a whole-hour manual offset.
  if(typeof b.eastern==='boolean' && !('clockMode' in b) && !('utcMinute' in b)){
    b.clockMode=b.eastern?0:2;
    b.utcMinute=0;
    delete b.eastern;
  }
  // Backups made before volume controls used only the alerts switch.
  if(!Object.prototype.hasOwnProperty.call(b,'volume') && !Object.prototype.hasOwnProperty.call(b,'introSound')){
    b.volume=+f.volume.value;
    b.introSound=f.introSound.checked;
  }
  if(!Object.prototype.hasOwnProperty.call(b,'confirmSound'))b.confirmSound=f.confirmSound.checked;
  if(!Object.prototype.hasOwnProperty.call(b,'metric'))b.metric=+f.metric.value;
  if(typeof b.metric==='boolean')b.metric=+b.metric;
  const bounded=(v,n)=>Number.isFinite(v) && Math.abs(v)<=n;
  if(!b || b.version!=='flight-tracker/1' || Object.keys(b).length!==keys.length ||
     !keys.every(k=>Object.prototype.hasOwnProperty.call(b,k)) ||
     typeof b.label!=='string' || !/^[A-Za-z0-9 \-]{0,8}$/.test(b.label) ||
     typeof b.watch!=='string' || !/^[A-Za-z0-9]{0,6}$/.test(b.watch) ||
     !bounded(b.lat,90) || !bounded(b.lon,180) ||
     !Number.isInteger(b.utcOffset) || b.utcOffset< -12 || b.utcOffset>14 ||
     ![0,15,30,45].includes(b.utcMinute) || (b.utcOffset===14 && b.utcMinute!==0) ||
     !fields.every(k=>Number.isInteger(b[k]) && Array.from(f[k].options).some(o=>Number(o.value)===b[k])) ||
     !flags.every(k=>typeof b[k]==='boolean')) throw Error(invalid);
}
$('export').onclick=()=>{
  try {
    const b={version:'flight-tracker/1',label:f.label.value,lat:f.lat.valueAsNumber,lon:f.lon.valueAsNumber,watch:f.watch.value.toUpperCase(),...clockOffset()};
    for(const k of fields) b[k]=Number(f[k].value);
    for(const k of flags) b[k]=f[k].checked;
    verify(b);
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([JSON.stringify(b,null,2)],{type:'application/json'}));
    a.download='flight-tracker.json';
    document.body.append(a);a.click();a.remove();
    setTimeout(()=>URL.revokeObjectURL(a.href),60000);
    $('result').value=say('Backup prepared. Keep it private.','Copie prête. Gardez ce fichier privé.');
  }catch{$('result').value=invalid}
};
$('restore').onchange=async e=>{
  const file=e.target.files[0];
  e.target.value='';
  if(!file)return;
  try {
    const revision=changes;
    if(file.size>4096)throw Error(invalid);
    const b=JSON.parse(await file.text());
    verify(b);
    const code=await restoredCode(b.label);
    if(revision!==changes || busy || expired)return;
    edited();
    closeSearch(); autoCode=code;
    for(const k of ['label','watch',...fields]) f[k].value=b[k];
    f.utcOffset.value=b.utcOffset*60+b.utcMinute;
    clockHint();
    for(const k of ['lat','lon']) f[k].value=b[k].toFixed(6);
    for(const k of flags) f[k].checked=b[k];
    rangeLabels();
    $('result').value=cfg.lan?say('Review the restored settings before saving.','Vérifiez les réglages avant de les enregistrer.'):say('Review the restored settings, then save and restart.','Vérifiez les réglages, puis enregistrez et redémarrez.');
  }catch{$('result').value=invalid}
};
setup.addEventListener('invalid',e=>{const section=e.target.closest('details');if(section)section.open=true},true);
const saveButton=setup.querySelector('.go'), done=$('done'), saved=$('saved');
let expireTimer, expired=false, busy=false, changes=0;
function edited(){
  ++changes;
  if(!busy && !expired && cfg.lan){done.hidden=true;saved.value=''}
}
setup.addEventListener('input',e=>{if(e.target.name)edited()});
function expire(){
  expired=true;
  if(busy)return;
  done.hidden=saveButton.disabled=true;
  saved.value=say('Session ended. Open More → Wi-Fi on the tracker and reload this page.','Session terminée. Ouvrez Plus → Wi-Fi sur l’appareil et rechargez cette page.');
}
if(cfg.lan){
  f.keep.hidden=true;setup.prepend(f.keep);
  $('network').remove();
  $('lanNote').hidden=false;
  $('lanNote').textContent=say('To switch networks, tap Change Wi-Fi on the tracker.','Pour changer de réseau, touchez « Changer de Wi-Fi » sur l’appareil.');
  saveButton.textContent=say('Save settings','Enregistrer les réglages');
  done.textContent=say('Done','Terminé');
  if(cfg.applied){
    done.hidden=false;
    saved.value=saveMessage();
  }
  if(Number.isFinite(cfg.remaining))expireTimer=setTimeout(expire,cfg.remaining);
}
function saveMessage(){
  return say('Saved. Keep editing or tap Done to return to Radar.','Réglages enregistrés. Modifiez-les ou touchez Terminé pour revenir au radar.');
}
async function sendSettings(finish){
  if(busy || expired || saveButton.disabled || (finish && done.hidden))return;
  const revision=changes, controller=new AbortController();
  const timeout=setTimeout(()=>controller.abort(),10000);
  busy=saveButton.disabled=done.disabled=true;
  if(!finish)done.hidden=true;
  saved.value=finish?say('Closing…','Fermeture…'):say('Saving…','Enregistrement…');
  let closed=false;
  try{
    if(cfg.lan)f.keep.checked=true;
    const body=new URLSearchParams(finish?undefined:new FormData(setup));
    if(!finish)for(const [name,value] of Object.entries(clockOffset()))body.set(name,value);
    const headers={'X-Flight-Tracker':'1','X-Setup-Start':String(cfg.started)};
    setup.inert=true;
    const res=await fetch(finish?'/done':'/save',{method:'POST',headers,body,signal:controller.signal});
    const result=await res.text();
    if(!res.ok){
      if(cfg.lan && res.status===403)expired=true;
      saved.value=result;
    }else if(finish){
      clearTimeout(expireTimer);
      closed=setup.hidden=true;
      $('lanNote').textContent=say('Dashboard closed. Your settings are saved.','Tableau de bord fermé. Réglages enregistrés.');
    }else if(cfg.lan){
      // Reload the saved form from the board so every menu, country name
      // and message follows a language change within the same session.
      if(!!cfg.french!==body.has('french')){
        closed=true;
        location.replace('/');
        return;
      }
      if(body.has('airFavorites'))initial=body.get('airFavorites');
      updateStars();
      const history=res.headers.get('X-Recent-Airports');
      if(history!==null){
        recent.splice(0,recent.length,...codes(history));
        if(opened && zone==='recent')searchAirports();
      }
      done.hidden=revision!==changes;
      saved.value=done.hidden?say('New changes need saving.','Enregistrez les nouvelles modifications.'):saveMessage();
    }else{
      closed=true;
      saved.value=say(result,'Enregistré. Redémarrage… Reconnectez votre téléphone au réseau habituel.');
    }
  }catch{
    saved.value=say('No reply. Check that Wi-Fi setup is open and reload this page.','Aucune réponse. Vérifiez que les réglages Wi-Fi sont ouverts et rechargez cette page.');
  }finally{
    clearTimeout(timeout);
    busy=setup.inert=false;
    saveButton.disabled=done.disabled=closed;
    if(expired && !closed)expire();
  }
}
setup.onsubmit=e=>{e.preventDefault();return sendSettings(false)};
done.onclick=()=>sendSettings(true);
if(cfg.french){
  document.documentElement.lang='fr-CA';
  const fr={
    'Keep saved Wi-Fi':'Garder le réseau enregistré',
    'Stay in demo mode':'Garder le mode démo','Network name':'Nom du réseau','Password':'Mot de passe',
    'Use a secured 2.4 GHz network.':'Utilisez un réseau sécurisé à 2,4 GHz.',
    'Tracking location':'Point de suivi','Favorites':'Favoris','Recent':'Récents','Maps':'Cartes',
    'This sets your saved Home. If you select an airport here, it replaces Home when you save.':'Modifiez votre point de base ici. Si vous choisissez un aéroport, il devient votre base à l’enregistrement.',
    'Worldwide':'Monde','Previous':'Précédent','Next':'Suivant','Close':'Fermer',
    'Or enter decimal degrees. Use a minus sign for south or west.':'Ou entrez les coordonnées en degrés décimaux. Les valeurs sud et ouest sont négatives.',
    'Display name':'Nom affiché','Up to 8 letters, digits, spaces or hyphens. Leave blank for LOCAL. Live tracking sends these coordinates to':'8 caractères, chiffres, espaces ou traits d’union. Laissez vide pour utiliser LOCAL. Le suivi envoie ces coordonnées à',
    'Radar & flights':'Radar et vols','Start range':'Portée initiale','Auto cycle':'Défilement','Off':'Désactivé',
    'Altitude filter':'Filtre d’altitude','All aircraft':'Tous les appareils',
    'Aircraft category':'Catégorie','General aviation':'Aviation générale','Cargo':'Fret','Helicopters':'Hélicoptères','Other':'Autres',
    'Automatic zoom':'Zoom automatique','Geographical map':'Carte géographique','Flight labels':'Étiquettes des vols','Flight trails':'Traces',
    'Estimate motion between reports':'Estimer le mouvement entre les relevés','Display, clock & sleep':'Écran, horloge et veille','Theme':'Thème','Brightness':'Luminosité',
    'Night':'Nuit','Day':'Jour','Automatic':'Automatique','Main clock':'Horloge principale',
    'Units':'Unités','Dim automatically at night':'Réduire la luminosité la nuit','Sleep':'Mise en veille',
    'Never':'Jamais','After 5 minutes':'Après 5 minutes','After 15 minutes':'Après 15 minutes','At night':'La nuit',
    'UTC offset':'Décalage UTC','Night starts':'Début de nuit','Night ends':'Fin de nuit','Spotting alerts':'Alertes',
    'Aircraft alerts':'Alertes de passage','Audible alerts':'Alertes sonores','Watch aircraft type':'Type à surveiller',
    'Keep sightings':'Historique','Session only':'Session seulement','1 day':'1 jour','7 days':'7 jours','30 days':'30 jours',
    'Sound':'Son','Speaker volume':'Volume du haut-parleur','0% · Muted':'0% · Muet','Intro sound':'Son au démarrage',
    'Confirmation sounds':'Sons de confirmation',
    'Set the volume to 0% to mute the tracker without changing your sound choices.':'Réglez le volume à 0 % pour couper le son sans modifier vos préférences.',
    'Backup & restore':'Sauvegarde et restauration','Download backup':'Télécharger la copie','Restore from backup':'Restaurer une copie',
    'Save the current form, including coordinates, to a private JSON file. Wi-Fi credentials, favorites and history are excluded.':'Le fichier JSON privé contient les réglages et les coordonnées. Il exclut le réseau Wi-Fi, les favoris et l’historique.',
    'Save and restart':'Enregistrer et redémarrer'
  };
  const nodes=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT);
  while(nodes.nextNode()){
    const n=nodes.currentNode,key=n.nodeValue.trim();
    if(Object.prototype.hasOwnProperty.call(fr,key))n.nodeValue=n.nodeValue.replace(key,fr[key]);
  }
}
</script></html>)HTML";

// Served from flash. No map requests, external scripts or persistent login.
constexpr char livePage[] = R"VIEW(<!doctype html>
<html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Flight Tracker · Live</title>
<style>
:root{color-scheme:dark;--bg:#061523;--panel:#102638;--ink:#f4faff;--mute:#a3bfd4;--mint:#68edd1;--gold:#ffbf5e;--edge:#244358}
*{box-sizing:border-box}body{margin:0 auto;max-width:58rem;padding:0 1rem 2rem;color:var(--ink);background:var(--bg);font:16px/1.4 system-ui,sans-serif;font-variant-numeric:tabular-nums}
[hidden]{display:none!important}header,.row{display:flex;align-items:center;gap:.6rem;justify-content:space-between}
header{padding:1.1rem 0}h1,h2,p{margin:0}h1{font-size:1.25rem}h2{font-size:1.05rem}
b,strong{color:var(--mint)}small,span,label,p{color:var(--mute);font-size:.87rem}button,input{font:inherit;color:inherit;border-radius:.65rem;padding:.75rem;border:1px solid var(--edge);background:var(--bg);width:100%}
input{min-width:0}button{cursor:pointer;font-weight:650;touch-action:manipulation}button:focus-visible,input:focus-visible{outline:2px solid var(--gold)}
article{background:var(--panel);padding:1rem;border-radius:1rem}#login{max-width:25rem;margin:9vh auto 0;display:grid;gap:.85rem;padding:1.4rem}
#title{color:var(--mint);font-size:1.3rem}#intro{font-size:1rem;color:var(--ink)}
output{color:var(--gold)}output:empty{display:none}.top{border-bottom:1px solid var(--edge);padding:0 0 .8rem}
main{display:grid;gap:1.5rem;margin-top:1rem}svg{width:100%;display:block;margin:auto;max-height:45vh;touch-action:manipulation}
svg text{fill:var(--mute);font-size:12px;text-anchor:middle}#blips g{cursor:pointer}
#detail{display:grid;gap:.7rem;touch-action:pan-y pinch-zoom;overflow-wrap:anywhere}
#detail strong{font-size:1.4rem;color:var(--gold)}
#detail small{display:block;font-size:.76rem}
#values{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));font-size:.9rem;gap:.62rem .3rem}
#values .wide{grid-column:1/-1}
#collapse,#closePhoto{margin:0;padding:0;width:2.5rem;height:2.5rem;flex-shrink:0;color:var(--mute);font-size:1.4rem}
#closePhoto{width:2.75rem;height:2.75rem}
#identity{margin-left:auto;text-align:right}
#more{padding:.55rem;font-size:.9rem;color:var(--mint)}
#tabs{display:grid;grid-template-columns:repeat(4,1fr);margin:0 -.4rem;border-bottom:1px solid var(--edge)}
#tabs button{font-size:clamp(.71rem,3.32vw,.86rem);background:none;border:none;color:var(--mute);border-radius:0;padding:0;height:2.7rem}
#tabs [aria-selected=true]{color:var(--mint);border-bottom:3px solid}
#sheet{display:grid;gap:.72rem}
#hero{display:flex;gap:.75rem;align-items:center}
#hero div{flex:1;min-width:0}
#hero img{display:block;width:100%;border-radius:.5rem}
#hero a{color:var(--mute);font-size:.73rem;display:block}
#hero a.site,#preview a.site{color:var(--mint);text-decoration:none}
#hero a.site{padding-top:.3rem;min-height:44px}
a.site b{display:block;text-decoration:underline;text-underline-offset:.14em}
#enlarge{display:block;position:relative;padding:0;border:none;cursor:zoom-in}
#enlarge:after{content:"+";position:absolute;right:.35rem;bottom:.35rem;background:#061523dc;border:1px solid;border-radius:50%;width:1.4rem;line-height:1.4rem}
#flight{display:grid;grid-template-columns:1fr auto 1fr;align-items:center;gap:.25rem}
#flight button{padding:.38rem;min-height:3.5rem;height:100%;border-color:#40756f}
#flight button:hover{background:#153b44}
#flight b{font-size:1.15rem}#flight b:after{content:" ›"}
#flight small{font-weight:450}
dialog{width:min(92%,23rem);background:var(--panel);color:var(--ink);border:1px solid var(--edge);border-radius:1rem;overflow-wrap:anywhere}
dialog::backdrop{background:#020c18bf}
dialog p{margin:.65rem 0 1rem}dialog button{margin-top:.5rem}
html:has(#preview[open]){overflow:hidden}
#preview{width:100%;height:100vh;height:100dvh;max-width:none;max-height:none;padding:0;border:none;border-radius:0;background:#020c18}
#preview[open]{display:grid;grid-template-rows:auto minmax(0,1fr) auto}
#preview .row{padding:.5rem 1rem}
#preview img{width:100%;height:100%;object-fit:contain;cursor:zoom-out}
#preview a{padding:1rem;width:fit-content;margin:auto;color:var(--mute)}
#send{color:#052134;background:var(--mint)}#send:disabled{opacity:.65}
#sheet svg{background:var(--bg);border-radius:.5rem;max-height:6.5rem}
#note{font-size:.8rem;color:var(--mute)}
#note:empty,#hero:empty{display:none}
.radar:has(#more[hidden])>svg{max-height:32vh}
#hero.route{display:grid;gap:.4rem}
#values.more{grid-template-columns:repeat(3,minmax(0,1fr))}
#values small{overflow-wrap:normal}
#sheet #values.more div{font-size:.88rem}
main>*{min-width:0}
#rows{margin-top:.8rem;display:grid;gap:.45rem}#rows button{display:grid;align-items:center;gap:.5rem;grid-template-columns:1.2fr 1fr 1fr;text-align:left;background:var(--panel);border-color:transparent}
#rows button span{text-align:right;font-weight:500}#rows [aria-pressed=true]{border-color:var(--gold);color:var(--gold)}
#rows small{display:block;font-weight:450}#lock{background:none;border:none;width:auto;color:var(--mint);font-size:.9rem;padding:.5rem}
#search{max-width:45%;font-size:1rem;padding:.55rem}footer{text-align:center;padding:1.5rem 0}
#location{overflow-wrap:anywhere}#age{white-space:nowrap;margin-left:auto}
#historyToggle,#timeline button{min-height:44px;font-size:.9rem;padding:.58rem}
#historyToggle{width:auto;color:var(--mint);white-space:nowrap}
#timeline{display:grid;gap:.85rem;max-width:34rem;margin:1rem auto}
#timeline .row>*{min-width:0}#timeline button:disabled{opacity:.45;cursor:default}
#timeline [aria-pressed=true],#playPass{color:#071525;background:var(--mint)}
#passes{display:grid;gap:.6rem}
#passes button{display:grid;gap:.4rem .6rem;align-items:center;text-align:left;grid-template-columns:4rem minmax(0,1fr) minmax(0,1.4fr);background:var(--panel);overflow-wrap:anywhere}
#passes small{display:block;font-weight:450}#passes time{color:var(--mint)}
#passes button>:last-child{text-align:right;color:var(--gold)}
#timeline #passPage{text-align:center;min-width:4rem}
#replay{display:grid;gap:.75rem;padding:.85rem}
#replay svg{max-height:38vh;background:var(--bg);border-radius:.65rem}
#scrub{padding:0;min-height:36px;accent-color:var(--gold)}
#passName{color:var(--gold);overflow-wrap:anywhere}#timeline time{white-space:nowrap}
#timeline #reloadPasses{width:auto;color:var(--mint)}
#readings{text-align:center;font-size:.94rem}
@media(min-width:760px){main{grid-template-columns:1fr 1fr}.radar{position:sticky;top:1rem;align-self:start}svg{max-height:60vh}}
@media(max-width:390px){#values{grid-template-columns:1fr 1fr}#rows button{font-size:.92rem;padding:.6rem}#rows button span{font-size:.8rem}}
</style>
<header><h1>Flight Tracker</h1><button hidden id="lock"></button></header>
<article id="login">
<h2 id="title"></h2>
<p id="intro"></p>
<output role="status" id="warning"></output>
</article>
<section hidden id="view">
<div class="row top"><b id="location"></b><span id="age"></span><button id="historyToggle" aria-controls="timeline"></button></div>
<section id="timeline" hidden aria-labelledby="passHeading">
<div class="row"><h2 id="passHeading"></h2><button id="reloadPasses"></button></div>
<div class="row" id="passFilter"><button id="overheadOnly"></button><button id="allPasses"></button></div>
<div class="row" id="passWindow"><button>15 min</button><button>30 min</button><button>60 min</button></div>
<p id="passHint"></p>
<output role="status" id="passStatus"></output>
<div id="passes"></div>
<div class="row" id="passNav" hidden><button id="passPrev"></button><span id="passPage"></span><button id="passNext"></button></div>
<article id="replay" hidden>
<div class="row"><h2 id="passName"></h2><time id="passTime"></time></div>
<svg id="trailPlot" viewBox="-155 -122 310 244" role="img"></svg>
<div id="readings"></div>
<input id="scrub" type="range" min="0" step="1">
<div class="row"><button id="playPass"></button><button id="closestPass"></button></div>
<p id="trailHint"></p>
</article>
</section>
<main id="current">
<div class="radar">
<svg viewBox="-150 -150 300 300">
<g fill="none" stroke="#204256">
<circle r="126" fill="#0b2031"/><circle r="84"/><circle r="42"/>
<path d="M0 -126V126M-126 0H126M-89 -89L89 89M-89 89L89 -89" stroke-dasharray="3 5"/>
<circle r="3" stroke="#68edd1" fill="#061523"/></g>
<text y="-135">N</text><text x="141" y="4">E</text><text y="144">S</text><text x="-141" y="4" id="west">W</text>
<g id="blips"></g></svg>
<article id="detail"><div class="row"><strong id="callsign"></strong><span id="identity"></span><button id="collapse" hidden>×</button></div>
<nav hidden id="tabs" role="tablist"></nav>
<div id="sheet" role="tabpanel">
<div id="hero"></div><div id="values"></div><p id="note" role="status"></p>
</div>
<button id="more"></button></article>
</div>
<div><div class="row"><h2 id="count"></h2><input type="search" id="search"></div><div id="rows"></div></div>
</main>
<footer><small id="expiry"></small></footer>
</section>
<dialog id="airport" aria-labelledby="place" aria-describedby="approval">
<h2 id="place"></h2><p id="approval" role="status"></p>
<button id="send"></button><button id="dismiss"></button>
</dialog>
<dialog id="preview" aria-labelledby="photoName">
<div class="row"><h2 id="photoName"></h2><button id="closePhoto">×</button></div>
</dialog>
<script>
const $=id=>document.getElementById(id), put=(id,t)=>$(id).textContent=t;
// Content-Language comes from the tracker before the first traffic report.
let fr=document.documentElement.matches(':lang(fr)'), chosen='', data=null, timer, expiry, polling, epoch=0;
const headers={'X-Flight-Tracker':'1'};
const say=(en,frText)=>fr?frText:en;
function closeView(message=''){
  clearPasses();$('timeline').hidden=true;$('current').hidden=false;
  closeDetails();++epoch;data=null;chosen='';clearTimeout(timer);clearTimeout(expiry);
  polling?.abort();$('search').value='';
  $('view').hidden=$('lock').hidden=true;$('login').hidden=false;
  for(const id of ['rows','blips','values','callsign','identity','location']) $(id).replaceChildren();
  document.documentElement.lang=fr?'fr-CA':'en';
  put('title',say('View closed','Vue fermée'));
  put('intro',say('Open More → Live on the tracker and reload this page.','Ouvrez Plus → Direct sur l’appareil et rechargez cette page.'));
  put('warning',message);
}
function el(tag,t){
  const node=document.createElement(tag);node.textContent=t;return node;
}
function svg(tag,attrs,parent){
  const n=document.createElementNS('http://www.w3.org/2000/svg',tag);
  for(const key of Object.keys(attrs)) n.setAttribute(key,attrs[key]);
  parent.append(n);return n;
}
const metric=()=>+data.metric===1,imperial=()=>+data.metric===2;
const altitude=n=>!Number.isFinite(n)?'—':metric()?Math.round(n*.3048)+' m':Math.round(n)+(fr?' pi':' ft');
const scaled=n=>n*(metric()?1.852:imperial()?1.150779:1);
const distance=n=>!Number.isFinite(n)?'—':scaled(n).toFixed(1)+(metric()?' km':imperial()?' mi':' NM');
let opened='',tab=0,extra=null,photo=null,detailReq;
const tabs=$('tabs'),sheet=$('sheet'),hero=$('hero'),grid=$('values');
const preview=$('preview');
function viewPhoto(name,img,credit){
  put('photoName',name);
  $('closePhoto').setAttribute('aria-label',say('Close photo','Fermer la photo'));
  preview.append(img.cloneNode(),credit.cloneNode(true));
  preview.showModal();
}
function closePhoto(){
  if(!preview.open)return;
  preview.close();
  preview.querySelector('img').remove();preview.querySelector('a').remove();
  put('photoName','');
  // Live updates may have replaced the button that opened the dialog.
  $('enlarge')?.focus({preventScroll:true});
}
preview.onclick=e=>{if(!e.target.closest('a[href]'))closePhoto()};
preview.oncancel=e=>{e.preventDefault();closePhoto()};
function closeDetails(){
  dismiss();
  detailReq?.abort();detailReq=extra=start=null;opened='';tab=0;photoReset();
  hero.replaceChildren();grid.replaceChildren();put('note','');
}
function photoReset(){
  closePhoto();
  if(photo?.src.startsWith('blob:'))URL.revokeObjectURL(photo.src);
  photo=null;
}
function directPhoto(d){
  if(typeof d.credit!=='string'||!d.credit.trim()||typeof d.photoSource!=='string'||typeof d.photoLink!=='string')return false;
  const jpg=/^https:\/\/t\.plnspttrs\.net\/\d{1,9}\/(\d{1,9})_[a-zA-Z0-9]{1,32}_280\.jpg$/.exec(d.photoSource);
  const page=/^https:\/\/www\.planespotters\.net\/photo\/(\d{1,9})\/[a-zA-Z0-9_-]+\?utm_source=api$/.exec(d.photoLink);
  return jpg && page && jpg[1]===page[1];
}
function usePhoto(src){
  // Reuse the same image on each traffic refresh. The tracker session
  // header is reserved for local fetches and never attached to an image.
  photo=new Image();
  photo.referrerPolicy='no-referrer';
  photo.src=src;
}
let start;
const card=$('detail');
card.onpointerdown=e=>{
  const trigger=e.target.closest('#flight button,#enlarge');
  if(opened && e.isPrimary && (trigger||!e.target.closest('button,a'))){
    start=[e.clientX,e.clientY];(trigger||card).setPointerCapture(e.pointerId);
  }else start=null;
};
card.onpointercancel=()=>start=null;
card.onpointerup=e=>{
  if(start && e.isPrimary && opened){
    const x=e.clientX-start[0];
    if(Math.abs(x)>40 && Math.abs(x)>1.5*Math.abs(e.clientY-start[1]))switchTab(tab+(x<0?1:-1));
  }
  start=null;
};
function switchTab(i,focus=false){
  if(i<0||i>3)return;
  tab=i;panel();
  if(focus)tabs.children[i].focus();
}
for(let i=0;i<4;i++){
  const b=el('button','');
  b.id='tab'+i;b.setAttribute('role','tab');b.setAttribute('aria-controls','sheet');
  // Some touch browsers suppress the synthesized click after a fast
  // swipe. Accept a short tap on release, retaining keyboard activation.
  let down;
  b.onpointerdown=e=>{down=e.isPrimary && e.pointerType==='touch'?[e.clientX,e.clientY]:null};
  b.onpointercancel=()=>down=null;
  b.onpointerup=e=>{
    if(down && e.isPrimary && Math.hypot(e.clientX-down[0],e.clientY-down[1])<12)switchTab(i);
    down=null;
  };
  b.onclick=()=>{if(tab!==i)switchTab(i)};tabs.append(b);
}
tabs.onkeydown=e=>{
  const dir={ArrowLeft:(tab+3)%4,ArrowRight:(tab+1)%4,Home:0,End:3}[e.key];
  if(dir!==undefined){e.preventDefault();switchTab(dir,true)}
};
function select(id){
  closeDetails();opened=chosen=id;put('callsign',data.planes.find(p=>p[0]===id)[1]);render();load();
  card.scrollIntoView({block:'nearest'});
}
$('collapse').onclick=()=>{closeDetails();panel();$('more').focus({preventScroll:true})};
$('more').onclick=()=>{select(chosen);tabs.children[0].focus({preventScroll:true})};
async function load(){
  if(!opened||detailReq)return;
  const req=detailReq=new AbortController(),timeout=setTimeout(()=>req.abort(),6000);
  const url='?hex='+encodeURIComponent(opened);
  const get=async path=>{
    const r=await fetch(path+url,{headers,cache:'no-store',signal:req.signal});
    if(req!==detailReq)throw Error();
    if(r.status===403)closeView(say('Session ended.','Session terminée.'));
    if(!r.ok)throw Error();
    return r;
  };
  let received=false;
  try{
    const d=await (await get('/detail')).json();
    if(req!==detailReq)return;
    if(d.hex!==opened||d.callsign!==$('callsign').textContent)throw Error();
    if(d.photoSource && !directPhoto(d))d.photo=false;
    if(!d.photo || d.photoLink!==extra?.photoLink || d.photoSource!==extra?.photoSource)photoReset();
    if(d.photo && d.photoSource && !photo)usePhoto(d.photoSource);
    received=true;extra=d;panel();
    if(d.photo && !d.photoSource && !photo){
      const blob=await (await get('/photo')).blob();
      if(req!==detailReq||blob.type!=='image/jpeg')return;
      usePhoto(URL.createObjectURL(blob));panel();
    }
  }catch{
    if(!received&&req===detailReq){extra={};photoReset();panel()}
  }finally{clearTimeout(timeout);if(req===detailReq)detailReq=null}
}
const num=Number.isFinite,val=(n,u='',dec=0)=>num(n)?n.toFixed(dec)+u:'—';
const deg=n=>val(n,'°'),speed=n=>num(n)?val(scaled(n),metric()?' km/h':imperial()?' mph':' kt'):'—';
function cell(title,value,wide=false){
  const n=el('div','');
  if(wide)n.className='wide';
  n.append(el('small',title),String(value??'—')||'—');grid.append(n);
}
const dialog=$('airport'),send=$('send');
let request;
function dismiss(){
  if(!request)return;
  request.controller?.abort();clearTimeout(request.timeout);
  const trigger=$(request.end);
  request=null;dialog.close();trigger?.focus({preventScroll:true});
  put('place','');put('approval','');put('send','');
}
$('dismiss').onclick=dismiss;
dialog.oncancel=e=>{e.preventDefault();dismiss()};
function offer(d,end){
  const id=d[end];
  request={end,from:d.from,to:d.to,body:new URLSearchParams({hex:d.hex,callsign:d.callsign,code:id})};
  put('place',[id,d[end+'Name']].filter(Boolean).join(' · '));
  put('approval',say('After sending, tap “Track airport” on the tracker within 30 seconds.','Après l’envoi, touchez « Suivre cet aéroport » sur l’appareil dans les 30 secondes.'));
  put('send',say('Send '+id+' to tracker','Envoyer '+id+' à l’appareil'));
  put('dismiss',say('Cancel','Annuler'));
  send.hidden=send.disabled=false;dialog.showModal();
}
send.onclick=async()=>{
  const r=request;
  if(!r||send.disabled)return;
  send.disabled=true;
  put('approval',say('Sending…','Envoi…'));
  put('dismiss',say('Close','Fermer'));
  r.controller=new AbortController();
  const timeout=setTimeout(()=>r.controller.abort(),6000);
  let status;
  try{
    status=(await fetch('/airport',{method:'POST',headers,body:r.body,signal:r.controller.signal})).status;
  }catch{}finally{clearTimeout(timeout)}
  if(request!==r)return;
  if(status===403)return closeView(say('Session ended.','Session terminée.'));
  if(status===202){
    put('approval',say('Confirm on tracker · Tap “Track airport” within 30 seconds.','Confirmez sur l’appareil · Touchez « Suivre cet aéroport » dans les 30 secondes.'));
    r.timeout=setTimeout(dismiss,30000);
  }else if(status===404)put('approval',say('Airport not found.','Aéroport introuvable.'));
  else{
    put('approval',status===409?say('Open Radar or Live on the tracker and try again.','Ouvrez Radar ou Direct sur l’appareil et réessayez.'):say('Request unavailable. Check the tracker.','Demande indisponible. Vérifiez l’appareil.'));
    send.disabled=false;
  }
  if(send.disabled){send.hidden=true;$('dismiss').focus()}
};
function flight(d){
  if(d.from&&d.to){
    const line=el('div','');line.id='flight';
    const place=end=>{
      const v=el('button','');v.id=end;v.setAttribute('aria-haspopup','dialog');
      v.append(el('b',d[end]),el('small',d[end+'Name']||''));v.onclick=()=>offer(d,end);return v;
    };
    line.append(place('from'),el('small','→'),place('to'));hero.append(line);
    if(Array.isArray(d.path)&&d.path.length>1){
      const map=svg('svg',{viewBox:'0 0 320 92'},hero);
      const xy=([x,y])=>[14+x*292,12+y*68];
      for(let x=40;x<320;x+=40)svg('path',{d:'M'+x+' 0v92',stroke:'#153448'},map);
      for(let y=23;y<92;y+=23)svg('path',{d:'M0 '+y+'h320',stroke:'#153448'},map);
      const pts=d.path.map(xy);
      svg('polyline',{points:pts.join(' '),stroke:'#68edd1',fill:'none','stroke-width':2},map);
      for(const p of [pts[0],pts.at(-1),d.plane&&xy(d.plane)])if(p)
        svg('circle',{cx:p[0],cy:p[1],r:5,stroke:'#071525','stroke-width':2,fill:p===pts[0]||p===pts.at(-1)?'#68edd1':'#ffbf5e'},map);
    }
    cell(say('Progress','Progrès'),num(d.fraction)?val(100*d.fraction,'%'):'—');
    cell(say('Remaining','Reste'),distance(d.remainingNM));
    cell(say('Est. arrival¹','Arrivée est.¹'),num(d.seconds)?new Date(Date.now()+d.seconds*1000).toLocaleTimeString(fr?'fr-CA':'en-GB',{hour:'2-digit',minute:'2-digit'}):'—');
  }
  cell(say('Bearing','Azimut'),deg(d.bearing));
  cell(say('Closest','Minimum'),distance(d.closest));
  cell(say('Closest in','Minimum dans'),num(d.passSeconds)?Math.floor(d.passSeconds/60)+':'+String(Math.floor(d.passSeconds%60)).padStart(2,'0'):'—');
  put('note',d.from?say('Possible route · ¹Phone time, at current speed','Trajet possible · ¹Heure du téléphone, à vitesse constante'):d.pending?say('Looking up route…','Recherche du trajet…'):say('No route match','Trajet indisponible'));
}
function panel(){
  const p=data?.planes.find(r=>r[0]===chosen);
  if(!p)return;
  const [id,call,reg,type,e,n,alt,spd,track,rate,dist]=p,d=extra||{};
  if(request&&(tab!==1||d.from!==request.from||d.to!==request.to))dismiss();
  const focused=document.activeElement.closest('#flight button,#enlarge')?.id;
  put('callsign',call);put('identity',[d.flightNumber,type,reg||id].filter(Boolean).join(' · '));
  hero.replaceChildren();grid.replaceChildren();put('note','');
  tabs.hidden=$('collapse').hidden=!opened;$('more').hidden=!!opened;
  $('collapse').setAttribute('aria-label',say('Close details','Fermer la fiche'));
  put('more',say('Aircraft details  ›','Fiche de l’avion  ›'));
  const names=fr?['Aperçu','Vol','Télémétrie','Technique']:['Overview','Flight','Telemetry','Technical'];
  names.forEach((t,i)=>{
    const b=tabs.children[i];b.textContent=t;b.tabIndex=i===tab?0:-1;b.setAttribute('aria-selected',i===tab);
  });
  sheet.setAttribute('aria-labelledby',opened?'tab'+tab:'callsign');
  hero.className=tab?'route':'';
  grid.className=tab?'more':'';
  const basic=()=>{
    cell('Altitude',altitude(alt));cell(say('Speed','Vitesse'),speed(spd));cell('Distance',distance(dist));cell(say('Track','Route'),deg(track));
  };
  if(!opened)return basic();
  if(tab===0){
    if(d.photo&&photo){
      const block=el('div',''),img=photo;
      img.alt=reg||call;
      const a=el('a','© '+(d.credit||'Airport-Data.com'));
      if(d.photoSource){
        a.className='site';
        a.append(el('b','Planespotters.net ↗'));
      }
      if(d.photoSource || /^https:\/\/(?:www\.)?airport-data\.com\/aircraft\/photo\//i.test(d.photoLink)){
        a.href=d.photoLink;a.target='_blank';a.rel='noopener noreferrer';
      }
      const zoom=el('button','');zoom.id='enlarge';zoom.setAttribute('aria-haspopup','dialog');
      zoom.setAttribute('aria-label',say('Enlarge photo','Agrandir la photo')+' · '+img.alt);
      zoom.onclick=()=>viewPhoto([call,reg].filter(Boolean).join(' · '),img,a);
      zoom.append(img);block.append(zoom,a);hero.append(block);
      img.onerror=()=>d.photoSource?zoom.remove():block.remove();
      if(img.complete&&!img.naturalWidth)img.onerror();
    }
    const info=el('div','');
    info.append(el('b',d.airline||reg||call),el('p',d.model||type||'—'));
    if(d.year)info.append(el('small',d.year+(num(d.ageYears)?' · '+d.ageYears+say(' years',' ans'):'')));
    hero.append(info);basic();
    if(d.movement)put('note',fr?({'Likely arrival':'Arrivée possible','Likely departure':'Départ possible'})[d.movement]||d.movement:d.movement);
  }else if(tab===1)flight(d);
  else if(tab===2){
    cell('Altitude',altitude(alt));cell(say('Selected','Sélection'),altitude(d.selectedAltitude));cell(say('Geometric','Géom.'),altitude(d.geometric));
    cell(say('Ground','Sol'),speed(spd));cell('IAS',speed(d.ias));cell('TAS',speed(d.tas));
    cell('Mach',val(d.mach,'',3));cell(say('Vertical rate','Taux vert.'),!num(rate)?'—':metric()?val(rate*.00508,' m/s',1):val(rate,fr?' pi/min':' ft/min'));
    cell(say('Roll','Roulis'),val(d.roll,'°',1));cell(say('Track','Route'),deg(track));cell(say('True hdg','Cap vrai'),deg(d.heading));cell(say('Mag hdg','Cap mag.'),deg(d.magHeading));
    cell(say('Selected heading','Cap sélectionné'),deg(d.selectedHeading),true);
  }else{
    cell(say('Owner / operator','Propriétaire / exploitant'),d.owner,true);
    cell('HEX',id);cell(say('Squawk','Code XPDR'),d.squawk);cell(say('Emergency','Urgence'),d.emergency==='none'?say('None','Aucune'):d.emergency);
    cell(say('Wind from','Vent de'),deg(d.windDir));cell(say('Wind','Vent'),speed(d.windSpeed));cell(say('Outside','Extérieur'),imperial()&&num(d.oat)?val(d.oat*1.8+32,' °F'):val(d.oat,' °C'));
    cell('Source',d.source);cell('Signal',val(d.rssi,' dBFS',1));cell(say('Position age','Âge pos.'),val(d.seen,' s'));
    cell('QNH',imperial()&&num(d.qnh)?val(d.qnh*.029529983,' inHg',2):val(d.qnh,' hPa',1));
    cell(say('Manufacturer','Constructeur'),d.manufacturer);
    cell(say('Category','Catégorie'),fr?({Cargo:'Fret',General:'Privé',Helicopter:'Hélicoptère',Other:'Autre'})[d.category]||d.category:d.category);
  }
  if(!extra||!extra.hex)put('note',!extra?say('Loading…','Chargement…'):say('Details unavailable','Détails indisponibles'));
  if(focused)$(focused)?.focus({preventScroll:true});
}

// Only fetch a page of four passes, or one track, when requested. Keep the
// live heartbeat so an expired session or a new station clears old tracks.
let windowMin=30,nearOnly=false,passOffset=0,passReq,passTimer;
const timeline=$('timeline'),passes=$('passes'),plot=$('trailPlot'),scrub=$('scrub');
const aircraftIcon='M0 -10 Q2 -9 2 -4 L10 2 V4 L2 1 L1 6 L4 8 V9 L0 8 L-4 9 V8 L-1 6 L-2 1 L-10 4 V2 L-2 -4 Q-2 -9 0 -10Z';
function clearPasses(){
  passReq?.abort();passReq=null;
  clearInterval(passTimer);passTimer=null;
  passes.replaceChildren();plot.replaceChildren();
  $('passNav').hidden=$('replay').hidden=true;
  scrub.oninput=$('playPass').onclick=$('closestPass').onclick=null;
  scrub.max=scrub.value=0;
  scrub.removeAttribute('aria-valuetext');plot.removeAttribute('aria-label');
  for(const id of ['passName','passTime','readings','trailHint','passStatus','passPage'])put(id,'');
}
function passClock(now,age,detail=false){
  return new Date(now-age*1000).toLocaleTimeString(fr?'fr-CA':'en-GB',
    {hour:'2-digit',minute:'2-digit',second:detail?'2-digit':undefined});
}
async function readPasses(url,show){
  clearPasses();
  put('passStatus',say('Loading…','Chargement…'));
  const req=passReq=new AbortController(),timeout=setTimeout(()=>req.abort(),6500);
  try{
    const response=await fetch(url,{headers,cache:'no-store',signal:req.signal});
    if(passReq!==req)return;
    if(response.status===403)return closeView(say('Session ended.','Session terminée.'));
    if(response.status===404)return put('passStatus',say('Pass expired. Refresh the list.','Passage expiré. Actualisez la liste.'));
    if(response.status===503)return put('passStatus',say('History is unavailable on this tracker.','Historique indisponible sur cet appareil.'));
    if(!response.ok)throw Error();
    const result=await response.json();
    if(passReq===req){put('passStatus','');show(result)}
  }catch{
    if(passReq===req)put('passStatus',say('No reply. Try again.','Aucune réponse. Réessayez.'));
  }finally{clearTimeout(timeout);if(passReq===req)passReq=null}
}
function listPasses(offset=0){
  passOffset=offset;
  $('passWindow').hidden=$('passFilter').hidden=$('passHint').hidden=false;
  put('passHeading',say('Flight history','Historique des vols'));
  put('reloadPasses',say('Refresh','Actualiser'));
  put('overheadOnly',say('Overhead','Survols'));
  put('allPasses',say('All flights','Tous les vols'));
  put('passPrev',say('Previous','Précédents'));put('passNext',say('Next','Suivants'));
  $('overheadOnly').setAttribute('aria-pressed',nearOnly);
  $('allPasses').setAttribute('aria-pressed',!nearOnly);
  for(const button of $('passWindow').children)button.setAttribute('aria-pressed',parseInt(button.textContent)===windowMin);
  put('passHint',say('Closest reported pass · Phone time','Passage le plus proche · Heure du téléphone'));
  readPasses('/history?minutes='+windowMin+'&overhead='+(nearOnly?1:0)+'&offset='+offset,({rows,total})=>{
    if(!rows.length){
      if(offset)return listPasses();
      return put('passStatus',nearOnly?say('No overhead passes in this period.','Aucun survol pour cette période.'):
        say('No flights in this period.','Aucun vol pour cette période.'));
    }
    const now=Date.now();
    for(const r of rows){
      const button=el('button',''),identity=el('div',r.callsign||r.hex),range=el('div',distance(r.distance)+' ›');
      const when=el('time',passClock(now,r.age));
      when.append(el('small',r.overhead?say('Overhead','Survol'):''));
      identity.append(el('small',[r.type,r.registration||r.hex].filter(Boolean).join(' · ')));
      range.append(el('small',altitude(r.altitude)+' · '+speed(r.speed)));
      button.append(when,identity,range);
      button.onclick=()=>openPass(r);passes.append(button);
    }
    $('passNav').hidden=total<=4;
    $('passPrev').disabled=!offset;$('passNext').disabled=offset+rows.length>=total;
    put('passPage',(offset/4+1)+' / '+Math.ceil(total/4));
  });
}
function openPass(row){
  $('passWindow').hidden=$('passFilter').hidden=$('passHint').hidden=true;
  put('passHeading',say('Flight replay','Revoir le vol'));
  put('reloadPasses',say('‹ History','‹ Historique'));
  readPasses('/track?minutes='+windowMin+'&id='+encodeURIComponent(row.id),({points})=>{
    const last=points.length-1,now=Date.now();
    if(last<0)return put('passStatus',say('Pass expired.','Passage expiré.'));
    const name=row.callsign||row.hex;
    put('passName',[name,row.registration||row.hex].filter(Boolean).join(' · '));
    plot.setAttribute('aria-label',name+say(' flight path',' · Trajectoire'));
    const dist=([,e,n])=>Math.hypot(e,n);
    const extent=Math.max(1,...points.map(dist)),k=100/extent;
    const xy=([,e,n])=>[k*e,-k*n];
    for(const r of [50,100])svg('circle',{r,stroke:'#254760',fill:'none'},plot);
    svg('path',{d:'M-100 0H100 M0 -100V100',stroke:'#254760','stroke-dasharray':'3 3'},plot);
    svg('text',{x:0,y:-107},plot).textContent='N';
    svg('text',{x:0,y:116},plot).textContent=distance(extent);
    svg('circle',{r:4,stroke:'#68edd1',fill:'#061523'},plot);
    const path=points.map((p,i)=>(i&&points[i-1][0]-p[0]<=90?'L':'M')+xy(p).join(' '));
    const line=(stroke,width)=>svg('path',{stroke,'stroke-width':width,fill:'none','stroke-linecap':'round'},plot);
    line('#7898ac',2).setAttribute('d',path.join(' '));
    const elapsed=line('#68edd1',3);
    const marker=svg('g',{fill:'#ffbf5e'},plot);
    const closest=points.reduce((index,p,i)=>dist(p)<dist(points[index])?i:index,0);
    scrub.max=last;
    scrub.setAttribute('aria-label',say('Recorded position','Position enregistrée'));
    put('trailHint',last?say('North up · One step per report · Center is ','Nord en haut · Un pas par relevé · Centre sur ')+data.label:
      say('Only one recorded position.','Une seule position enregistrée.'));
    put('closestPass',say('Closest pass','Au plus près'));
    $('closestPass').disabled=$('playPass').disabled=scrub.disabled=!last;
    function pause(){
      clearInterval(passTimer);passTimer=null;
      put('playPass',say('Play','Lecture'));
    }
    function seek(i){
      scrub.value=i;
      const p=points[i],[x,y]=xy(p),clock=passClock(now,p[0],true);
      elapsed.setAttribute('d',path.slice(0,i+1).join(' '));
      // Orient along the recorded segment, never across a gap. A lone
      // position or stationary report has no direction to draw.
      const from=points[Math.max(0,i-1)],to=points[Math.min(last,i+1)];
      const de=to[1]-from[1],dn=to[2]-from[2];
      marker.replaceChildren();
      marker.setAttribute('transform','translate('+x+' '+y+')');
      if((de||dn) && from[0]-p[0]<=90 && p[0]-to[0]<=90){
        svg('circle',{r:13,fill:'#061523',stroke:'#ffbf5e'},marker);
        svg('path',{d:aircraftIcon,transform:'rotate('+Math.atan2(de,dn)*180/Math.PI+')'},marker);
      }else svg('circle',{r:6,stroke:'#061523','stroke-width':2},marker);
      put('passTime',clock);
      put('readings',[distance(dist(p)),altitude(p[3]),speed(p[4])].join('  ·  '));
      scrub.setAttribute('aria-valuetext',clock+' · '+$('readings').textContent);
      if(i===last)pause();
    }
    $('closestPass').onclick=()=>{pause();seek(closest)};
    scrub.oninput=()=>{pause();seek(+scrub.value)};
    $('playPass').onclick=()=>{
      if(passTimer)return pause();
      if(+scrub.value===last)seek(0);
      put('playPass','Pause');
      passTimer=setInterval(()=>seek(+scrub.value+1),Math.max(100,Math.min(650,18000/last)));
    };
    $('replay').hidden=false;
    pause();seek(0);
  });
}
$('allPasses').onclick=()=>{nearOnly=false;listPasses()};
$('overheadOnly').onclick=()=>{nearOnly=true;listPasses()};
$('passWindow').onclick=e=>{if(e.target.tagName==='BUTTON'){windowMin=parseInt(e.target.textContent);listPasses()}};
$('passPrev').onclick=()=>listPasses(passOffset-4);
$('passNext').onclick=()=>listPasses(passOffset+4);
$('reloadPasses').onclick=()=>listPasses($('passFilter').hidden?passOffset:0);
function viewMode(){
  $('current').hidden=!timeline.hidden;
  $('age').hidden=!timeline.hidden;
  put('historyToggle',timeline.hidden?say('History','Historique'):say('‹ Live','‹ Direct'));
  put('location',data.label+(timeline.hidden?'   /   '+distance(data.range):''));
}
$('historyToggle').onclick=()=>{
  timeline.hidden=!timeline.hidden;
  viewMode();
  if(timeline.hidden){clearPasses();render()}
  else{closeDetails();listPasses()}
};
function render(){
  if(!data)return;
  const text=$('search').value.trim().toUpperCase();
  const items=data.planes.filter(p=>p.slice(0,4).some(s=>s.includes(text)));
  const selected=items.find(p=>p[0]===chosen) || items[0];
  if(selected)chosen=selected[0];
  if(opened&&(!selected||selected[0]!==opened||selected[1]!==$('callsign').textContent))closeDetails();
  const rows=$('rows'), group=$('blips');
  rows.replaceChildren();group.replaceChildren();
  put('count',items.length+say(items.length===1?' flight':' flights',items.length===1?' vol':' vols'));
  if(!selected)rows.append(el('p',data.stale?say('Waiting for a fresh report…','En attente de données récentes…'):say('No flights in this view.','Aucun vol dans cette vue.')));
  $('detail').hidden=!selected;
  for(const p of items){
    const [id,call,reg,type,e,n,alt,spd,track,rate,dist]=p, active=p===selected;
    const btn=el('button',''), name=el('div',call);
    name.append(el('small',type||reg||id));
    btn.append(name,el('span',altitude(alt)),el('span',distance(dist)));
    btn.setAttribute('aria-pressed',active);btn.onclick=()=>select(id);rows.append(btn);
    if(active)panel();
    const scale=126/data.range;
    const g=svg('g',{transform:'translate('+e*scale+' '+-n*scale+')'},group);
    g.onclick=btn.onclick;
    const ink=active?'#ffbf5e':alt===null?'#a3bfd4':alt<10000?'#68edd1':alt>25000?'#e8a4ff':'#75cfff';
    svg('circle',{r:14,fill:active?'#071525':'transparent',stroke:active?ink:'none'},g);
    if(track===null)svg('circle',{r:5,fill:'none',stroke:ink,'stroke-width':2},g);
    else svg('path',{fill:ink,d:aircraftIcon,transform:'rotate('+track+')'},g);
  }
  if(selected)group.append(group.children[items.indexOf(selected)]);
}
async function poll(id){
  const controller=new AbortController(), abort=setTimeout(()=>controller.abort(),5000);
  polling=controller;
  try{
    const response=await fetch('/traffic',{headers,cache:'no-store',signal:controller.signal});
    if(id!==epoch)return;
    if(response.status===403)return closeView(say('Session ended.','Session terminée.'));
    if(!response.ok)throw Error();
    const result=await response.json();
    if(id!==epoch)return;
    const changed=data && (data.label!==result.label||data.fr!==result.fr||data.metric!==result.metric);
    data=result;fr=data.fr;
    document.documentElement.lang=fr?'fr-CA':'en';
    document.title=say('Flight Tracker · Live','Flight Tracker · Direct');
    $('view').hidden=$('lock').hidden=false;$('login').hidden=true;
    put('lock',say('Close view','Fermer la vue'));put('west',fr?'O':'W');
    $('search').placeholder=say('Filter','Filtrer');$('search').setAttribute('aria-label',$('search').placeholder);
    viewMode();
    put('age',data.stale?say('Waiting','En attente'):say('LIVE','DIRECT')+' · '+data.age+' s');
    put('expiry','adsb.fi   ·   '+say('Closes in ','Fin dans ')+Math.ceil(data.expires/60)+' min');
    if(timeline.hidden){render();load()}
    else if(changed)listPasses();
    clearTimeout(expiry);expiry=setTimeout(()=>closeView(say('Session ended.','Session terminée.')),data.expires*1000);
    timer=setTimeout(()=>poll(id),5000);
  }catch{if(id===epoch)closeView(say('Tracker offline or session ended.','Appareil hors ligne ou session terminée.'))}
  finally{clearTimeout(abort);if(polling===controller)polling=null}
}
$('search').oninput=render;
$('lock').onclick=()=>closeView();
window.addEventListener('pagehide',()=>closeView());
document.documentElement.lang=fr?'fr-CA':'en';
document.title=say('Flight Tracker · Live','Flight Tracker · Direct');
put('title',say('Connecting…','Connexion…'));
poll(epoch);
</script></html>)VIEW";
} // namespace tracker::portal
