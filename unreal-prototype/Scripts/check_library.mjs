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
  assert.equal(clips.length, 41)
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
  let pairs = 0, heights = 0
  for (const id of clips) {
    await page.locator(`#clips [data-id="${id}"]`).click()
    await ready(1)
    if (await page.locator('#compare').isVisible()) {
      await page.locator('#compare').click()
      await ready(2)
      await page.locator('#compare').click()
      pairs++
    }
    if (await page.locator('#heights').isVisible()) {
      await page.locator('#heights').click()
      await ready(3)
      const badges = await page.locator('#split span').allTextContents()
      assert.deepEqual(badges.map(s => s.split(' ')[0]), ['Low','Middle','High'])
      await page.locator('#heights').click()
      heights++
    }
  }
  assert.equal(pairs, 18)
  assert.equal(heights, 30)
  await page.keyboard.press('ArrowRight')
  assert.equal(await page.locator('#offset').textContent(), '+17 ms')
  await page.keyboard.press('c')
  await ready(1)
  await page.keyboard.press('s')
  await page.locator('#saved').click()
  assert.equal(await page.locator('#clips button').count(), 1)
  for (const filename of ['Open.mp4', 'Rally.mp4']) {
    const [movie] = await Promise.all([
      page.waitForEvent('popup'), page.locator(`a[href="${filename}"]`).click()
    ])
    await movie.waitForFunction(() => document.querySelector('video')?.readyState >= 2)
    const data = await movie.locator('video').evaluate(v => [v.videoWidth,v.videoHeight,v.duration])
    assert.deepEqual(data, [1920,1080,18])
    await movie.close()
  }
  assert.deepEqual(errors, [])
  console.log(`Verified ${clips.length} clips, ${pairs} stance pairs, ${heights} height selections and both films`)
} finally {
  await browser.close()
}
