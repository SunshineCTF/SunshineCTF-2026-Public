# print_print_revolution — writeup

0. Reverse the custom templating engine's directives: `%p` / `%N$p` leak stack words, and `%N$w` performs `*(argN) = arg(N+1)` — an 8-byte arbitrary write. Standard format-string tooling doesn't understand these.
1. Leak libc with `%73$p` (a libc return address sitting on the stack) → libc base → `system`.
2. The template buffer aligns so its first qword is vararg slot 7. Send `"%7$w" + pad + p64(strcspn@GOT) + p64(system)`: `%7$w` writes `*(arg7) = arg8`, i.e. `strcspn@GOT = system`.
3. Send `/bin/sh`: the main loop calls `strcspn(line, "\n")`, which is now `system("/bin/sh")`.
4. `cat flag.txt`.
