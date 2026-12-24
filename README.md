# nvspeed
A minimal Nvidia GPU fan speed controller written in C.
# Installation
## Arch Linux
```
$ git clone https://aur.archlinux.org/packages/nvspeed-git
$ cd nvspeed-git
$ makepkg --nobuild
$ cd src/nvspeed/src/
$ make config
# Configure config.h, and the Makefile
$ cd ../../..
$ makepkg -si
```
# Building
## Dependencies
- CUDA: for getting GPU temperature and setting fan speed with NVML
- [binaryfs](https://github.com/iakobvs/binaryfs): GPU temperature IPC header, checked out at `lib/binaryfs` via git submodule
```
# Install dependencies
$ your-package-manager-install cuda
# Clone with --recurse-submodules, or initialize the submodule in an existing checkout:
$ git submodule update --init --recursive
$ make config
# Configure config.h, and the Makefile
$ make
$ sudo make install
```
# Usage
Sudo is required to set fan speed for NVML.
```
$ sudo nvspeed
```
## Configuration
Temperature and fan speed are configured in config.h.

### Temperature IPC (`NVSPEED_TEMP_BFS`)
By default the daemon publishes the current GPU temperature (max across all
devices) as a `uint32_t` value in **whole degrees Celsius** through
[`binaryfs`](https://github.com/iakobvs/binaryfs) at `/tmp/nvspeed/temp.bfs` every
`INTERVAL` seconds. The `bfs_write()`/`bfs_read_weak()` API uses `int64_t` and
accepts values in `[0, UINT32_MAX]`, stored in the low 32 bits of the packed
counter word. Readers use `bfs_read_weak()` and never block.

The writer heartbeat is the counter's `seq`: every loop iteration publishes
the current value (even when unchanged) and bumps `seq` once, so `seq`
advances about once per `INTERVAL` (default 1 s; the pause follows the
fan-control work and a signal only resumes the remaining sleep). A reader
that sees the same `seq` on several consecutive reads treats the writer as
dead or hung: `cfan` gives up after `CFAN_GPU_BFS_STALE_TICKS` (3) unchanged
reads and `dwmblocks-fast` renders `?` after `USE_NVSPEED_BFS_STALE_TICKS`
(3) unchanged renders. A failed publish does not bump `seq`; the next
successful loop does.

The counter file persists across daemon restarts: cleanup keeps it (as it
keeps the lock file) so every process keeps naming the same inode and a
restarted writer continues the same `seq` instead of splitting readers
between an old pinned inode and a fresh counter. A reader detects a dead
writer by the unchanged `seq`, never by the file disappearing. An empty or
legacy-text file at the counter path is still recovered by the writer.

The legacy text file backend (`NVSPEED_PRINT_TEMP`) is kept: it writes
**millidegrees Celsius** (e.g. `45000\n` for 45 °C) to `/tmp/nvspeed/temp`,
mimicking hwmon sysfs. Select a backend in `config.h` and rebuild.
