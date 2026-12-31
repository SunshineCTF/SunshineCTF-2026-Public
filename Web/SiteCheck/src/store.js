'use strict';
const crypto = require('crypto');

// Simple in-memory store. State is intentionally ephemeral: a redeploy resets
// all player accounts, which is fine for a CTF.
const users = new Map();   // username -> { id, username, passHash, salt, isAdmin, profile }
const byId = new Map();    // id -> user
const results = new Map(); // resultId -> { id, userId, target, stats, screenshot, createdAt }

const FLAG = process.env.FLAG || 'sun{local_dev_placeholder_flag}';
const RESERVED = new Set(['admin', 'root', 'system', 'sitecheck']);

function hash(password, salt) {
  return crypto.scryptSync(password, salt, 32).toString('hex');
}

function createUser(username, password, opts = {}) {
  const salt = crypto.randomBytes(16).toString('hex');
  const user = {
    id: crypto.randomUUID(),
    username,
    salt,
    passHash: hash(password, salt),
    isAdmin: !!opts.isAdmin,
    profile: opts.profile || {},
  };
  users.set(username.toLowerCase(), user);
  byId.set(user.id, user);
  return user;
}

function register(username, password) {
  const key = (username || '').trim();
  if (!key || !password) return { error: 'Username and passphrase are required.' };
  if (!/^[a-zA-Z0-9_\-]{3,24}$/.test(key)) {
    return { error: 'Username must be 3-24 chars: letters, numbers, _ or -.' };
  }
  if (RESERVED.has(key.toLowerCase()) || users.has(key.toLowerCase())) {
    return { error: 'That callsign is already taken.' };
  }
  const user = createUser(key, password, {
    profile: {
      title: 'Junior Inspector',
      clearance: 'BRONZE',
      bio: 'Newly issued SiteCheck credentials. Welcome aboard, inspector!',
    },
  });
  return { user };
}

function login(username, password) {
  const user = users.get((username || '').trim().toLowerCase());
  if (!user) return null;
  if (hash(password, user.salt) !== user.passHash) return null;
  return user;
}

function saveResult(r) {
  const id = crypto.randomUUID();
  const rec = { id, ...r, createdAt: Date.now() };
  results.set(id, rec);
  return rec;
}

// Seed the privileged "site checker" account whose browser drone runs every
// scan. Its personnel file holds the flag, far below the fold.
const adminPass = crypto.randomBytes(24).toString('hex'); // unknown to players
const admin = createUser('admin', adminPass, {
  isAdmin: true,
  profile: {
    title: 'Chief Inspection Drone',
    clearance: 'OMEGA',
    bio: 'Automated SiteCheck agent. Executes every diagnostic on behalf of the fleet.',
    flag: FLAG,
  },
});

module.exports = {
  users, byId, results,
  register, login, saveResult,
  getUserById: (id) => byId.get(id),
  admin,
  FLAG,
};
