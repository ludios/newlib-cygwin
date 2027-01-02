// If SIGCHLD comes in during fork(), does the child still get its own signals?
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static volatile int count;
static void handler (int sig) { count++; }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGCHLD, handler);
  for (int busy = 0; busy < 2; busy++)
    for (int i = 0; i < 2; i++)
      {
	pid_t pid = fork ();
	if (!pid) for (;;) pause ();
	usleep (300000);
	if (busy) kill (pid, SIGKILL);
	if (!fork ())
	  {
	    count = 0;
	    if (!fork ()) _exit (0);
	    for (int j = 0; j < 100; j++) usleep (10000);
	    int n = count;
	    raise (SIGCHLD);
	    printf ("%s SIGCHLD in the parent %s fork(): the child got %d SIGCHLD of its own child within 1 s, expected 1; %d after raise (SIGCHLD), expected 2\n",
		    n == 1 && count == 2 ? "ok" : "BUG", busy ? "during" : "not during", n, count);
	    _exit (0);
	  }
	if (!busy) { usleep (1500000); kill (pid, SIGKILL); }
	while (wait (NULL) > 0 || errno == EINTR) ;
      }
  return 0;
}
