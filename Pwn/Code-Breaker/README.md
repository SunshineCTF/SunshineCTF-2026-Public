# code_breaker

Deploy using `pwnmake`

## Summary

Encrypted key-value store with a 4-layer custom protocol (framing, key
exchange, auth, stream cipher). The heap bug is a refcount UAF in DELETE
when a slot was COPY'd — but reaching it requires fully reversing and
reimplementing the protocol stack from a stripped binary. Tcache poison
to overwrite a BSS function pointer with `system@plt`, triggered via ECHO.

glibc 2.39. Safe-linking is load-bearing.

## Inspiration

Protocol-gated heap exploitation.
