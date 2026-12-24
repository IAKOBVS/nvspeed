# nvspeed formal-verification notes

Date: 2026-12-22
Verdict: **MODEL-ONLY** (see `projects/LEAN-VERIFICATION-FEASIBILITY.md` §2)
Tool: **TLA+ / TLC** (TLA+ 2.19, `/usr/bin/tlc`, `/usr/share/java/tla2tools.jar`)
and **CBMC 6.11.0** (`cbmc`) for the two pure helpers (see "CBMC harnesses")

A full functional-correctness proof of the C code is not feasible: the daemon
is NVML I/O, sysfs files, mmap'd atomics, signals and a POSIX control loop, and
no C-semantics frontend exists. What is feasible is a bounded model of the pure
state machine plus invariant checks, which is what `tla/` contains. This is a
model, not a proof about the compiled C.

## Candidates for modelling

| Candidate | Location | Model status |
|---|---|---|
| `nv_step` ramp (`STEPDOWN_MAX`, immediate increase) | `nvspeed.c:568-579` (spec anchor `nvspeed.c:566`) | Modelled (`Low`/`Ramp` in `tla/NvRampLock.tla`); CBMC-proved (`cbmc/nv_step_harness.c`) |
| Curve index and temperature clamp | `nvspeed.c:818-820` | Modelled as `target \in 0..TempMax` |
| Hardware fan-range clamp | `nvspeed.c:824-827` | Modelled as `Clamp` |
| `c_utoa_lt3_p` fixed-width formatting | `nvspeed.c:603-624` (spec anchor `nvspeed.c:601`) | Fuzzed (see `test/fuzz/`); CBMC-proved (`cbmc/c_utoa_lt3_p_harness.c`) |
| `find_curve` curve-file parsing | `nvspeed-print.c:145-175` | Fuzzed, not modelled (see `test/fuzz/`) |
| Single-instance lock (`flock`, unlink) | `nvspeed.c:283-296`, `:939-1004` | Modelled (`held`/`pathInode`, `BuggyUnlink`) |

## TLA+ model

`tla/NvRampLock.tla` models two instances that each (a) read a curve target and
apply `nv_step` plus the hardware clamp atomically, and (b) acquire/release the
lock. `BuggyUnlink` enables the old cleanup behaviour (unlink a held lock file),
after which a second instance can lock a fresh inode.

Checked invariants: `TypeOK`, `RampInRange`, `NeverBelowTargetOrMax`,
`MutualExclusion`, under the `StateConstraint` that keeps the state space small.
Constants: `Instances = {"A", "B"}`, `TempMax = 6`, `StepMax = 2`,
`SpeedMin = 1`, `SpeedMax = 5`.

Results:

- `NvRampLock.cfg` (fixed lock, `BuggyUnlink = FALSE`): no error,
  432 distinct states, depth 6, under a second.
- `NvRampLockBuggy.cfg` (`BuggyUnlink = TRUE`): `MutualExclusion` violated at
  depth 4 - A acquires inode 1, A unlinks it, B acquires inode 2, both hold a
  lock. This is the NEW-01 race.

## How to run

```sh
cd proofs/tla
tlc -metadir /tmp/tlc-nv -config NvRampLock.cfg NvRampLock.tla
# expected: "Model checking completed. No error has been found."

tlc -metadir /tmp/tlc-nv-buggy -config NvRampLockBuggy.cfg NvRampLock.tla
# expected (exit status 12): "Error: Invariant MutualExclusion is violated."
```

`-metadir` keeps TLC's `states/` scratch data out of the repository. The model
is not referenced by `build.py` or any Ninja target.

## CBMC harnesses

Two bounded proofs over the real C, ranked in
`agentic/runs/2026-12-22-1028/repro-fixes/proofs/CBMC-PLAN.md` (#4
`c_utoa_lt3_p`, honorable mention `nv_step`). They reuse the unit-test fixture
include pattern (`test/include/nvspeed_fixture.h`: `config.h`, fake NVML,
`nvspeed.c` with `main()` renamed) with `-DENABLE_ASSERTS`, so the helpers'
own `NVSPEED_ASSERT` contracts are checked too. Both target functions are
loop-free, so the unwind bound does not affect their soundness; there is no
I/O and no pointer input beyond the formatter's buffer.

### `nv_step` - `cbmc/nv_step_harness.c`

Properties, each with fresh nondeterministic inputs (all SUCCESS):

- full unsigned range, no assumption: `low <= last`, `next >= speed`,
  `next >= low`, `next == speed || next == low`,
  `next <= max(speed, last)`, and `nv_step(next, next) == next`
  (fixed point);
- 0..255 inputs (a fan-speed byte): `next <= 255`;
- 0..100 inputs (the documented `@pre`): the postconditions plus
  `next <= 100`;
- monotonicity: `speed1 <= speed2 && last1 <= last2` implies
  `nv_step(speed1, last1) <= nv_step(speed2, last2)`.

The harness's own 9 assertions and the 4 internal `NVSPEED_ASSERT`s of
`nv_step` (`nvspeed.c:574-577`) all hold.

```sh
cbmc -I. -Ilib/binaryfs -Itest/include -DENABLE_ASSERTS --function main --unwind 4 \
     --bounds-check --pointer-check proofs/cbmc/nv_step_harness.c
# ** 0 of 983 failed (1 iterations)
# VERIFICATION SUCCESSFUL
```

### `c_utoa_lt3_p` - `cbmc/c_utoa_lt3_p_harness.c`

`num` is nondeterministic with `num <= 999`; the buffer is 4 bytes with a
sentinel in `buf[3]`. Properties (all SUCCESS):

- the return pointer is `buf+1`, `buf+2` or `buf+3` and matches the decimal
  digit count of `num`;
- `buf[3]` keeps its sentinel: no write past the 3 documented bytes;
- the written bytes are the exact decimal digits of `num` in the 1-, 2- and
  3-digit cases, and digits only;
- `--bounds-check --pointer-check` on every write.

The harness's own 15 assertions and the 5 internal `NVSPEED_ASSERT`s of
`c_utoa_lt3_p` (`nvspeed.c:606-621`) all hold.

```sh
cbmc -I. -Itest/include -DENABLE_ASSERTS --function main --unwind 4 \
     --bounds-check --pointer-check proofs/cbmc/c_utoa_lt3_p_harness.c
# ** 0 of 607 failed (1 iterations)
# VERIFICATION SUCCESSFUL
```

The property totals include the fixture and daemon functions CBMC keeps in
the translation unit (e.g. `nv_init`, `nv_mainloop`); every one of them is
SUCCESS as well.

## Limits

- Unsigned C arithmetic is modelled as `Nat` over a small bounded range; no
  overflow behaviour is modelled.
- NVML, signals, filesystem errors and the binaryfs IPC are outside the model.
- The ramp model checks state invariants, not termination or optimality.
- The CBMC harnesses are bounded too: they cover the documented input domains
  of the two pure helpers (unconstrained `unsigned int` for `nv_step`,
  `num <= 999` for the formatter) but say nothing about the daemon's NVML,
  sysfs, signal or IPC paths, which remain model-only (TLA+) or fuzz/tested.
