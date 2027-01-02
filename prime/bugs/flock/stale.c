/* OFD locks: a parent and its child have the same open file.  The parent
   unlocks, then the child locks a part again.  */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef F_OFD_SETLK
#define F_OFD_GETLK 15
#define F_OFD_SETLK 16
#define F_OFD_SETLKW 17
#endif

static int
lock (int fd, int type, off_t start, off_t len)
{
  struct flock fl = { .l_type = type, .l_whence = SEEK_SET, .l_start = start, .l_len = len };
  return fcntl (fd, F_OFD_SETLK, &fl);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int to[2], from[2], res = -1;
  char c;
  pipe (to);
  pipe (from);
  int fd = open ("stale.lock", O_RDWR | O_CREAT, 0600);
  lock (fd, F_WRLCK, 0, 100);
  pid_t pid = fork ();
  if (pid == 0)
    {
      read (to[0], &c, 1);
      res = lock (fd, F_WRLCK, 10, 10);
      write (from[1], &res, sizeof res);
      read (to[0], &c, 1);
      _exit (0);
    }
  lock (fd, F_UNLCK, 0, 0);
  write (to[1], "x", 1);
  read (from[0], &res, sizeof res);
  int other = open ("stale.lock", O_RDWR);
  int res2 = lock (other, F_WRLCK, 10, 10);
  printf ("%s the child's lock returned %d, then the same lock of another open file returned %d, expected 0 and -1\n",
	  res == 0 && res2 == -1 ? "ok " : "BUG", res, res2);
  write (to[1], "x", 1);
  waitpid (pid, NULL, 0);
  unlink ("stale.lock");
}
