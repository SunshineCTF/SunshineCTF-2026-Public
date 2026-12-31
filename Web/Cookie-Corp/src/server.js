'use strict';

const path = require('path');
const express = require('express');
const cookieParser = require('cookie-parser');

const store = require('./store');
const bot = require('./bot');

const app = express();
const PORT = parseInt(process.env.PORT || '3000', 10);

app.set('view engine', 'ejs');
app.set('views', path.join(__dirname, 'views'));
app.use(express.json({ limit: '256kb' }));
app.use(express.urlencoded({ extended: false, limit: '256kb' }));
app.use(cookieParser());
app.use('/static', express.static(path.join(__dirname, 'public')));

// Body-parser throws on malformed JSON/urlencoded bodies. Handle it quietly so a
// client fuzzing the API can't fill the logs with stack traces.
app.use((err, req, res, next) => {
  if (err && (err.type === 'entity.parse.failed' || err.status === 400)) {
    return res.status(400).json({ error: 'bad request body' });
  }
  return next(err);
});

function setAuthCookies(res, sid, role) {
  res.cookie('session', sid, {
    httpOnly: true,
    path: '/',
    sameSite: 'lax',
    priority: 'high',
  });
  res.cookie('role', role, {
    httpOnly: true,
    path: '/',
    sameSite: 'lax',
  });
}

function currentUser(req) {
  return store.userFromSession(req.cookies && req.cookies.session);
}

function requireUser(req, res) {
  const user = currentUser(req);
  if (!user) {
    res.status(401).json({ error: 'not authenticated' });
    return null;
  }
  return user;
}

function sanitizeRecipe(body) {
  const L = store.LIMITS;
  const title = String((body && body.title) || 'Untitled Batch').slice(0, L.MAX_TITLE_LEN);
  let ingredients = Array.isArray(body && body.ingredients) ? body.ingredients : [];
  if (ingredients.length > L.MAX_INGREDIENTS) {
    return { error: `too many ingredients (max ${L.MAX_INGREDIENTS})` };
  }
  const clean = [];
  for (const ing of ingredients) {
    if (!ing || typeof ing !== 'object') continue;
    let name = String(ing.name == null ? '' : ing.name).slice(0, L.MAX_NAME_LEN);
    let value = String(ing.value == null ? '' : ing.value).slice(0, L.MAX_VALUE_LEN);
    name = name.replace(/[^\x21-\x7e]/g, '').replace(/[=;,\s"\\]/g, '');
    value = value.replace(/[^\x21-\x7e]/g, '').replace(/[;,\s"\\]/g, '');
    if (!name) continue;
    clean.push({ name, value });
  }
  return { title, ingredients: clean };
}

app.get('/', (req, res) => {
  res.render('index', { user: currentUser(req) });
});

app.get('/dashboard', (req, res) => {
  const user = currentUser(req);
  if (!user) return res.redirect('/');
  res.render('dashboard', {
    user,
    recipes: store.recipesByOwner(user.username),
    queue: bot.queueLength(),
  });
});

app.get('/builder', (req, res) => {
  const user = currentUser(req);
  if (!user) return res.redirect('/');
  res.render('builder', { user, limits: store.LIMITS });
});

app.get('/recipe/:id', (req, res) => {
  const user = currentUser(req);
  if (!user) return res.redirect('/');
  const recipe = store.getRecipe(req.params.id);
  if (!recipe || recipe.owner !== user.username) {
    return res.status(404).render('recipe', { user, recipe: null });
  }
  res.render('recipe', { user, recipe });
});

app.get('/review/:id', (req, res) => {
  const user = currentUser(req);
  if (!user) return res.redirect('/');
  const recipe = store.getRecipe(req.params.id);
  if (!recipe || (recipe.owner !== user.username && user.role !== 'reviewer')) {
    return res.status(404).render('review', { user, recipe: null });
  }
  res.render('review', { user, recipe });
});

app.post('/register', async (req, res) => {
  const username = String((req.body && req.body.username) || '').trim().slice(0, 32);
  const password = String((req.body && req.body.password) || '');
  if (!/^[A-Za-z0-9_\-]{3,32}$/.test(username)) {
    return res.status(400).json({ error: 'username must be 3-32 chars [A-Za-z0-9_-]' });
  }
  if (password.length < 4) {
    return res.status(400).json({ error: 'password too short' });
  }
  const { user, error } = await store.createUser(username, password, 'baker');
  if (error) return res.status(409).json({ error });
  const sid = store.newSession(user.username);
  setAuthCookies(res, sid, user.role);
  res.json({ ok: true, user: user.username, role: user.role });
});

app.post('/login', async (req, res) => {
  const username = String((req.body && req.body.username) || '');
  const password = String((req.body && req.body.password) || '');
  const user = await store.verifyUser(username, password);
  if (!user) return res.status(401).json({ error: 'bad credentials' });
  const sid = store.newSession(user.username);
  setAuthCookies(res, sid, user.role);
  res.json({ ok: true, user: user.username, role: user.role });
});

app.post('/logout', (req, res) => {
  store.destroySession(req.cookies && req.cookies.session);
  res.clearCookie('session', { path: '/' });
  res.clearCookie('role', { path: '/' });
  res.json({ ok: true });
});

app.get('/api/whoami', (req, res) => {
  const user = currentUser(req);
  if (!user) return res.status(401).json({ error: 'not authenticated' });
  res.json({
    user: user.username,
    role: (req.cookies && req.cookies.role) || null,
    identity_role: user.role,
    tiers: store.TIERS,
  });
});

app.post('/api/recipe', (req, res) => {
  const user = requireUser(req, res);
  if (!user) return;
  if (store.countRecipes(user.username) >= store.LIMITS.MAX_RECIPES_PER_USER) {
    return res.status(429).json({ error: 'recipe limit reached; delete old batches' });
  }
  const r = sanitizeRecipe(req.body);
  if (r.error) return res.status(400).json({ error: r.error });
  const recipe = store.createRecipe(user.username, r.title, r.ingredients);
  res.json({ ok: true, id: recipe.id, ingredients: recipe.ingredients.length });
});

app.post('/api/recipe/:id/submit', (req, res) => {
  const user = requireUser(req, res);
  if (!user) return;
  const recipe = store.getRecipe(req.params.id);
  if (!recipe || recipe.owner !== user.username) {
    return res.status(404).json({ error: 'no such recipe' });
  }
  if (!store.canSubmit(user.username)) {
    return res.status(429).json({ error: 'slow down -- inspector is busy' });
  }
  if (bot.queueLength() >= store.LIMITS.MAX_QUEUE) {
    return res.status(503).json({ error: 'review queue full, try again shortly' });
  }
  store.markSubmit(user.username);
  recipe.seal = null;
  recipe.flag = null;
  bot.enqueue(recipe);
  res.json({ ok: true, status: 'queued' });
});

app.post('/api/seal', (req, res) => {
  const user = currentUser(req);
  if (!user || user.role !== 'reviewer') {
    return res.status(403).json({ error: 'inspector authorization required' });
  }
  const recipeId = String((req.body && req.body.recipeId) || '');
  const recipe = store.getRecipe(recipeId);
  if (!recipe) return res.status(404).json({ error: 'no such recipe' });

  const claimedTier = (req.cookies && req.cookies.role) || 'baker';
  if (claimedTier === 'chief') {
    recipe.seal = 'chief';
    recipe.flag = store.FLAG;
  } else {
    recipe.seal = 'reviewed';
    recipe.flag = null;
  }
  res.json({ ok: true, seal: recipe.seal, tier: claimedTier });
});

async function bootstrap() {
  await store.createUser(bot.ADMIN_USER, bot.ADMIN_PASS, 'reviewer');
}

let server;
bootstrap().then(() => {
  server = app.listen(PORT, () => {
    console.log(`[cookiecorp] listening on :${PORT}`);
  });
});

async function stop() {
  await bot.shutdown();
  if (server) server.close(() => process.exit(0));
  setTimeout(() => process.exit(0), 2000);
}
process.on('SIGTERM', stop);
process.on('SIGINT', stop);

module.exports = app;
