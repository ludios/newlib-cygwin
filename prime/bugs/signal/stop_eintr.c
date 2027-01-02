/* Stopping and continuing a process must not end nanosleep(), sleep(), pause() and sigsuspend(), if it has no handler. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <sys/wait.h>

int main (void)
{
  const char *names[] = { "nanosleep (3 s)", "sleep (3)", "pause()", "sigsuspend()" };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int k = 0; k < 4; k++)
    {
      int p[2];
      pipe (p);
      pid_t pid = fork ();
      if (pid == 0)
	{
	  struct timespec ts = { 3, 0 }, a, b;
	  sigset_t set;
	  sigemptyset (&set);
	  clock_gettime (CLOCK_MONOTONIC, &a);
	  int r = k == 0 ? nanosleep (&ts, NULL) : k == 1 ? sleep (3) : k == 2 ? pause () : sigsuspend (&set);
	  int e = errno;
	  clock_gettime (CLOCK_MONOTONIC, &b);
	  char buf[100];
	  int n = sprintf (buf, "returned %d, errno %d after %.1f s", r, e, b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9);
	  write (p[1], buf, n);
	  _exit (0);
	}
      close (p[1]);
      int status, r;
      sleep (1);
      kill (pid, SIGTSTP);
      waitpid (pid, &status, WUNTRACED);
      int stopped = WIFSTOPPED (status);
      usleep (300000);
      kill (pid, SIGCONT);
      usleep (700000);
      r = waitpid (pid, &status, WNOHANG);
      char buf[101] = "";
      if (r == pid)
	{
	  read (p[0], buf, 100);
	  printf ("BUG: %s %s, because of SIGTSTP and SIGCONT (stopped: %d), expected to go on waiting\n", names[k], buf, stopped);
	}
      else
	{
	  printf ("ok: %s went on after SIGTSTP and SIGCONT (stopped: %d)\n", names[k], stopped);
	  kill (pid, SIGKILL);
	  waitpid (pid, &status, 0);
	}
      close (p[0]);
    }
  return 0;
}
