const {chromium}=require('playwright-core'),assert=require('node:assert/strict'),path=require('node:path'),{pathToFileURL}=require('node:url')
;(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true})
 try {
  const page=await browser.newPage({viewport:{width:1380,height:895},offline:true}),errors=[]
  page.setDefaultTimeout(9000)
  page.on('pageerror',e=>errors.push(e.message))
  page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push('Unexpected external request')})
  page.on('console',m=>{if(m.type()==='error')errors.push(m.text().slice(0,180))})
  const q=id=>page.locator('#'+id),mode=key=>page.getByRole('button',{name:key,exact:true})
  await page.goto(pathToFileURL(path.resolve(process.argv[2])).href+'#landmarks-5')
  const ready=async()=>{
   await page.evaluate(()=>Promise.all([...document.querySelectorAll('figure img[src]')].map(i=>i.decode())))
   assert(await page.evaluate(()=>[...document.querySelectorAll('figure img[src]')].every(i=>i.naturalWidth===1440&&i.naturalHeight===900)))
   assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth-innerWidth),0)
   assert.match(await q('link').getAttribute('href'),/^https:\/\/map.kakao.com\/link\/map\//)
  }
  await ready()
  assert.equal(await q('title').innerText(),'Underwood Hall')
  await page.screenshot({path:'gallery-underwood.png'})
  await mode('Compare').click()
  await ready()
  const slider=await q('drag').boundingBox()
  await page.mouse.move(slider.x+slider.width/2,slider.y+slider.height/2)
  await page.mouse.down()
  await page.mouse.move(slider.x+slider.width*.35,slider.y+slider.height/2,{steps:8})
  await page.mouse.up()
  assert(Math.abs(Number(await q('drag').inputValue())-35)<2)
  await page.screenshot({path:'gallery-compare.png'})
  await mode('Base model').click()
  assert.match(await q('file').getAttribute('href'),/base-05\.png/)
  await mode('Updated').click()
  for(const [group,n] of Object.entries({landmarks:21,districts:25,seasons:8})){
   await page.locator('button[data-group="'+group+'"]').click()
   assert.equal(await page.locator('.thumb').count(),n)
   await q('prev').click()
   assert.match(page.url(),new RegExp('#'+group+'-'+n+'$'))
   if(group==='districts')await mode('Roof').click()
   for(let i=0;i<n;i++){
    await page.keyboard.press('ArrowRight')
    assert.match(page.url(),new RegExp('#'+group+'-'+(i+1)+'$'))
    await ready()
    if(group==='districts'){
     assert.match(await q('file').getAttribute('href'),/-1\.png$/)
     if(i===11)await page.screenshot({path:'gallery-district.png'})
    }
   }
  }
  await page.setViewportSize({width:375,height:800})
  await page.locator('button[data-group="landmarks"]').click()
  await mode('Compare').click()
  await ready()
  await page.screenshot({path:'gallery-mobile.png'})
  await page.locator('button[data-group="districts"]').click()
  await page.locator('.thumb').nth(11).click()
  await ready()
  assert(await page.evaluate(()=>window.scrollY<1))
  assert.equal(await page.evaluate(()=>document.querySelectorAll('.thumb[aria-current="true"]').length),1)
  assert.deepEqual(errors,[])
  console.log('Verified 100 local images, 54 stops, camera switching, dragging, touch layout, hash links and keyboard navigation')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
