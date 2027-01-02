/* fork() in a signal handler that runs on an alternate stack */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int pid, error, status;

static void
handler (int sig)
{
  pid = fork ();
  error = errno;
  if (!pid)
    _exit (7);
  if (pid > 0)
    waitpid (pid, (int *) &status, 0);
}

int
main ()
{
  stack_t st = { .ss_sp = malloc (1 << 20), .ss_size = 1 << 20 };
  struct sigaction sa = { .sa_handler = handler, .sa_flags = SA_ONSTACK };

  setvbuf (stdout, NULL, _IONBF, 0);
  sigaltstack (&st, NULL);
  sigaction (SIGUSR1, &sa, NULL);
  raise (SIGUSR1);
  if (pid > 0 && status == 0x700)
    printf ("ok: fork() on an alternate signal stack works\n");
  else
    printf ("BUG: fork() on an alternate signal stack = %d (%s), status of the child 0x%x, expected a child that exits with 7\n",
	    pid, pid < 0 ? strerror (error) : "ok", status);
}
