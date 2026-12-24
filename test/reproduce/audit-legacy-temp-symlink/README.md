# AUDIT - Legacy temp file follows symlinks (arbitrary root file overwrite)

- **Finding**: `nv_temp_init()` opens `NVSPEED_PATH "/" NVSPEED_FILE_TEMP` with
  `O_CREAT | O_WRONLY` (no `O_NOFOLLOW`, no `O_EXCL`) and then `chmod()`s the
  same path. If the runtime directory (`mkdir(..., 0777)`) contains a symlink
  named `temp`, the root daemon follows it: it chmods the target to `0644`,
  returns a descriptor to it, and `nv_temp_write()` overwrites its contents.
- **Introducing commit**: `f7d01cb` (2026-06-30, "nvspeed: printt
  temperature") added `nv_temp_init`/`nv_temp_write` with the path-based
  open/chmod. `203567c` only added the mode argument to `open()`;
  `eb52f1b`/`7fbd16e` changed the error handling, not the symlink following.
- **Location**: `nvspeed.c:591-607` (`nv_temp_init`), `nvspeed.c:844-871`
  (`nv_mode_setup`, `mkdir` 0777), `nvspeed.c:631-664` (`nv_temp_write`).
- **Expected**: a symlink at the temp path is refused (`O_NOFOLLOW`, or
  `O_EXCL` after creating a fresh file), and permissions are set on the fd
  (`fchmod`), so the victim file is untouched.
- **Actual**: the victim file is chmodded from `0600` to `0644` and its
  contents are overwritten through the returned fd.
- **Severity**: high (the daemon runs as root; the runtime dir is world
  writable, so the target is arbitrary).

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/audit-legacy-temp-symlink/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/audit-legacy-temp-symlink
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/audit-legacy-temp-symlink
```

The repro is built with the legacy text backend (`NVSPEED_TEST_TEXT_IPC`),
runs unprivileged, and only shows that the symlink is followed - as root the
overwritten file is arbitrary.

## Observed output

Before the fix:

```text
AUDIT legacy temp symlink repro
victim before: mode 0600
nv_temp_init child: returned a fd (exit 0)
victim after:  mode 0644, content "PWNtim
"
expected: symlink refused (O_NOFOLLOW) or chmod via fchmod; victim stays 0600/"victim"
```

After the fix (`O_NOFOLLOW` + `fchmod`):

```text
AUDIT legacy temp symlink repro
victim before: mode 0600
test/include/../../nvspeed.c:602:nv_temp_init
nvspeed: Too many levels of symbolic links
nvspeed: Success
nv_temp_init child: refused (exit 1)
victim after:  mode 0600, content "victim
"
expected: symlink refused (O_NOFOLLOW) or chmod via fchmod; victim stays 0600/"victim"
```

## Reproducibility

Always. Deterministic; no race or hardware involved.

## Suggested fix direction

Create the temp file with `O_CREAT | O_EXCL | O_NOFOLLOW` (or `O_NOFOLLOW` and
validate with `fstat` that it is a regular file owned by the daemon), and use
`fchmod(fd, ...)` instead of `chmod(path, ...)`. The runtime directory should
also be created `0700` and validated. No code is changed here (audit only).
