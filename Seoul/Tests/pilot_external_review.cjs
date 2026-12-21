// Offline smoke test of the external road review. No map provider connections.
const {chromium}=require('playwright-core'),assert=require('node:assert/strict')
const {pathToFileURL}=require('node:url'),path=require('node:path')
;(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true})
 try {
 const page=await browser.newPage({viewport:{width:1410,height:875},offline:true}),errors=[]
 page.setDefaultTimeout(12000)
 page.on('pageerror',e=>{errors.push(e.message);console.error(e.message)})
 page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push('Network request')})
 const q=k=>page.locator('#'+k)
 await page.goto(pathToFileURL(path.resolve(process.argv[2])).href)
 await q('loading').waitFor({state:'hidden'})
 let totals=await page.evaluate(()=>{
 let n=0,spot=0,changes=0
 for(const p of places){
  const url=new URL(realRoute(p,places[1]))
  if(url.origin!=='https://map.kakao.com'||url.hash||url.search)throw Error(p.id)
  if(p.id!=='start-yonsei'){
    if(!url.pathname.startsWith('/link/by/car/')||!url.pathname.endsWith(onEarth(places[1].road).join(','))||!url.pathname.includes(onEarth(p.road).join(',')))throw Error('Endpoint '+p.id)
    n++
  }
  if(p.proposal)changes++
  if(p.spot)spot++
 }
 return [n,spot,changes,data.review.filter(r=>r.spot_checks).length]
 })
 console.log(totals)
 assert.deepEqual(totals,[22847,30,143,25])
 assert.equal(await q('verified').textContent(),'Partial')
 await q('review').click()
 assert.equal(await page.locator('.areaChoice').count(),26)
 await page.locator('.changes').filter({hasText:/changed/}).first().click()
 assert(await q('proposal').isVisible())
 await q('review').click()
 await q('firstChange').click()
 assert.equal(await q('proposal').getAttribute('aria-pressed'),'true')
 await q('proposal').click()
 assert.equal(await q('proposal').getAttribute('aria-pressed'),'false')
 await q('proof').click()
 await q('path').click()
 await q('details').click()
 await q('dismiss').click()
 await q('check').selectOption('spot')
 await q('district').selectOption('')
 assert.equal(await page.locator('.place').count(),30)
 for(const [width,height] of [[1380,810],[390,840],[320,665]]){
   await page.setViewportSize({width,height})
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
   await q('review').click()
   assert(await page.evaluate(()=>document.getElementById('panel').scrollWidth<=document.getElementById('panel').clientWidth+1))
   await q('dismiss').click()
 }
 assert.deepEqual(errors,[])
 console.log('Offline links, district choices, review and layouts passed')
 } finally {await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})

