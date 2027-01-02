// SA_NOCLDSTOP must still work after fork(), and end with exec().
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int count;
static void handler (int sig) { count++; }

static int stop_a_child (void)	// returns the number of SIGCHLDs
{
  pid_t pid = fork ();
  if (!pid) for (;;) pause ();
  usleep (300000);
  count = 0;
  kill (pid, SIGSTOP);
  for (int i = 0; i < 100; i++) usleep (10000);
  int n = count;
  kill (pid, SIGKILL);
  usleep (300000);		// not while we fork again, see forksig.c
  return n;
}

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { 0 };
  sa.sa_handler = handler; sa.sa_flags = SA_NOCLDSTOP;
  sigaction (SIGCHLD, &sa, NULL);
  int n = stop_a_child ();
  printf ("%s same process: %d SIGCHLD, expected 0\n", n ? "BUG" : "ok", n);
  if (!fork ())
    {
      n = stop_a_child ();
      printf ("%s after fork(): %d SIGCHLD, expected 0\n", n ? "BUG" : "ok", n);
      _exit (0);
    }
  while (wait (NULL) > 0 || errno == EINTR) ;
  return 0;
}
