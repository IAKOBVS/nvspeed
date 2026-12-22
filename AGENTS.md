# nvspeed — agent guide

## Build

```sh
make config      # copy config.def.h -> config.h (edit config.h first)
make             # builds nvspeed + nvspeed-print
sudo make install  # strips, copies to /usr/local/bin
```

## Debug / dev loop

```sh
# debug build with verbose DBG() stderr output:
CPPFLAGS=-DDEBUG=1 make

# rebuild + reinstall + restart running daemon:
./reload
```

## Key files

| Path | Role |
|------|------|
| `config.def.h` | Default config template — `make config` copies it to `config.h` |
| `config.h` | Local config (gitignored) — edit fan curves, `INTERVAL`, `STEPDOWN_MAX`, `NVSPEED_TEMP_BFS`/`NVSPEED_PRINT_TEMP` |
| `macros.h` | `DBG()`, `DIE_GRACEFUL()`, `likely/unlikely`, `ATTR_INLINE` helpers |
| `nvspeed.c` | Main daemon — NVML init, fan control loop, CLI `--medium`/`--high`, temp file write |
| `nvspeed-print.c` | Utility to print current fan curve from `/tmp/nvspeed/curve` |

## Temperature IPC (`NVSPEED_TEMP_BFS`, `NVSPEED_PRINT_TEMP`)

The daemon publishes the current GPU temperature (max across all devices) every
`INTERVAL` seconds for other processes (`cfan`, `dwmblocks-fast`), using
`../binaryfs/binaryfs.h` by default: an `int64_t` in **whole degrees Celsius**
in the mmap'd counter `/tmp/nvspeed/temp.bfs` (`NVSPEED_TEMP_BFS 1`). Readers use
`bfs_read_weak()`, which is non-blocking and returns the last published value.
Every loop publishes (even an unchanged temperature), bumping an atomic `seq`
so readers can detect a dead or hung writer.

The legacy text backend (`NVSPEED_PRINT_TEMP`) is kept: it writes
**millidegrees Celsius** (e.g. `45000\n`) to `/tmp/nvspeed/temp`
(`NVSPEED_FILE_TEMP`), mimicking hwmon sysfs. Enable at most one backend.

- **Select:** `NVSPEED_TEMP_BFS` / `NVSPEED_PRINT_TEMP` in `config.h`.
- **No CLI flag** — this is a compile-time only switch.

## Oddities / gotchas

- `.gitignore` ignores `nvspeed`, `nvspeed-print`, `test` (binaries) and `config.h` (generated local config).
- Runtime requires `sudo` (NVML fan control). Single-instance enforced via `/tmp/nvspeed/nvspeed.lock`.
- NVML path hardcoded: lib at `/opt/cuda/lib64`, header at `/opt/cuda/include/nvml.h`.
- C89-ish style — no VLAs, no `//` comments, space-indented, no clang-format config.
- No CI, no linter/formatter, no typechecker — `CFLAGS` include `-fanalyzer -Wall -Wextra -Wpedantic` for static analysis at build time.
- Tests (`make test`) test `nv_step`, fan curve table integrity, and macros. No GPU required.

## Conventions

- Every change must be documented in `CHANGES.md` with date/time, rationale, and affected files.

## Commands

```sh
make clean && CPPFLAGS=-DDEBUG=1 make && sudo ./nvspeed --medium
```
