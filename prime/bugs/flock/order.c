/* OFD locks: a child locks two parts of a file, then the parent, which has the
   same open file, unlocks the first one.  */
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

static int
can_lock (off_t start, off_t len)
{
  int fd = open ("order.lock", O_RDWR);
  int res = lock (fd, F_WRLCK, start, len);
  close (fd);
  return res == 0;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int descending = 0; descending < 2; descending++)
    {
      int fd = open ("order.lock", O_RDWR | O_CREAT, 0600);
      pid_t pid = fork ();
      if (pid == 0)
	{
	  if (lock (fd, F_WRLCK, descending ? 20 : 0, 10)
	      || lock (fd, F_WRLCK, descending ? 0 : 20, 10))
	    perror ("child");
	  _exit (0);
	}
      waitpid (pid, NULL, 0);
      int before0 = can_lock (0, 10), before20 = can_lock (20, 10);
      int res = lock (fd, F_UNLCK, 0, 10);
      int after0 = can_lock (0, 10), after20 = can_lock (20, 10);
      printf ("%s child locked %s: before: others can lock [0,10): %d, [20,30): %d; "
	      "parent's F_UNLCK of [0,10) returned %d, after that: %d, %d, expected 1, 0\n",
	      after0 && !after20 ? "ok " : "BUG",
	      descending ? "[20,30), then [0,10)" : "[0,10), then [20,30)",
	      before0, before20, res, after0, after20);
      close (fd);
    }
  unlink ("order.lock");
}
