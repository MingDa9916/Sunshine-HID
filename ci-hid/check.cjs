const {chromium} = require('playwright-core')
const fs = require('fs'), assert=require('node:assert/strict'),path=require('path')
;(async()=>{
 const browser=await chromium.launch({executablePath:fs.existsSync('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome')?'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome':undefined,headless:true})
 try {
 const page=await browser.newPage({viewport:{width:1290,height:1080}})
 page.setDefaultTimeout(15000)
 const errors=[],requests=[]
 page.on('pageerror',e=>errors.push(e.message))
 page.on('console',m=>{if(m.type()==='error') console.log(m.text().slice(0,160))})
 let settings={controller:'enabled',keybindings:'[0x11,0x5B]',port:'37989',locale:'zh'},posts=0,applied=false
 await page.route('**/*',async route=>{
   const r=route.request(),u=new URL(r.url()),p=u.pathname
   requests.push(u.hostname+p)
   const json=obj=>route.fulfill({json:obj})
   if(u.hostname==='api.github.com' && p==='/repos/MingDa9916/Sunshine-HID/releases/latest')return json({tag_name:'v2026.1228.2',name:'Sunshine HID 2026.1228.2',html_url:'https://github.com/MingDa9916/Sunshine-HID/releases/tag/v2026.1228.2',body:'Test'})
   if(u.hostname!=='localhost')return route.abort()
   if(p==='/api/configLocale')return json({locale:'zh'})
   if(p==='/api/config'){
     if(r.method()==='POST'){settings=r.postDataJSON();posts++;return json({status:true})}
     return json({platform:'macos',version:'2026.1228.1',...settings})
   }
   if(p==='/api/restart'){applied=true;return json({})}
   if(p==='/api/logs')return route.fulfill({body:''})
   if(p.startsWith('/api/'))return json({permissions:[],clients:[],named_certs:[],status:true})
   const file=path.resolve(process.env.WEBROOT||'web-src/build/assets/web',p.startsWith('/assets/')||p.startsWith('/images/')?p.slice(1):'index.html')
   return route.fulfill({path:file})
 })
 try{
 const visit=async()=>{await page.goto('http://localhost/config');await page.getByRole('button',{name:'VideoToolbox 编码器'}).click();await page.locator('#vt_vbr_enabled').waitFor()}
 await visit()
 let q=id=>page.locator('#vt_vbr_'+id)
 assert(await q('enabled').isChecked())
 await page.locator('summary').filter({hasText:'预览各分辨率'}).click()
 assert.match(await page.locator('#videotoolbox-encoder table').innerText(),/2772.*6.8.*9.6/)
 await q('enabled').uncheck(); assert(await q('target').isDisabled()); await q('enabled').check()
 await q('target').fill('12000'); assert(await page.locator('.config-actions .btn-primary').isDisabled())
 await q('target').fill('5400');await q('peak').fill('8000');await q('buffer').fill('0.35');await q('quality').selectOption('saver')
 await q('auto_fps').uncheck()
 await page.locator('.config-actions .btn-primary').click()
 await page.locator('.config-actions .btn-success').click()
 await page.waitForTimeout(250)
 assert(applied && posts===2)
 assert.equal(settings.vt_vbr_auto_fps,'disabled');assert.equal(settings.vt_vbr_quality,'saver');assert.equal(settings.vt_vbr_target,5400);assert.equal(settings.port,'37989');assert.equal(settings.keybindings,'[0x11,0x5B]')
 await visit();assert(!(await q('auto_fps').isChecked()));assert.equal(await q('buffer').inputValue(),'0.35')
 await page.goto('http://localhost/troubleshooting');await page.waitForTimeout(500)
 assert.equal(await page.locator('.virtual-gamepad-card').count(),0)
 await page.goto('http://localhost/');await page.locator('a[href$="/tag/v2026.1228.2"]').waitFor()
 assert(!requests.some(x=>x.includes('/virtual-input/')||x.includes('SunshineStream/Sunshine/releases')))
 assert.deepEqual(errors,[])
 console.log('Chinese UI, validation, preview, persistence, keybindings, Apply, hidden gamepad, release link: PASS')
 }catch(e){console.log((await page.locator('body').innerText()).slice(0,350),errors.slice(0,3));throw e}
 } finally {await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
