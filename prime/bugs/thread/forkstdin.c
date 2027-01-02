/* fork() while another thread waits for input in fgets() */
#include <stdio.h>
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int forked;
static int fds[2];

static void *
reader (void *arg)
{
  char line[80];
  FILE *fp = fdopen (fds[0], "r");
  fgets (line, sizeof line, fp);
  return NULL;
}

static void *
forker (void *arg)
{
  pid_t pid = fork ();
  if (!pid)
    _exit (0);
  forked = 1;
  waitpid (pid, NULL, 0);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t r, f;
  pipe (fds);
  pthread_create (&r, NULL, reader, NULL);
  usleep (300000);
  pthread_create (&f, NULL, forker, NULL);
  for (int i = 0; i < 50 && !forked; i++)
    usleep (100000);
  char msg[200];
  int n = sprintf (msg, "%s: while another thread waits in fgets(), fork() %s, expected it to return at once\n",
		   forked ? "ok" : "BUG", forked ? "returned" : "didn't return in 5 s");
  write (1, msg, n);
  _exit (0);
}
