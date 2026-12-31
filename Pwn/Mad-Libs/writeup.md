# mad_libs — writeup

1. `printf(buf)` format string with PIE + partial RELRO.
2. Leak PIE base and libc return address via `%p` at stack offsets 47 and 43.
3. Compute `system` from libc base, `printf@GOT` from PIE base.
4. Use `%hhn` writes to overwrite `printf@GOT` → `system`.
5. Next iteration: `printf(buf)` is now `system(buf)` → send `/bin/sh`.
