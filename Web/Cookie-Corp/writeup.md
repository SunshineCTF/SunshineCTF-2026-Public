# CookieCorp &mdash; Writeup

**Flag:** `sun{c00kie_jar_0verfl0w_ev1cts_the_chief}`

**TL;DR:** Deliver a cookie-jar overflow *as a recipe*. The inspector bot loads your ingredients into
its own browser as cookies. Flood past Chromium's 180-cookies-per-domain limit to evict the inspector's
`HttpOnly` `role` cookie, then set `role=chief` as the **last** ingredient. The review console's
automatic seal call now runs with Chief authority and bakes the flag into your recipe.

---

## 1. Recon

Register a Baker Badge and poke around:

- **Fabricator** (`/builder`): build a recipe of `{name, value}` ingredients and submit it for review.
- Submitting queues the recipe for an automated **Quality Inspector** that "loads your recipe into the
  fabrication mixer" and stamps a verdict.
- The batch page (`/recipe/<id>`) shows the resulting seal: *standard* or the **Chief's Golden Seal**,
  which "attaches a reward" (the flag). The site states only the **Chief** can award the golden seal.

Look at what a review actually does. `GET /review/<id>` renders your recipe and runs
`/static/js/mixer.js`, which does, for every ingredient, in order:

```js
document.cookie = ing.name + '=' + ing.value + '; path=/';
```

...and then calls the verdict endpoint:

```js
fetch('/api/seal', { method: 'POST', credentials: 'same-origin', body: JSON.stringify({ recipeId }) });
```

So **an ingredient is just a cookie**, set in the *inspector's* browser, and the inspector then seals
the recipe. Two things stand out:

- `GET /api/whoami` shows your `role` is `baker`, alongside `tiers: ["baker","reviewer","chief"]`.
- The seal level is clearly tied to a `role` &mdash; and you can set cookies via ingredients.

## 2. First (failing) idea: just set `role=chief`

Add a single ingredient `role=chief` and submit. Result: **standard seal, no flag**.

Why? At login the server sets the inspector's cookies as:

- `session` &mdash; `HttpOnly; Priority=High`
- `role=reviewer` &mdash; `HttpOnly` (default **Medium** priority)

Because `role` already exists as an **`HttpOnly`** cookie, JavaScript (`document.cookie`) is **not
allowed to overwrite it**. Your `role=chief` write is silently dropped, and the seal call still sees
`role=reviewer` &rarr; standard seal.

This is the crux of the challenge: *you cannot overwrite an `HttpOnly` cookie from JS directly.*

## 3. The technique: cookie-jar overflow

Chromium enforces a hard **180-cookie-per-domain** limit. When you exceed it, the browser garbage-
collects ~30 cookies using a priority-aware LRU, in this order:

```
non-secure Low -> secure Low -> non-secure Medium -> non-secure High -> secure Medium -> secure High
```

(&ge;50 Medium and &ge;100 High are preserved; least-recently-accessed first within a bucket.)

So if we set **~180+ junk cookies**, the jar overflows and the browser starts evicting Medium-priority
cookies &mdash; including the inspector's `HttpOnly` `role=reviewer` (Medium). The `session` cookie is
`Priority=High`, so it survives; the inspector stays authenticated.

Once `role` has been **evicted**, it no longer exists, so setting `role=chief` from JS is now allowed.

**Ordering is critical:** the junk flood must come *before* the `role=chief` write. If you set
`role=chief` first (while the HttpOnly `role` is still alive) it is blocked; and if the flood later
evicts `role`, you're left with *no* `role` cookie at all &rarr; still not `chief`.

## 4. The payload recipe

Build one recipe whose ingredient list is:

```
c000=x, c001=x, ... c219=x,        # ~220 junk cookies -> overflow the jar, evict HttpOnly role
role=chief                          # written LAST, after role has been evicted -> sticks
```

Submit it. The inspector bot:

1. logs in &rarr; gets `session` (High) + `role=reviewer` (Medium),
2. opens `/review/<id>`; `mixer.js` dispenses the 220 junk cookies (overflow &rarr; `role` evicted),
   then writes `role=chief` (now allowed),
3. calls `POST /api/seal`; the request carries `role=chief`, so the server applies the **golden seal**
   and bakes the flag into the recipe.

Open your batch page and read the flag off the Golden Seal.

## 5. Why you can't shortcut it

- `/api/seal` is gated on the **session identity** being the inspector (`reviewer`). A baker's session
  is `403`, so forging `role=chief` in *your own* browser and calling `/api/seal` yourself fails &mdash;
  the attack must run inside the inspector's browser, which only happens during a review.
- No flood &rarr; HttpOnly `role` can't be overwritten &rarr; standard seal.
- Flood but `role=chief` placed first &rarr; blocked, then evicted &rarr; no `role` &rarr; standard seal.
- Under-threshold flood (e.g. 150) &rarr; jar never overflows &rarr; `role` survives as `reviewer`.

## 6. Automated solve

`solve/solve.py`:

```bash
python3 solve/solve.py http://<host>:<port>
# [+] FLAG: sun{c00kie_jar_0verfl0w_ev1cts_the_chief}
```

It registers a baker, builds `[220 junk, role=chief]`, submits, and scrapes the flag off the batch page.
