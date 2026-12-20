# mmap shared memory IPC plan

Replace the `pwrite`/`pread` text-file IPC (`/tmp/nvspeed/temp`) with a single
`atomic_uint` in shared memory via `mmap(MAP_SHARED)`. After setup, temperature
transfer is a pointer dereference — zero syscalls.

## Data format

```
Shared memory: /dev/shm/nvspeed-temp   (4 bytes, created by nvspeed)
Type:          atomic_uint              (GPU temp in °C, no conversion)
```

## Data flow

```
nvspeed:  NVML → temp°C → atomic_store_explicit(shm, temp, release)
cfan:     temp = atomic_load_explicit(shm, acquire)
```

## Ordering rationale

`memory_order_release` (writer) / `memory_order_acquire` (reader): maximum
safety, correct on all architectures (x86 compiles to plain `mov`, ARM/RISC-V
emit `dmb ish`). Init asserts `atomic_is_lock_free` to catch non-lock-free
platforms at startup.

---

## Changes by file

### nvspeed/config.def.h

- Add `NVSPEED_SHM_PATH "/dev/shm/nvspeed-temp"`
- Replace `NVSPEED_PRINT_TEMP` with `NVSPEED_SHM_TEMP 1`
- Remove `NVSPEED_FILE_TEMP` (no longer used)

### nvspeed/nvspeed.c

- Add `#include <stdatomic.h>` + `#include <sys/mman.h>`
- Replace `nv_temp_init()` / `nv_temp_write()` / `global_temp_old_sz` with
  `nv_shm_init()`:

  ```c
  static atomic_uint *nvshm_temp;

  static int nv_shm_init(void)
  {
      int fd = open(NVSPEED_SHM_PATH, O_CREAT | O_RDWR, 0644);
      if (unlikely(fd < 0)) { DIE_GRACEFUL(nv_ret); return -1; }
      if (unlikely(ftruncate(fd, sizeof(atomic_uint)) == -1))
          { DIE_GRACEFUL(nv_ret); return -1; }
      void *p = mmap(NULL, sizeof(atomic_uint), PROT_READ | PROT_WRITE,
                     MAP_SHARED, fd, 0);
      if (unlikely(p == MAP_FAILED)) { DIE_GRACEFUL(nv_ret); return -1; }
      close(fd);
      nvshm_temp = p;
      assert(atomic_is_lock_free(nvshm_temp));
      atomic_store_explicit(nvshm_temp, 0, memory_order_release);
      return 0;
  }
  ```

- In `nv_mainloop()` (inside `#if NVSPEED_SHM_TEMP`):

  ```c
  atomic_store_explicit(nvshm_temp, max, memory_order_release);
  ```

- In `nv_cleanup()`:

  ```c
  if (nvshm_temp)
      munmap((void *)nvshm_temp, sizeof(atomic_uint));
  ```

- In `nv_mode_cleanup()`:

  ```c
  (void)unlink(NVSPEED_SHM_PATH);
  /* Keep old unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP) one release cycle
   * to clean up old text file on upgrade. */
  ```

### cfan/config.def.h

```c
#define CFAN_GPU_SHM_PATH "/dev/shm/nvspeed-temp"
#define CFAN_USE_GPU_SHM  1
```

### cfan/cfan.h

```c
unsigned int c_temp_gpu_shm_get(void);
void c_gpu_shm_init(void);
```

### cfan/cfan.c

- Add `#include <stdatomic.h>` + `#include <sys/mman.h>`

- Globals (`#if CFAN_USE_GPU_SHM`):

  ```c
  static int nvshm_fd = -1;
  static atomic_uint *nvshm_temp;
  ```

- `c_gpu_shm_init()` — retry loop matching `c_init` pattern:

  ```c
  static void c_gpu_shm_init(void)
  {
      for (unsigned int retry = 5; retry; --retry) {
          nvshm_fd = open(CFAN_GPU_SHM_PATH, O_RDONLY);
          if (likely(nvshm_fd != -1))
              break;
          if (retry > 1)
              nanosleep(&c_sleeptime, NULL);
      }
      if (unlikely(nvshm_fd == -1))
          DIE_GRACEFUL();
      void *p = mmap(NULL, sizeof(atomic_uint), PROT_READ, MAP_SHARED,
                     nvshm_fd, 0);
      if (unlikely(p == MAP_FAILED))
          DIE_GRACEFUL();
      nvshm_temp = p;
      assert(atomic_is_lock_free(nvshm_temp));
  }
  ```

- `c_temp_gpu_shm_get()`:

  ```c
  static unsigned int c_temp_gpu_shm_get(void)
  {
      if (unlikely(!nvshm_temp))
          return (unsigned int)-1;
      return atomic_load_explicit(nvshm_temp, memory_order_acquire);
  }
  ```

- In `c_cleanup()` (`#if CFAN_USE_GPU_SHM`):

  ```c
  if (nvshm_temp)
      munmap((void *)nvshm_temp, sizeof(atomic_uint));
  if (nvshm_fd != -1)
      close(nvshm_fd);
  ```

### cfan/table-temp.h

- Remove `"/tmp/nvspeed/temp"` from `c_table_temps[]`
- Add to `c_table_fn_temps[]`:

  ```c
  c_temp_gpu_shm_get,
  ```

- Add to `c_table_fn_init[]`:

  ```c
  c_gpu_shm_init,
  ```

---

## Edge cases

| Scenario | Behavior |
|---|---|
| cfan starts before nvspeed | 5-try retry with 1s sleep, then DIE_GRACEFUL |
| nvspeed crashes mid-flight | Last value persists in tmpfs; cfan reads stale temp (harmless) |
| Non-lock-free atomic_uint | `assert` fires at init on both sides |
| Permission mismatch | nvspeed creates 0644, cfan opens O_RDONLY |

## Backward compat

- Old `/tmp/nvspeed/temp` text file is no longer created.
- `nv_mode_cleanup()` keeps the old `unlink` for one release to clean up the
  stale file on upgrade.
- Launch both daemons — if old cfan runs, it hits the file path and gets
  `ENOENT` after a few seconds; gated by graceful teardown in the
  NVML-fallback path.
