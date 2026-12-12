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
  await keyboard.press('Space')
  async function load() {
    await page.locator('#meter').waitFor({state:'hidden'})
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
  await releaseAt(65)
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
  assert.deepEqual(errors, [])
  console.log(
    'Chrome: aimed return, early and late misses, wide miss and pause passed',
  )
} finally {
  await browser.close()
}
