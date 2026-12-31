'use strict';

// The public hostname the challenge is served on (blocked from scanning).
const APP_PUBLIC_HOST = (process.env.APP_PUBLIC_HOST || '').toLowerCase();

// --- The intentionally-flawed URL filter -----------------------------------
// It rejects only a handful of *literal* hostname strings. It never
// canonicalizes the host, so alternate spellings of loopback slip through:
//   127.0.0.2, 2130706433 (decimal), 127.1, [::1], ...
const DENY = new Set(['localhost', '127.0.0.1', '0.0.0.0']);

function validateTarget(raw) {
  let u;
  try {
    u = new URL(raw);
  } catch (_) {
    return { ok: false, reason: 'That does not look like a valid URL.' };
  }
  if (u.protocol !== 'http:' && u.protocol !== 'https:') {
    return { ok: false, reason: 'Only http:// and https:// targets are supported.' };
  }
  const host = u.hostname.toLowerCase();
  if (DENY.has(host) || (APP_PUBLIC_HOST && host === APP_PUBLIC_HOST)) {
    return { ok: false, reason: 'For safety, SiteCheck will not inspect internal or local addresses.' };
  }
  return { ok: true, url: u };
}

// --- Loopback detection used ONLY to decide cookie attachment --------------
// This is deliberately thorough (unlike the filter above): the inspection
// drone only presents its admin credentials to a genuine loopback address,
// so pointing the drone at an external site never leaks its session.
function ipv4ToLong(host) {
  const parts = host.split('.');
  if (parts.length === 0 || parts.length > 4) return null;
  const nums = [];
  for (const p of parts) {
    if (p === '') return null;
    let n;
    if (/^0x[0-9a-f]+$/i.test(p)) n = parseInt(p, 16);
    else if (/^0[0-7]+$/.test(p)) n = parseInt(p, 8);
    else if (/^[0-9]+$/.test(p)) n = parseInt(p, 10);
    else return null;
    if (!Number.isFinite(n) || n < 0) return null;
    nums.push(n);
  }
  const n = nums.length;
  let value;
  if (n === 1) value = nums[0];
  else if (n === 2) value = (nums[0] << 24) | (nums[1] & 0xffffff);
  else if (n === 3) value = (nums[0] << 24) | (nums[1] << 16) | (nums[2] & 0xffff);
  else value = (nums[0] << 24) | (nums[1] << 16) | (nums[2] << 8) | nums[3];
  return value >>> 0;
}

function isLoopbackHost(hostname) {
  let h = (hostname || '').toLowerCase();
  if (h.startsWith('[') && h.endsWith(']')) h = h.slice(1, -1);
  if (h === '::1' || h === '0:0:0:0:0:0:0:1') return true;
  if (h.startsWith('::ffff:')) h = h.slice(7); // IPv4-mapped IPv6
  const long = ipv4ToLong(h);
  if (long === null) return false;
  return ((long >>> 24) & 0xff) === 127;
}

module.exports = { validateTarget, isLoopbackHost, APP_PUBLIC_HOST };
