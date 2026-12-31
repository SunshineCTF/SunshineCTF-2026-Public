# print_print_revolution

Deploy using `pwnmake`

## Summary

Format-string exploitation against a custom templating engine with non-standard
directives (a `%N$w` arbitrary write), so off-the-shelf fmtstr tooling doesn't
apply. Leak libc, then overwrite `strcspn@GOT` with `system`.
