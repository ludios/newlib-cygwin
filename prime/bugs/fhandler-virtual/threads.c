/* Two threads use lseek() on the same descriptor at the same time.  With the argument
   "own", each has a descriptor of its own, for comparison. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <pthread.h>
#include <sys/wait.h>

static volatile int stop;

static void *
seek (void *arg)
{
  int fd = (int) (long) arg;
  while (!stop)
    lseek (fd, 0, SEEK_SET);
  return NULL;
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *name = argc > 1 ? argv[1] : "/proc/self/environ";
  int own = argc > 2 && !strcmp (argv[2], "own");
  pid_t pid = fork ();
  if (!pid)
    {
      int fd = open (name, O_RDONLY), fd2 = own ? open (name, O_RDONLY) : fd;
      pthread_t t[2];
      pthread_create (t, NULL, seek, (void *) (long) fd);
      pthread_create (t + 1, NULL, seek, (void *) (long) fd2);
      sleep (3);
      stop = 1;
      for (int i = 0; i < 2; i++)
	pthread_join (t[i], NULL);
      _exit (0);
    }
  int st, i;
  for (i = 0; i < 100 && !waitpid (pid, &st, WNOHANG); i++)
    usleep (100000);
  if (i == 100)
    {
      printf ("BUG: a process hangs after lseek() on %s in two threads\n", name);
      kill (pid, SIGKILL);
    }
  else if (WIFSIGNALED (st))
    printf ("BUG: lseek() on %s in two threads crashed with signal %d\n", name, WTERMSIG (st));
  else
    printf ("ok: %s, exit status %d\n", name, WEXITSTATUS (st));
  return 0;
}
