// Local browser integration test for embedded HTML with simulated ESP32 handlers.
const {chromium}=require(process.argv[2] || 'playwright-core');
const assert=require('node:assert/strict');
const fs=require('node:fs');
(async()=>{
  fs.mkdirSync('out',{recursive:true});
  const header=fs.readFileSync('WebDashboard.h','utf8');
  const source=header.split('R"HTML(')[1].split(')HTML"')[0];
  const packed=fs.readFileSync('LivePageData.h','ascii').split('{')[1].split('}')[0];
  const live=require('node:zlib').gunzipSync(Buffer.from(packed.match(/\d+/g).map(Number))).toString('utf8');
  assert.equal(live,header.split('R"VIEW(')[1].split(')VIEW"')[0].replace(/\r\n/g,'\n'));
  const local='http://flight-tracker.local/',ip='http://192.168.1.42/';
  const opts={theme:0,brightness:3,sleep:0,altitude:0,zoom:1,cycle:0,metric:0,labels:1,trails:1,estimate:1,alerts:1,sound:0,volume:5,introSound:1,confirmSound:1,autoDim:1,utcOffset:-5,utcMinute:0,nightStart:22,nightEnd:7,map:0,category:0,retention:1,watch:'',autoZoom:0,french:0,clockMode:0};
  Object.assign(opts,{airFavorites:'AMS NRT',airRecent:'NRT JFK YYZ AMS',airMaps:'AMS YYZ YQB JFK YVR YUL YHU'});
  const defaults={paired:'true',keep:'Keep saved Wi-Fi',lat:'45.470600',lon:'-73.740800'};
  const started=123456;
  function setupPage(french,lan,remaining,label,applied,airMaps){
    const values={...defaults,label,lang:french?'fr-CA':'en',
      options:JSON.stringify({...opts,airMaps,french:+french,started,applied:+applied,
        ...(label==='YUL'?{airportLabel:true}:{}),...(lan?{lan:1,remaining}:{})})};
    return source.replace(/@(\w+)/g,(m,key)=>key in values?values[key]:m);
  }
  const catalog=fs.readFileSync('AirportData.h','ascii').split('airportData[] = {')[1].split('};')[0];
  const realAirports=require('node:zlib').gunzipSync(Buffer.from(catalog.match(/\d+/g).map(Number))).toString('utf8');
  const index=fs.readFileSync('AirportIndex.h','ascii');
  const realMaps=index.split('constexpr char atlasCodes[]=')[1].split(';')[0].replace(/["\s]+/g,' ').trim();
  const airports=[
    ['YHU','CYHU','CA','Montreal','Saint-Hubert',45.5,-73.4],
    ['YUL','CYUL','CA','Montréal','Pierre Elliott Trudeau',45.4706,-73.7408],
    ['YMX','CYMX','CA','Mirabel','Montreal Mirabel',45.7,-74.0],
    ['YQB','CYQB','CA','Quebec City','Quebec Jean Lesage International','46.79110','-71.39330'],
    ['YVR','CYVR','CA','Vancouver','Vancouver International',49.2,-123.2],
    ['YYZ','CYYZ','CA','Toronto','Pearson',43.6777,-79.6248],
    ['','','CA','Test','Missing code',2,3],
    ['','CYZZ','CA','Trail','Trail Airport',49.1,-117.6],
    ['NRT','RJAA','JP','Tokyo','Narita',35.7,140.3],
    ['JFK','KJFK','US','New York','John F Kennedy',40.6413,-73.7781],
    ['AMS','EHAM','NL','Amsterdam','Schiphol',52.3,4.76],
    ['CMB','','LK','Colombo','Bandaranaike',7.18,79.88],
    ['TST','KTST','US','<img src=x>','<script>throw Error()</script>',1,2],
    ['BRO','KBRO','US','Sydney','Invalid latitude',92.1,120.3],
  ].map(row=>row.join('\t')).join('\n');
  // Test the actual headers. A simulated CSP can accidentally permit a photo
  // or request the device would block.
  const portal=fs.readFileSync('Portal.cpp','utf8');
  assert(!source.includes('@token') && !portal.includes('"/settings"'));
  assert(!live.includes('X-View-Code'));
  const policies=[...portal.matchAll(/sendHeader\("Content-Security-Policy",\s*((?:"[^"]+"\s*)+)\);/g)]
    .map(([,strings])=>[...strings.matchAll(/"([^"]+)"/g)].map(m=>m[1]).join(''));
  const setupPolicy=policies.find(value=>value.includes("form-action 'self'"));
  const livePolicy=policies.find(value=>value.includes("img-src blob:"));
  assert.match(setupPolicy,/connect-src 'self'/);
  assert.match(livePolicy,/connect-src 'self'; img-src blob: https:\/\/t\.plnspttrs\.net;/);
  assert(!setupPolicy.includes('plnspttrs'));
  assert.match(livePolicy,/form-action 'none'/);
  const traffic={label:'YUL',age:4,expires:582,stale:false,range:25,metric:0,fr:false,planes:[
    ['DE0000','ACA418','C-GITU','A321',5,6,7063,254,52,1150,7.81],
    ['DE0001','WJA213','C-FVUY','B738',-13,8,10400,281,132,-1300,15.26],
    ['DE0002','TSC621','C-GTSI','A332',-7,-13,12200,295,34,-800,14.76],
    ['DE0003','DAL152','N123DU','A220',15,-9,32000,442,210,0,17.49],
    ['DE0004','UAL240','N702UA','B38M',-4,20,29100,415,95,950,20.39],
    ['DE0005','POE108','C-GLQF','DH8D',-19,-5,4900,203,78,-700,19.65],
    ['DE0006','AFR347','F-HRBA','B789',18,11,null,null,null,null,21.1]
  ]};
  const airframe={
    airline:'Air Canada',model:'Airbus A321',manufacturer:'Airbus',category:'Commercial',
    year:2010,ageYears:16,owner:'Air Canada',squawk:'0524',emergency:'none',
    geometric:7240,selectedAltitude:12000,heading:51,magHeading:64,selectedHeading:60,
    ias:243,tas:265,mach:0.41,oat:-7,roll:3.2,bearing:40,closest:1.32,passSeconds:123,
    windDir:263,windSpeed:15,qnh:1010.5,source:'ADS-B',rssi:-17.2,seen:5,
    from:'YYZ',to:'YUL',fromName:'Toronto Pearson',toName:'Montréal–Trudeau',flightNumber:'AC418',
    fraction:.69,remainingNM:88.2,seconds:1250,plane:[.71,.31],
    path:Array.from({length:17},(_,i)=>[i/16,1-i/16-.12*Math.sin(i*Math.PI/16)])
  };
  const large={model:'Airbus A220',photo:true,credit:'Test Photographer',
    photoSource:'https://t.plnspttrs.net/12345/1234567_a1b2c3d4e5_280.jpg',
    photoLink:'https://www.planespotters.net/photo/1234567/aircraft-example?utm_source=api'};
  const aircraft=(id,call)=>({hex:id,callsign:call,...(id==='DE0000'?airframe:id==='DE0003'?large:
    id==='DE0002'?{model:'Airbus A330',airline:'Air Transat',photo:true,credit:'Test Photo',photoLink:'https://airport-data.com/aircraft/photo/demo.html'}:
    {owner:'<img src=x>',airline:'<img src=x>',photo:true,credit:'<script>',photoLink:'javascript:alert(1)'})});
  const browser=await chromium.launch({headless:true});
  try {
    for(const w of [360,412,1024]){
      // Both board languages must work independently of the browser's locale.
      const locale=w===412?'en-US':'fr-CA';
      const page=await browser.newPage({viewport:{width:w,height:844},hasTouch:true,locale});
      const language=async french=>{
        assert.equal(await page.evaluate(()=>navigator.language),locale);
        assert.equal(await page.locator('html').getAttribute('lang'),french?'fr-CA':'en');
      };
      const errors=[];
      const jpeg=Buffer.from(await page.evaluate(()=>{
        const c=document.createElement('canvas'); c.width=480;c.height=240;
        return c.toDataURL('image/jpeg').split(',')[1];
      }),'base64');
      const largeJpeg=Buffer.from(await page.evaluate(()=>{
        const c=document.createElement('canvas'); c.width=420;c.height=280;
        return c.toDataURL('image/jpeg').split(',')[1];
      }),'base64');
      let photos=0,details=0,cdn=0;
      let historyCode=200;
      const logs=Array.from({length:6},(_,i)=>({
        id:50+i,hex:traffic.planes[i][0],callsign:traffic.planes[i][1],type:traffic.planes[i][3],
        registration:traffic.planes[i][2],age:60+80*i,distance:i===0?1.2:i*3.35,
        altitude:i===5?null:3400+950*i,speed:i===5?null:160+20*i,overhead:i===0,count:i===5?1:5
      }));
      const sent=[];
      let airportStatus=202;
      let saved,showLive=false,requests=0,mode='normal',frSetup=false,lan=false,directory=0;
      let saves=0,finishes=0,saveStatus=200,holdSave,remaining=300000,home='YUL',applied=false;
      page.on('pageerror',error=>errors.push(error.message));
      await page.route('**/*',async r=>{
        const req=r.request(), path=new URL(req.url()).pathname;
        assert(!('x-view-code' in req.headers()));
        if(req.url()===large.photoSource){
          assert.equal(req.resourceType(),'image');
          assert.equal(req.method(),'GET');
          assert(!req.headers()['x-flight-tracker'] && !req.headers()['x-setup-start'] && !req.headers().referer);
          ++cdn;
          return r.fulfill({contentType:'image/jpeg',body:largeJpeg});
        }
        assert.notEqual(path,'/settings');
        if(path==='/'){
          assert.equal(req.method(),'GET');
          assert.equal(new URL(req.url()).search,'');
          const body=showLive?live:setupPage(frSetup,lan,remaining,home,applied,mode==='catalog'?realMaps:opts.airMaps);
          const headers={'Content-Security-Policy':showLive?livePolicy:setupPolicy};
          if(showLive)headers['Content-Language']=['fr','stale','offline'].includes(mode)?'fr-CA':'en';
          return r.fulfill({status:200,contentType:'text/html; charset=utf-8',body,headers});
        }
        if(['/traffic','/detail','/photo','/airport','/save','/done','/history','/track'].includes(path))
          assert.equal(req.headers()['x-flight-tracker'],'1');
        if(path==='/history'||path==='/track'){
          assert.equal(req.method(),'GET');
          const query=new URL(req.url()).search;
          if(historyCode!==200)return r.fulfill({status:historyCode,body:''});
          if(path==='/history'){
            assert.match(query,/^\?minutes=(15|30|60)&overhead=[01]&offset=(0|4)$/);
            const offset=Number(query.at(-1));
            const hits=query.includes('overhead=1')?(query.includes('minutes=15')?[]:logs.slice(0,1)):logs;
            return r.fulfill({json:{total:hits.length,rows:hits.slice(offset,offset+4)}});
          }
          assert.match(query,/^\?minutes=(15|30|60)&id=5[0-5]$/);
          const points=query.endsWith('55')?[[460,0,-16.75,null,null]]:[
            [90,-1.2,-1.5,3700,163],[75,-.65,-1.31,3550,162],[60,0,-1.2,3400,160],
            [45,.62,-1.19,3275,157],[30,1.25,-1.27,3125,154]
          ];
          return r.fulfill({json:{points}});
        }
        if(path==='/save'||path==='/done')assert.equal(req.headers()['x-setup-start'],String(started));
        if(path==='/airports.tsv'){
          directory++;
          assert.equal(req.method(),'GET');
          assert.equal(new URL(req.url()).search,'');
          if(mode==='unavailable')return r.fulfill({status:503,body:'Unavailable'});
          return r.fulfill({contentType:'text/tab-separated-values; charset=utf-8',body:mode==='catalog'?realAirports:airports});
        }
        if(path==='/airport'){
          assert.equal(req.url(),local+'airport');
          assert.equal(req.method(),'POST');
          assert.match(req.headers()['content-type'],/^application\/x-www-form-urlencoded/);
          const body=Object.fromEntries(new URLSearchParams(req.postData()));
          assert.deepEqual(body,{hex:'DE0000',callsign:'ACA418',code:body.code});
          sent.push(body.code);
          return r.fulfill({status:airportStatus,body:''});
        }
        if(path==='/detail'||path==='/photo'){
          assert.equal(req.method(),'GET');
          const url=new URL(req.url());
          assert.equal(url.host,'flight-tracker.local');assert.match(url.search,/^\?hex=[A-F\d]{6}$/);
          const id=url.searchParams.get('hex');
          if(path==='/photo'){
            photos++;
            return mode==='failedPhoto'?r.fulfill({status:404,body:'No photo'}):r.fulfill({contentType:'image/jpeg',body:jpeg});
          }
          details++;
          if(mode==='locked')return r.fulfill({status:403,body:'Denied'});
          if(mode==='missing')return r.fulfill({status:404,body:'Unavailable'});
          const p=traffic.planes.find(p=>p[0]===id);
          const json=aircraft(id,p?p[1]:'<img src=x>');
          if(mode==='wrongCredit')json.photoLink=large.photoLink.replace('1234567','7654321');
          if(mode==='rerouted')json.to='YQB';
          return r.fulfill({json});
        }
        if(path==='/traffic'){
          ++requests;
          assert.equal(req.method(),'GET');
          assert([local+'traffic',ip+'traffic'].includes(req.url()));
          assert(!req.headers().referer?.includes('#'));
          if(mode==='expired')return r.fulfill({status:403,body:'Denied'});
          if(mode==='offline')return r.abort();
          const payload=mode==='stale'?{...traffic,fr:true,stale:true,planes:[]}:
            mode==='fr'?{...traffic,fr:true,metric:1}:mode==='imperial'?{...traffic,metric:2}:mode==='unknown'?{...traffic,metric:1,planes:[['BAD000','<img src=x>','Q','',4,7,null,null,null,null,8.1]]}:traffic;
          return r.fulfill({json:payload});
        }
        if(path==='/save'){
          assert.equal(req.method(),'POST');
          if(lan)assert.equal(req.url(),local+'save');
          saved=new URLSearchParams(req.postData());
          assert(!saved.has('token'));
          assert(!saved.has('eastern'));
          for(const key of ['clockMode','utcOffset','utcMinute'])assert.equal(saved.getAll(key).length,1);
          assert.match(saved.get('clockMode'),/^[012]$/);
          assert.match(saved.get('utcMinute'),/^(0|15|30|45)$/);
          const offset=Number(saved.get('utcOffset'))*60+Number(saved.get('utcMinute'));
          assert(offset>=-720 && offset<=840);
          if(!lan)return r.fulfill({body:'Saved settings.'});
          ++saves;
          assert(saved.has('keep')&&!saved.has('ssid')&&!saved.has('pass'));
          if(holdSave)await holdSave;
          if(saveStatus!==200)return r.fulfill({status:saveStatus,body:saveStatus===400?'Check the coordinates.':'Denied'});
          frSetup=saved.has('french');
          applied=true;
          return r.fulfill({body:'Saved. The tracker is still connected.',headers:{'X-Recent-Airports':'YQB NRT'}});
        }
        if(path==='/done'){
          assert(lan);
          assert.equal(req.url(),local+'done');
          assert.equal(req.method(),'POST');
          assert(!req.postData());
          applied=false;
          ++finishes;
          return r.fulfill({body:'OK'});
        }
        return r.abort();
      });
      await page.goto('http://tracker.test/');
      await language(false);
      assert.equal(await page.locator('[name="keep"]').isChecked(),true);
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      if(w===412) await page.screenshot({path:'out/phone.png'});
      assert.equal(directory,0);
      const input=page.locator('#airport'), matches=page.locator('#matches .choose');
      const country=page.locator('#country'), stars=page.locator('#matches .star');
      const codes=async()=> (await matches.allInnerTexts()).map(s=>s.split(/\s/)[0]);
      const field=name=>page.locator('[name='+name+']');
      assert.match(await page.locator('#homeHint').textContent(),/replaces Home when you save/);
      await field('lat').fill('45.101');
      assert.equal(await field('label').inputValue(),'');
      assert.equal(await field('label').getAttribute('placeholder'),'LOCAL');
      assert.equal(directory,0);
      home='LOFT';
      await page.reload();
      await field('lon').fill('-71.111');
      assert.equal(await field('label').inputValue(),'LOFT');
      assert.equal(saved,undefined);
      home='YUL';
      await page.reload();
      const checkQuebec=async()=>{
        assert.equal(await field('label').inputValue(),'YQB');
        assert.equal(await field('lat').inputValue(),'46.79110');
        assert.equal(await field('lon').inputValue(),'-71.39330');
      };
      await page.locator('#world').tap();
      await country.waitFor();
      assert.equal(await country.locator('option').count(),6);
      await country.selectOption('JP');
      assert.deepEqual(await codes(),['NRT']);
      await page.locator('#recent').tap();
      assert.deepEqual(await codes(),['NRT','JFK','YYZ','AMS']);
      await page.locator('#maps').tap();
      await matches.first().waitFor();
      assert.equal(await matches.count(),6);
      await page.locator('#nextAir').tap();
      assert.deepEqual(await codes(),['YVR']);
      await page.locator('#prevAir').tap();
      await input.fill('JFK');
      await stars.first().tap();
      assert.equal(await field('label').inputValue(),'YUL');
      assert.equal(await stars.first().getAttribute('aria-pressed'),'true');
      assert(await input.evaluate(el=>el.checkValidity()));
      await input.fill('');
      await page.locator('#favorites').tap();
      assert.deepEqual(await codes(),['AMS','NRT','JFK']);
      await stars.last().tap();
      assert(await field('airFavorites').isDisabled());
      await stars.first().tap();
      assert.equal(await field('airFavorites').inputValue(),'NRT');
      assert(!await field('airFavorites').isDisabled());
      await page.locator('#world').tap();
      await input.tap();
      await page.keyboard.type('cyqb');
      await page.keyboard.press('Enter');
      assert.equal(saved,undefined);
      assert.equal(await matches.count(),1);
      await matches.first().tap();
      await checkQuebec();
      await input.fill('Québec');
      assert.equal(await matches.count(),1);
      await input.fill('Jean Lesage');
      assert.equal(await matches.count(),1);
      await matches.first().tap();
      await checkQuebec();
      await page.locator('#world').tap();
      await country.selectOption('NL');
      assert.deepEqual(await codes(),['AMS']);
      await country.selectOption('');
      await input.fill('montreal');
      assert.equal(await matches.count(),3);
      await input.fill('MONTRÉAL');
      assert.equal(await matches.count(),3);
      await input.fill('tst');
      assert.equal(await matches.count(),1);
      assert((await matches.first().innerText()).includes('<img src=x>'));
      assert.equal(await page.locator('#matches img,#matches script').count(),0);
      await input.fill('invalid latitude');
      assert.equal(await matches.count(),0);
      await input.fill('narita');
      await input.press('Enter');
      assert.equal(saved,undefined);
      assert.equal(await matches.count(),1);
      await input.fill('rjaa');
      await matches.first().tap();
      assert.equal(await input.inputValue(),'');
      assert.equal(await field('label').inputValue(),'NRT');
      assert.equal(await field('lon').inputValue(),'140.3');
      await field('lat').fill('35.6');
      assert.equal(await field('label').inputValue(),'');
      await input.fill('cyzz');
      await matches.first().tap();
      assert.equal(await field('label').inputValue(),'CYZZ');
      await input.fill('cmb');
      await matches.first().tap();
      assert.equal(await field('label').inputValue(),'CMB');
      await field('label').fill('LOCAL');
      await field('lon').fill('79.7');
      assert.equal(await field('label').inputValue(),'LOCAL');
      assert.equal(directory,1);
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await input.fill('KJFK');await matches.first().tap();
      await page.locator('summary').nth(2).tap();
      const units=field('metric');
      assert.equal(await units.inputValue(),'0');
      await units.selectOption('1');
      assert.equal(await page.locator('[name=zoom] option:checked').textContent(),'46.3 km');
      await units.selectOption('2');
      assert.equal(await page.locator('[name=zoom] option:checked').textContent(),'28.8 mi');
      assert.equal(await page.locator('[name=altitude] option').nth(1).textContent(),'Below 10 000 ft');
      await page.locator('[name=zoom]').selectOption('2');
      await page.locator('[name=map]').check();
      await page.locator('[name=category]').selectOption('4');
      await page.locator('[name=autoZoom]').check();
      const display=page.locator('details:has(#display)'),clock=field('clockMode'),utc=field('utcOffset');
      await display.locator('summary').tap();
      assert.equal(await clock.inputValue(),'0');
      assert.match(await page.locator('#clockHint').innerText(),/airport .*daylight saving/);
      assert(await utc.isHidden());
      await clock.selectOption('1');
      assert.match(await page.locator('#clockHint').innerText(),/saved Home/);
      assert(await utc.isHidden());
      await clock.selectOption('2');
      assert(await utc.isVisible());
      assert.equal(await utc.locator('option').count(),105);
      for(const [value,text] of [[-720,'UTC-12:00'],[-15,'UTC-00:15'],[0,'UTC+00:00'],[345,'UTC+05:45'],[840,'UTC+14:00'],[-210,'UTC-03:30']]){
        await utc.selectOption(String(value));
        assert.equal(await utc.locator('option:checked').textContent(),text);
      }
      await display.locator('summary').tap();
      await page.locator('summary').nth(4).tap();
      await page.locator('[name=retention]').selectOption('2');
      await page.locator('[name=watch]').fill('a388');
      await page.locator('#audio summary').tap();
      const volume=field('volume'), intro=field('introSound'), confirm=field('confirmSound'), audible=field('sound');
      assert.equal(await volume.inputValue(),'5');
      assert(await page.getByLabel('Confirmation sounds').isChecked());
      assert(await intro.isChecked() && !await audible.isChecked());
      await volume.selectOption('0');
      assert(await intro.isChecked() && await confirm.isChecked() && !await audible.isChecked());
      await confirm.uncheck();
      assert(await intro.isChecked() && !await audible.isChecked());
      await intro.uncheck();
      await audible.check();
      await volume.selectOption('8');
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await page.locator('details:has(#restore) summary').tap();
      await page.locator('[name=keep]').uncheck();
      await page.locator('[name=ssid]').fill('test-only-network');
      await page.locator('[name=pass]').fill('test-only-private');
      const downloaded=page.waitForEvent('download');
      await page.locator('#export').tap();
      const file=await downloaded;
      const raw=fs.readFileSync(await file.path(),'utf8');
      assert(!/test-only|token|ssid|pass|airFavorites|airRecent|airMaps|NRT/i.test(raw));
      const backup=JSON.parse(raw);
      assert.equal(backup.clockMode,2);
      assert.equal(backup.utcOffset,-4);
      assert.equal(backup.utcMinute,30);
      assert(!('eastern' in backup));
      assert.equal(backup.metric,2);
      assert.equal(backup.volume,8);
      assert.equal(backup.introSound,false);
      assert.equal(backup.confirmSound,false);
      assert.equal(backup.sound,true);
      assert.equal(backup.watch,'A388');assert.equal(backup.category,4);
      assert.equal(backup.autoZoom,true);assert.equal(backup.label,'JFK');
      await page.locator('[name=keep]').check();
      await input.fill('CYUL');await matches.first().tap();
      await page.locator('[name=watch]').fill('');
      const restore=async doc=>page.locator('#restore').setInputFiles({name:'file.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(doc))});
      for(const broken of [{...backup,metric:3},{...backup,metric:null},{...backup,metric:'2'},{...backup,category:42},{...backup,autoZoom:1},{...backup,token:'bogus'},{...backup,lat:91},{...backup,watch:'<html>'},
                           {...backup,volume:11},{...backup,volume:-1},{...backup,volume:1.5},{...backup,volume:'7'},
                           {...backup,clockMode:-1},{...backup,clockMode:3},{...backup,clockMode:'2'},{...backup,eastern:true},
                           {...backup,utcOffset:-13},{...backup,utcOffset:14},{...backup,utcOffset:5.5},
                           {...backup,utcMinute:undefined},{...backup,utcMinute:1},{...backup,utcMinute:'30'},
                           {...backup,volume:undefined},{...backup,introSound:undefined},{...backup,introSound:1},
                           {...backup,confirmSound:1},{...backup,confirmSound:null}]){
        await page.locator('#result').evaluate(el=>el.value='');
        await restore(broken);
        await page.waitForFunction(()=>document.querySelector('#result').value.includes('Invalid'));
        assert.equal(await page.locator('[name=label]').inputValue(),'YUL');
      }
      for(const eastern of [false,true]){
        await page.locator('#result').evaluate(el=>el.value='');
        await restore({...backup,clockMode:undefined,utcMinute:undefined,eastern});
        await page.waitForFunction(()=>document.getElementById('result').value.includes('Review'));
        assert.equal(await clock.inputValue(),eastern?'0':'2');
        assert.equal(await utc.inputValue(),'-240');
        assert.equal(await page.locator('#fixedOffset').evaluate(el=>el.hidden),eastern);
      }
      for(const [label,expected] of [['JFK',''],['KJFK',''],['LOFT','LOFT'],['MY HOME','MY HOME']]){
        await page.locator('#result').evaluate(el=>el.value='');
        await restore({...backup,label});
        await page.waitForFunction(()=>document.getElementById('result').value.includes('Review'));
        assert.equal(await field('label').inputValue(),label);
        await field('lon').fill('10.2');
        assert.equal(await field('label').inputValue(),expected);
      }
      for(const [value,expected] of [[true,1],[false,0],[1,1],[0,0],[2,2],[undefined,2]]){
        await page.locator('#result').evaluate(el=>el.value='');
        await restore({...backup,metric:value});
        await page.waitForFunction(()=>document.getElementById('result').value.includes('Review'));
        assert.equal(await units.inputValue(),String(expected));
      }
      await volume.selectOption('0');
      await intro.check();
      await page.locator('#result').evaluate(el=>el.value='');
      await restore({...backup,volume:undefined,introSound:undefined,confirmSound:undefined});
      await page.waitForFunction(()=>document.getElementById('result').value.includes('Review'));
      assert.equal(await volume.inputValue(),'0');
      assert(await intro.isChecked() && !await confirm.isChecked());
      await confirm.check();
      await page.locator('#result').evaluate(el=>el.value='');
      await restore({...backup,confirmSound:undefined});
      await page.waitForFunction(()=>document.getElementById('result').value.includes('Review'));
      assert(await confirm.isChecked() && !await intro.isChecked());
      await page.locator('#result').evaluate(el=>el.value='');
      await restore(backup);
      await page.waitForFunction(()=>document.querySelector('#result').value.includes('Review'));
      assert.equal(await volume.inputValue(),'8');
      assert(!await intro.isChecked() && !await confirm.isChecked() && await audible.isChecked());
      assert.equal(await page.locator('[name=label]').inputValue(),'JFK');
      assert.equal(await page.locator('[name=watch]').inputValue(),'A388');
      assert.equal(saved,undefined);
      await page.getByText('Save and restart',{exact:true}).tap();
      await page.waitForFunction(()=>document.getElementById('saved').value.includes('Saved'));
      assert(await page.locator('#setup .go').isDisabled());
      assert(await page.locator('#done').isHidden());
      assert.equal(saved.get('metric'),'2');
      assert.equal(saved.get('clockMode'),'2');
      assert.equal(saved.get('utcOffset'),'-4');
      assert.equal(saved.get('utcMinute'),'30');
      assert.equal(saved.get('volume'),'8');
      assert(!saved.has('introSound') && !saved.has('confirmSound') && saved.has('sound'));
      assert.equal(saved.get('zoom'),'2');assert.equal(saved.get('label'),'JFK');assert.equal(saved.has('map'),true);
      assert.equal(saved.has('pass'),false);
      assert.equal(saved.has('airport'),false);
      assert.equal(saved.get('airFavorites'),'NRT');
      assert(!saved.has('airMaps')&&!saved.has('airRecent'));
      assert.equal(await page.locator('#firmwareTab,#updates,[name=image]').count(),0);
      assert.deepEqual(errors,[]);
      assert.equal(saved.get('watch'),'A388');
      assert.equal(saved.get('category'),'4');assert.equal(saved.get('retention'),'2');
      frSetup=true;mode='unavailable';
      await page.reload();
      await language(true);
      assert.equal(await page.locator('#location summary').textContent(),'Point de suivi');
      await display.locator('summary').tap();
      assert.equal(await page.getByLabel('Horloge principale').inputValue(),'0');
      assert.match(await page.locator('#clockHint').innerText(),/changements d’heure/);
      await clock.selectOption('1');
      assert.match(await page.locator('#clockHint').innerText(),/domicile/);
      await clock.selectOption('2');
      assert.equal(await page.getByLabel(/^Décalage UTC/).inputValue(),'-300');
      await clock.selectOption('0');
      await display.locator('summary').tap();
      assert.match(await page.locator('#homeHint').textContent(),/devient votre base/);
      assert.equal(await page.locator('#audio summary').textContent(),'Son');
      await page.locator('#audio summary').tap();
      assert.equal(await page.getByLabel('Volume du haut-parleur').inputValue(),'5');
      assert.equal(await volume.locator('option').first().textContent(),'0% · Muet');
      assert(await page.getByLabel('Son au démarrage').isChecked());
      assert(await page.getByLabel('Sons de confirmation').isChecked());
      await page.locator('#audio summary').tap();
      assert.match(await page.locator('[name=metric] option').nth(2).textContent(),/Impérial/);
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await page.locator('#favorites').tap();
      await page.waitForFunction(()=>document.getElementById('found').value.includes('indisponible'));
      await field('label').fill('MY HOME');
      assert.equal(await field('label').inputValue(),'MY HOME');
      mode='normal';
      await page.locator('#maps').tap();
      await matches.first().waitFor();
      assert.equal(await matches.count(),6);
      assert.equal(await page.locator('#favorites').textContent(),'Favoris');
      assert.equal(await page.locator('#maps').textContent(),'Cartes');
      assert.equal(await page.locator('#recent').textContent(),'Récents');
      assert.equal(await page.locator('#world').textContent(),'Monde');
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await input.fill('rjaa');
      assert.equal(await matches.count(),0);
      await page.locator('#world').tap();
      assert.equal(await matches.count(),1);
      assert.match(await country.locator('option[value="JP"]').textContent(),/Japon/);
      await page.locator('#closeAir').tap();
      assert.equal(await input.inputValue(),'');
      assert.equal(await field('label').inputValue(),'MY HOME');
      frSetup=false; mode='catalog';
      await page.reload();
      await page.locator('#world').tap();
      await country.waitFor();
      const firstCode=async()=> (await matches.first().innerText()).split(/\s/)[0];
      assert.equal(await country.locator('option').count(),new Set(realAirports.trimEnd().split('\n').map(r=>r.split('\t')[2])).size+1);
      await country.selectOption('NL');
      assert.equal(await firstCode(),'AMS');
      assert.equal(await page.locator('#found').textContent(),'1–6 of '+realAirports.split('\n').filter(r=>r.split('\t')[2]==='NL').length);
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      if(w===412)await page.screenshot({path:'out/phone-airports.png'});
      await country.selectOption('');
      await page.locator('#maps').tap();
      assert.equal(await page.locator('#found').textContent(),'1–6 of '+realMaps.split(' ').length);
      for(const code of ['SYD','NRT','GRU','JNB','DXB','MEX']){
        await input.fill(code);
        assert.equal(await firstCode(),code);
      }
      await input.fill('SCIP');
      assert(!(await codes()).includes('IPC'));
      await page.locator('#world').tap();
      assert.equal(await firstCode(),'IPC');
      for(const [key,code] of [['SYD','SYD'],['eham','AMS'],['Montréal','YHU'],['CYUL','YUL'],['Quebec City','YQB'],['CYQB','YQB'],['Jean Lesage','YQB']]){
        await input.fill(key);
        assert.equal(await firstCode(),code,key);
      }
      await matches.first().tap();
      await checkQuebec();
      await page.locator('#audio summary').tap();
      await volume.selectOption('0');
      await page.getByText('Save and restart',{exact:true}).tap();
      await page.waitForFunction(()=>document.getElementById('saved').value.includes('Saved'));
      assert.equal(saved.get('label'),'YQB');
      assert(!saved.has('airFavorites'));
      assert.equal(saved.get('volume'),'0');
      assert(saved.has('introSound') && saved.has('confirmSound') && !saved.has('sound'));
      assert.equal(saved.get('lat'),'46.79110');
      assert.equal(saved.get('lon'),'-71.39330');
      mode='normal';lan=true;
      for(const french of [false,true]){
        frSetup=french;saved=undefined;
        saves=finishes=0;saveStatus=200;remaining=300000;
        await page.goto(ip);
        assert.equal(page.url(),ip);
        assert(await page.locator('#setup').isVisible());
        await language(french);
        await page.goto(local);
        assert.equal(page.url(),local);
        assert(await page.locator('#setup').isVisible());
        assert.equal(await page.locator('#hint,[name=token]').count(),0);
        await language(french);
        assert.equal(await page.locator('#network,#firmwareTab,#updates,[name=pass],[name=ssid]').count(),0);
        assert(await field('keep').isChecked() && await field('keep').isHidden());
        assert.match(await page.locator('#lanNote').textContent(),french?/Changer de Wi-Fi/:/Change Wi-Fi/);
        const save=page.getByRole('button',{name:french?'Enregistrer les réglages':'Save settings',exact:true});
        assert(await save.isVisible());
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
        if(w===412&&!french)await page.screenshot({path:'out/phone-lan.png'});
        await display.locator('summary').tap();
        if(w===412&&!french){
          await display.evaluate(el=>el.scrollIntoView());
          await page.screenshot({path:'out/phone-clock.png'});
        }
        await display.locator('summary').tap();
        await field('lon').fill('-71.123');
        assert.equal(await field('label').inputValue(),'');
        await page.locator('details:has(#restore) summary').tap();
        await restore({...backup,french});
        await page.locator('#result').filter({hasText:french?'Vérifiez':'Review'}).waitFor();
        assert.doesNotMatch(await page.locator('#result').textContent(),/restart|redémarr/i);
        assert.equal(await field('label').inputValue(),'JFK');
        assert.equal(await clock.inputValue(),'2');
        assert.equal(await utc.inputValue(),'-210');
        await display.locator('summary').tap();
        await utc.selectOption('345');
        await clock.selectOption(french?'0':'1');
        assert(await utc.isHidden());
        await display.locator('summary').tap();
        await field('lat').fill('50.1');
        assert.equal(await field('label').inputValue(),'');
        await input.fill('cyqb');
        await stars.first().tap();
        await matches.first().tap();await checkQuebec();
        // The saved network must survive a form reset or browser state restoration.
        await field('keep').evaluate(n=>{n.checked=false});
        const done=page.locator('#done'), status=page.locator('#saved');
        assert(await done.isHidden());
        // Hold the first reply so a second submit cannot race the first.
        let release;
        holdSave=new Promise(resolve=>{release=resolve});
        const posting=page.waitForRequest(local+'save');
        await save.tap();
        await posting;
        assert(await save.isDisabled());
        await page.locator('#setup').evaluate(form=>form.requestSubmit());
        release();holdSave=undefined;
        await status.filter({hasText:french?/enregistré/i:/saved/i}).waitFor();
        assert(await save.isEnabled());
        assert.equal(saves,1);
        assert(await done.isVisible());
        assert.equal(await done.innerText(),french?'Terminé':'Done');
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
        assert.equal(saved.get('airFavorites'),'AMS NRT YQB');
        assert(await field('airFavorites').isDisabled());
        assert(await page.locator('#airChange').isHidden());
        assert.equal(saved.has('french'),french);
        assert.equal(saved.get('clockMode'),french?'0':'1');
        assert.equal(saved.get('utcOffset'),'5');
        assert.equal(saved.get('utcMinute'),'45');
        assert.equal(saved.get('label'),'YQB');
        assert.equal(saved.get('metric'),'2');
        assert.equal(saved.get('volume'),'8');
        assert(!saved.has('introSound') && !saved.has('confirmSound') && saved.has('sound'));
        // Undo the star relative to the newly saved list, not the page-load list.
        await page.locator('#recent').tap();
        assert.deepEqual(await codes(),['YQB','NRT']);
        await stars.first().tap();
        assert(await done.isHidden());
        assert(!await field('airFavorites').isDisabled());
        await field('lat').fill('45.111');
        await field('lon').fill('-73.555');
        await field('label').fill('HOME');
        saveStatus=400;
        await save.tap();
        await status.filter({hasText:'Check the coordinates.'}).waitFor();
        assert(await save.isEnabled() && await done.isHidden());
        assert.equal(saves,2);
        assert.equal(saved.get('airFavorites'),'AMS NRT');
        assert(!await field('airFavorites').isDisabled());
        saveStatus=200;
        await save.tap();
        await done.waitFor();
        assert(await save.isEnabled());
        assert.equal(saves,3);
        assert.equal(saved.get('airFavorites'),'AMS NRT');
        assert.equal(saved.get('label'),'HOME');
        assert.equal(saved.get('lat'),'45.111');
        assert.equal(saved.get('lon'),'-73.555');
        assert(await field('airFavorites').isDisabled());
        await done.tap();
        await page.locator('#setup').waitFor({state:'hidden'});
        assert.equal(finishes,1);
        assert.equal(saves,3);
        assert.match(await page.locator('#lanNote').innerText(),french?/fermé/i:/closed/i);
        // Reload uses the tracker's remaining time. Exercise both a server
        // refusal and local expiry, with instructions for reopening setup.
        remaining=french?250:300000;
        saveStatus=403;
        await page.reload();
        assert.equal(page.url(),local);
        if(!french)await save.tap();
        await status.filter({hasText:/Wi-Fi/}).waitFor({timeout:5000});
        assert(await save.isDisabled() && await done.isHidden());
        assert.equal(saves,french?3:4);
        assert.deepEqual(errors,[]);
      }
      // A language change saved in setup refreshes the controls and keeps
      // Done available for this session. Failures must not change language.
      remaining=300000;frSetup=false;saveStatus=200;
      await page.goto(local);
      for(const french of [true,false]){
        await page.locator('details:has(#display) summary').tap();
        await field('french').setChecked(french);
        await language(!french);
        saveStatus=400;
        await page.locator('#setup .go').tap();
        await page.locator('#saved').filter({hasText:'Check the coordinates.'}).waitFor();
        assert.equal(frSetup,!french);
        await language(!french);
        saveStatus=200;
        await Promise.all([page.waitForEvent('load'),page.locator('#setup .go').tap()]);
        assert.equal(page.url(),local);
        assert.equal(frSetup,french);
        await language(french);
        assert.equal(await page.locator('#location summary').textContent(),french?'Point de suivi':'Tracking location');
        assert.equal(await page.locator('#done').innerText(),french?'Terminé':'Done');
        assert(await page.locator('#done').isVisible());
      }
      await page.locator('#done').tap();
      await page.locator('#setup').waitFor({state:'hidden'});
      lan=frSetup=false;showLive=true;
      await page.addInitScript(()=>{
        Date.now=()=>Date.UTC(2026,11,26,13,4,0);
        const original=window.fetch;
        window.fetch=(...args)=>{
          if(location.hash)throw Error('Unexpected URL fragment');
          return original(...args);
        };
      });
      const reopen=async()=>{
        await page.reload();
        if(mode!=='offline')await page.locator('#view').waitFor();
      };
      const privacy=async (url,closed=false)=>{
        assert.equal(page.url(),url);
        assert(await page.evaluate(()=>!history.state&&!localStorage.length&&!sessionStorage.length&&!document.cookie));
        if(closed)assert(await page.evaluate(()=>data===null));
      };
      mode='expired';
      await page.goto(local);
      assert.equal(await page.locator('#pin,#connect,#login input').count(),0);
      await page.locator('#warning').filter({hasText:'Session ended'}).waitFor();
      await language(false);
      assert.match(await page.locator('#intro').textContent(),/More → Live/);
      await privacy(local,true);
      assert(await page.locator('#view').isHidden());
      assert.equal(requests,1);
      mode='normal';
      await page.goto(ip);
      await page.locator('#rows button').first().waitFor();
      await privacy(ip);
      await reopen();
      await privacy(ip);
      assert.equal(requests,3);
      await page.goto(local);
      await page.locator('#rows button').first().waitFor();
      await language(false);
      assert.equal(await page.locator('#lock').textContent(),'Close view');
      await privacy(local);
      if(w===412)await page.screenshot({path:'out/phone-live.png'});
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      assert.equal(await page.locator('#blips g').count(),7);
      const card=page.locator('#detail'), tabs=page.locator('#tabs button'), panel=page.locator('#sheet');
      const session=await page.context().newCDPSession(page);
      const swipe=async (dir,start=panel)=>{
        const {x,width}=await panel.boundingBox();
        const {y,height}=await start.boundingBox();
        const move=(type,f)=>session.send('Input.dispatchTouchEvent',{type,touchPoints:f===null?[]:[{x:x+width*f,y:y+height/2,id:1}]});
        const f=dir==='left'?.8:.2;
        await move('touchStart',f);await move('touchMove',.5);
        await move('touchMove',1-f);await move('touchEnd',null);
        // Let Chromium present the selected card before sending a new tap.
        await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done))));
      };
      const active=async n=>{
        await page.locator('#tab'+n+'[aria-selected=true]').waitFor({timeout:3500});
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      };
      const shot=async name=>{
        if(w===412){
          await page.evaluate(()=>scrollTo(0,0));
          await page.screenshot({path:'out/phone-'+name+'.png'});
        }
      };
      const timeline=page.locator('#timeline'),toggle=page.locator('#historyToggle');
      const recentPasses=page.locator('#passes button'),replay=page.locator('#replay');
      await toggle.tap();
      await recentPasses.nth(3).waitFor();
      assert(await page.locator('#current').isHidden());
      assert.equal(await page.locator('#passPage').innerText(),'1 / 2');
      assert.match(await recentPasses.first().textContent(),/Overhead.*ACA418.*1.2 NM/);
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await shot('history');
      await page.locator('#passNext').tap();
      await recentPasses.filter({hasText:'POE108'}).tap();
      await replay.waitFor();
      assert(await page.locator('#playPass').isDisabled());
      assert.equal(await page.locator('#trailPlot g path').count(),0);
      assert.match(await page.locator('#readings').innerText(),/16.8 NM.*—.*—/);
      await page.locator('#reloadPasses').tap();
      await page.locator('#passPrev').tap();
      await recentPasses.nth(3).waitFor();
      await page.locator('#overheadOnly').tap();
      await recentPasses.first().waitFor();
      assert.equal(await recentPasses.count(),1);
      await timeline.getByText('15 min',{exact:true}).tap();
      await page.locator('#passStatus').filter({hasText:/No overhead/}).waitFor();
      await timeline.getByText('60 min',{exact:true}).tap();
      await recentPasses.first().tap();
      await replay.waitFor();
      const slider=page.locator('#scrub'),play=page.locator('#playPass');
      assert.equal(await slider.inputValue(),'0');
      await page.locator('#closestPass').tap();
      assert.equal(await slider.inputValue(),'2');
      assert.equal(await page.locator('#trailPlot g path').count(),1);
      assert.match(await page.locator('#readings').textContent(),/1.2 NM.*3400 ft.*160 kt/);
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await shot('replay');
      await play.tap();
      await page.waitForFunction(()=>document.getElementById('scrub').value==='4',{},{timeout:4000});
      assert.equal(await play.innerText(),'Play');
      await slider.press('ArrowLeft');
      assert.equal(await slider.inputValue(),'3');
      await page.locator('#reloadPasses').tap();await recentPasses.first().waitFor();
      historyCode=404;await recentPasses.first().tap();
      await page.locator('#passStatus').filter({hasText:/expired/}).waitFor();
      historyCode=503;await page.locator('#reloadPasses').tap();
      await page.locator('#passStatus').filter({hasText:/unavailable/}).waitFor();
      historyCode=200;await page.locator('#allPasses').tap();await recentPasses.nth(3).waitFor();
      await toggle.tap();
      assert(await timeline.isHidden());
      assert.equal(await recentPasses.count(),0);
      assert.equal(details,0);assert.equal(photos,0);
      await page.locator('#more').tap();
      await active(0);
      await page.waitForFunction(()=>document.querySelector('#hero').textContent.includes('Airbus A321'),undefined,{timeout:4000});
      assert((await card.textContent()).includes('Airbus A321'));
      assert((await card.textContent()).includes('2010'));
      assert((await card.textContent()).includes('AC418'));
      await shot('overview');
      await swipe('left');await active(1);
      assert.equal(await panel.locator('polyline').count(),1);
      assert((await panel.textContent()).includes('YYZ'));
      assert((await panel.textContent()).includes('69%'));
      assert((await panel.textContent()).includes('2:03'));
      await shot('flight');
      const origin=page.locator('#from'),destination=page.locator('#to');
      const dialog=page.getByRole('dialog'), send=dialog.locator('#send'), dismiss=dialog.locator('#dismiss');
      const response=async text=>dialog.locator('#approval').filter({hasText:text}).waitFor({timeout:3500});
      assert.equal(await panel.locator('button[aria-haspopup=dialog]').count(),2);
      await swipe('right',origin);await active(0);
      assert(await dialog.isHidden());
      await tabs.nth(1).tap();await active(1);
      await origin.tap();
      assert.equal(await send.textContent(),'Send YYZ to tracker');
      await response('Track airport');
      await shot('request');
      await dismiss.tap();
      await destination.press('Enter');
      assert.equal(await send.textContent(),'Send YUL to tracker');
      await page.keyboard.press('Escape');
      assert(await dialog.isHidden());
      assert(await destination.evaluate(n=>document.activeElement===n));
      assert.deepEqual(sent,[]);
      await origin.tap();
      for(const [status,message] of [[409,'Radar or Live'],[503,'unavailable'],[404,'Airport not found']]){
        airportStatus=status;
        await send.tap();await response(message);
      }
      assert(await send.isHidden());
      await dismiss.tap();
      airportStatus=202;
      await destination.tap();await send.tap();await response('Confirm on tracker');
      assert.match(await dialog.textContent(),/30 seconds/);
      assert(await send.isHidden());
      if(w===412){
        await page.waitForResponse(r=>r.url().includes('/detail?'),{timeout:7500});
        await response('Confirm on tracker');
        await dismiss.tap();await origin.tap();
        mode='rerouted';
        await dialog.waitFor({state:'hidden',timeout:7500});
        assert.match(await destination.textContent(),/YQB/);
        mode='normal';
      }else await dismiss.tap();
      assert.deepEqual(sent,['YYZ','YYZ','YYZ','YUL']);
      await swipe('left',destination);await active(2);
      assert(await dialog.isHidden());
      assert((await panel.textContent()).includes('12000 ft'));
      assert((await panel.textContent()).includes('1150 ft/min'));
      assert((await panel.textContent()).includes('0.410'));
      await shot('telemetry');
      await swipe('left');await active(3);
      assert((await panel.textContent()).includes('0524'));
      assert((await panel.textContent()).includes('Air Canada'));
      assert((await panel.textContent()).includes('-17.2 dBFS'));
      assert((await panel.textContent()).includes('1010.5 hPa'));
      assert((await panel.textContent()).includes('Commercial'));
      await shot('technical');
      await swipe('right');await active(2);
      await tabs.nth(1).tap();await active(1);
      await tabs.nth(1).press('ArrowLeft');await active(0);
      await tabs.nth(0).press('End');await active(3);
      await page.locator('#collapse').tap();
      assert(await page.locator('#tabs').isHidden());
      assert(await page.locator('#more').isVisible());
      await page.locator('#rows button').nth(2).tap();
      await active(0);
      assert.equal(await page.locator('#callsign').textContent(),'TSC621');
      await page.locator('#hero img').waitFor();
      await page.waitForFunction(()=>document.querySelector('#hero img')?.naturalWidth===480);
      assert.equal(await page.locator('#hero a').getAttribute('rel'),'noopener noreferrer');
      assert.equal(await page.locator('#hero a').getAttribute('href'),'https://airport-data.com/aircraft/photo/demo.html');
      const zoom=page.locator('#enlarge'),preview=page.locator('#preview');
      const fullSize=async()=>{
        const {width,height}=page.viewportSize();
        assert.deepEqual(await preview.boundingBox(),{x:0,y:0,width,height});
        assert.equal((await preview.locator('img').boundingBox()).width,width);
        assert.equal(await preview.locator('img').evaluate(img=>getComputedStyle(img).objectFit),'contain');
      };
      await page.locator('#hero img').tap();
      await preview.getByRole('button',{name:'Close photo'}).waitFor();
      await fullSize();
      assert.equal(await preview.locator('h2').textContent(),'TSC621 · C-GTSI');
      assert.equal(await preview.locator('img').getAttribute('src'),await page.locator('#hero img').getAttribute('src'));
      assert.equal(await preview.locator('a').textContent(),'© Test Photo');
      assert.equal(await preview.locator('a').getAttribute('href'),'https://airport-data.com/aircraft/photo/demo.html');
      assert.equal(await preview.locator('a').getAttribute('rel'),'noopener noreferrer');
      if(w===412){
        await page.setViewportSize({width:844,height:w});await fullSize();
        await page.waitForResponse(r=>r.url().includes('/detail?'),{timeout:7500});
        await page.setViewportSize({width:w,height:844});await fullSize();
      }
      await preview.locator('img').tap();
      assert(await preview.isHidden());
      await active(0);
      assert(await zoom.evaluate(n=>document.activeElement===n));
      await zoom.press('Enter');
      assert(await preview.isVisible());
      await page.keyboard.press('Escape');
      assert(await preview.isHidden());
      assert(await zoom.evaluate(n=>document.activeElement===n));
      assert.equal(await page.locator('#callsign').textContent(),'TSC621');
      assert.equal(await preview.locator('img,a').count(),0);
      await swipe('left',zoom);await active(1);
      assert(await preview.isHidden());
      assert.equal(photos,1);
      // The larger thumbnail uses the provider's own URL. It never passes
      // through the tracker's authenticated /photo request.
      await page.locator('#rows button').nth(3).press('Enter');
      await active(0);
      await page.waitForFunction(()=>document.querySelector('#hero img')?.naturalWidth===420);
      assert(cdn>0);
      const checkLarge=async part=>{
        const image=part.locator('img'), source=part.locator('a');
        assert.equal(await image.getAttribute('src'),large.photoSource);
        assert.equal(await image.getAttribute('referrerpolicy'),'no-referrer');
        assert.equal(await source.getAttribute('href'),large.photoLink);
        assert.equal(await source.getAttribute('rel'),'noopener noreferrer');
        assert.equal(await source.getAttribute('target'),'_blank');
        assert.match(await source.textContent(),/© Test Photographer/);
        assert.match(await source.textContent(),/Planespotters\.net/);
      };
      await checkLarge(page.locator('#hero'));
      await zoom.tap();
      await preview.waitFor();
      await fullSize();
      await checkLarge(preview);
      await preview.locator('img').tap();
      const rendered=cdn;
      await page.evaluate(()=>load());
      await checkLarge(page.locator('#hero'));
      assert.equal(cdn,rendered);
      assert(await page.evaluate(d=>[
        {photoSource:d.photoSource.replace('.net/','.net.invalid/')},
        {photoSource:d.photoSource+'?x=1'},
        {photoSource:d.photoSource.replace('12345/','../')},
        {photoLink:d.photoLink.replace('www.','')},
        {photoLink:'javascript:alert(1)'}, {credit:''}
      ].every(fields=>!directPhoto({...d,...fields})),large));
      mode='wrongCredit';
      await page.locator('#rows button').nth(3).press('Enter');
      await page.waitForFunction(()=>document.querySelector('#hero').textContent.includes('Airbus A220'));
      assert.equal(await page.locator('#hero img,#hero a').count(),0);
      assert.equal(cdn,rendered);
      assert.equal(photos,1);
      await page.locator('#search').fill('WJA');
      assert.equal(await page.locator('#hero img').count(),0);
      assert(await page.locator('#tabs').isHidden());
      assert.equal(await page.locator('#rows button').count(),1);
      assert.equal(await page.locator('#callsign').textContent(),'WJA213');
      mode='failedPhoto';
      await page.locator('#more').tap();
      await page.waitForFunction(()=>document.querySelector('#hero').textContent.includes('<img src=x>'));
      assert.equal(await page.locator('#hero img,#hero script').count(),0);
      await tabs.nth(3).tap();assert((await panel.textContent()).includes('<img src=x>'));
      assert.equal(await panel.locator('img').count(),0);
      mode='missing';
      await page.locator('#rows button').first().tap();
      await page.waitForFunction(()=>document.querySelector('#note').textContent.includes('unavailable'));
      assert(!(await panel.textContent()).includes('Air Canada'));
      await page.locator('#lock').tap();
      await privacy(local,true);
      assert.equal(await page.locator('#callsign').textContent(),'');
      assert.equal(await panel.textContent().then(x=>x.trim()),'');
      mode='imperial';await reopen();
      await page.locator('#more').tap();
      await page.waitForFunction(()=>document.querySelector('#hero').textContent.includes('Airbus A321'));
      assert((await panel.textContent()).includes('7063 ft'));
      assert((await panel.textContent()).includes('292 mph'));
      assert((await panel.textContent()).includes('9.0 mi'));
      assert((await page.locator('#location').textContent()).includes('28.8 mi'));
      await tabs.nth(1).tap();
      assert((await panel.textContent()).includes('101.5 mi'));
      await tabs.nth(2).tap();
      assert((await panel.textContent()).includes('1150 ft/min'));
      assert((await panel.textContent()).includes('280 mph'));
      await tabs.nth(3).tap();
      assert((await panel.textContent()).includes('19 °F'));
      assert((await panel.textContent()).includes('29.84 inHg'));
      assert((await panel.textContent()).includes('17 mph'));
      await page.locator('#lock').tap();
      mode='unknown';await reopen();
      await page.locator('#detail').waitFor();
      assert.equal(await page.locator('#callsign').textContent(),'<img src=x>');
      assert.equal(await page.locator('img').count(),0);
      assert((await page.locator('#values').textContent()).includes('15.0 km'));
      await page.locator('#lock').tap();
      mode='fr';await reopen();
      await language(true);
      assert.equal(await page.locator('#lock').textContent(),'Fermer la vue');
      assert.equal(await toggle.innerText(),'Historique');
      await toggle.tap();
      await recentPasses.first().tap();
      await replay.waitFor();
      assert.equal(await play.innerText(),'Lecture');
      assert.match(await page.locator('#readings').innerText(),/km.*m.*km\/h/);
      await play.tap();
      await page.locator('#lock').tap();
      assert(await page.evaluate(()=>!passTimer&&!passReq&&!plot.childElementCount&&!passes.childElementCount));
      assert.equal(await page.locator('#passName').textContent(),'');
      await reopen();
      historyCode=403;await toggle.tap();
      await page.locator('#warning').filter({hasText:'Session terminée'}).waitFor();
      await privacy(local,true);
      historyCode=200;await reopen();
      await page.locator('#more').tap();
      await active(0);
      await page.waitForFunction(()=>document.querySelector('#hero').textContent.includes('Airbus A321'),undefined,{timeout:4000});
      assert.equal(await tabs.nth(2).textContent(),'Télémétrie');
      await tabs.nth(1).tap();await active(1);
      await origin.tap();assert.equal(await send.textContent(),'Envoyer YYZ à l’appareil');
      await send.tap();await response('Confirmez sur l’appareil');
      assert.equal(sent.at(-1),'YYZ');
      await dismiss.tap();
      await tabs.nth(2).tap();await active(2);
      assert((await panel.textContent()).includes('5.8 m/s'));
      assert((await panel.textContent()).includes('470 km/h'));
      await page.locator('#rows button').nth(1).tap();
      await page.locator('#hero a').waitFor();
      assert.equal(await page.locator('#hero a').getAttribute('href'),null);
      await page.getByRole('button',{name:/Agrandir la photo/}).tap();
      assert.equal(await preview.locator('a').getAttribute('href'),null);
      assert.equal(await preview.locator('a').textContent(),'© <script>');
      await preview.getByRole('button',{name:'Fermer la photo'}).tap();
      assert(await preview.isHidden());
      await zoom.tap();
      assert(await preview.isVisible());
      mode='stale';
      await page.locator('#detail').waitFor({state:'hidden',timeout:7500});
      assert(await preview.isHidden());
      assert.equal(await preview.locator('img,a').count(),0);
      assert.equal(await preview.locator('h2').textContent(),'');
      assert.equal(await panel.locator('img').count(),0);
      assert((await panel.textContent()).trim()==='');
      await page.locator('#lock').tap();
      assert.match(await page.locator('#intro').textContent(),/Plus → Direct/);
      await reopen();
      await page.locator('#view').waitFor();
      assert.equal(await page.locator('#age').textContent(),'En attente');
      assert(await page.locator('#detail').isHidden());
      await page.locator('#lock').tap();
      mode='fr';await reopen();
      await page.locator('#more').tap();await tabs.nth(1).tap();
      airportStatus=403;
      await origin.tap();await send.tap();
      await page.locator('#warning').filter({hasText:'Session terminée'}).waitFor();
      assert(await dialog.isHidden());
      assert(await page.locator('#view').isHidden());
      await privacy(local,true);
      mode='offline';await reopen();
      await page.waitForFunction(()=>document.getElementById('warning').textContent.includes('hors ligne'));
      await language(true);
      assert.deepEqual(errors,[]);
      console.log('PASS',w,'plain URL and IP, browser-independent board language, language changes, local expiry, country selection, airport search, stars, recent, maps, backup/restore, repeated LAN saves, retries, Done, three unit systems, Close view, filters, flight history, overhead, replay, four details, airport requests, touch swipes, fullscreen photos, attribution and stale data');
      await page.close();
    }
  }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1});
