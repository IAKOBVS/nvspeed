# NEW-09 - DIE_ERRNO evaluates errno after fprintf

- **Finding**: `DIE_ERRNO(nv_ret, errno)` substitutes the expression `errno`
  directly into `nv_exit()` after the macro's `fprintf()`. Standard I/O may
  change `errno` even when it succeeds, so the diagnostic can report a
  clobbered value instead of the errno of the failed operation.
- **Location**: `macros.h` (`DIE_ERRNO`); call sites in `nvspeed.c`
  (`nv_sig_setup`, `nv_temp_init`, `nv_mainloop`).
- **Expected**: the err argument is captured before anything is printed.
- **Actual**: `nv_exit()` receives whatever `errno` is after `fprintf()`.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
gcc -std=gnu11 -g -O0 -Wall -Wextra -I. \
    test/reproduce/new-09-die-errno-order/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/new-09-die-errno-order
/tmp/opencode/nvspeed-repro-build/new-09-die-errno-order
```

The repro replaces `fprintf` with a stub that clobbers `errno` (as a failing
or allocating stdio call can), sets `errno = EINVAL`, expands the real
`DIE_ERRNO`, and reports what the stubbed `nv_exit()` received.

## Observed output (before the fix)

```text
reported errno: 9, expected: 22 (EINVAL)
```

After the fix:

```text
reported errno: 22, expected: 22 (EINVAL)
```

## Reproducibility

Always. The clobbering stub makes the evaluation order deterministic.
