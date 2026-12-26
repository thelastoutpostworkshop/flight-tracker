// Run the actual embedded dashboard JS against a tiny fake form. No network or board.
import {readFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import vm from 'node:vm';

const html = readFileSync(new URL('../WebDashboard.h',import.meta.url),'utf8');
const source = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const opts = {theme:2,brightness:3,zoom:1,sleep:0,cycle:0,altitude:1,utcOffset:-5,
              nightStart:22,nightEnd:7,metric:1,labels:1,alerts:1,trails:1,french:0,watch:'A320',retention:2,category:4,autoZoom:0};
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
  for (const [,id] of html.matchAll(/\bid="([^"]+)"/g)) ids[id]=element();
  const airports = Array.from(html.matchAll(/data-pos="([^"]+)">([^<]+)</g),
                             ([,pos,textContent])=>({dataset:{pos},textContent}));
  const meter = element(), install = element(), save = element();
  ids.setup.elements=ids.update.elements=fields;
  ids.setup.querySelector=()=>save;
  ids.update.querySelector=name=>name==='progress'?meter:install;
  fields.token.value='example-token';
  const context = {
    document:{getElementById:id=>ids[id],querySelectorAll:()=>airports,createElement:element},
    Option:class {constructor(text,value){this.text=text;this.value=value}},
    FormData:class {},URLSearchParams, setTimeout:fn=>fn(),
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
      return {ok:true,text:async()=>url==='/progress'?'100':'OK'};
    }
  };
  vm.runInNewContext(source.replace('@paired',String(paired))
                    .replace('@options',JSON.stringify(opts)).replace('@capacity','1966080'),context);
  assert.equal(fields.ssid.disabled,paired);
  fields.keep.checked=!paired; fields.keep.onchange();
  assert.equal(fields.pass.disabled,!paired);
  assert.equal(ids.location.hidden,!paired);
  assert.equal(fields.utcOffset.children.length,27);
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
  const bad={target:{files:[new Blob(['{"token":"x"}'])]}};
  await ids.restore.onchange(bad);
  assert.equal(ids.result.value,'Invalid tracker settings.');
  assert.equal(fields.token.value,'example-token');
  assert.equal(calls.length,0);
  ids.airport.value='montREAL';
  await ids.airport.oninput();
  assert.equal(calls.shift()[0],'/airports.tsv');
  assert.equal(ids.matches.children.length,2);
  assert.equal(ids.matches.children[0].children[0].textContent,'YUL');
  assert(ids.airport.error);
  ids.airport.value='rjaa';
  await ids.airport.oninput();
  assert.equal(ids.matches.children.length,1);
  ids.matches.children[0].onclick();
  assert.equal(fields.label.value,'NRT');
  assert.equal(fields.lon.value,'140.3');
  assert.equal(ids.airport.error,'');
  fields.lat.oninput();
  assert.equal(fields.label.value,'');
  ids.airport.value='';
  await ids.airport.oninput();
  assert.equal(ids.matches.children.length,3);
  ids.canada.onclick();
  assert.equal(ids.matches.children.length,2);
  ids.closeAir.onclick();
  assert.equal(ids.matches.children.length,0);
  assert.equal(calls.length,0);
  assert.equal(airports.length,5);
  assert.equal(airports.find(a=>a.textContent==='YQB').dataset.pos,'46.79110,-71.39330');
  for (const airport of airports) {
    airport.onclick();
    assert.equal(fields.label.value,airport.textContent);
    assert.equal([fields.lat.value,fields.lon.value].join(','),airport.dataset.pos);
    fields.lon.oninput();assert.equal(fields.label.value,'');
  }
  await ids.setup.onsubmit(event);
  assert.equal(calls.shift()[0],'/save');
  ids.firmwareTab.onclick();
  assert(ids.setup.hidden && !ids.updates.hidden);
  fields.image.files=[new Blob([new Uint8Array(4*1024*1024)])];
  await ids.update.onsubmit(event);
  assert.equal(calls.length,0);
  fields.image.files=[new Blob([new Uint8Array(65536+4096)])];
  await ids.update.onsubmit(event);
  assert.deepEqual(calls.map(([url])=>url),['/update','/update','/progress']);
  assert.equal(calls[0][1].headers['X-Session'],'example-token');
  assert.equal(calls[1][1].headers['X-Offset'],65536);
  assert.equal(calls[1][1].body.size,4096);
  assert.equal(calls[2][1].headers['X-Session'],'example-token');
  assert.equal(meter.value,100);
}
console.log('PASS dashboard controls, three unit systems, airport shortcuts, upload size, session, chunks and status');
