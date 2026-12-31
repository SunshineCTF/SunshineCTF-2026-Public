'use strict';

const crypto = require('crypto');
const { promisify } = require('util');
const fs = require('fs');
const path = require('path');

const scrypt = promisify(crypto.scrypt);

const TIERS = ['baker', 'reviewer', 'chief'];

function loadFlag() {
  if (process.env.FLAG && process.env.FLAG.trim()) return process.env.FLAG.trim();
  const candidates = [
    path.join(__dirname, '..', 'flag.txt'),
    path.join(__dirname, 'flag.txt'),
    '/flag.txt',
  ];
  for (const p of candidates) {
    try {
      const v = fs.readFileSync(p, 'utf8').trim();
      if (v) return v;
    } catch (_) { /* */ }
  }
  return 'sun{PLACEHOLDER_FLAG_SET_flag.txt_OR_env_FLAG}';
}
const FLAG = loadFlag();

const LIMITS = {
  MAX_INGREDIENTS: 300,
  MAX_NAME_LEN: 48,
  MAX_VALUE_LEN: 64,
  MAX_TITLE_LEN: 60,
  MAX_RECIPES_PER_USER: 40,
  MAX_QUEUE: 200,
  SUBMIT_COOLDOWN_MS: 4000,
  MAX_USERS: 5000,
  MAX_SESSIONS_PER_USER: 5,
};

const users = new Map();
const sessions = new Map();
const recipes = new Map();
const lastSubmit = new Map();
// username -> array of session ids, oldest first, so we can cap sessions per user.
const userSessions = new Map();

async function hashPassword(password, salt) {
  const buf = await scrypt(password, salt, 32);
  return buf.toString('hex');
}

async function createUser(username, password, role = 'baker') {
  if (users.has(username)) return { error: 'username taken' };
  // Cap the total user count so a registration flood can't exhaust memory. The
  // seeded inspector account is always allowed through.
  if (role === 'baker' && users.size >= LIMITS.MAX_USERS) {
    return { error: 'registration temporarily closed' };
  }
  const salt = crypto.randomBytes(16).toString('hex');
  const hash = await hashPassword(password, salt);
  const user = { username, salt, hash, role };
  users.set(username, user);
  return { user };
}

async function verifyUser(username, password) {
  const user = users.get(username);
  if (!user) return null;
  const hash = await hashPassword(password, user.salt);
  if (hash.length === user.hash.length &&
      crypto.timingSafeEqual(Buffer.from(hash), Buffer.from(user.hash))) {
    return user;
  }
  return null;
}

function newSession(username) {
  const sid = crypto.randomBytes(32).toString('hex');
  sessions.set(sid, username);
  // Keep only the most recent MAX_SESSIONS_PER_USER sessions per user so the
  // sessions map can't grow without bound from repeated logins.
  let list = userSessions.get(username);
  if (!list) {
    list = [];
    userSessions.set(username, list);
  }
  list.push(sid);
  while (list.length > LIMITS.MAX_SESSIONS_PER_USER) {
    const old = list.shift();
    sessions.delete(old);
  }
  return sid;
}

function userFromSession(sid) {
  if (!sid) return null;
  const username = sessions.get(sid);
  if (!username) return null;
  return users.get(username) || null;
}

function destroySession(sid) {
  if (!sid) return;
  const username = sessions.get(sid);
  sessions.delete(sid);
  if (username) {
    const list = userSessions.get(username);
    if (list) {
      const i = list.indexOf(sid);
      if (i !== -1) list.splice(i, 1);
      if (list.length === 0) userSessions.delete(username);
    }
  }
}

function createRecipe(owner, title, ingredients) {
  const id = crypto.randomBytes(12).toString('hex');
  const recipe = {
    id,
    owner,
    title,
    ingredients,
    seal: null,
    flag: null,
    status: 'draft',
    createdAt: Date.now(),
    reviewedAt: null,
  };
  recipes.set(id, recipe);
  return recipe;
}

function getRecipe(id) {
  return recipes.get(id) || null;
}

function recipesByOwner(owner) {
  return [...recipes.values()]
    .filter((r) => r.owner === owner)
    .sort((a, b) => b.createdAt - a.createdAt);
}

function countRecipes(owner) {
  return recipesByOwner(owner).length;
}

function canSubmit(username) {
  const last = lastSubmit.get(username) || 0;
  return Date.now() - last >= LIMITS.SUBMIT_COOLDOWN_MS;
}
function markSubmit(username) {
  lastSubmit.set(username, Date.now());
}

module.exports = {
  TIERS,
  FLAG,
  LIMITS,
  users,
  sessions,
  recipes,
  createUser,
  verifyUser,
  newSession,
  userFromSession,
  destroySession,
  createRecipe,
  getRecipe,
  recipesByOwner,
  countRecipes,
  canSubmit,
  markSubmit,
};
