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
CUDA: for getting GPU temperature and setting fan speed with NVML
```
# Install dependencies
$ your-package-manager-install cuda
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
devices) as an `int64_t` in **whole degrees Celsius** through
[`binaryfs`](../binaryfs/binaryfs.h) at `/tmp/nvspeed/temp.bfs` every
`INTERVAL` seconds. Readers use `bfs_read_weak()` and never block.

The legacy text file backend (`NVSPEED_PRINT_TEMP`) is kept: it writes
**millidegrees Celsius** (e.g. `45000\n` for 45 °C) to `/tmp/nvspeed/temp`,
mimicking hwmon sysfs. Select a backend in `config.h` and rebuild.
