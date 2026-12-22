# nvspeed fuzz harness

`fuzz_pure.c` is one libFuzzer harness for the pure parsing/formatting/ramp
surface:

- `find_curve()` curve-file parsing (`nvspeed-print.c:145-175`),
- `c_utoa_lt3_p()` fixed-width number formatting (`nvspeed.c:603-624`),
- `nv_step()` ramp-down (`nvspeed.c:568-579`).

It reuses the unit-test include pattern: `nvspeed_fixture.h` (fake NVML,
`NVSPEED_PATH` under the test tmpdir) with `NVSPEED_TEST_TEXT_IPC` so the text
backend's formatter is compiled, then `nvspeed-print.c` with its `main()`
renamed. Input layout: bytes 0-3 and 4-7 are two little-endian `uint32_t`
(fan target and last speed, and `target % 1000` for the formatter); bytes 8+
are written verbatim to the curve file.

The harness aborts if `nv_step` violates its documented postconditions, if the
formatter disagrees with `snprintf("%u")`, or if `find_curve` returns anything
other than the three static tables.

Not part of the default build: `build.py` only discovers tests under
`test/unit` and `test/integration`, and no Ninja target references this
directory.

## Seeds

`corpus/` holds seeds copied from the unit tests: the `nv_step` cases from
`nv_step_all_paths.c`, the digit boundaries from `c_utoa_lt3_p_boundaries.c`
(0, 9, 10, 99, 100, 999), and the curve-file texts from
`find_curve_selections.c` / `find_curve_crlf.c` (including empty, no newline,
CRLF, trailing space, extra line and a 300-byte truncated name).

## Run

```sh
# fuzz for 60 s with ASan+UBSan (writes new units to .fuzz/corpus)
test/fuzz/run.sh 60

# gcov line/branch coverage: seed corpus only vs after a 60 s campaign
test/fuzz/coverage.sh 60
```

Both scripts build into `$OUT` (default `.fuzz/`, gitignored) with `clang` and
the repo's test include paths. `run.sh` needs `clang` with libFuzzer support;
`coverage.sh` additionally needs `gcovr` and uses `llvm-cov gcov` (clang's
gcov notes are newer than GCC's `gcov` accepts).

## Coverage (2026-12-22, clang 23, 30 s campaign)

Whole translation unit (`nvspeed.c` + `nvspeed-print.c` + `fuzz_pure.c`),
gcovr: lines 10.2% (44/431), branches 8.7% (28/322) - identical before and
after; the harness never calls the daemon's I/O paths.

Per target function, from `llvm-cov gcov -b -c`:

| Target | Lines before -> after | Branches before -> after |
|---|---|---|
| `nv_step` (`nvspeed.c:568-579`) | 9/9 -> 9/9 | 10/14 -> 10/14 |
| `c_utoa_lt3_p` (`nvspeed.c:603-624`) | 18/18 -> 18/18 | 9/14 -> 9/14 |
| `find_curve` (`nvspeed-print.c:145-175`) | 17/23 -> 17/23 | 9/12 -> 9/12 |

The seed corpus already saturates every reachable arm; the 30 s campaign
(about 6.3M executions) adds no branch coverage but does exercise the three
functions ~12.6M / ~6.3M / ~3.3M times without a crash or assertion failure.
Remaining arms, classified:

- `nvspeed.c:574-577`, `:606-607`, `:609`, `:615`, `:621` - the failure arms of
  `NVSPEED_ASSERT`. **Unreachable** while the functions honour their contracts
  (`nv_step` postconditions, `num <= 999`, non-NULL buffer); they exist to catch
  a bug.
- `nvspeed-print.c:149-153`, `:156-160`, `:161-165` - `open`/`read`/`close`
  error exits. **Harness-limited**: no syscall fault injection in the fuzz
  target; covered by `test/unit/nvspeed-print/nvspeed-print/find_curve_error_paths.c`
  (`test_read_fail`, `test_close_fail`).
- The curve index and hardware clamp (`nvspeed.c:818-820`, `:824-827`) live inside
  `nv_mainloop` and are not fuzzed here; they are covered by the
  `nv_mainloop` unit tests and modelled in `proofs/tla/NvRampLock.tla`.
