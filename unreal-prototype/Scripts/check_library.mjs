import assert from 'node:assert/strict'
import { chromium } from '../../web-prototype/node_modules/playwright-core/index.mjs'

const browser = await chromium.launch({channel: 'chrome'})
try {
  const page = await browser.newPage({viewport: {width: 1360, height: 820}})
  const errors = []
  page.on('pageerror', error => errors.push(error.message))
  page.on('requestfailed', request => errors.push(request.url()))
  const url = new URL('../Saved/Library/index.html', import.meta.url)
  await page.goto(url.href+'#rally-11/compare')
  const clips = await page.locator('#clips button').evaluateAll(buttons => buttons.map(b => b.dataset.id))
  assert.equal(clips.length, 47)
  const ready = async panes => {
    await page.waitForFunction(count => {
      const metrics = document.querySelectorAll('#metrics span')
      return metrics.length === count && Array.from(metrics).every(m => m.textContent.includes('cm'))
    }, panes)
    assert.equal(await page.locator('#offset').textContent(), 'Contact')
  }
  await ready(2)
  assert.deepEqual(await page.locator('#split span').allTextContents(), ['Open stance','Step through'])
  await page.locator('#compare').click()
  const modes = [
    ['before','previous',['Before · 2a01be5','Current']],
    ['spin','spin',['Flat','Topspin','Slice']],
    ['pressure','pressure',['Stretched','Jammed','Defensive']],
    ['heights','heights',['Low','Middle','High']]
  ]
  const counts = {before:0, spin:0, pressure:0, heights:0}
  let pairs = 0
  for (const id of clips) {
    await page.locator(`#clips [data-id="${id}"]`).click()
    await ready(1)
    if (await page.locator('#compare').isVisible()) {
      await page.locator('#compare').click()
      await ready(2)
      await page.locator('#compare').click()
      pairs++
    }
    for (const [name,mode,expected] of modes) {
      const button = page.locator('#'+name)
      if (!await button.isVisible()) continue
      await button.click()
      await ready(expected.length)
      assert.equal(new URL(page.url()).hash, '#'+id+'/'+mode)
      const badges = await page.locator('#split span').allTextContents()
      assert.deepEqual(name === 'heights' ? badges.map(s => s.split(' ')[0]) : badges, expected)
      assert.equal(await page.locator('#comparisons [aria-pressed=true]').count(), 1)
      assert.equal(await page.locator('#split [aria-current=true]').count(), 1)
      await button.click()
      counts[name]++
    }
  }
  assert.equal(pairs, 18)
  assert.deepEqual(counts, {before:47, spin:18, pressure:6, heights:30})
  for (const [hash,label] of [['drive-4/spin','Topspin'], ['drive-35/pressure','Stretched'], ['drive-16/previous','Current']]) {
    await page.goto(url.href+'#'+hash)
    await page.waitForSelector('#clips [data-id="'+hash.split('/')[0]+'"][aria-current=true]')
    await ready(label === 'Current' ? 2 : 3)
    assert.equal(await page.locator('#split [aria-current=true]').textContent(), label)
  }
  await page.locator('#before').click()
  await ready(1)
  await page.locator('#elbows').click()
  await page.waitForFunction(() => document.querySelector('#metrics span').textContent.includes('°'))
  assert.match(await page.locator('#metrics span').textContent(), /Left \d+°.*Right \d+°/)
  await page.locator('#elbows').click()
  await ready(1)
  await page.keyboard.press('ArrowRight')
  assert.equal(await page.locator('#offset').textContent(), '+17 ms')
  await page.keyboard.press('c')
  await ready(1)
  await page.keyboard.press('s')
  await page.locator('#saved').click()
  assert.equal(await page.locator('#clips button').count(), 1)
  for (const filename of ['Previous.mp4', 'Open.mp4', 'Rally.mp4']) {
    const [movie] = await Promise.all([
      page.waitForEvent('popup'), page.locator(`a[href="${filename}"]`).click()
    ])
    await movie.waitForFunction(() => document.querySelector('video')?.readyState >= 2)
    const data = await movie.locator('video').evaluate(v => [v.videoWidth,v.videoHeight,v.duration])
    assert.deepEqual(data, [1920,1080,18])
    await movie.close()
  }
  assert.deepEqual(errors, [])
  console.log(`Verified ${clips.length} clips, ${pairs} stance pairs, ${counts.heights} heights, ${counts.spin} spins, ${counts.pressure} pressure shots, ${counts.before} prior versions and three films`)
} finally {
  await browser.close()
}
