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
  await keyboard.down('Space')
  await keyboard.down('ArrowLeft')
  await page.getByText('Topspin · In', { exact: true }).waitFor()
  await keyboard.up('ArrowLeft')
  await keyboard.up('Space')
  await keyboard.down('f')
  await page.getByText('Backhand · Flat', { exact: true }).waitFor()
  await page.getByText('Flat · In', { exact: true }).waitFor()
  await keyboard.up('f')
  await keyboard.down('c')
  await page.getByText('Slice · In', { exact: true }).waitFor()
  assert.equal(await page.locator('#stats').textContent(), '3 / 3 in')
  await keyboard.press('2')
  await page.getByText(/Out of reach/).waitFor()
  await keyboard.press('p')
  assert.match(await status.textContent(), /Paused/)
  assert.deepEqual(errors, [])
  console.log('Chrome: three returns, wide miss and pause passed')
} finally {
  await browser.close()
}
