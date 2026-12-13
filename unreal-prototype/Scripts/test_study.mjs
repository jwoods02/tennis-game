import assert from 'node:assert/strict'
import { pathToFileURL } from 'node:url'
import { resolve } from 'node:path'
import { chromium } from '../../web-prototype/node_modules/playwright-core/index.mjs'

const defaultUrl=new URL('../Saved/Study/index.html',import.meta.url)
const url=process.argv[2] ? pathToFileURL(resolve(process.argv[2],'index.html')) : defaultUrl
const browser=await chromium.launch({channel:'chrome'})
const errors=[]
try {
  const page=await browser.newPage({viewport:{width:1440,height:900}})
  page.on('pageerror',e=>errors.push(e.message))
  page.on('requestfailed',r=>{
    // Seeking cancels the in-flight byte range before starting a new one.
    if (r.resourceType()==='media' && r.failure()?.errorText==='net::ERR_ABORTED') return
    errors.push(r.url())
  })
  page.setDefaultTimeout(12000)
  const get=id=>page.locator('#'+id)
  const ready=async (id,versions)=>{
    await page.waitForFunction(id=>location.hash.split('/')[0]==='#'+id &&
      document.getElementById('stage').ariaBusy==='false',id)
    assert.deepEqual(await page.locator('.pane').evaluateAll(panes=>panes.map(p=>p.dataset.version)),
      versions.split(''),id)
    assert.ok((await page.locator('.readout').allTextContents()).every(Boolean))
  }
  const go=async (id,versions,frame='')=>{
    await page.goto(url.href+'#'+id+'/'+versions+frame)
    await ready(id,versions)
  }
  await page.goto(url.href)
  await ready('drive-1','AD')
  const clips=await page.evaluate(()=>window.catalog.clips)
  const mixed=clips.filter(c=>c.group==='Mixed rally')
  const paced=clips.filter(c=>c.group==='Court pace')
  const solos={mixed,paced}
  const footwork=clips.filter(c=>c.group==='Footwork')
  assert.equal(clips.filter(c=>c.id.startsWith('drive-')).length,40)
  assert.ok(clips.some(c=>c.id.startsWith('rally-')))
  assert.equal(new Set(clips.map(c=>c.id)).size,clips.length)
  assert.equal(await page.locator('#clips button[data-id]').count(),clips.length)
  const first=clips.find(c=>c.id==='drive-1').variants.D
  assert.equal(await get('frame').textContent(),Number.isInteger(first.contact)
    ? 'Frame '+(first.contact+1)+' / '+first.frames : 'Interpolated')
  assert.equal(await get('offset').textContent(),'0 ms')
  await page.keyboard.press('ArrowLeft')
  assert.match(await get('offset').textContent(),/^−\d+ ms$/)
  await page.keyboard.press('c')
  await page.keyboard.press('ArrowRight')
  assert.match(await get('offset').textContent(),/^\+\d+ ms$/)
  await page.keyboard.press('c')
  assert.equal(await get('offset').textContent(),'0 ms')
  await page.keyboard.press('g')
  assert.ok(await get('inspection').isVisible())
  for (const channel of ['speed','shaft','face','left','right','hip','leftAnkle','rightAnkle']) {
    await get('signal').selectOption(channel)
    assert.ok((await page.locator('#legend span').allTextContents()).every(v=>/^[AD] -?\d/.test(v)))
  }
  const plot=await get('plot').boundingBox()
  await page.mouse.click(plot.x+plot.width*.2,plot.y+plot.height*.5)
  assert.match(await get('offset').textContent(),/^−\d+ ms$/)
  await page.keyboard.press('c')

  const select=async (i,version)=>page.locator('.badge select').nth(i).selectOption(version)
  await select(0,'B')
  await ready('drive-1','BD')
  await select(1,'C')
  await ready('drive-1','BC')
  await select(1,'B')
  await ready('drive-1','CB')
  await select(0,'M')
  await ready('drive-1','MB')
  const source=clips.find(c=>c.id==='drive-1').variants.B.source
  assert.ok((await get('source').textContent()).includes(source))
  await page.keyboard.press('Home')
  assert.equal(await page.locator('.held:visible').textContent(),'First marker sample')
  assert.equal(await page.locator('#legend span').first().textContent(),'Source —')
  await page.keyboard.press('End')
  assert.equal(await page.locator('.held:visible').textContent(),'Last marker sample')
  await page.keyboard.press('c')
  assert.equal(await page.locator('.held:visible').count(),0)
  await go('drive-34','AD','/f70/Front/JTG/right')
  assert.equal(await get('signal').inputValue(),'right')
  assert.equal(await get('frame').textContent(),'Frame 71 / 174')
  assert.ok((await page.locator('.readout').allTextContents()).every(text=>text.startsWith('Elbows')))
  assert.equal(await page.locator('.overlay:visible').count(),2)
  const elbows=await page.locator('.readout').allTextContents()
  const chart=await page.locator('#legend span').allTextContents()
  assert.deepEqual(chart.map(v=>v.split(' ')[1]),elbows.map(v=>v.split(' ').at(-1)))
  await page.keyboard.press('v')
  await ready('drive-34','D')
  await page.keyboard.press('v')
  await ready('drive-34','AD')
  await page.keyboard.press('s')
  await get('saved').click()
  assert.equal(await page.locator('#clips [data-id]').count(),1)
  await get('all').click()
  await page.keyboard.press('s')
  assert.equal(await get('save').getAttribute('aria-pressed'),'false')

  await get('play').click()
  await page.waitForFunction(()=>document.getElementById('frame').textContent!=='Frame 71 / 174')
  await get('play').click()
  await get('loop').selectOption('hit')
  await page.keyboard.press('Home')
  await page.keyboard.press('Space')
  await page.waitForFunction(()=>Math.abs(+document.getElementById('seek').value-77)<=16)
  await page.keyboard.press('Space')
  await get('loop').selectOption('shot')
  await get('help').click()
  assert.ok((await page.locator('.credit').textContent()).includes('Lublin University of Technology'))
  assert.deepEqual(await page.locator('.footCredit a').evaluateAll(links=>links.map(a=>a.href)),
    ['https://doi.org/10.6084/m9.figshare.32085123.v1','https://creativecommons.org/licenses/by/4.0/'])
  assert.match(await page.locator('.footCredit').textContent(),/Julie Emmerson, Laurie Needham, Sean Williams and Steffi Colyer \(2026\)/)
  assert.match(await page.locator('.footCredit').textContent(),/mirrored, rescaled and resampled/)
  assert.equal(await get('footworkTip').isVisible(),!!footwork.length)
  assert.equal(await get('pacedTip').isVisible(),!!paced.length)
  assert.equal(await get('mixedTip').isVisible(),!!mixed.length)
  await page.keyboard.press('Escape')
  await page.locator('[data-focus=drive-4]').click()
  await ready('drive-4','AD')
  await page.keyboard.press('6')
  assert.ok((await page.locator('.readout').allTextContents()).every(text=>text.startsWith('Ankles')))
  await page.keyboard.press('5')
  assert.equal(await page.locator('#views [aria-pressed=true]').textContent(),'Grip')
  const rect=await get('court').boundingBox()
  await page.mouse.move(rect.x+rect.width/2,rect.y+rect.height/2)
  await page.mouse.down()
  await page.mouse.move(rect.x+rect.width/3,rect.y+rect.height/3,{steps:3})
  await page.mouse.up()
  assert.equal(await page.locator('#views [aria-pressed=true]').count(),0)
  await page.keyboard.press('r')
  assert.equal(await page.locator('#views [aria-pressed=true]').textContent(),'Grip')

  for (const [width,height] of [[320,688],[390,850],[768,1024],[1024,768],[1280,720],[1440,900]]) {
    await page.setViewportSize({width,height})
    await page.waitForTimeout(100)
    const overflow=await page.evaluate(()=>['body','main','#stage','.timeline','.cameras','.summary'].filter(s=>{
      const el=document.querySelector(s)
      return el.scrollWidth>el.clientWidth+1
    }))
    assert.deepEqual(overflow,[],width+'px')
    if (width<400) assert.ok(await page.locator('#panes.stacked').count())
  }
  await page.setViewportSize({width:1180,height:760})
  await go('drive-1','AD')
  let pairs=0, markerPairs=0, misses=0
  for (const c of clips) {
    await page.locator('[data-id="'+c.id+'"]').evaluate(b=>b.click())
    const mode=c.group==='Footwork' ? 'ED' : c.variants.A ? 'AD' : 'D'
    await ready(c.id,mode)
    assert.equal(await get('offset').textContent(),'0 ms')
    if (c.group==='Footwork') {
      assert.deepEqual(Object.keys(c.variants),['D','E'])
      assert.deepEqual(c.variants.E,c.variants.D)
      assert.equal(await get('impact').textContent(),'Mark')
      assert.equal(await get('frame').textContent(),c.variants.D.time.toFixed(2)+' s')
      assert.equal(await page.locator('#views [aria-pressed=true]').textContent(),'Feet')
      assert.ok((await page.locator('.readout').allTextContents()).every(t=>t.startsWith('Ankles')))
      continue
    }
    if (c.miss) {
      misses++
      assert.ok((await get('meta').textContent()).includes('Miss'))
      assert.equal(await get('impact').textContent(),'Swing')
    }
    if (c.variants.B) {
      await go(c.id,'BC')
      pairs++
    }
    if (mixed.includes(c) || paced.includes(c)) {
      assert.equal(c.film,mixed.includes(c) ? 'mixed' : 'paced')
      assert.ok(c.id.startsWith(c.film+'-'))
      assert.deepEqual(Object.keys(c.variants),['D'])
      assert.ok(await get('compare').isDisabled())
      assert.equal(await page.locator('.badge select').count(),0)
      assert.ok((await get('title').textContent()).startsWith(c.group))
      assert.ok((await get('meta').textContent()).includes(c.variants.D.time.toFixed(1)+' s'))
      continue
    }
    if (c.variants.D.source) {
      await go(c.id,'MD')
      markerPairs++
    }
    if (c.variants.B || c.variants.D.source) await go(c.id,mode)
  }
  if (clips.some(c=>c.variants.E)) {
    await go('drive-1','ED','/hit/Feet/G/leftAnkle')
    assert.deepEqual((await page.locator('#legend span').allTextContents()).map(t=>t[0]),['E','D'])
    await page.keyboard.press('v')
    await ready('drive-1','D')
    await page.keyboard.press('v')
    await ready('drive-1','ED')
  }
  if (footwork.length) {
    assert.deepEqual(footwork.map(c=>c.variants.D.time),[3.18,5.7,7.8,8.95,12.5,20.4,23.1,23.6])
    await go('drive-4','BC','/hit/Grip')
    await page.locator('[data-id="footwork-318"]').evaluate(b=>b.click())
    await ready('footwork-318','ED')
    assert.ok(page.url().endsWith('#footwork-318/ED/mark/Feet'))
    await page.keyboard.press('ArrowLeft')
    assert.equal(await get('frame').textContent(),'3.17 s')
    await page.keyboard.press('c')
    assert.equal(await get('frame').textContent(),'3.18 s')
    await page.locator('[data-focus="drive-4"]').click()
    await ready('drive-4','BC')
    assert.equal(await page.locator('#views [aria-pressed=true]').textContent(),'Grip')
    await go('footwork-570','ED','/f31/Front/G/rightAnkle')
    assert.equal(await get('signal').inputValue(),'rightAnkle')
    assert.equal(await page.locator('#views [aria-pressed=true]').textContent(),'Front')
    await go('footwork-2360','ED')
    assert.equal(await page.locator('#views [aria-pressed=true]').textContent(),'Feet')
  }
  for (const set of Object.values(solos)) {
    if (!set.length) continue
    assert.ok(set.length<=8)
    assert.ok(set.every((c,i)=>!i || set[i-1].variants.D.time<c.variants.D.time))
    const shot=set[0]
    await go('drive-4','BC')
    await page.locator('[data-id="'+shot.id+'"]').evaluate(b=>b.click())
    await ready(shot.id,'D')
    await page.keyboard.press('v')
    await ready(shot.id,'D')
    await page.locator('[data-focus="drive-4"]').click()
    await ready('drive-4','BC')
    await go(shot.id,'D','/f30/Grip/JG/right')
    assert.equal(await page.locator('#legend span').count(),1)
    assert.equal(await get('frame').textContent(),'Frame 31 / '+shot.variants.D.frames)
  }
  const films=await page.evaluate(()=>Object.keys(window.catalog.films))
  const paired=films.filter(v=>v==='A' || v==='D')
  const cut=name=>page.locator('[data-cut="'+name+'"]')
  const filmReady=async (count,allowStart=false)=>{
    await page.waitForFunction(([total,allowStart])=>{
      const videos=Array.from(document.querySelectorAll('video'))
      return videos.filter(v=>!v.hidden).length===total &&
        videos.every(v=>v.hidden ? v.paused : v.readyState>=2 && (allowStart || v.currentTime>0) && !v.seeking)
    },[count,allowStart])
  }
  const seekFilm=async time=>{
    await get('filmSeek').evaluate((s,t)=>{s.value=t;s.dispatchEvent(new Event('input'))},time)
    await page.waitForFunction(t=>Array.from(document.querySelectorAll('video:not([hidden])')).every(v=>
      !v.seeking && Math.abs(v.currentTime-t)<.025),time)
  }
  const closeFilm=async ()=>{
    await page.keyboard.press('Escape')
    await page.waitForFunction(()=>Array.from(document.querySelectorAll('video')).every(v=>v.paused && !v.error))
  }
  assert.equal(await get('watch').isVisible(),!!films.length)
  if (films.length) {
    await go('drive-1','AD')
    await get('watch').click()
    await filmReady(paired.length || 1)
    assert.equal(await cut('footwork').count(),films.includes('firstFit') ? 1 : 0)
    await get('runFilm').click()
    await seekFilm(4.125)
    for (const version of paired) {
      await cut(version).click()
      await filmReady(1)
    }
    if (paired.length===2) {
      await cut('both').click()
      await filmReady(2)
    }
    const timelines=Object.entries(solos).filter(([id])=>films.includes(id))
    for (const [id,set] of timelines) {
      assert.ok(set.length)
      await cut(id).click()
      await filmReady(1,true)
      assert.equal(await page.locator('video:visible').getAttribute('data-version'),id)
      assert.equal(await get('filmTitle').textContent(),set[0].group)
      assert.equal(await get('filmSeek').getAttribute('aria-label'),set[0].group+' time')
      assert.deepEqual(await page.locator('#filmShots button').evaluateAll(bs=>bs.map(b=>b.dataset.shot)),set.map(c=>c.id))
      assert.ok(set.at(-1).variants.D.time<await page.locator('video:visible').evaluate(v=>v.duration))
      await seekFilm(id==='mixed' ? 5.625 : 7.75)
    }
    if (paired.length) {
      await cut(paired.length===2 ? 'both' : paired[0]).click()
      await filmReady(paired.length)
      assert.ok(await get('filmShots').isHidden())
      assert.ok(Math.abs(await page.locator('video:visible').first().evaluate(v=>v.currentTime)-4.125)<.025)
    }
    for (const [id] of timelines) {
      await cut(id).click()
      await filmReady(1)
      const time=await page.locator('video:visible').evaluate(v=>v.currentTime)
      assert.ok(Math.abs(time-(id==='mixed' ? 5.625 : 7.75))<.025)
    }
    for (const [id,set] of timelines) {
      await cut(id).click()
      await page.setViewportSize({width:320,height:688})
      assert.ok(await get('film').evaluate(el=>el.scrollWidth<=el.clientWidth))
      const shot=set.at(-1)
      await page.locator('[data-shot="'+shot.id+'"]').click()
      await ready(shot.id,'D')
      assert.equal(await get('film').isHidden(),true)
      await page.setViewportSize({width:1180,height:760})
      await get('watch').click()
      await filmReady(1)
      assert.equal(await cut(id).getAttribute('aria-pressed'),'true')
      const time=await page.locator('video:visible').evaluate(v=>v.currentTime)
      assert.ok(Math.abs(time-shot.variants.D.time)<1.1)
    }
    await closeFilm()
    if (films.includes('firstFit')) {
      await go('footwork-780','ED','/mark/Feet')
      await get('watch').click()
      await filmReady(2)
      assert.equal(await cut('footwork').getAttribute('aria-pressed'),'true')
      assert.equal(await page.locator('[data-mark]').count(),footwork.length)
      assert.equal(await page.locator('#filmMarks [aria-current=true]').getAttribute('data-mark'),'footwork-780')
      assert.deepEqual(await page.locator('video:visible').evaluateAll(v=>v.sort((a,b)=>
        a.getBoundingClientRect().left-b.getBoundingClientRect().left).map(e=>e.dataset.version)),['firstFit','mixed'])
      await get('filmRate').selectOption('.25')
      await page.locator('[data-mark="footwork-2040"]').click()
      await page.waitForFunction(()=>Array.from(document.querySelectorAll('video:not([hidden])')).every(v=>
        !v.paused && !v.seeking && v.playbackRate===.25 && v.currentTime>19.55 && v.currentTime<20.4))
      await get('runFilm').click()
      await page.waitForFunction(()=>{
        const [a,b]=document.querySelectorAll('video:not([hidden])')
        return a.paused && b.paused && Math.abs(a.currentTime-b.currentTime)<.04 &&
          Math.abs(document.getElementById('filmSeek').max-Math.min(a.duration,b.duration))<.01
      })
      await page.setViewportSize({width:320,height:688})
      assert.ok(await get('film').evaluate(el=>el.scrollWidth<=el.clientWidth))
      await cut('mixed').click()
      assert.equal(await get('filmMarks').isHidden(),true)
      await cut('footwork').click()
      await filmReady(2)
      assert.ok(+(await get('filmSeek').inputValue())>19)
      await get('inspectMark').click()
      await ready('footwork-2040','ED')
      assert.ok(await get('film').isHidden())
      await page.waitForFunction(()=>Array.from(document.querySelectorAll('video')).every(v=>v.paused && !v.error))

      await page.addInitScript(()=>{
        const context=HTMLCanvasElement.prototype.getContext
        HTMLCanvasElement.prototype.getContext=function(type,...args) {
          return type==='webgl2' ? null : context.call(this,type,...args)
        }
      })
      await page.reload()
      await page.locator('#status button').click()
      await filmReady(2)
      assert.equal(await cut('footwork').getAttribute('aria-pressed'),'true')
      assert.ok(await get('inspectMark').isHidden())
      assert.ok(+(await get('filmSeek').inputValue())>19)
      await closeFilm()
    }
  }
  assert.deepEqual(errors,[])
  console.log('Verified '+clips.length+' clips, '+pairs+' retargeted/fitted pairs, '+markerPairs+
    ' source/playable pairs, '+mixed.length+' mixed highlights, '+paced.length+' paced highlights, '+footwork.length+' footwork windows, '+
    misses+' misses, '+films.length+' films and six viewport sizes.')
} finally {
  await browser.close()
}
