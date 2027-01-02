/* A process calls system() while its child locks and unlocks a file with
   flock(), using the same descriptor, which has O_CLOEXEC.  */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static double
now (void)
{
  struct timeval tv;
  gettimeofday (&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

enum { CALLS = 200 };

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2], n = 0;
  char c;
  pipe (p);
  pid_t pid = fork ();
  if (pid == 0)
    {
      close (p[0]);
      int fd = open ("spawnhang.lock", O_RDWR | O_CREAT | O_CLOEXEC, 0600);
      pid_t worker = fork ();
      if (worker == 0)
	{
	  close (p[1]);
	  for (double end = now () + 25; now () < end;)
	    {
	      flock (fd, LOCK_EX);
	      flock (fd, LOCK_UN);
	    }
	  _exit (0);
	}
      for (int i = 0; i < CALLS; i++)
	{
	  system ("true");
	  write (p[1], "x", 1);
	}
      kill (worker, SIGKILL);
      _exit (0);
    }
  close (p[1]);
  fcntl (p[0], F_SETFL, O_NONBLOCK);
  double last = now ();
  while (now () - last < 10 && n < CALLS)
    if (read (p[0], &c, 1) == 1)
      {
	n++;
	last = now ();
      }
    else
      usleep (10000);
  printf ("%s %d of %d calls of system() returned%s, expected all\n",
	  n == CALLS ? "ok " : "BUG", n, CALLS, n == CALLS ? "" : ", then none for 10 s");
  kill (pid, SIGKILL);
  unlink ("spawnhang.lock");
}
