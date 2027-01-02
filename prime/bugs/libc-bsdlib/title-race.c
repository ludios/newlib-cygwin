/* While a process changes its title, /proc/PID/cmdline shows the original
   arguments, or a mix, and reading it can take a second.  */
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double
now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec / 1e9;
}

int
main (int argc, char **argv)
{
  char name[64], buf[1000], bad[1000] = "";
  int wrong = 0, all = 0;
  double slowest = 0, end, start;
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      alarm (30);
      setproctitle ("-short");
      for (;;)
	{
	  setproctitle ("-a longer title");
	  setproctitle ("-short");
	}
    }
  sleep (1);
  sprintf (name, "/proc/%d/cmdline", pid);
  for (end = now () + 8; now () < end; all++)
    {
      start = now ();
      int fd = open (name, O_RDONLY);
      int n = read (fd, buf, sizeof buf - 1);
      close (fd);
      if (now () - start > slowest)
	slowest = now () - start;
      buf[n < 0 ? 0 : n] = 0;
      if (strcmp (buf, "short") && strcmp (buf, "a longer title"))
	{
	  wrong++;
	  strcpy (bad, buf);
	}
    }
  kill (pid, SIGKILL);
  printf ("%s /proc/PID/cmdline while the process changes its title: %d of %d "
	  "wrong, e.g. \"%s\", the slowest took %.3f s; expected 0 wrong\n",
	  wrong ? "BUG" : "ok", wrong, all, bad, slowest);
  return 0;
}
