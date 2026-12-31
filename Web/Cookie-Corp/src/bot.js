'use strict';

const puppeteer = require('puppeteer');

const BASE = process.env.BOT_BASE_URL || `http://127.0.0.1:${process.env.PORT || 3000}`;
const ADMIN_USER = process.env.ADMIN_USER || 'inspector';
const ADMIN_PASS = process.env.ADMIN_PASS || require('crypto').randomBytes(18).toString('hex');
const REVIEW_TIMEOUT_MS = 20000;

let browser = null;
const queue = [];
let working = false;
let reviewsSinceLaunch = 0;
const MAX_REVIEWS_PER_BROWSER = 50;
// Hard ceiling on a single review, above the per-navigation timeout, so a hung
// page or a wedged Chromium can never stall the whole queue.
const REVIEW_HARD_TIMEOUT_MS = REVIEW_TIMEOUT_MS + 10000;

function withTimeout(promise, ms, label) {
  let timer;
  const timeout = new Promise((_, reject) => {
    timer = setTimeout(() => reject(new Error(`${label} timed out after ${ms}ms`)), ms);
  });
  return Promise.race([promise, timeout]).finally(() => clearTimeout(timer));
}

async function recycleBrowser() {
  const old = browser;
  browser = null;
  reviewsSinceLaunch = 0;
  if (old) { try { await old.close(); } catch (_) { /* */ } }
}

async function getBrowser() {
  if (browser && browser.connected) return browser;
  browser = await puppeteer.launch({
    headless: 'new',
    args: [
      '--no-sandbox',
      '--disable-setuid-sandbox',
      '--disable-dev-shm-usage',
      '--disable-gpu',
    ],
  });
  return browser;
}

async function newContext(b) {
  if (typeof b.createBrowserContext === 'function') return b.createBrowserContext();
  return b.createIncognitoBrowserContext();
}

async function reviewOne(recipe) {
  const b = await getBrowser();
  const ctx = await newContext(b);
  const page = await ctx.newPage();
  try {
    page.setDefaultNavigationTimeout(REVIEW_TIMEOUT_MS);

    await page.goto(`${BASE}/`, { waitUntil: 'domcontentloaded' });
    const loginStatus = await page.evaluate(async (u, p) => {
      const r = await fetch('/login', {
        method: 'POST',
        headers: { 'content-type': 'application/json' },
        credentials: 'same-origin',
        body: JSON.stringify({ username: u, password: p }),
      });
      return r.status;
    }, ADMIN_USER, ADMIN_PASS);
    if (loginStatus !== 200) throw new Error(`inspector login failed (${loginStatus})`);

    await page.goto(`${BASE}/review/${recipe.id}`, { waitUntil: 'domcontentloaded' });
    await page.waitForFunction('window.__cc_done', { timeout: REVIEW_TIMEOUT_MS });
    const result = await page.evaluate(() => window.__cc_done);

    recipe.status = 'reviewed';
    recipe.reviewedAt = Date.now();
    return result;
  } finally {
    try { await ctx.close(); } catch (_) { /* */ }
  }
}

async function drain() {
  if (working) return;
  working = true;
  try {
    while (queue.length) {
      const recipe = queue.shift();
      recipe.status = 'reviewing';
      try {
        await withTimeout(reviewOne(recipe), REVIEW_HARD_TIMEOUT_MS, `review ${recipe.id}`);
      } catch (err) {
        recipe.status = 'reviewed';
        recipe.reviewedAt = Date.now();
        console.error(`[bot] review of ${recipe.id} errored:`, err.message);
        // A timeout or crash may have left Chromium wedged; drop it so the next
        // review starts from a fresh browser.
        await recycleBrowser();
      }
      reviewsSinceLaunch += 1;
      if (reviewsSinceLaunch >= MAX_REVIEWS_PER_BROWSER) {
        await recycleBrowser();
      }
    }
  } finally {
    working = false;
  }
}

function enqueue(recipe) {
  recipe.status = 'queued';
  queue.push(recipe);
  setImmediate(drain);
}

function queueLength() {
  return queue.length;
}

async function shutdown() {
  if (browser) { try { await browser.close(); } catch (_) { /* */ } }
}

module.exports = {
  BASE,
  ADMIN_USER,
  ADMIN_PASS,
  enqueue,
  queueLength,
  shutdown,
};
