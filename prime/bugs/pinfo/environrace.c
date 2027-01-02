// Reading /proc/PID/environ of a program that changes its environment mustn't kill it.
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;
static char buf[1 << 22];

static void with_setenv (void)		// one thread, only setenv() and unsetenv()
{
  static char value[300000];
  for (unsigned i = 0; ; i++)
    {
      memset (value, 'v', sizeof value);
      value[(i * 7919) % 290000 + 5000] = 0;
      setenv ("TESTVAR", value, 1);
      if (i % 2) unsetenv ("TESTVAR");
    }
}
static void with_environ (void)		// one thread, sets environ to a new array, like bash
{
  char **old = NULL;
  for (unsigned i = 0; ; i++)
    {
      char **e = malloc (40000 * sizeof *e);
      for (int j = 0; j < 39999; j++) e[j] = "A=B";
      e[39999] = NULL;
      environ = e;
      free (old);
      old = e;
    }
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int kind = 0; kind < 2; kind++)
    {
      pid_t pid = fork ();
      if (!pid) kind ? with_environ () : with_setenv ();
      usleep (200000);
      char path[64];
      sprintf (path, "/proc/%d/environ", pid);
      int reads = 0, bad = 0, status = 0;
      pid_t res = 0;
      for (time_t end = time (NULL) + 10; time (NULL) < end && !(res = waitpid (pid, &status, WNOHANG)); reads++)
	{
	  int fd = open (path, O_RDONLY);
	  ssize_t n = fd < 0 ? -1 : read (fd, buf, sizeof buf);
	  if (fd >= 0) close (fd);
	  if (n < 100) bad++;
	}
      kill (pid, SIGKILL);
      for (int i = 0; i < 500 && !res; i++) { usleep (10000); res = waitpid (pid, &status, WNOHANG); }
      int dead = res == pid && WIFSIGNALED (status) && WTERMSIG (status) != SIGKILL;
      printf ("%s a program that calls %s in a loop: %d reads of %s, %d got nothing; %s\n",
	      dead || !res ? "BUG" : "ok", kind ? "environ = new; free (old)" : "setenv()", reads, path, bad,
	      dead ? "the program crashed" : !res ? "the program hangs, and SIGKILL doesn't kill it" : "the program was fine");
#ifdef __CYGWIN__
      if (!res && argc > 1) { printf ("waiting for gdb, pid %d\n", pid); sleep (100); }
      if (!res) { char cmd[99]; sprintf (cmd, "/cygdrive/c/Windows/System32/taskkill.exe /f /pid $(cat /proc/%d/winpid) > /dev/null", pid); system (cmd); }
#endif
    }
  return 0;
}
