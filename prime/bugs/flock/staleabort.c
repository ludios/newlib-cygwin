/* OFD locks: a process locks 100 bytes and forks.  Then it unlocks the second
   half, and the child does the same.  */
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
  int to[2], status;
  char c;
  pipe (to);
  int fd = open ("staleabort.lock", O_RDWR | O_CREAT, 0600);
  lock (fd, F_WRLCK, 0, 100);
  pid_t pid = fork ();
  if (pid == 0)
    {
      read (to[0], &c, 1);
      _exit (lock (fd, F_UNLCK, 50, 50) ? 1 : 0);
    }
  lock (fd, F_UNLCK, 50, 50);
  write (to[1], "x", 1);
  waitpid (pid, &status, 0);
  printf ("%s the child's fcntl (F_OFD_SETLK, F_UNLCK): wait status %#x, expected 0\n",
	  status ? "BUG" : "ok ", status);
  unlink ("staleabort.lock");
}
