/* If a process group leader exits, each stopped process of its orphaned group gets SIGHUP and SIGCONT. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>

int main (void)
{
  int p[2], status, i;
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  pid_t leader = fork ();
  if (leader == 0)
    {
      pid_t pids[3];
      setpgid (0, 0);
      for (i = 0; i < 3; i++)
	if ((pids[i] = fork ()) == 0)
	  {
	    close (p[1]);
	    for (;;)
	      pause ();
	  }
      sleep (1);
      for (i = 0; i < 3; i++)
	{
	  kill (pids[i], SIGSTOP);
	  waitpid (pids[i], &status, WUNTRACED);
	}
      write (p[1], pids, sizeof pids);
      _exit (0);
    }
  pid_t pids[3];
  read (p[0], pids, sizeof pids);
  waitpid (leader, &status, 0);
  sleep (2);
  int left = 0;
  for (i = 0; i < 3; i++)
    if (kill (pids[i], 0) == 0)
      {
	left++;
	kill (pids[i], SIGKILL);
      }
  printf ("%s: %d of 3 stopped processes are still there after their group leader has ended, expected 0\n", left ? "BUG" : "ok", left);
  return 0;
}
