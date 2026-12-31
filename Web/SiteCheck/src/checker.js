'use strict';
const path = require('path');
const crypto = require('crypto');
const { chromium } = require('playwright');
const { isLoopbackHost } = require('./ssrf');
const { sign, COOKIE_NAME } = require('./auth');

const SCREENSHOT_DIR = path.join(__dirname, 'screenshots');
const VIEWPORT = { width: 1280, height: 800 };
const NAV_TIMEOUT_MS = 15000;

let browserPromise = null;
function getBrowser() {
  if (!browserPromise) {
    browserPromise = chromium.launch({
      args: ['--no-sandbox', '--disable-dev-shm-usage'],
    });
  }
  return browserPromise;
}

// Run one diagnostic: navigate, time it, count fetched resources, screenshot
// the viewport only. The drone attaches its admin session ONLY when the target
// is a real loopback address, so external scans never carry credentials.
async function runCheck(targetUrl, adminUserId) {
  const browser = await getBrowser();
  const context = await browser.newContext({
    viewport: VIEWPORT,
    ignoreHTTPSErrors: true,
    userAgent: 'SiteCheck-InspectionDrone/2062.1',
  });

  const u = new URL(targetUrl);
  if (isLoopbackHost(u.hostname)) {
    await context.addCookies([{
      name: COOKIE_NAME,
      value: sign(adminUserId),
      url: `${u.protocol}//${u.host}`,
      httpOnly: true,
      sameSite: 'Lax',
    }]);
  }

  const page = await context.newPage();
  let fileCount = 0;
  page.on('response', () => { fileCount += 1; });

  const id = crypto.randomUUID();
  const filename = `${id}.png`;
  const stats = { ok: false, status: null, loadMs: null, fileCount: 0, error: null };

  try {
    const start = Date.now();
    const resp = await page.goto(targetUrl, {
      waitUntil: 'load',
      timeout: NAV_TIMEOUT_MS,
    });
    stats.loadMs = Date.now() - start;
    stats.status = resp ? resp.status() : null;
    // Give fragment-driven scrolling a beat to settle before the capture.
    await page.waitForTimeout(400);
    await page.screenshot({
      path: path.join(SCREENSHOT_DIR, filename),
      fullPage: false,
    });
    stats.ok = true;
  } catch (err) {
    stats.error = err.message ? err.message.split('\n')[0] : 'navigation failed';
  } finally {
    stats.fileCount = fileCount;
    await context.close();
  }

  return { screenshot: stats.ok ? filename : null, stats };
}

module.exports = { runCheck, SCREENSHOT_DIR, VIEWPORT };
