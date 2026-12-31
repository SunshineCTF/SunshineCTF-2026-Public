# cache_money

Deploy using `pwnmake`

## Summary

glibc 2.39 tcache use-after-free / double-free. Defeat safe-linking and leak
libc through the unsorted bin, poison a tcache fd to hand out the BSS wallet
table, forge a wallet whose ledger is `free@GOT`, and overwrite it with `system`.

## Inspiration

tcache poisoning with the glibc 2.32+ safe-linking bypass.
