import { chromium } from 'playwright-core'
import assert from 'node:assert/strict'

const browser = await chromium.launch({ channel: 'chrome' })
try {
  const page = await browser.newPage({
    extraHTTPHeaders: { 'x-smoke-test': '1' },
  })
  const points = []
  page.on('response', (r) => {
    if (r.url().endsWith('/__point'))
      points.push({ status: r.status(), ...r.request().postDataJSON() })
  })
  const errors = []
  page.on('pageerror', (e) => errors.push(e))
  await page.goto('http://localhost:5173')
  await page.waitForSelector('canvas')
  const status = page.locator('#status')
  const keyboard = page.keyboard
  await keyboard.press('1')
  async function load() {
    await page.locator('#meter').waitFor({ state: 'hidden' })
    await page.waitForFunction(() => {
      if (!document.querySelector('#meter').hidden) return true
      window.dispatchEvent(new KeyboardEvent('keydown', { code: 'Space' }))
    })
  }
  async function releaseAt(percent) {
    await page.waitForFunction((p) => {
      if (parseFloat(document.querySelector('#needle').style.left) < p)
        return false
      window.dispatchEvent(new KeyboardEvent('keyup', { code: 'Space' }))
      return true
    }, percent)
  }
  await load()
  await keyboard.down('w')
  await keyboard.down('d')
  await releaseAt(69)
  await page.getByText(/km\/h/).waitFor()
  await page.evaluate(
    () =>
      new Promise((resolve) => {
        const start = performance.now()
        function frame() {
          if (performance.now() - start > 100) resolve()
          else requestAnimationFrame(frame)
        }
        frame()
      }),
  )
  await keyboard.up('w')
  await keyboard.up('d')
  await page.getByText('Clean · In', { exact: true }).waitFor()
  await load()
  await releaseAt(10)
  await page.getByText(/Too early/).waitFor()
  await load()
  await page.getByText(/Too late/).waitFor()
  assert.equal(await page.locator('#stats').textContent(), '1 / 3 in')
  await keyboard.press('2')
  await page.getByText(/Out of reach/).waitFor()
  await keyboard.press('Escape')
  assert.match(await status.textContent(), /Paused/)
  await keyboard.press('p')
  assert.doesNotMatch(await status.textContent(), /Paused/)
  await page.evaluate(() => {
    Math.random = () => 0.5
  })
  await keyboard.press('3')
  await load()
  await releaseAt(69)
  await page.locator('#cpuPower').waitFor()
  await page.getByText(/2 shots/).waitFor()
  await page.getByText(/CPU point/).waitFor()
  assert.match(await page.locator('#stats').textContent(), /You 0 – 1 CPU/)
  await page.evaluate(() => {
    Math.random = () => 0.999
  })
  await load()
  await keyboard.down('a')
  await keyboard.down('s')
  await releaseAt(69)
  await keyboard.up('a')
  await keyboard.up('s')
  const saved = page.waitForResponse((r) => r.url().endsWith('/__point'))
  await page.getByText(/Your point/).waitFor()
  await saved
  assert.equal(points.length, 6)
  assert.ok(points.every((p) => p.status === 204))
  assert.equal(
    points[0].events.find((e) => e.event === 'shot' && e.hitter === 'human')
      .heldAim,
    true,
  )
  assert.ok(
    !points[0].events.some((e) => e.event === 'movement' && (e.dx || e.dz)),
  )
  assert.equal(points[4].winner, 'cpu')
  assert.ok(
    points[4].events.some(
      (e) => e.hitter === 'cpu' && e.contactIfStationaryMs > 0,
    ),
  )
  assert.equal(points[5].winner, 'human')
  assert.match(await page.locator('#stats').textContent(), /You 1 – 1 CPU/)
  await keyboard.press('4')
  for (const stroke of ['Punch volley', 'Overhead']) {
    await load()
    await releaseAt(68)
    await page
      .getByText(`${stroke} · In`, { exact: true })
      .waitFor({ timeout: 5000 })
  }
  assert.equal(await page.locator('#stats').textContent(), '2 / 2 in')
  assert.deepEqual(errors, [])
  console.log(
    'Chrome: practice shots, pause, rally scoring, punch volley and overhead passed',
  )
} finally {
  await browser.close()
}
