// Run the actual embedded dashboard JS against a tiny fake form. No network or board.
import {readFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import vm from 'node:vm';

const html = readFileSync(new URL('../WebDashboard.h',import.meta.url),'utf8');
const source = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const opts = {started:1234,theme:2,brightness:3,zoom:1,sleep:0,cycle:0,altitude:1,clockMode:0,utcOffset:-5,utcMinute:0,volume:7,introSound:0,confirmSound:0,sound:1,
              nightStart:22,nightEnd:7,metric:1,labels:1,alerts:1,trails:1,french:0,watch:'A320',retention:2,category:4,autoZoom:0,
              airFavorites:'YUL',airRecent:'NRT YHU',airMaps:'YUL YHU'};
const event = {preventDefault(){}};
for (const paired of [false,true]) {
  const fields={}, ids={}, calls=[];
  function element(){
    const children = [];
    return {value:'',children,options:children,append(...args){children.push(...args)},add(o){children.push(o)},
            replaceChildren(){children.length=0},setCustomValidity(message){this.error=message},
            addEventListener(){},setAttribute(k,v){this[k]=v}};
  }
  for (const [,name] of html.matchAll(/\bname="([^"]+)"/g)) fields[name]=element();
  for (const [,id] of html.matchAll(/\bid="([^"]+)"/g)) ids[id]={...element(),id};
  const save = element();
  ids.setup.elements=fields;
  ids.setup.querySelector=()=>save;
  assert(!fields.token);
  const context = {
    document:{getElementById:id=>ids[id],createElement:element},
    Option:class {constructor(text,value){this.text=text;this.value=value}},
    FormData:class {},URLSearchParams,AbortController,setTimeout,clearTimeout,
    fetch:async (url,request)=>{
      calls.push([url,request]);
      if(url==='/airports.tsv')return {ok:true,text:async()=>[
        'YUL\tCYUL\tCA\tMontréal\tTrudeau\t45.4706\t-73.7408',
        'YHU\tCYHU\tCA\tMontreal\tSaint-Hubert\t45.5\t-73.4',
        'NRT\tRJAA\tJP\tTokyo\tNarita\t35.7\t140.3',
        'NAN\tBAD\tUS\tFake\tInvalid\t91\t0',
        'XYZ\tBAD\tUS\tFake\tInvalid\t0\t-181',
        'MALFORMED'
      ].join('\n')};
      return {ok:true,text:async()=>'OK'};
    }
  };
  vm.runInNewContext(source.replace('@paired',String(paired))
                    .replace('@options',JSON.stringify(opts)),context);
  assert.equal(fields.ssid.disabled,paired);
  fields.keep.checked=!paired; fields.keep.onchange();
  assert.equal(fields.pass.disabled,!paired);
  assert.equal(ids.location.hidden,!paired);
  assert.equal(fields.clockMode.children.length,3);
  assert.equal(fields.clockMode.value,0);
  assert(ids.fixedOffset.hidden && !fields.eastern);
  assert.equal(fields.utcOffset.children.length,105);
  assert.equal(fields.utcOffset.value,-300);
  fields.clockMode.value=2;fields.clockMode.onchange();
  assert(!ids.fixedOffset.hidden);
  for(const [i,o] of fields.utcOffset.options.entries()){
    const m=i*15-720;
    assert.equal(o.value,m);
    fields.utcOffset.value=m;
    const {utcOffset,utcMinute}=context.clockOffset();
    assert.equal(utcOffset*60+utcMinute,m);
    assert([0,15,30,45].includes(utcMinute));
  }
  fields.utcOffset.value=paired?-210:345;
  assert.equal(fields.metric.options.length,3);
  assert.equal(fields.metric.value,1);
  assert.equal(fields.zoom.options[1].text,'46.3 km');
  assert.equal(fields.altitude.options[1].text,'Below 3 048 m');
  fields.metric.value=2;fields.metric.onchange();
  assert.equal(fields.zoom.options[1].text,'28.8 mi');
  assert.equal(fields.altitude.options[1].text,'Below 10 000 ft');
  fields.metric.value=0;fields.metric.onchange();
  assert.equal(fields.zoom.options[1].text,'25 NM');
  assert.equal(fields.nightStart.value,22);
  assert.equal(ids.radar.children.length,5);
  assert.equal(fields.watch.value,'A320');
  assert.equal(fields.retention.value,2);
  assert.equal(fields.category.value,4);
  assert.equal(fields.category.children.length,6);
  assert.equal(fields.volume.value,7);
  assert.deepEqual(fields.volume.options.map(o=>o.text),['0% · Muted','10%','20%','30%','40%','50%','60%','70%','80%','90%','100%']);
  const sounds=ids.sounds.children.map(label=>label.children[0]);
  assert.deepEqual(sounds.map(s=>[s.name,s.checked]),[['introSound',false],['confirmSound',false],['sound',true]]);
  const bad={target:{files:[new Blob(['{"token":"x"}'])]}};
  await ids.restore.onchange(bad);
  assert.equal(ids.result.value,'Invalid tracker settings.');
  assert(!fields.token);
  assert.equal(calls.length,0);
  ids.airport.value='montREAL';
  await ids.airport.oninput();
  assert.equal(calls.shift()[0],'/airports.tsv');
  assert.equal(ids.matches.children.length,2);
  const matches=()=>ids.matches.children.map(row=>row.children[0].children[0].textContent);
  assert.deepEqual(matches(),['YHU','YUL']);
  assert(ids.airport.error);
  ids.airport.value='rjaa';
  await ids.airport.oninput();
  assert.equal(ids.matches.children.length,1);
  ids.matches.children[0].children[0].onclick();
  assert.equal(fields.label.value,'NRT');
  assert.equal(fields.lon.value,'140.3');
  assert.equal(ids.airport.error,'');
  fields.lat.oninput();
  assert.equal(fields.label.value,'');
  ids.airport.value='';
  await ids.airport.oninput();
  assert.equal(ids.country.options.length,3);
  assert.equal(ids.matches.children.length,0);
  ids.country.value='JP';
  await ids.country.onchange();
  assert.deepEqual(matches(),['NRT']);
  await ids.recent.onclick();
  assert.deepEqual(matches(),['NRT','YHU']);
  await ids.maps.onclick();
  assert.deepEqual(matches(),['YHU','YUL']);
  ids.matches.children[0].children[1].onclick();
  assert.equal(fields.airFavorites.value,'YUL YHU');
  assert(!fields.airFavorites.disabled);
  await ids.favorites.onclick();
  assert.deepEqual(matches(),['YUL','YHU']);
  ids.matches.children[1].children[1].onclick();
  assert(fields.airFavorites.disabled);
  ids.matches.children[0].children[1].onclick();
  assert.equal(fields.airFavorites.value,'');
  assert(!fields.airFavorites.disabled);
  assert.equal(ids.matches.children.length,0);
  assert.equal(fields.label.value,'');
  ids.closeAir.onclick();
  assert.equal(ids.matches.children.length,0);
  assert.equal(calls.length,0);
  await ids.setup.onsubmit(event);
  const [path,req]=calls.shift();
  assert.equal(path,'/save');
  assert.equal(req.headers['X-Flight-Tracker'],'1');
  assert.equal(req.headers['X-Setup-Start'],'1234');
  assert(!req.body.has('token'));
  assert.equal(req.body.get('utcOffset'),paired?'-4':'5');
  assert.equal(req.body.get('utcMinute'),paired?'30':'45');
  assert.equal(calls.length,0);
}
console.log('PASS dashboard controls, all 105 fixed clock offsets, volume and sound switches, units, four airport tabs, stars, backup validation and settings submission');
