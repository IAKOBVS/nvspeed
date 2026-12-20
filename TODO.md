# TODO

## Signal handling

### Handled signals (nvspeed.c:99-104)
- `SIGTERM`, `SIGINT`, `SIGHUP` — all set `nv_quit = 1` via `nv_sig_handler()` (nvspeed.c:90-94)
- Uses legacy `signal()` — not POSIX-recommended `sigaction()`, no `SA_RESTART` (SysV semantics risk on old systems)

### Missing signals
- **SIGQUIT** — default action is core dump; daemon exits without cleanup (lock/temp/curve files orphaned)
- **SIGPIPE** — default action terminates silently; harmless currently but worth ignoring as daemon best practice

### Potential bugs
- `nanosleep()` at nvspeed.c:257 return value unchecked — `EINTR` here is benign (speeds up shutdown), but worth a comment

### Minor issues
- `global_fd_temp` (nvspeed.c:156) opened in `nv_temp_init()`, never explicitly closed — relies on OS on exit
- SIGHUP handled same as SIGTERM/SIGINT — conventional use is config reload (not applicable without runtime reload mechanism, but worth noting)
- No `sigprocmask()` anywhere — signals not blocked during critical sections; currently safe since handler is trivial but fragile against future changes

### Cleanup flow (nvspeed.c:60-77)
Workaround: `_Exit()` in `nv_exit()` (nvspeed.c:86) skips stdio flush — fine for stderr but means any future stdout buffering would be lost on error path.

### Priority order
1. Add `signal(SIGQUIT, nv_sig_handler)` / `SIG_IGN` — prevent core-dump-without-cleanup
2. Add `signal(SIGPIPE, SIG_IGN)` — daemon hardening
3. Consider `sigaction()` migration for portable `SA_RESTART` semantics
