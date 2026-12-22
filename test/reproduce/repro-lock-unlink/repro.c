/* Lock-unlink race (TLA+ NvRampLock, BuggyUnlink = TRUE / NEW-01).
 *
 * Old cleanup unlinked the lock file while still holding it. Instance B could
 * open the old inode, A would unlink and close, B would lock the orphaned
 * inode, and C would create and lock a fresh inode at the same path: two
 * instances running.
 *
 * nv_mode_cleanup() now keeps the lock file. This repro exercises the real
 * nv_mode_setup()/nv_mode_cleanup() pair and checks that the path keeps
 * naming the locked inode, then replays the old unlink sequence with raw
 * syscalls to show the race it used to allow.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN repro_lock_unlink
#include "nvspeed_fixture.h"

static int
raw_unlink_race(const char *path)
{
	int fd_a;
	int fd_b;
	int fd_c;
	int both = 0;

	(void)unlink(path);
	fd_a = open(path, O_CREAT | O_RDWR, 0600);
	if (fd_a < 0 || flock(fd_a, LOCK_EX) != 0)
		return -1;
	fd_b = open(path, O_RDWR);
	if (fd_b < 0) {
		close(fd_a);
		return -1;
	}
	/* The old cleanup: unlink the held lock file, then close it. */
	(void)unlink(path);
	close(fd_a);
	if (flock(fd_b, LOCK_EX | LOCK_NB) == 0) {
		fd_c = open(path, O_CREAT | O_RDWR, 0600);
		if (fd_c >= 0 && flock(fd_c, LOCK_EX | LOCK_NB) == 0)
			both = 1;
		if (fd_c >= 0)
			close(fd_c);
	}
	close(fd_b);
	(void)unlink(path);
	return both;
}

int
main(void)
{
	const char *lock_path = NVSPEED_PATH "/" NVSPEED_FILE_LOCK;
	const char *demo_path = NVSPEED_TEST_TMPDIR "/lock-race-demo";
	struct stat before;
	struct stat after;
	struct stat via_b;
	int fd_b;
	int fd_c;
	int b_blocked_while_a_holds;
	int b_locks_after_cleanup;
	int c_blocked_after_cleanup;
	int path_inode_stable;
	int old_sequence_split;
	int ok = 1;

	test_reset_all();
	nv_temptospeed = FAN_CURVE_DEFAULT;
	nv_mode_setup();
	if (stat(lock_path, &before) != 0) {
		perror("stat lock");
		return 2;
	}

	/* Instance B opens the lock file while A holds it. */
	fd_b = open(lock_path, O_RDWR | O_CLOEXEC);
	if (fd_b < 0) {
		perror("open lock (B)");
		return 2;
	}
	b_blocked_while_a_holds = flock(fd_b, LOCK_EX | LOCK_NB) != 0;

	/* A shuts down: cleanup closes the descriptor but keeps the file. */
	nv_mode_cleanup();

	b_locks_after_cleanup = flock(fd_b, LOCK_EX | LOCK_NB) == 0;

	/* C starts now: the path must still name B's inode, so C is refused. */
	fd_c = open(lock_path, O_RDWR | O_CLOEXEC);
	c_blocked_after_cleanup = fd_c >= 0 && flock(fd_c, LOCK_EX | LOCK_NB) != 0 &&
	                          errno == EWOULDBLOCK;
	if (fd_c >= 0)
		close(fd_c);

	path_inode_stable = fstat(fd_b, &via_b) == 0 && stat(lock_path, &after) == 0 &&
	                    via_b.st_ino == after.st_ino && before.st_ino == after.st_ino;
	close(fd_b);

	old_sequence_split = raw_unlink_race(demo_path);

	printf("lock-unlink race repro\n");
	printf("B blocked while A holds lock:           %d (expected 1)\n",
	       b_blocked_while_a_holds);
	printf("B locks after cleanup closes A:         %d (expected 1)\n",
	       b_locks_after_cleanup);
	printf("C blocked while B holds the same inode: %d (expected 1)\n",
	       c_blocked_after_cleanup);
	printf("lock path inode unchanged by cleanup:   %d (expected 1)\n",
	       path_inode_stable);
	printf("old unlink-while-held sequence lets two instances lock: %d (expected 1, the bug)\n",
	       old_sequence_split);

	ok = b_blocked_while_a_holds && b_locks_after_cleanup && c_blocked_after_cleanup &&
	     path_inode_stable && old_sequence_split == 1;
	printf("%s\n", ok ? "PASS: current cleanup keeps one lock inode"
	                  : "FAIL: lock inode split or race not demonstrated");
	return ok ? 0 : 1;
}
