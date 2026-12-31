# SiteCheck — Writeup

**Category:** Web
**Flag:** `sun{fr4gm3nt3d_r3fl3ct10ns_1n_th3_futur3}`

## TL;DR
1. **SSRF** past a naive hostname denylist using an alternate loopback address (`127.0.0.2`
   or `[::1]`) to make the inspection drone scan the app itself.
2. Discover from the returned screenshot that **the drone is authenticated as `admin`**.
3. The flag sits on the admin personnel file **below the screenshot fold**; use a
   **URL fragment** (`#clearance`) to scroll it into the viewport so the snapshot captures it.

Final payload:
```
http://127.0.0.2:3000/profile#clearance
```

---

## Recon
SiteCheck lets a logged-in user submit a URL. A headless-browser "inspection drone" visits
it and returns three things: load time, number of files fetched, and a **viewport
screenshot**. Notably, the raw HTML of the target is *never* returned — only the rendered
image and a few numbers. Anything we want to read, we have to *see*.

## Stage 1 — SSRF past the filter
Pointing the drone at the app itself is the obvious move, but the filter rejects:
```
http://localhost:3000/     -> blocked
http://127.0.0.1:3000/     -> blocked
http://0.0.0.0:3000/       -> blocked
```
The filter is a **literal string denylist** of `localhost`, `127.0.0.1`, `0.0.0.0`. It never
canonicalizes the host, so any other loopback representation slips through — *as long as the
URL parser doesn't rewrite it back onto the list.*

Note that decimal / short / hex forms do **not** work here: the WHATWG URL parser rewrites
`http://2130706433/`, `http://127.1/`, and `http://0x7f000001/` all to `127.0.0.1`, which is
on the denylist. What *does* work is any other address in `127.0.0.0/8`, or IPv6 loopback:
```
http://127.0.0.2:3000/     -> allowed, reaches the app
http://[::1]:3000/         -> allowed, reaches the app
```
(The app binds all interfaces, so every `127.x` address and `::1` land on it.)

## Stage 2 — Discover the drone is admin
Scan `http://127.0.0.2:3000/dashboard` (or `/`). The screenshot shows a banner:
> ◉ Logged in as: **admin** — CLEARANCE: **OMEGA**

The drone carries an admin session. (Design note: the drone only presents its admin cookie
to genuine loopback IP literals, so aiming it at your own external server does **not** leak
the cookie — a DNS name that resolves to loopback reaches the app but renders logged-out.)

## Stage 3 — The flag is below the fold; use a URL fragment
Scan `http://127.0.0.2:3000/profile`. The snapshot shows the admin **personnel file**:
identity card, OMEGA clearance badge, and a **FILE INDEX** listing the page's sections:
```
FILE INDEX   overview   service-record   clearance
```
The flag lives in the `clearance` section, but that section is far below the 1280×800 capture
viewport, so the default snapshot doesn't include it. Because the checker captures the
**viewport only** (not the full page), we need the browser to scroll there *before* the
screenshot is taken.

A **URL fragment** does exactly that: navigating to a URL ending in `#clearance` makes the
browser jump to the element with `id="clearance"` on load. Submit:
```
http://127.0.0.2:3000/profile#clearance
```
The drone loads the page, the browser scrolls the classified section into view, and the
snapshot now contains the flag.

## Automated solve
See `solve.py`:
```
python3 solve.py http://CHALLENGE_HOST:3000
```
It registers an account, submits the fragment payload, downloads the snapshot to
`solve_flag.png`, and (if `pytesseract` is installed) OCRs the flag.

## Root causes
- **SSRF filter by string denylist** instead of resolving the host and blocking the loopback
  / private ranges as a whole (`127.0.0.0/8`, `::1`, RFC1918, link-local).
- **Confused-deputy screenshot service** running with a privileged (admin) session that is
  reachable via the same SSRF.
- **Sensitive data rendered in a page the privileged bot can screenshot**, retrievable via a
  client-controlled `#fragment` that steers the capture.
