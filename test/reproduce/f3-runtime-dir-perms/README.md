# F3 / NEW-04 - Runtime dir is world-writable and the curve is chmod()ed by path

- **Finding**: `nv_mode_setup()` creates `NVSPEED_PATH` with `mkdir(0777)` and
  then `chmod()`s the curve file by path. A local user who can write the
  runtime directory can redirect the root `chmod()` to an arbitrary file
  through a symlink; the directory is also world-writable when the umask
  allows it.
- **Location**: `nvspeed.c` (`nv_mode_setup`, the `mkdir` and curve `chmod`).
- **Expected**: the runtime directory is private to its owner (`0700`) and the
  curve permissions are applied to an already-open, non-symlink descriptor.
- **Actual**: the directory is `0777` with umask 0, and a pre-created curve
  symlink makes `chmod()` change the victim file's mode.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f3-runtime-dir-perms/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/f3-runtime-dir-perms
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f3-runtime-dir-perms
```

Part A runs the real `nv_mode_setup()` in a child with `umask(0)` and reports
the created directory mode. Part B pre-creates the runtime directory and a
curve symlink to a victim file, then runs `nv_mode_setup()` again.

## Observed output (before the fix)

```text
F3/NEW-04 runtime dir repro
A: setup child exit 0, runtime dir mode 777 (expected 700 after fix)
B: setup child exit 0, victim mode 644 (expected 600 after fix)
```

After the fix:

```text
F3/NEW-04 runtime dir repro
A: setup child exit 0, runtime dir mode 700 (expected 700 after fix)
B: setup child exit 1, victim mode 600 (expected 600 after fix)
```

## Reproducibility

Always. Deterministic; no GPU or hardware involved.
