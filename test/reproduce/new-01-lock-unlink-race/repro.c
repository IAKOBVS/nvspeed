/* NEW-01: nv_mode_cleanup() unlinks the lock file, so two instances can both
 * hold the "single-instance" flock on different inodes.
 *
 * Sequence reproduced: A holds inode X; B opens X; A unlinks X and closes it;
 * B acquires the flock on X; C creates a new inode Y and acquires its flock.
 * Both B and C now believe they are the only instance.
 *
 * The second run repeats the same sequence without the cleanup unlink, which
 * is the fixed behavior (the lock file is never removed): C is refused.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/file.h>
#include <unistd.h>

static int
lock_pair(int do_unlink, const char *path)
{
	int a = open(path, O_CREAT | O_RDWR, 0600);
	int b;
	int c;
	int rb;
	int rc;

	if (a < 0)
		return -1;
	(void)flock(a, LOCK_EX);
	b = open(path, O_RDWR);
	if (do_unlink)
		(void)unlink(path);
	(void)close(a);
	rb = flock(b, LOCK_EX | LOCK_NB);
	c = open(path, O_CREAT | O_RDWR, 0600);
	rc = flock(c, LOCK_EX | LOCK_NB);
	(void)close(b);
	(void)close(c);
	return rb == 0 && rc == 0;
}

int
main(void)
{
	char path[] = "/tmp/opencode/nvspeed-lock-race-XXXXXX";
	int fd = mkstemp(path);
	int with_unlink;
	int without_unlink;

	if (fd < 0)
		return 77;
	(void)close(fd);
	(void)unlink(path);

	printf("NEW-01 lock unlink race repro\n");
	with_unlink = lock_pair(1, path);
	(void)unlink(path);
	without_unlink = lock_pair(0, path);
	(void)unlink(path);
	printf("with cleanup unlink (current): both instances locked: %d (expected 1)\n",
	       with_unlink);
	printf("without unlink (fixed):       both instances locked: %d (expected 0)\n",
	       without_unlink);
	return 0;
}
