# safe_house

Deploy using `pwnmake`

## Summary

Two-process sandbox escape. A sandboxed front-end ROPs to relay IPC to a
privileged broker; the broker's `LOAD` handler bounds-checks a *signed* handle
only against the upper limit, so a negative handle indexes before the public
range into a pre-opened secret slot holding the flag.
