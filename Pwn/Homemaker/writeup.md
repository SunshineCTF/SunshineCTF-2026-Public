
## Reference exploit

`homemaker/exploit.py` is a working solve: corrupt `drum_capacity` via the
parity column, leak the canary + saved rbp + PIE base in one `READOUT`, then
ROP into `system("/bin/sh")`. ~50 lines.

```bash
cd homemaker && python3 exploit.py
```

Host, port and binary path are constants at the top -- edit them. The compiled
challenge is committed next to it as `homemaker/homemaker` (byte-identical to
what the container serves, sha256 `94a000d8cf...`), so the exploit runs without
building anything first.