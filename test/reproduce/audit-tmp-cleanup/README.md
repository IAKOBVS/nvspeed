# AUDIT - Test temp-dir cleanup misses `nvspeed-notemp-stderr.log`

- **Finding**: `cleanup_test_tmpdir()` in `build.py` removes only the names
  listed in `TEST_TMP_DIRS`, `TEST_TMP_FILES` and `TEST_TMP_PATTERNS`, but the
  notemp fixture writes `NVSPEED_TEST_TMPDIR "/nvspeed-notemp-stderr.log"`
  (`test/include/nvspeed_notemp_fixture.h:24`) and that name is not in
  `TEST_TMP_FILES` (`build.py:17-24`). Every `python3 build.py test` therefore
  leaves the file behind in the shared test temp dir.
- **Introducing commit**: `f396025` (2026-11-29, "build: enforce spec coverage
  and isolate test temp files [AI]") added the cleanup lists; the notemp
  fixture that writes the log was added later without extending the list.
- **Location**: `build.py:17-24` (`TEST_TMP_FILES`), `build.py:678-689`
  (`cleanup_test_tmpdir`), `test/include/nvspeed_notemp_fixture.h:24`.
- **Expected**: after the test run finishes, the test temp dir contains no
  files created by the suite.
- **Actual**: `nvspeed-notemp-stderr.log` survives `cleanup_test_tmpdir()`.
- **Severity**: low (test artifact only; no production impact).

## Command

The test binaries are already built in `test/bin/`; `NVSPEED_TEST_TMPDIR` was
compiled into them as `/tmp/nvspeed-tests-$(id -u)`.

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
ulimit -c 0
rm -f /tmp/nvspeed-tests-$(id -u)/nvspeed-notemp-stderr.log
./test/bin/integration-nvspeed-notemp
ls -la /tmp/nvspeed-tests-$(id -u)/
python3 - <<'EOF'
import sys
sys.path.insert(0, ".")
import build
from pathlib import Path
d = Path(f"/tmp/nvspeed-tests-{__import__('os').getuid()}")
build.cleanup_test_tmpdir(d)
print("after cleanup:", sorted(p.name for p in d.iterdir()))
print("listed:", "nvspeed-notemp-stderr.log" in build.TEST_TMP_FILES)
EOF
```

## Observed output

```text
ok: test_spec_mainloop_temp_failure_no_temp
ok: test_spec_multi_device_no_temp_output
ok: test_spec_temp_output_disabled
integration-nvspeed-notemp tests: PASS
--- tmpdir after direct run:
-rw-r--r-- 1 james james 91 ... nvspeed-notemp-stderr.log
after cleanup: ['nvspeed-notemp-stderr.log']
listed: False
```

## Fix direction

Add `"nvspeed-notemp-stderr.log"` to `TEST_TMP_FILES` (or delete the whole
per-uid temp dir after a run). Not fixed in this audit: test-only change
outside the audit's no-fix scope.
