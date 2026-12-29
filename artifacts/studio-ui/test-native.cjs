// Test the exact HTML compiled into the Windows application with a local WebView2 stub.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {chromium}=require('playwright');
const read=file=>fs.readFileSync(path.resolve(__dirname,'../../desmume/src/frontend/windows',file),'utf8');

function snapshot(){
  const cpp=read('StudioWeb.cpp');
  const data={section:5,connected:0,controller:1,mapping:0,delay:3,volume:75,hkFull:122,
    defaultKeys:{hkPause:19,key_OpenROM:131151}};
  for(const [,id] of cpp.matchAll(/(?:\{L"|add\(L")(\w+)",/g)) data[id]??=0;
  for(let i=0;i<19;++i)data['pad'+i]=65+i;
  for(let i=0;i<14;++i)data['button'+i]=i;
  const keys=read('hotkey.cpp');
  const specials={Pause:'hkPause',FrameAdvance:'hkFrame',FastForwardToggle:'hkFast',LCDsSwap:'hkSwap',
    QuickSave:'hkSave',QuickLoad:'hkLoad',PrintScreen:'hkShot',Microphone:'pad12'};
  for(const [,name,code] of keys.matchAll(/keys->(\w+)\.code\s*=\s*"([^"]+)"/g))
    data[specials[name]??'key_'+code.replaceAll(' ','_')]=0;
  for(const [,code] of keys.matchAll(/"((?:SaveToSlot|LoadFromSlot|SelectSlot)\d)"/g))data['key_'+code]=0;
  return data;
}

(async()=>{
  const html=[...read('StudioWeb.inc').matchAll(/LR"WEB\(([\s\S]*?)\)WEB",/gu)].map(m=>m[1]).join('');
  const browser=await chromium.launch({channel:process.env.STUDIO_BROWSER||'chrome',headless:true});
  try {
    const page=await browser.newPage({viewport:{width:990,height:744}});
    page.setDefaultTimeout(3000);
    const errors=[];
    page.on('pageerror',err=>errors.push(err.message));
    await page.evaluate(()=>{
      window.messages=[];
      window.chrome.webview={
        addEventListener:(name,handler)=>window.onNative=handler,
        postMessage:data=>messages.push(data)
      };
    });
    await page.setContent(html);
    const data=snapshot();
    await page.evaluate(start=>window.onNative({data:{start}}),data);
    assert.deepEqual(await page.evaluate(()=>messages),['ready','loaded']);
    const ids=await page.evaluate(()=>sections.hotkeys[2].map(f=>f.id).filter(Boolean));
    for(const id of Object.keys(data).filter(id=>id.startsWith('key_')))assert(ids.includes(id),id);
    const tab=name=>page.click('[data-do="tab:'+name+'"]');
    const names=await page.evaluate(()=>Object.keys(sections));
    assert.equal(names.length,12);
    const themes=require('./themes.js');
    assert.equal(read('StudioThemes.inc').match(/\{ RGB\(/g).length,themes.length);
    await tab('appearance');
    const choices=page.locator('[data-choice=theme]');
    assert.deepEqual((await choices.allTextContents()).map(s=>s.trim()),themes.map(t=>t.name));
    for(const [id,t] of themes.entries()){
      await choices.nth(id).click();
      const current=await page.evaluate(()=>{
        const css=getComputedStyle(document.documentElement);
        const picked=document.querySelector('[data-choice=theme][aria-pressed=true]');
        return [picked.dataset.val,css.getPropertyValue('--accent'),css.getPropertyValue('--base'),css.colorScheme];
      });
      assert.deepEqual(current,[String(id),t.accent,t.base,t.light?'light':'dark']);
    }
    await page.fill('#search',themes.at(-1).name);
    assert.equal(await choices.count(),themes.length);
    await page.click('[data-do=apply]');
    assert.equal(await page.evaluate(()=>messages.at(-1)),'apply\ntheme='+(themes.length-1));
    for(const size of [{width:990,height:744},{width:760,height:520}]){
      await page.setViewportSize(size);
      for(const name of names){
        await tab(name);
        assert.match(await page.locator('#content h2').innerText(),/[а-яё]/i);
        assert(await page.locator('#content .row').count()>0,name);
        assert(await page.locator('#content').evaluate(el=>el.scrollWidth<=el.clientWidth+1),name);
      }
    }
    await tab('controls');
    await page.click('[data-do="bind:pad4"]');
    await page.evaluate(()=>window.onNative({data:{button:8}}));
    await tab('hotkeys');
    await page.click('[data-do="defaults"]');
    assert.equal(await page.locator('[data-pref=hkPause]').innerText(),'Пауза');
    await page.click('[data-do="bind:key_OpenROM"]');
    await page.keyboard.press('Control+Shift+K');
    assert.equal(await page.locator('[data-pref=key_OpenROM]').innerText(),'Ctrl + Shift + K');
    await tab('fullscreen');
    await page.fill('#search','скрытия');
    await page.locator('[data-pref=delay]').press('ArrowRight');
    await tab('audio');
    const slider=await page.locator('[data-pref=volume]').boundingBox();
    await page.mouse.move(slider.x+slider.width*.75,slider.y+slider.height/2);
    await page.mouse.down();
    await page.mouse.move(slider.x+slider.width*.3,slider.y+slider.height/2,{steps:10});
    await page.mouse.up();
    await page.click('[data-do=apply]');
    const saved=await page.evaluate(()=>messages.at(-1).split('\n'));
    for(const setting of ['apply','button8=4','button4=8','mapping=3','delay=4','key_OpenROM=393291'])
      assert(saved.includes(setting),setting);
    assert(saved.some(line=>/^volume=[23]\d$/.test(line)),'volume');
    assert.deepEqual(errors,[]);
    const masks=[...read('StudioIcons.h').matchAll(/a\[\]=\{([0-9,]+)\}/g)];
    assert(masks.length>=46);
    for(const [,mask] of masks){
      const alpha=mask.split(',').map(Number);
      assert(alpha.includes(0) && Math.max(...alpha)>180,'empty icon mask');
      assert(alpha.some(v=>v>0 && v<128) && alpha.some(v=>v>=128 && v<255),'missing antialiasing');
    }
    console.log(names.length+' sections, '+themes.length+' themes, '+ids.length+' shortcuts, '+masks.length+' antialiased icon masks passed');
  } finally {await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
