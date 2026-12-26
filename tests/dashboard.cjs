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
  const csp="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; form-action 'self'; base-uri 'none'";
  const traffic={label:'YUL',age:4,expires:582,stale:false,range:25,metric:false,fr:false,planes:[
    ['DE0000','ACA418','C-GITU','A321',5,6,7063,254,52,1150,7.81],
    ['DE0001','WJA213','C-FVUY','B738',-13,8,10400,281,132,-1300,15.26],
    ['DE0002','TSC621','C-GTSI','A332',-7,-13,12200,295,34,-800,14.76],
    ['DE0003','DAL152','N123DU','A220',15,-9,32000,442,210,0,17.49],
    ['DE0004','UAL240','N702UA','B38M',-4,20,29100,415,95,950,20.39],
    ['DE0005','POE108','C-GLQF','DH8D',-19,-5,4900,203,78,-700,19.65],
    ['DE0006','AFR347','F-HRBA','B789',18,11,null,null,null,null,21.1]
  ]};
  const browser=await chromium.launch({headless:true});
  try {
    for(const w of [360,412,1024]){
      const page=await browser.newPage({viewport:{width:w,height:844},hasTouch:true});
      const errors=[];
      let saved,uploads=0,showLive=false,requests=0,mode='normal',frSetup=false;
      page.on('pageerror',error=>errors.push(error.message));
      await page.route('**/*',async r=>{
        const req=r.request(), path=new URL(req.url()).pathname;
        if(path==='/') return r.fulfill({status:200,contentType:'text/html; charset=utf-8',body:showLive?live:frSetup?pageHtml.replace('"french":0','"french":1'):pageHtml,headers:{'Content-Security-Policy':csp}});
        if(path==='/traffic'){
          ++requests;
          assert.equal(req.method(),'GET');
          assert.equal(new URL(req.url()).search,'');
          if(req.headers()['x-view-code']!=='01234567') return r.fulfill({status:403,body:'Denied'});
          if(mode==='offline')return r.abort();
          const payload=mode==='stale'?{...traffic,fr:true,stale:true,planes:[]}:
            mode==='unknown'?{...traffic,metric:true,planes:[['BAD000','<img src=x>','Q','',4,7,null,null,null,null,8.1]]}:traffic;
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
      await page.getByText('JFK',{exact:true}).tap();
      await page.locator('summary').nth(2).tap();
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
      assert.equal(backup.watch,'A388');assert.equal(backup.category,4);
      assert.equal(backup.autoZoom,true);assert.equal(backup.label,'JFK');
      await page.locator('[name=keep]').check();
      await page.getByText('YUL',{exact:true}).tap();
      await page.locator('[name=watch]').fill('');
      const restore=async doc=>page.locator('#restore').setInputFiles({name:'file.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(doc))});
      for(const broken of [{...backup,category:42},{...backup,autoZoom:1},{...backup,token:'bogus'},{...backup,lat:91},{...backup,watch:'<html>'}]){
        await restore(broken);
        await page.waitForFunction(()=>document.querySelector('#result').value.includes('Invalid'));
        assert.equal(await page.locator('[name=label]').inputValue(),'YUL');
      }
      await restore(backup);
      await page.waitForFunction(()=>document.querySelector('#result').value.includes('Review'));
      assert.equal(await page.locator('[name=label]').inputValue(),'JFK');
      assert.equal(await page.locator('[name=watch]').inputValue(),'A388');
      assert.equal(saved,undefined);
      await page.getByText('Save and restart',{exact:true}).tap();
      await page.waitForFunction(()=>document.getElementById('saved').value.includes('Saved'));
      assert.equal(saved.get('zoom'),'2');assert.equal(saved.get('label'),'JFK');assert.equal(saved.has('map'),true);
      assert.equal(saved.has('pass'),false);
      await page.locator('#firmwareTab').tap();
      await page.locator('[name=image]').setInputFiles({name:'demo.bin',mimeType:'application/octet-stream',buffer:Buffer.alloc(65536+4096)});
      await page.locator('#update input[type=checkbox]').check();
      await page.locator('#update button').tap();
      await page.waitForFunction(()=>document.querySelector('progress').value===100);
      assert.equal(uploads,2);assert.deepEqual(errors,[]);
      assert.equal(saved.get('watch'),'A388');assert.equal(saved.get('token'),'mock-test');
      assert.equal(saved.get('category'),'4');assert.equal(saved.get('retention'),'2');
      frSetup=true;
      await page.reload();
      assert.equal(await page.locator('#settingsTab').textContent(),'Réglages');
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
      await page.locator('#firmwareTab').tap();
      assert.equal(await page.locator('#update button').textContent(),'Installer le micrologiciel');
      showLive=true;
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
      await page.locator('#rows button').nth(2).tap();
      assert.equal(await page.locator('#callsign').textContent(),'TSC621');
      await page.locator('#search').fill('WJA');
      assert.equal(await page.locator('#rows button').count(),1);
      assert.equal(await page.locator('#callsign').textContent(),'WJA213');
      await page.locator('#lock').tap();
      assert.equal(await page.locator('#callsign').textContent(),'');
      mode='unknown';await login('01234567');
      await page.locator('#detail').waitFor();
      assert.equal(await page.locator('#callsign').textContent(),'<img src=x>');
      assert.equal(await page.locator('img').count(),0);
      assert((await page.locator('#values').textContent()).includes('15.0 km'));
      await page.locator('#lock').tap();
      mode='stale';await login('01234567');
      await page.locator('#view').waitFor();
      assert.equal(await page.locator('#age').textContent(),'En attente');
      assert(await page.locator('#detail').isHidden());
      await page.locator('#lock').tap();
      mode='offline';await login('01234567');
      await page.waitForFunction(()=>document.getElementById('warning').textContent.includes('hors ligne'));
      assert.deepEqual(errors,[]);
      console.log('PASS',w,'touch controls, private settings backup, restore validation, mock OTA, live login, selection, filters, stale and offline states');
      await page.close();
    }
  }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1});
