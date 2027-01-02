/* A stopped process still has threads. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

static int
threads (pid_t pid)
{
  char buf[200];
  int n = -1;
  sprintf (buf, "/proc/%d/status", pid);
  FILE *f = fopen (buf, "r");
  while (fgets (buf, sizeof buf, f))
    sscanf (buf, "Threads: %d", &n);
  fclose (f);
  return n;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int s;
  pid_t pid = fork ();
  if (!pid)
    for (;;)
      pause ();
  usleep (500000);
  int a = threads (pid);
  kill (pid, SIGSTOP);
  waitpid (pid, &s, WUNTRACED);
  int b = threads (pid);
  printf ("%s: Threads in /proc/%d/status: %d, and after SIGSTOP: %d, expected at least 1\n", b > 0 ? "ok" : "BUG", pid, a, b);
  kill (pid, SIGKILL);
}
