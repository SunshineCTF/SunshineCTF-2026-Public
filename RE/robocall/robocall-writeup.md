# robocall CTF challenge write-up

Write-up author & challenge creator: Kyle Cahalan ([ThatOneKMC](https://github.com/ThatCodingKMC/) on github)


### Introduction

This challenge is a reverse engineering challenge requiring the solver exercise their knowledge of function stack frames and how to prevent an integer parse (a `scanf("%d")`-style read) from writing to a variable by giving it invalid input. Solving the challenge requires disassembling the binary and finding where stack memory can be retrieved to obtain the flag hidden in the stack. To obtain the flag the user must run functions in a particular order to position a non-overwritten int variable over a part of the flag and have the variable printed. This must be done several times since the amount of bytes retrieved after each run is less than the flag length.

## Solving

### Step 1:
Reverse engineer the source code. Start by creating a diagram to track which functions call which each other. While doing this you hopefully discover that the flag is being placed onto the stack and what location it is placed at. Look for ways to pull data front the stack.

### Step 2:
Find the numeric input parse that can be aborted (by sending non-numeric input) to prevent a value being written to the location of a variable that is later printed to stdout. Note the binary doesn't call `scanf`, it uses a small hand-rolled parser (`raw_parse_int()`) that behaves the same way: it only writes the variable when the input is a valid number. Start thinking about how you can get the variable's stack frame above a piece of the flag.

### Step 3:
The abortable parse is the pair of "are you sure?" prompts inside `cancel_plan()`, each read by
`raw_parse_int()`. If you answer them with non-numeric input the parse fails, `choice` is never
written, and the second prompt prints whatever was already sitting in `choice`'s stack slot:
`You've entered "<leftover>"`. That leftover is a piece of the flag if you line the two
up.

Reaching `cancel_plan()` from the deepest menu you're in takes a fixed tail (Call `1` → all
other inquiries `6` → cancel plan `2`, then the account-lookup roleplay), so that part of the
depth is constant. What you *control* is how much stack you burn **before** taking that tail.

Several menu paths are loops: they nest a call and eventually `return start_position()`, so each
round-trip permanently adds its frames to the stack and drops you back at the main menu, ready to
do another. Measuring them, each adds a fixed amount:

| loop | how to trigger (from the main menu) | stack added |
|------|--------------------------------------|-------------|
| scream | `3`, then a frustration level | **288** |
| report a service outage | `1` (call), `2` (report outage), then an address | **1024** |
| technical support → outage | `1` (call), `4` (tech support), `1`, then an address | **1392** |

Because they all return to `start_position`, they **compose additively** and in any order: build
up `288·s + 1024·o + 1392·t` bytes, then take the tail to `cancel_plan` and abort both prompts.

`place_flag()` doesn't store the flag contiguously, it scatters it as thirteen 4-byte chunks,
each parked at one of the *reachable* stack depths (the values you can actually hit by combining
those loops). So leaking chunk `k` means solving a little subset-sum: which counts of scream /
outage / tech add up to chunk `k`'s depth? Crucially, **screaming alone can't reach 9 of the 13
chunks** (their depths aren't multiples of 288), you have to loop through the phone menu
(outage/technical) to line those up. Scream is one tool among several.

Convert each leaked decimal back to 4 little-endian bytes and you have that chunk.

### Step 4:
Each connection only leaks 4 bytes, so automate it. Compute the reachable depths (subset-sums of
`{288, 1024, 1392}`), take the 13 smallest that hold a chunk, and for each one solve for the loop
counts. Then per chunk: open a connection, drive the menu to build that exact depth, take the tail
to `cancel_plan`, abort both prompts, read `You've entered "<n>"`, and decode `struct.pack("<i", n)`.
Concatenate the chunks and you have the whole flag. A reference solver is in
[`robocall-solver.pwntools.py`](robocall-solver.pwntools.py), it does exactly this subset-sum and
works locally via `process()` or against the live service via `remote(host, port)`.

Running it yields (note the different loop mixes per chunk):

```
[chunk  0] depth 1024  (outage x1)          -> b'sun{'
[chunk  1] depth 1152  (scream x4)          -> b'you_'
[chunk  3] depth 1392  (tech x1)            -> b'_be_'
[chunk  6] depth 1680  (scream x1, tech x1) -> b't_of'
 ...
sun{you_must_be_some_sort_of_nimble_space_navigator}
```

---

### Design note (for challenge authors, not solvers)
Three things make the "read leftover stack" trick actually work here:

* **The menu loops are the coins.** Their frame sizes (288 / 1024 / 1392) have gcd 16, so their
  combinations reach a dense set of depths; the flag chunks are placed at the 13 smallest
  reachable ones (see `CHUNK_DEPTH[]` in `main.c`). Recompute that list with the same coin values
  if you change which loops exist.
* **Where chunk 0 lands is calibrated.** `FLAG_CBASE` in `main.c` is `(baseline choice address) -
  (place_flag buffer base)`; it depends on the compiler's stack layout, so if you change the base
  image or compiler, rerun `calibrate.sh` and paste the new value in before shipping. `CHUNK_DEPTH[]`
  itself is compiler-agnostic and doesn't need recalibration.
* **All console I/O uses raw `read()`/`write()` instead of `printf`/`scanf`.** glibc's stdio keeps
  ~1 KB of scratch on the stack per call, which would overwrite the flag bytes before you could
  read them. The raw helpers avoid that, so the scattered flag survives until it's leaked.
