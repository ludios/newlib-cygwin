/* /proc/PID/status of a Windows program must not show the ignored signals of the
   process that reads it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

static unsigned long
ignored (pid_t pid)
{
  char buf[200];
  unsigned long m = -1;
  sprintf (buf, "/proc/%d/status", pid);
  FILE *f = fopen (buf, "r");
  while (fgets (buf, sizeof buf, f))
    sscanf (buf, "SigIgn: %lx", &m);
  fclose (f);
  return m;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      freopen ("/dev/null", "w", stdout);
      execl ("/cygdrive/c/Windows/System32/ping.exe", "ping", "-n", "10", "127.0.0.1", NULL);
      _exit (1);
    }
  sleep (1);
  unsigned long a = ignored (pid);
  signal (SIGUSR1, SIG_IGN);
  signal (SIGPIPE, SIG_IGN);
  unsigned long b = ignored (pid);
  printf ("%s: SigIgn of ping.exe: %#lx, and after this process has ignored two signals itself: %#lx, expected no change\n",
	  a == b ? "ok" : "BUG", a, b);
  kill (pid, SIGKILL);
}
