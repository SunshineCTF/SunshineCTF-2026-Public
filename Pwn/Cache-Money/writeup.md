# cache_money — writeup

0. Open several `0xf0`/`0x100` wallets up front so the frees don't recycle each other.
1. `transfer` frees a wallet's ledger then hands the dangling pointer to another wallet — a use-after-free read+write primitive.
2. UAF-read a chunk freed into an *empty* tcache bin to recover the safe-linking page key (`chunk >> 12`), defeating `PROTECT_PTR`.
3. Fill `tcache[0x110]`, then `transfer` one more chunk into the unsorted bin and UAF-read it → libc base.
4. UAF-write to poison a tcache fd (safe-link encoded) so the next allocation returns the BSS `wallets[]` array; forge a fake wallet whose `ledger = free@GOT`.
5. Deposit `system` over `free@GOT`.
6. Open a wallet whose ledger data is `"/bin/sh"` and close it → `free(ledger)` is now `system("/bin/sh")`.
7. `cat flag.txt`.
