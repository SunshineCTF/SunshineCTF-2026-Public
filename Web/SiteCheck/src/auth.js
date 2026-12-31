'use strict';
const crypto = require('crypto');

// Per-boot signing secret. Players never see it, so admin tokens cannot be forged.
const SECRET = crypto.randomBytes(32);
const COOKIE_NAME = 'sc_session';

function sign(userId) {
  const payload = Buffer.from(String(userId)).toString('base64url');
  const mac = crypto.createHmac('sha256', SECRET).update(payload).digest('base64url');
  return `${payload}.${mac}`;
}

function verify(token) {
  if (typeof token !== 'string' || !token.includes('.')) return null;
  const [payload, mac] = token.split('.');
  const expected = crypto.createHmac('sha256', SECRET).update(payload).digest('base64url');
  const a = Buffer.from(mac || '');
  const b = Buffer.from(expected);
  if (a.length !== b.length || !crypto.timingSafeEqual(a, b)) return null;
  try {
    return Buffer.from(payload, 'base64url').toString('utf8');
  } catch (_) {
    return null;
  }
}

module.exports = { sign, verify, COOKIE_NAME };
