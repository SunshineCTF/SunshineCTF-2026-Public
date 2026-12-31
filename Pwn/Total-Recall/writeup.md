# total_recall — writeup

1. Receive 8-byte stack leak from phase1's `write(1, &rsp, 8)`.
2. Compute phase2's buffer address: `buf = leaked_rsp - 0x80`.
3. Send 0x18 junk bytes for phase1's short read.
4. In phase2's big read (0x400 bytes), overflow saved RIP with `pivot` address and place three chained SROP frames.
5. Materialise `rax = 0xf` (`rt_sigreturn`) via `pivot`'s `read()` returning exactly 15 bytes.
6. SROP chain: `open("flag.txt", 0)` → `read(3, buf, 0x60)` → `write(1, buf, 0x60)`.
