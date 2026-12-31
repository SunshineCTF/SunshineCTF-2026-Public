# code_breaker — writeup

0. Reverse the stripped binary: extract the 256-byte SBOX, key derivation, auth token computation, and stream cipher. Build a working client that completes the handshake and sends encrypted commands.
1. `STATUS` → returns raw `vault_cfg` struct. First 8 bytes = `&default_hook` → PIE base leak.
2. `STORE slot 0` (0x80) → `COPY slot 0 → slot 2` (refcnt=2) → `DELETE slot 0` (free, refcnt=1, pointer kept) → `LOAD slot 0` → UAF read of tcache fd → heap safe-linking key.
3. `STORE slot 3` (reuses freed chunk) → `STORE slot 4` → `DELETE slot 4` → `DELETE slot 3` → tcache chain rebuilt. Slot 0 still has the dangling pointer.
4. `UPDATE slot 0` with `p64(key ^ &vault_cfg.fn)` → tcache fd poisoned to target `vault_cfg.fn` in BSS.
5. `STORE slot 5` (pops normal chunk) → `STORE slot 6` with `p64(system@plt)` (lands on `vault_cfg.fn`, overwrites it).
6. `ECHO "/bin/sh"` → `vault_cfg.fn("/bin/sh")` → `system("/bin/sh")` → shell.
