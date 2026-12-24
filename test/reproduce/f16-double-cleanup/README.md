# F16 - `nv_cleanup()` is not idempotent (`nvmlShutdown` called twice)

- **Finding**: `nv_cleanup()` never clears `nv_inited`, so calling it twice
  runs `nvmlShutdown()` twice (and repeats the runtime-file cleanup). The
  per-GPU fan-policy restore is skipped on the second call only because `nv`
  is set to `NULL`.
- **Location**: `nvspeed.c:301-323` (`nv_cleanup`), specifically
  `nvspeed.c:308` (`if (nv_inited)`), `nvspeed.c:318` (`nvmlShutdown()`), and
  `nvspeed.c:320-321` (`free(nv); nv = NULL;`); `nv_inited` is set at
  `nvspeed.c:438` and never reset.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f16-double-cleanup/repro.c -o /tmp/opencode/nvspeed-repro-build/f16-double-cleanup
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f16-double-cleanup
```

The fake NVML counts `nvmlShutdown` and `nvmlDeviceSetFanControlPolicy` calls
(`test/include/fake_nvml.h:69-79,122-127,232-245`).

## Observed output

```text
F16 double cleanup repro
after 1st nv_cleanup: nvmlShutdown=1, fan-policy restores=2, nv=NULL
after 2nd nv_cleanup: nvmlShutdown=2, fan-policy restores=2, nv=NULL
```

- **Expected**: The second `nv_cleanup()` is a no-op: `nvmlShutdown` stays
  **1**.
- **Actual**: `nvmlShutdown` goes **1 -> 2** after the second call.

## Root cause

`nv_cleanup()` guards NVML teardown on `nv_inited`, which is only ever set to 1
(`nvspeed.c:438`) and is not cleared after `nvmlShutdown()`
(`nvspeed.c:318`). Freeing and nulling `nv` (`nvspeed.c:320-321`) prevents a
double free and a second policy-restore loop, but the shutdown call and
`nv_mode_cleanup()` run again. In the legacy text backend the open
`global_fd_temp` is also never closed by `nv_cleanup` (only `nv_mainloop`
re-entry closes it, `nvspeed.c:720-724`), so the descriptor leaks until process
exit.

## Reproducibility

Always. Deterministic counter observation; no race or hardware involved.

## Suggested fix direction

Make cleanup one-shot: reset `nv_inited` (and/or track a `cleaned` state)
after the NVML teardown, and close the legacy temperature fd in cleanup. No
code is proposed here.
