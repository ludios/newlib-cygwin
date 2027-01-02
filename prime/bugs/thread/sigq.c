/* pthread_sigqueue() with signal 0 and with signals that don't exist */
#include <stdio.h>
#include <errno.h>
#include <signal.h>
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int sigs[] = { 0, NSIG, 1000000, -1 };
  for (int i = 0; i < 4; i++)
    {
      int sig = sigs[i], want = sig ? EINVAL : 0, status = 0;
      pid_t pid = fork (), r = 0;
      if (!pid)
	{
	  union sigval v = { 0 };
	  int r = pthread_sigqueue (pthread_self (), sig, v);
	  _exit (r == want ? 0 : r == -1 ? 99 : r ? r : 98);
	}
      for (int j = 0; j < 40 && !r; j++)
	{
	  usleep (100000);
	  r = waitpid (pid, &status, WNOHANG);
	}
      printf ("%s: pthread_sigqueue() with signal %d: ", r && !status ? "ok" : "BUG", sig);
      if (!r)
	{
	  kill (pid, SIGKILL);
	  printf ("hangs");
	}
      else if (WIFEXITED (status))
	printf ("returned %d", !status ? want : WEXITSTATUS (status) == 99 ? -1 : WEXITSTATUS (status) == 98 ? 0 : WEXITSTATUS (status));
      else
	printf ("ended the process, status %#x", status);
      printf (", expected %d\n", want);
    }
  return 0;
}
