/* fcntl (F_SETLKW) and fcntl (F_OFD_SETLKW) have to wait although there is no
   deadlock.  */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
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
lock (int fd, int cmd, off_t start)
{
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = start, .l_len = 1 };
  return fcntl (fd, cmd, &fl);
}

/* Lock a byte, wait for another one, if not negative, and then end after a
   while.  */
static pid_t
start (int cmd, int first, int second, int ms)
{
  int p[2];
  char c;
  pipe (p);
  pid_t pid = fork ();
  if (pid == 0)
    {
      int fd = open ("deadlock.lock", O_RDWR);
      if (first >= 0)
	lock (fd, cmd, first);
      write (p[1], "x", 1);
      if (second >= 0)
	lock (fd, cmd, second);
      usleep (ms * 1000);
      _exit (0);
    }
  read (p[0], &c, 1);
  close (p[0]);
  close (p[1]);
  return pid;
}

static void
result (const char *what, int res)
{
  printf ("%s %s: %d (%s), expected 0\n", res ? "BUG" : "ok ", what, res,
	  res ? strerror (errno) : "no error");
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("deadlock.lock", O_RDWR | O_CREAT, 0600);

  /* A has byte 1 for 2 s.  This process has byte 0, and B waits for that.  Now
     this process waits for A, which waits for nobody.  */
  lock (fd, F_SETLKW, 0);
  start (F_SETLKW, 1, -1, 2000);
  start (F_SETLKW, -1, 0, 0);
  usleep (500000);
  result ("F_SETLKW, while another process waits for a lock of this one",
	  lock (fd, F_SETLKW, 1));
  close (fd);
  while (wait (NULL) > 0);

  /* The same without anybody who waits.  This process only has a child, which
     does nothing.  */
  fd = open ("deadlock.lock", O_RDWR | O_CREAT, 0600);
  lock (fd, F_OFD_SETLKW, 0);
  start (F_OFD_SETLKW, 1, -1, 2000);
  result ("F_OFD_SETLKW, while this process has a child",
	  lock (fd, F_OFD_SETLKW, 1));
  close (fd);
  while (wait (NULL) > 0);
  unlink ("deadlock.lock");
}
