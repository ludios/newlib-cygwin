/* A shell ends while one of its jobs is stopped. Nobody can continue the job
   anymore, so POSIX wants the system to send it SIGHUP and SIGCONT. */
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

/* SAME_GROUP: whether the job is in the process group of the shell.
   Returns whether the job has ended. */
static int
test (int same_group)
{
  int p[2], status;
  struct pollfd pfd = { .events = POLLIN };
  pid_t shell, job;

  pipe (p);
  if (!(shell = fork ()))
    {
      close (p[0]);
      setsid ();
      if (!(job = fork ()))
	{
	  if (!same_group)
	    setpgid (0, 0);
	  raise (SIGSTOP);
	  pause ();
	  _exit (0);
	}
      write (p[1], &job, sizeof job);
      waitpid (job, &status, WUNTRACED);
      _exit (WIFSTOPPED (status) ? 0 : 1);
    }
  close (p[1]);
  read (p[0], &job, sizeof job);
  waitpid (shell, &status, 0);
  if (status)
    printf ("the job did not stop\n");
  /* The pipe gets closed when the job ends. */
  pfd.fd = p[0];
  int ended = poll (&pfd, 1, 5000);
  close (p[0]);
  kill (job, SIGKILL);
  return ended;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  printf ("job in the shell's own process group: %s\n", test (1) ? "ended" : "still stopped");
  if (test (0))
    printf ("ok: the stopped job got SIGHUP and SIGCONT when its shell exited\n");
  else
    printf ("BUG: the stopped job still exists 5 s after its shell exited, expected SIGHUP and SIGCONT to end it\n");
}
