// Local browser integration test for embedded HTML with simulated ESP32 handlers.
const {chromium}=require(process.argv[2] || 'playwright-core');
const assert=require('node:assert/strict');
const fs=require('node:fs');
(async()=>{
  fs.mkdirSync('out',{recursive:true});
  const header=fs.readFileSync('WebDashboard.h','utf8');
  const source=header.split('R"HTML(')[1].split(')HTML"')[0];
  const live=header.split('R"VIEW(')[1].split(')VIEW"')[0];
  const opts={theme:0,brightness:3,sleep:0,altitude:0,zoom:1,cycle:0,metric:0,labels:1,trails:1,estimate:1,alerts:1,sound:0,autoDim:1,utcOffset:-5,nightStart:22,nightEnd:7,map:0,category:0,retention:1,watch:'',autoZoom:0,french:0,eastern:1};
  const tokens={options:JSON.stringify(opts),token:'mock-test',paired:'true',keep:'Keep saved Wi-Fi',label:'YUL',lat:'45.470600',lon:'-73.740800',capacity:'1966080',slot:'Dual app slots ready',disabled:''};
  const pageHtml=source.replace(/@(\w+)/g,(m,key)=>key in tokens?tokens[key]:m);
  const catalog=fs.readFileSync('AirportData.h','ascii').split('airportData[] = {')[1].split('};')[0];
  const realAirports=require('node:zlib').gunzipSync(Buffer.from(catalog.match(/\d+/g).map(Number))).toString('utf8');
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
    ['CMB','','LK','Colombo','Bandaranaike',7.18,79.88],
    ['TST','KTST','US','<img src=x>','<script>throw Error()</script>',1,2],
    ['BRO','KBRO','US','Sydney','Invalid latitude',92.1,120.3],
  ].map(row=>row.join('\t')).join('\n');
  // Test the actual headers. A simulated CSP can accidentally permit a photo
  // or request the device would block.
  const portal=fs.readFileSync('Portal.cpp','utf8');
  const policies=[...portal.matchAll(/sendHeader\("Content-Security-Policy",\s*((?:"[^"]+"\s*)+)\);/g)]
    .map(([,strings])=>[...strings.matchAll(/"([^"]+)"/g)].map(m=>m[1]).join(''));
  assert.equal(policies.length,2);
  const [setupPolicy,livePolicy]=policies;
  assert.match(livePolicy,/img-src blob:;/);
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
  const aircraft=(id,call)=>({hex:id,callsign:call,...(id==='DE0000'?airframe:
    id==='DE0002'?{model:'Airbus A330',airline:'Air Transat',photo:true,credit:'Test Photo',photoLink:'https://airport-data.com/aircraft/photo/demo.html'}:
    {owner:'<img src=x>',airline:'<img src=x>',photo:true,credit:'<script>',photoLink:'javascript:alert(1)'})});
  const browser=await chromium.launch({headless:true});
  try {
    for(const w of [360,412,1024]){
      const page=await browser.newPage({viewport:{width:w,height:844},hasTouch:true});
      const errors=[];
      const jpeg=Buffer.from(await page.evaluate(()=>{
        const c=document.createElement('canvas'); c.width=8;c.height=4;
        return c.toDataURL('image/jpeg').split(',')[1];
      }),'base64');
      let photos=0,details=0;
      let saved,uploads=0,showLive=false,requests=0,mode='normal',frSetup=false,directory=0;
      page.on('pageerror',error=>errors.push(error.message));
      await page.route('**/*',async r=>{
        const req=r.request(), path=new URL(req.url()).pathname;
        if(path==='/') return r.fulfill({status:200,contentType:'text/html; charset=utf-8',body:showLive?live:frSetup?pageHtml.replace('"french":0','"french":1'):pageHtml,headers:{'Content-Security-Policy':showLive?livePolicy:setupPolicy}});
        if(path==='/airports.tsv'){
          directory++;
          assert.equal(req.method(),'GET');
          assert.equal(new URL(req.url()).search,'');
          if(mode==='unavailable')return r.fulfill({status:503,body:'Unavailable'});
          return r.fulfill({contentType:'text/tab-separated-values; charset=utf-8',body:mode==='catalog'?realAirports:airports});
        }
        if(path==='/detail'||path==='/photo'){
          assert.equal(req.method(),'GET');
          assert.equal(req.headers()['x-view-code'],'01234567');
          const url=new URL(req.url());
          assert.equal(url.host,'tracker.test');assert.match(url.search,/^\?hex=[A-F\d]{6}$/);
          const id=url.searchParams.get('hex');
          if(path==='/photo'){
            photos++;
            return mode==='failedPhoto'?r.fulfill({status:404,body:'No photo'}):r.fulfill({contentType:'image/jpeg',body:jpeg});
          }
          details++;
          if(mode==='locked')return r.fulfill({status:403,body:'Denied'});
          if(mode==='missing')return r.fulfill({status:404,body:'Unavailable'});
          const p=traffic.planes.find(p=>p[0]===id);
          return r.fulfill({json:aircraft(id,p?p[1]:'<img src=x>')});
        }
        if(path==='/traffic'){
          ++requests;
          assert.equal(req.method(),'GET');
          assert.equal(new URL(req.url()).search,'');
          if(req.headers()['x-view-code']!=='01234567') return r.fulfill({status:403,body:'Denied'});
          if(mode==='offline')return r.abort();
          const payload=mode==='stale'?{...traffic,fr:true,stale:true,planes:[]}:
            mode==='fr'?{...traffic,fr:true,metric:1}:mode==='imperial'?{...traffic,metric:2}:mode==='unknown'?{...traffic,metric:1,planes:[['BAD000','<img src=x>','Q','',4,7,null,null,null,null,8.1]]}:traffic;
          return r.fulfill({json:payload});
        }
        if(path==='/save') {saved=new URLSearchParams(req.postData());return r.fulfill({body:'Saved settings.'})}
        if(path==='/update'){assert.equal(req.headers()['x-session'],'mock-test');uploads++;return r.fulfill({body:'OK'});}
        if(path==='/progress'){assert.equal(req.headers()['x-session'],'mock-test');return r.fulfill({body:'100'});}
        return r.abort();
      });
      await page.goto('http://tracker.test/');
      assert.equal(await page.locator('[name="keep"]').isChecked(),true);
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      if(w===412) await page.screenshot({path:'out/phone.png'});
      assert.equal(directory,0);
      const input=page.locator('#airport'), matches=page.locator('#matches button');
      const field=name=>page.locator('[name='+name+']');
      const checkQuebec=async()=>{
        assert.equal(await field('label').inputValue(),'YQB');
        assert.equal(await field('lat').inputValue(),'46.79110');
        assert.equal(await field('lon').inputValue(),'-71.39330');
      };
      await page.getByText('YQB',{exact:true}).tap();
      await checkQuebec();
      assert.equal(directory,0);
      await page.locator('#montreal').tap();
      await matches.first().waitFor();
      assert.equal(await matches.count(),3);
      assert((await matches.first().innerText()).startsWith('YUL'));
      await page.locator('#canada').tap();
      assert.equal(await matches.count(),6);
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
      await page.locator('#nextAir').tap();
      assert.equal(await matches.count(),4);
      await page.locator('#prevAir').tap();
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
      await page.getByText('JFK',{exact:true}).tap();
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
      await page.locator('summary').nth(4).tap();
      await page.locator('[name=retention]').selectOption('2');
      await page.locator('[name=watch]').fill('a388');
      await page.locator('summary').nth(5).tap();
      await page.locator('[name=keep]').uncheck();
      await page.locator('[name=ssid]').fill('test-only-network');
      await page.locator('[name=pass]').fill('test-only-private');
      const downloaded=page.waitForEvent('download');
      await page.locator('#export').tap();
      const file=await downloaded;
      const raw=fs.readFileSync(await file.path(),'utf8');
      assert(!/test-only|mock-test|token|ssid|pass/i.test(raw));
      const backup=JSON.parse(raw);
      assert.equal(backup.metric,2);
      assert.equal(backup.watch,'A388');assert.equal(backup.category,4);
      assert.equal(backup.autoZoom,true);assert.equal(backup.label,'JFK');
      await page.locator('[name=keep]').check();
      await page.getByText('YUL',{exact:true}).tap();
      await page.locator('[name=watch]').fill('');
      const restore=async doc=>page.locator('#restore').setInputFiles({name:'file.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(doc))});
      for(const broken of [{...backup,metric:3},{...backup,metric:null},{...backup,metric:'2'},{...backup,category:42},{...backup,autoZoom:1},{...backup,token:'bogus'},{...backup,lat:91},{...backup,watch:'<html>'}]){
        await restore(broken);
        await page.waitForFunction(()=>document.querySelector('#result').value.includes('Invalid'));
        assert.equal(await page.locator('[name=label]').inputValue(),'YUL');
      }
      for(const [value,expected] of [[true,1],[false,0],[1,1],[0,0],[2,2],[undefined,2]]){
        await page.locator('#result').evaluate(el=>el.value='');
        await restore({...backup,metric:value});
        await page.waitForFunction(()=>document.getElementById('result').value.includes('Review'));
        assert.equal(await units.inputValue(),String(expected));
      }
      await restore(backup);
      await page.waitForFunction(()=>document.querySelector('#result').value.includes('Review'));
      assert.equal(await page.locator('[name=label]').inputValue(),'JFK');
      assert.equal(await page.locator('[name=watch]').inputValue(),'A388');
      assert.equal(saved,undefined);
      await page.getByText('Save and restart',{exact:true}).tap();
      await page.waitForFunction(()=>document.getElementById('saved').value.includes('Saved'));
      assert.equal(saved.get('metric'),'2');
      assert.equal(saved.get('zoom'),'2');assert.equal(saved.get('label'),'JFK');assert.equal(saved.has('map'),true);
      assert.equal(saved.has('pass'),false);
      assert.equal(saved.has('airport'),false);
      await page.locator('#firmwareTab').tap();
      await page.locator('[name=image]').setInputFiles({name:'demo.bin',mimeType:'application/octet-stream',buffer:Buffer.alloc(65536+4096)});
      await page.locator('#update input[type=checkbox]').check();
      await page.locator('#update button').tap();
      await page.waitForFunction(()=>document.querySelector('progress').value===100);
      assert.equal(uploads,2);assert.deepEqual(errors,[]);
      assert.equal(saved.get('watch'),'A388');assert.equal(saved.get('token'),'mock-test');
      assert.equal(saved.get('category'),'4');assert.equal(saved.get('retention'),'2');
      frSetup=true;mode='unavailable';
      await page.reload();
      assert.equal(await page.locator('#settingsTab').textContent(),'Réglages');
      assert.match(await page.locator('[name=metric] option').nth(2).textContent(),/Impérial/);
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await page.locator('#canada').tap();
      await page.waitForFunction(()=>document.getElementById('found').value.includes('indisponible'));
      await page.getByText('YYZ',{exact:true}).tap();
      assert.equal(await field('label').inputValue(),'YYZ');
      mode='normal';
      await page.locator('#canada').tap();
      await matches.first().waitFor();
      assert.equal(await matches.count(),6);
      assert.equal(await page.locator('#world').textContent(),'Monde');
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await input.fill('rjaa');
      assert.equal(await matches.count(),0);
      await page.locator('#world').tap();
      assert.equal(await matches.count(),1);
      await page.locator('#closeAir').tap();
      assert.equal(await input.inputValue(),'');
      assert.equal(await field('label').inputValue(),'YYZ');
      await page.locator('#firmwareTab').tap();
      assert.equal(await page.locator('#update button').textContent(),'Installer le micrologiciel');
      frSetup=false; mode='catalog';
      await page.reload();
      await page.locator('#canada').tap();
      await matches.first().waitFor();
      const firstCode=async()=> (await matches.first().innerText()).split(/\s/)[0];
      assert.equal(await firstCode(),'YUL');
      assert((await matches.nth(3).innerText()).startsWith('YQB'));
      assert.equal(await page.locator('#found').textContent(),'1–6 of '+realAirports.split('\n').filter(r=>r.split('\t')[2]==='CA').length);
      if(w===412)await page.screenshot({path:'out/phone-airports.png'});
      await page.locator('#montreal').tap();
      for(const [i,code] of ['YUL','YHU','YMX'].entries())assert((await matches.nth(i).innerText()).startsWith(code));
      await page.locator('#world').tap();
      assert.equal(await page.locator('#found').textContent(),'1–6 of '+realAirports.trimEnd().split('\n').length);
      for(const [key,code] of [['SYD','SYD'],['eham','AMS'],['Montréal','YUL'],['CYUL','YUL'],['Québec','YQB'],['Quebec City','YQB'],['CYQB','YQB'],['Jean Lesage','YQB']]){
        await input.fill(key);
        assert.equal(await firstCode(),code,key);
      }
      await matches.first().tap();
      await checkQuebec();
      await page.getByText('Save and restart',{exact:true}).tap();
      await page.waitForFunction(()=>document.getElementById('saved').value.includes('Saved'));
      assert.equal(saved.get('label'),'YQB');
      assert.equal(saved.get('lat'),'46.79110');
      assert.equal(saved.get('lon'),'-71.39330');
      mode='normal'; showLive=true;
      await page.addInitScript(()=>{Date.now=()=>Date.UTC(2026,11,26,13,4,0)});
      await page.reload();
      const login=async pin=>{
        await page.locator('#pin').fill(pin);
        await page.locator('#connect').tap();
      };
      assert.equal(requests,0);
      await login('11234567');
      await page.waitForFunction(()=>document.getElementById('warning').textContent.length);
      assert(await page.locator('#view').isHidden());
      await login('01234567');
      await page.locator('#rows button').first().waitFor();
      if(w===412)await page.screenshot({path:'out/phone-live.png'});
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      assert.equal(await page.locator('#blips g').count(),7);
      const card=page.locator('#detail'), tabs=page.locator('#tabs button'), panel=page.locator('#sheet');
      const session=await page.context().newCDPSession(page);
      const swipe=async dir=>{
        const {x,y,width,height}=await panel.boundingBox();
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
      await swipe('left');await active(2);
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
      await page.waitForFunction(()=>document.querySelector('#hero img')?.naturalWidth===8);
      assert.equal(await page.locator('#hero a').getAttribute('rel'),'noopener noreferrer');
      assert.equal(await page.locator('#hero a').getAttribute('href'),'https://airport-data.com/aircraft/photo/demo.html');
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
      assert.equal(await page.locator('#callsign').textContent(),'');
      assert.equal(await panel.textContent().then(x=>x.trim()),'');
      mode='imperial';await login('01234567');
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
      mode='unknown';await login('01234567');
      await page.locator('#detail').waitFor();
      assert.equal(await page.locator('#callsign').textContent(),'<img src=x>');
      assert.equal(await page.locator('img').count(),0);
      assert((await page.locator('#values').textContent()).includes('15.0 km'));
      await page.locator('#lock').tap();
      mode='fr';await login('01234567');
      await page.locator('#more').tap();
      await active(0);
      await page.waitForFunction(()=>document.querySelector('#hero').textContent.includes('Airbus A321'),undefined,{timeout:4000});
      assert.equal(await tabs.nth(2).textContent(),'Télémétrie');
      await tabs.nth(2).tap();await active(2);
      assert((await panel.textContent()).includes('5.8 m/s'));
      assert((await panel.textContent()).includes('470 km/h'));
      mode='normal';
      await page.locator('#rows button').nth(1).tap();
      await page.locator('#hero a').waitFor();
      assert.equal(await page.locator('#hero a').getAttribute('href'),null);
      mode='stale';
      await page.locator('#detail').waitFor({state:'hidden',timeout:7500});
      assert.equal(await panel.locator('img').count(),0);
      assert((await panel.textContent()).trim()==='');
      await page.locator('#lock').tap();
      await login('01234567');
      await page.locator('#view').waitFor();
      assert.equal(await page.locator('#age').textContent(),'En attente');
      assert(await page.locator('#detail').isHidden());
      await page.locator('#lock').tap();
      mode='offline';await login('01234567');
      await page.waitForFunction(()=>document.getElementById('warning').textContent.includes('hors ligne'));
      assert.deepEqual(errors,[]);
      console.log('PASS',w,'airport search, shortcuts, offline fallback, localized controls, backup/restore, mock OTA, three unit systems, live login, filters, four details, touch swipes, attribution and stale data');
      await page.close();
    }
  }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1});
