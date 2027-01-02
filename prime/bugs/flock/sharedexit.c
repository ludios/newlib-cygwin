/* Two processes share a flock() lock, as after fork(), and close it at the
   same time, while two others wait for it.  */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <unistd.h>

static const char name[] = "sharedexit.lock";

static double
now (void)
{
  struct timeval tv;
  gettimeofday (&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

static pid_t
waiter (void)
{
  pid_t pid = fork ();
  if (pid == 0)
    {
      int fd = open (name, O_RDWR);
      _exit (flock (fd, LOCK_EX) != 0);
    }
  return pid;
}

/* Return whether both waiters got the lock.  */
static int
test (void)
{
  int p[2], go[2];
  char c;
  pid_t pids[2], sharing[2];
  pipe (p);
  pipe (go);
  int fd = open (name, O_RDWR | O_CREAT, 0600);
  flock (fd, LOCK_EX);
  for (int i = 0; i < 2; i++)
    if ((sharing[i] = fork ()) == 0)
      {
	close (go[1]);
	write (p[1], "x", 1);
	read (go[0], &c, 1);	/* until this ends in both */
	close (fd);
	_exit (0);
      }
  close (fd);
  read (p[0], &c, 1);
  read (p[0], &c, 1);
  close (go[0]);
  for (int i = 0; i < 2; i++)
    {
      int keep = go[1];
      if ((pids[i] = fork ()) == 0)
	{
	  close (keep);
	  int fd = open (name, O_RDWR);
	  _exit (flock (fd, LOCK_EX) != 0);
	}
    }
  usleep (150000);
  close (go[1]);
  close (p[0]);
  close (p[1]);
  waitpid (sharing[0], NULL, 0);
  waitpid (sharing[1], NULL, 0);
  int got = 0;
  for (double end = now () + 4; now () < end && got < 2; usleep (20000))
    for (int i = 0; i < 2; i++)
      if (pids[i] && waitpid (pids[i], NULL, WNOHANG) == pids[i])
	{
	  pids[i] = 0;
	  got++;
	}
  for (int i = 0; i < 2; i++)
    if (pids[i])
      {
	kill (pids[i], SIGKILL);
	waitpid (pids[i], NULL, 0);
      }
  return got == 2;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  double end = now () + 60;
  int rounds = 0, bad = 0;
  while (now () < end && bad < 3)
    {
      rounds++;
      bad += !test ();
    }
  printf ("%s in %d of %d rounds, two waiters didn't get the lock within 4 s after all who had it ended, expected 0\n",
	  bad ? "BUG" : "ok ", bad, rounds);
  unlink (name);
}
