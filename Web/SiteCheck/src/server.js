'use strict';
const path = require('path');
const fs = require('fs');
const express = require('express');
const cookieParser = require('cookie-parser');

const store = require('./store');
const auth = require('./auth');
const { validateTarget } = require('./ssrf');
const { runCheck, SCREENSHOT_DIR } = require('./checker');

const PORT = parseInt(process.env.PORT || '3000', 10);
const app = express();

app.set('view engine', 'ejs');
app.set('views', path.join(__dirname, 'views'));
app.use(express.urlencoded({ extended: false }));
app.use(cookieParser());
app.use('/static', express.static(path.join(__dirname, 'public')));

fs.mkdirSync(SCREENSHOT_DIR, { recursive: true });

// Attach the current user (if any) from the signed session cookie.
app.use((req, res, next) => {
  const token = req.cookies[auth.COOKIE_NAME];
  const userId = token ? auth.verify(token) : null;
  req.user = userId ? store.getUserById(userId) : null;
  res.locals.user = req.user;
  next();
});

function requireLogin(req, res, next) {
  if (!req.user) return res.redirect('/login');
  next();
}

app.get('/', (req, res) => {
  if (req.user) return res.redirect('/dashboard');
  res.render('login', { mode: 'welcome', error: null });
});

app.get('/login', (req, res) => res.render('login', { mode: 'login', error: null }));
app.get('/register', (req, res) => res.render('register', { error: null }));

app.post('/register', (req, res) => {
  const { username, password } = req.body;
  const { user, error } = store.register(username, password);
  if (error) return res.status(400).render('register', { error });
  setSession(res, user);
  res.redirect('/dashboard');
});

app.post('/login', (req, res) => {
  const { username, password } = req.body;
  const user = store.login(username, password);
  if (!user) return res.status(401).render('login', { mode: 'login', error: 'Invalid callsign or passphrase.' });
  setSession(res, user);
  res.redirect('/dashboard');
});

app.post('/logout', (req, res) => {
  res.clearCookie(auth.COOKIE_NAME);
  res.redirect('/login');
});

app.get('/dashboard', requireLogin, (req, res) => {
  res.render('dashboard', { error: null });
});

app.post('/scan', requireLogin, async (req, res) => {
  const target = (req.body.url || '').trim();
  const check = validateTarget(target);
  if (!check.ok) {
    return res.status(400).render('dashboard', { error: check.reason });
  }
  try {
    const { screenshot, stats } = await runCheck(target, store.admin.id);
    const rec = store.saveResult({
      userId: req.user.id,
      target,
      stats,
      screenshot,
    });
    res.redirect(`/result/${rec.id}`);
  } catch (err) {
    res.status(500).render('dashboard', { error: 'The inspection drone malfunctioned. Try again.' });
  }
});

app.get('/result/:id', requireLogin, (req, res) => {
  const rec = store.results.get(req.params.id);
  if (!rec || rec.userId !== req.user.id) return res.status(404).render('notfound');
  res.render('result', { rec });
});

// Screenshots are only served to the player who requested that scan.
app.get('/screenshots/:file', requireLogin, (req, res) => {
  const file = path.basename(req.params.file);
  const owns = [...store.results.values()].some(
    (r) => r.screenshot === file && r.userId === req.user.id
  );
  if (!owns) return res.status(403).send('forbidden');
  res.sendFile(path.join(SCREENSHOT_DIR, file));
});

// Personnel file for the CURRENT session user. The drone is admin, so when the
// drone views this page it renders admin's file (flag included, below the fold).
app.get('/profile', requireLogin, (req, res) => {
  res.render('profile', { profile: req.user.profile, username: req.user.username });
});

app.use((req, res) => res.status(404).render('notfound'));

function setSession(res, user) {
  res.cookie(auth.COOKIE_NAME, auth.sign(user.id), {
    httpOnly: true,
    sameSite: 'lax',
  });
}

// Listen on the unspecified address for dual-stack (IPv4 + IPv6) so loopback
// aliases like 127.0.0.2 and [::1] both reach the app.
app.listen(PORT, () => {
  console.log(`SiteCheck online at :${PORT}`);
});
