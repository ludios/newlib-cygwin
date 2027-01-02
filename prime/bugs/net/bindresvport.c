/* bindresvport () takes the last used port out of the memory that all Cygwin processes
   share, and puts -1 there until it has found the next one. If the process is killed
   meanwhile, every later bindresvport () waits forever, in a busy loop. */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>

static void once ()
{
  int s = socket (AF_INET, SOCK_STREAM, 0);
  if (bindresvport (s, NULL))
    perror ("bindresvport");
  close (s);
}
static void *loop (void *arg)
{
  for (;;)
    once ();
}
int main (int argc, char **argv)
{
  int sig = argc > 1 ? atoi (argv[1]) : SIGTERM, n, st;
  setvbuf (stdout, NULL, _IONBF, 0);
  for (n = 1; n <= 60; n++)
    {
      pid_t p = fork ();
      if (!p)
	{
	  pthread_t t;
	  for (int i = 0; i < 7; i++)
	    pthread_create (&t, NULL, loop, NULL);
	  loop (NULL);
	}
      usleep (100000 + rand () % 20000);
      kill (p, sig);
      waitpid (p, &st, 0);
      /* Does it still work? */
      if (!(p = fork ()))
	{
	  once (); _exit (0);
	}
      int i;
      for (i = 0; i < 100 && waitpid (p, &st, WNOHANG) == 0; i++)
	usleep (100000);
      if (i == 100)
	{
	  printf ("BUG: after %d processes were ended by signal %d in bindresvport, it hangs (for 10 s) in every process, expected a port\n", n, sig);
	  kill (p, SIGKILL);
	  return 1;
	}
    }
  printf ("ok: bindresvport still works after %d processes were killed while using it\n", n - 1);
  return 0;
}
