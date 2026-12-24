# F10 - Incomplete signal handling: no SIGQUIT, SIGPIPE fatal, `signal()`

- **Finding**: `nv_sig_setup()` installed handlers only for SIGTERM/SIGINT/SIGHUP
  with `signal()`, so SIGQUIT left the single-instance lock behind, SIGPIPE kept
  its default action (a closed IPC reader kills the daemon), and `signal()`
  implicitly enables `SA_RESTART` instead of an explicit `sigaction` mask/flags.
- **Location**: `nvspeed.c:403-408` (pre-fix `nv_sig_setup`).
- **Expected**: TERM/INT/HUP/QUIT set `nv_quit` through `sigaction()`; SIGPIPE is
  ignored so writes fail with `EPIPE` instead of terminating the process.
- **Actual (baseline `HEAD`)**: SIGQUIT and SIGPIPE are at `SIG_DFL` and the
  handlers carry `SA_RESTART`.
  `git show HEAD:nvspeed.c | grep SIGQUIT` returns nothing.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f10-signal-handling/repro.c -o /tmp/opencode/nvspeed-repro-build/f10-signal-handling
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f10-signal-handling
```

## Observed output

Before the fix (working tree with the SIGQUIT WIP hunk only):

```text
F10 signal-handling repro (after nv_sig_setup)
SIGTERM: handler flags=0x14000000 SA_RESTART=1
SIGINT: handler flags=0x14000000 SA_RESTART=1
SIGHUP: handler flags=0x14000000 SA_RESTART=1
SIGQUIT: handler flags=0x14000000 SA_RESTART=1
SIGPIPE: SIG_DFL
child writing to a closed pipe: killed by signal 13
```

After the fix (`sigaction`, empty mask, no `SA_RESTART`, SIGPIPE ignored):

```text
F10 signal-handling repro (after nv_sig_setup)
SIGTERM: handler flags=0x4000000 SA_RESTART=0
SIGINT: handler flags=0x4000000 SA_RESTART=0
SIGHUP: handler flags=0x4000000 SA_RESTART=0
SIGQUIT: handler flags=0x4000000 SA_RESTART=0
SIGPIPE: SIG_IGN
child writing to a closed pipe: exit 0 (EPIPE handled)
```

`0x4000000` is glibc's internal `SA_RESTORER`; it is not `SA_RESTART`.

## Reproducibility

Always. SIGPIPE delivery is deterministic. The SIGQUIT half was already fixed
by the uncommitted WIP hunk in `nv_sig_setup()`, so the current tree only
reproduces the SIGPIPE and `signal()`-semantics parts; the baseline evidence is
the `git show HEAD:nvspeed.c` grep above.
