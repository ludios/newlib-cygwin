/* SIGSTOP and SIGCONT without handlers must not end pause(), sigsuspend() etc. */
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static const char *names[] = { "pause", "sigsuspend", "nanosleep", "read(pipe)", "poll(-1)", "sigwaitinfo", 0 };
static int call (int n)
{
  int fd[2]; char c;
  sigset_t s;
  pipe (fd);
  switch (n)
    {
    case 0: return pause ();
    case 1: sigemptyset (&s); return sigsuspend (&s);
    case 2: { struct timespec t = { 20 }; return nanosleep (&t, &t); }
    case 3: return read (fd[0], &c, 1);
    case 4: { struct pollfd p = { fd[0], POLLIN }; return poll (&p, 1, -1); }
    case 5: sigemptyset (&s); sigaddset (&s, SIGUSR1); return sigwaitinfo (&s, NULL);
    }
  return 0;
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; names[i]; i++)
    {
      pid_t pid = fork ();
      int st;
      if (!pid)
	{
	  int r = call (i);
	  printf ("%s: %s returned %d, %s, after SIGSTOP and SIGCONT; expected: goes on waiting\n", i == 5 ? "note (Linux, too)" : "BUG", names[i], r, strerror (errno));
	  _exit (1);
	}
      usleep (500000);
      kill (pid, SIGSTOP);
      waitpid (pid, &st, WUNTRACED);
      usleep (300000);
      kill (pid, SIGCONT);
      usleep (500000);
      if (waitpid (pid, &st, WNOHANG) == 0)
	{
	  printf ("ok: %s goes on waiting\n", names[i]);
	  kill (pid, SIGKILL);
	  waitpid (pid, &st, 0);
	}
    }
  return 0;
}
