// Local browser integration test for embedded HTML with simulated ESP32 handlers.
const {chromium}=require(process.argv[2] || 'playwright-core');
const assert=require('node:assert/strict');
const fs=require('node:fs');
(async()=>{
  fs.mkdirSync('out',{recursive:true});
  const source=fs.readFileSync('WebDashboard.h','utf8').split('R"HTML(')[1].split(')HTML"')[0];
  const opts={theme:0,brightness:3,sleep:0,altitude:0,zoom:1,cycle:0,metric:0,labels:1,trails:1,estimate:1,alerts:1,sound:0,autoDim:1,utcOffset:-5,nightStart:22,nightEnd:7,map:0};
  const tokens={options:JSON.stringify(opts),token:'mock-test',paired:'true',keep:'Keep saved Wi-Fi',label:'YUL',lat:'45.470600',lon:'-73.740800',capacity:'1966080',slot:'Dual app slots ready',disabled:''};
  const pageHtml=source.replace(/@(\w+)/g,(_,key)=>tokens[key]);
  const browser=await chromium.launch({headless:true});
  try {
    for(const w of [360,412,1024]){
      const page=await browser.newPage({viewport:{width:w,height:844},hasTouch:true});
      const errors=[];
      let saved,uploads=0;
      page.on('pageerror',error=>errors.push(error.message));
      await page.route('**/*',async r=>{
        const req=r.request(), path=new URL(req.url()).pathname;
        if(path==='/') return r.fulfill({status:200,contentType:'text/html; charset=utf-8',body:pageHtml,headers:{'Content-Security-Policy':"default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; form-action 'self'; base-uri 'none'"}});
        if(path==='/save') {saved=new URLSearchParams(req.postData());return r.fulfill({body:'Saved settings.'})}
        if(path==='/update'){assert.equal(req.headers()['x-session'],'mock-test');uploads++;return r.fulfill({body:'OK'});}
        if(path==='/progress')return r.fulfill({body:'100'});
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
      await page.getByText('Save and restart').tap();
      await page.waitForFunction(()=>document.getElementById('saved').value.includes('Saved'));
      assert.equal(saved.get('zoom'),'2');assert.equal(saved.get('label'),'JFK');assert.equal(saved.has('map'),true);
      assert.equal(saved.has('pass'),false);
      await page.locator('#firmwareTab').tap();
      await page.locator('[name=image]').setInputFiles({name:'demo.bin',mimeType:'application/octet-stream',buffer:Buffer.alloc(65536+4096)});
      await page.locator('#update input[type=checkbox]').check();
      await page.locator('#update button').tap();
      await page.waitForFunction(()=>document.querySelector('progress').value===100);
      assert.equal(uploads,2);assert.deepEqual(errors,[]);
      console.log('PASS',w,'dashboard: touch form, settings, mock OTA upload');
      await page.close();
    }
  }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1});
