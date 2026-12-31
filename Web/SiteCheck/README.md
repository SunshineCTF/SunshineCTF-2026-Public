# SiteCheck (SunshineCTF 2026 — Web)

Retro-future ("Jetsons", ~2062) web challenge. Players get a dashboard that runs a headless
"site check" on a submitted URL — load time, file count, and a **viewport screenshot**.

- **Flag:** `sun{fr4gm3nt3d_r3fl3ct10ns_1n_th3_futur3}` (standard `sun{...}` format; see `flag.txt`)
- **Category / difficulty:** Web / medium
- **Player-facing text:** `description.md`
- **Intended solution:** `writeup.md`
- **Autosolver:** `solve.py`

## Vulnerability chain
1. **SSRF** — the URL filter is a literal-string denylist (`localhost`, `127.0.0.1`,
   `0.0.0.0`). Alternate loopback addresses (`127.0.0.2`, `[::1]`) bypass it and point the
   inspection drone at the app itself.
2. **Confused deputy** — the drone (Playwright/Chromium) runs authenticated as `admin`, so
   scanning the app renders admin-only pages. The admin cookie is attached **only** for
   genuine loopback IP literals, preventing cookie exfiltration to an attacker-controlled host.
3. **URL-fragment screenshot exfil** — the flag is on the admin profile below the capture
   viewport; a `#clearance` fragment scrolls it into view so the snapshot captures it.

Final payload: `http://127.0.0.2:3000/profile#clearance`

## Build & run
```bash
export FLAG="$(cat flag.txt)"      # inject the real flag
docker compose up --build          # serves on :3000
```
Without `FLAG`, a placeholder is used (local dev). Set `APP_PUBLIC_HOST` to the public
hostname players reach the challenge on so it is also excluded from scanning (optional).

The app + Playwright worker run in a **single container** (single Node process) so that
loopback SSRF from the drone reaches the app. Base image is the official
`mcr.microsoft.com/playwright:v1.48.0-jammy` (Node + Chromium + deps), version-matched to the
`playwright` package pinned in `src/package.json`.

## Source layout (`src/`)
| File | Role |
|------|------|
| `server.js`  | Express app: auth (signed httpOnly cookie), dashboard, `/scan`, `/profile`, screenshot serving |
| `ssrf.js`    | The intentionally-flawed URL filter **and** the strict loopback check used for cookie attachment |
| `checker.js` | Playwright drone: fixed 1280×800 **viewport-only** screenshot, resource/time stats, admin cookie |
| `store.js`   | In-memory users/results; seeds the `admin` drone account and injects the flag into its profile |
| `auth.js`    | HMAC-signed session tokens (per-boot secret; admin token cannot be forged) |
| `views/`     | EJS templates; `profile.ejs` places the flag in `#clearance` far below the fold |
| `public/`    | Retro-future stylesheet |

## Maintenance notes
- State is **in-memory** and ephemeral by design; a redeploy resets all player accounts.
- The screenshot is deliberately **viewport-only** and in-page anchor jumps are **instant**
  (no smooth scrolling) so the `#fragment` capture is deterministic. Do not re-enable
  `scroll-behavior: smooth` or switch to `fullPage: true` — either breaks the intended puzzle.
- The flag section (`#clearance`) has a large trailing spacer beneath it so the browser can
  scroll it fully into the viewport. Keep that spacer if editing `profile.ejs`.
- The admin cookie is attached only when the target host is a **loopback IP literal**
  (`ssrf.isLoopbackHost`). Do not loosen this to hostnames — it would let players exfiltrate
  the admin session to an external server (unintended solve).

## Testing
```bash
cd src && npm install && npx playwright install chromium
FLAG="$(cat ../flag.txt)" node server.js       # then, in another shell:
python3 ../solve.py http://127.0.0.1:3000      # writes solve_flag.png containing the flag
```
