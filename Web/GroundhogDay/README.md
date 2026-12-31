# GroundhogDay — deployment guide

Retro-futurist weather console (Googie / Populuxe, 1962). The challenge is a
reflected SSRF that pivots through `gopher://` into a loopback-only PDF service
running an outdated wkhtmltopdf, giving LFI on `/flag.txt`.

Full exploit chain: [`writeup.md`](writeup.md). Autosolver: [`solve.py`](solve.py).

> [!IMPORTANT]
> This needs to be a per-instance challenge. Players get file-read inside the
> container, and the renderer will happily fetch outbound URLs.

## Build and run

Requires Docker and Docker Compose.

```bash
docker compose up -d --build
```

The console is then at `http://<host-ip>/` (host port 80 → container 5000).

Verify the whole chain:

```bash
python3 solve.py http://localhost
```

## Stopping

```bash
docker compose down
```

## Layout

| Process | Bind | Published | Role |
|---|---|---|---|
| `web/app.py` | `0.0.0.0:5000` | yes, host `:80` | public forecast console |
| `web/internal.py` | `127.0.0.1:8000` | **no** | station feed + PDF rendering |

Both run in the one container under the unprivileged user `jorgin`, started by
`web/entrypoint.sh`. The flag is baked into the image at `/flag.txt` (mode 0644),
outside `/app` so Flask never serves it statically.

## Maintenance notes

- **`platform: linux/amd64` must stay.** The wkhtmltopdf binary is copied from
  `icalialabs/wkhtmltopdf:alpine` and is x86_64 only. On arm64 hosts it runs under
  emulation, which is slow to start but works.
- **Keep libcurl compatible with the gopher POST pivot.** libcurl 8.22.0 rejects
  encoded CR/LF in gopher selectors; the SSRF still reaches the archive but
  `solve.py` fails at `/report` with no data. The Dockerfile uses Alpine 3.22
  (currently libcurl 8.14.1) and checks the libcurl version at build time.
  After changing the base image or dependencies, rebuild and run `solve.py`
  against the container to check the complete exploit chain.
- **Do not upgrade the PDF engine.** wkhtmltopdf 0.12.5 allows local file access by
  default; 0.12.6+ disables it and the challenge stops being solvable. The Dockerfile
  pins the 2018 binary on purpose and runs `wkhtmltopdf --version` at build time so a
  broken copy fails the build instead of failing at runtime.
- **`COPY --from=` only copies the file you name.** That binary needs
  `libssl.so.1.0.0` / `libcrypto.so.1.0.0`, which Alpine 3.22 no longer ships, so
  those two libraries are copied from the same image. Without them the binary exits
  127. `libssl1.0` and `ttf-ubuntu-font-family` do not exist in Alpine 3.22 repos —
  do not add them back, they fail the whole `apk add`.
- **The build context is the repo root**, not `web/`, so `flag.txt` can be copied in.
- **Do not publish port 8000.** The internal service binds loopback and is unpublished;
  either protection alone would do, and both are intentional.
- To rotate the flag, edit `flag.txt` and rebuild.

Logs:

```bash
docker compose logs -f web
```

## Files

| Path | Purpose |
|---|---|
| `flag.txt` | the flag, copied to `/flag.txt` at build time |
| `description.md` | player-facing description |
| `writeup.md` | intended solution |
| `solve.py` | autosolver, exercises the full chain |
| `web/app.py` | public console, holds the SSRF sink |
| `web/internal.py` | loopback archive service, holds the PDF renderer |
| `web/feed.py` | randomised observation generator |
| `web/entrypoint.sh` | starts both processes |
| `web/templates/index.html` | console markup |
| `web/static/styles.css` | Googie / Populuxe styling |
