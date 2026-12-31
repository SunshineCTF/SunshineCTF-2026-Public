# Build

Build using pwnmake.

## Exploit tech
Leak the canary + saved rbp + PIE base in one `READOUT`, then
ROP into `system("/bin/sh")`. ~50 lines.