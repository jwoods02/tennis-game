import { chromium } from 'playwright-core'
import assert from 'node:assert/strict'

const browser = await chromium.launch({ channel: 'chrome' })
try {
  const page = await browser.newPage()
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
  await keyboard.down('a')
  await releaseAt(69)
  await keyboard.up('a')
  await page.getByText('Clean · In', { exact: true }).waitFor()
  await load()
  await releaseAt(10)
  await page.getByText(/Too early/).waitFor()
  await load()
  await page.getByText(/Too late/).waitFor()
  assert.equal(await page.locator('#stats').textContent(), '1 / 3 in')
  await keyboard.press('2')
  await page.getByText(/Out of reach/).waitFor()
  await keyboard.press('p')
  assert.match(await status.textContent(), /Paused/)
  await page.evaluate(() => {
    Math.random = () => 0.5
  })
  await keyboard.press('3')
  await load()
  await releaseAt(69)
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
  await page.getByText(/Your point/).waitFor()
  assert.match(await page.locator('#stats').textContent(), /You 1 – 1 CPU/)
  assert.deepEqual(errors, [])
  console.log(
    'Chrome: practice shots, pause, CPU return, new point and scoring both ways passed',
  )
} finally {
  await browser.close()
}
