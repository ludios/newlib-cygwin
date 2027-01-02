/* stat ("/proc/PID/fd/N/x"), where descriptor N isn't a directory, must fail
   with ENOTDIR, and do nothing else. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>

static void
child (pid_t other, int do_stat)
{
  char path[64], b[64], name[64];
  struct stat st;
  int fd[3], i, bad = 0;

  sprintf (path, "/proc/%d/fd/20/x", other);
  if (do_stat)
    {
      errno = 0;
      int r = stat (path, &st);
      printf ("stat (\"%s\") = %d, %s\n", path, r, strerror (errno));
    }
  for (i = 0; i < 3; i++)
    {
      sprintf (name, "/tmp/f%d", i);
      fd[i] = open (name, O_RDWR | O_CREAT, 0600);
    }
  for (i = 0; i < 3; i++)
    {
      sprintf (path, "/proc/self/fd/%d", fd[i]);
      int n = readlink (path, b, sizeof b - 1);
      b[n < 0 ? 0 : n] = 0;
      sprintf (name, "/tmp/f%d", i);
      printf ("descriptor %d: '%s', expected '%s'\n", fd[i], b, name);
      if (strcmp (b, name))
	bad = 1;
    }
  _exit (bad);
}

static int
run (int do_stat)
{
  int status = -1, i;
  pid_t me = getpid (), pid = fork ();
  if (!pid)
    child (me, do_stat);
  for (i = 0; i < 50 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  if (i == 50)
    {
      printf ("the child hangs\n");
      kill (pid, SIGKILL);	/* it doesn't even die from that */
    }
  return status;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("/tmp", 01777);
  dup2 (open ("/dev/null", O_RDWR), 20);
  int without = run (0), with = run (1);
  printf ("%s: status of the child without stat(): %#x, with it: %#x, expected 0\n",
	  with ? "BUG" : "ok", without, with);
}
