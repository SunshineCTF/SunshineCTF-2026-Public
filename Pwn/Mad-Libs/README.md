# mad_libs

Deploy using `pwnmake`

## Summary

Textbook format-string vulnerability (`printf(buf)`) with PIE + partial RELRO.
Leak stack values via `%p`, overwrite `printf@GOT` with `system` via `%n`,
trigger with `/bin/sh`. 8 iterations, easy-medium difficulty.
