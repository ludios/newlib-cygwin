/* If a handler without SA_RESTART interrupts read(), it must fail with EINTR,
   even if another signal, whose handler has SA_RESTART, gets handled right
   after it. */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int usr2;
static void on_alrm (int s) { raise (SIGUSR2); /* blocked until we return */ }
static void on_usr2 (int s) { usr2 = 1; }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      int fd[2];
      char c;
      struct sigaction sa = { .sa_handler = on_usr2, .sa_flags = SA_RESTART };
      sigaction (SIGUSR2, &sa, NULL);
      sa.sa_handler = on_alrm;
      sa.sa_flags = 0;
      sigfillset (&sa.sa_mask);
      sigaction (SIGALRM, &sa, NULL);
      pipe (fd);
      alarm (1);
      int r = read (fd[0], &c, 1);
      if (r == -1 && errno == EINTR && usr2)
	printf ("ok: read() failed with EINTR\n");
      else
	printf ("BUG: read() = %d, %s, SIGUSR2 %d\n", r, strerror (errno), usr2);
      _exit (0);
    }
  for (int i = 0; i < 40; i++, usleep (100000))
    if (waitpid (pid, NULL, WNOHANG) == pid)
      return 0;
  printf ("BUG: read() still waits 3 s after SIGALRM, whose handler has no SA_RESTART; expected: EINTR\n");
  kill (pid, SIGKILL);
  return 0;
}
