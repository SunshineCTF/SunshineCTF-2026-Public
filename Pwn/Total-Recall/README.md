# total_recall

Deploy using `pwnmake`

## Summary

Tiny static non-PIE binary with no libc, no `pop rax`. phase1 leaks 8 bytes
of the stack pointer, phase2 provides a 0x400-byte read that overflows the
saved return address. Code addresses are fixed (no PIE); stack address comes
from the leak. Chain three SROP frames for open/read/write.

## Inspiration

Minimalist SROP challenge.
