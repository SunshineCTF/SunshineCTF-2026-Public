# CookieCorp &mdash; SunshineCTF 2026 (Web)

Retro-futuristic custom-cookie dashboard. The intended vulnerability is a **cookie-jar overflow**
that evicts an `HttpOnly` authorization cookie from the admin bot's browser and overwrites it with an
attacker-chosen value, forcing the top-tier "golden seal" (which carries the flag) onto the player's
own recipe.

- **Category:** Web
- **Difficulty:** Hard
- **Flag:** `sun{c00kie_jar_0verfl0w_ev1cts_the_chief}` (in `flag.txt`; format `sun{...}`)
- **Theme:** Retro Future / Space Age (Jetsons / Googie)

---

## How it works (spoilers)

Every recipe *ingredient* is dispensed into the browser's cookie tray as a `name=value` cookie by the
review console (`src/public/js/mixer.js`). So the recipe builder is literally a cookie-setting
primitive, and it runs inside the inspector bot's browser when a batch is reviewed.

Two cookies are set by the server at login (`src/server.js:setAuthCookies`):

| Cookie    | Attributes                              | Role                                   |
|-----------|-----------------------------------------|----------------------------------------|
| `session` | `HttpOnly; Path=/; Priority=High`       | identity; **survives** a Medium flood  |
| `role`    | `HttpOnly; Path=/` (default **Medium**) | authorization tier; **evictable**      |

`POST /api/seal`:
- **Gate:** the *session* must belong to the inspector account (identity role `reviewer`). A baker's
  session is rejected `403`, so a player can never seal their own recipe directly.
- **Tier:** the seal level is taken from the *`role` cookie* (client-controllable in the bot's browser).
  `chief` &rarr; golden seal &rarr; the flag is baked into the recipe. Nothing is ever legitimately `chief`.

Chromium caps a domain at **180 cookies** and, when exceeded, purges ~30 via priority-aware LRU
(non-secure-low &rarr; secure-low &rarr; **non-secure-medium** &rarr; ...; High is protected). A recipe
that floods ~220 junk ingredients overflows the jar and evicts the Medium `role` cookie while the
High-priority `session` survives. A final ingredient `role=chief` (placed **last**, after eviction)
then sticks &mdash; the browser refuses to overwrite a *live* `HttpOnly` cookie, so ordering matters.
The console's automatic seal call then runs as the Chief.

See `writeup.md` for the full solution.

---

## Build & run

Single container (Express app **and** the Puppeteer inspector bot run in one process/image).

```bash
docker compose up --build
# app on http://localhost:3000
```

The inspector account gets a random unguessable password at boot (leave `ADMIN_USER`/`ADMIN_PASS`
unset) so players cannot log in as the inspector.

### Local dev (no Docker)

```bash
cd src
npm install            # downloads Puppeteer's Chromium
PORT=3000 node server.js
```

---

## Verify / autosolver

`solve/solve.py` is a full end-to-end autosolver (also a good health check):

```bash
python3 solve/solve.py http://localhost:3000
# [+] FLAG: sun{...}
```

Optional second arg is the flood size (default `220`).

Negative checks that should all fail to produce a flag (proving the intended path): no flood; the
`role=chief` ingredient placed first; a below-threshold flood (~150); and a baker calling `/api/seal`
directly (`403`).

---

## Configuration

| Env var        | Default                    | Notes                                             |
|----------------|----------------------------|---------------------------------------------------|
| `PORT`         | `3000`                     | listen port                                       |
| `FLAG`         | contents of `flag.txt`     | overrides the flag file                           |
| `ADMIN_USER`   | `inspector`                | inspector account username                        |
| `ADMIN_PASS`   | random per boot            | **leave unset in prod**                           |
| `BOT_BASE_URL` | `http://127.0.0.1:3000`    | how the bot reaches the app (in-container)        |

Tuning knobs live in `src/store.js` (`LIMITS`): `MAX_INGREDIENTS` (300), name/value length caps,
per-user recipe cap, review-queue cap, and submit cooldown.

---

## Maintenance notes

- **State is in-memory** (`src/store.js`) &mdash; restarting the container resets all users/recipes.
  This is intentional and fine for a shared multiplayer instance.
- **Multiplayer isolation:** each review runs in a fresh incognito browser context (`src/bot.js`), so
  one player's cookie flood never affects another's review. Reviews are processed serially off a
  bounded queue.
- **Reliability:** the exploit depends on Chromium's 180/domain cookie cap and priority eviction. The
  Dockerfile pins Chromium via Puppeteer's bundled download; if you bump the `puppeteer` version,
  re-run `solve/solve.py` a few times to confirm the flood threshold still evicts `role`.
- If Chromium fails to launch in your environment, confirm the system libs in the `Dockerfile` are
  present and that `--no-sandbox` is in the launch args (`src/bot.js`).

## Files

```
Dockerfile                 single-container image (Node + Chromium)
docker-compose.yml         wraps the one service
flag.txt                   sun{...}
description.md             player-facing description
writeup.md                 intended solution
solve/solve.py             autosolver / health check
src/server.js              Express app, routes, cookie logic
src/bot.js                 Puppeteer inspector (fresh context per review)
src/store.js               in-memory state + limits
src/public/js/mixer.js     ingredient->cookie loader (the flood vector)
src/public/css/retro.css   space-age theme
src/views/*.ejs            pages
```
