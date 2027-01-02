/* fnmatch() needs four bytes of stack for each byte of the string and of the
   pattern, and crashes if there isn't enough. */
#include <fnmatch.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static char *s;

static void *
thread (void *arg)
{
  _exit (fnmatch ("*b", s, 0));
}

static void
t (size_t len, int in_thread)
{
  s = malloc (len + 1);
  memset (s, 'a', len);
  strcpy (s + len - 1, "b");
  pid_t pid = fork ();
  if (!pid)
    {
      pthread_t th;
      if (!in_thread)
	thread (NULL);
      pthread_create (&th, NULL, thread, NULL);
      pthread_join (th, NULL);
    }
  int status;
  waitpid (pid, &status, 0);
  char got[50];
  if (WIFSIGNALED (status))
    sprintf (got, "killed by signal %d", WTERMSIG (status));
  else
    sprintf (got, "%d", WEXITSTATUS (status));
  printf ("%s: fnmatch (\"*b\", string of %zu bytes, 0) in %s: %s, expected 0\n",
	  status ? "BUG" : "ok", len, in_thread ? "another thread" : "the main thread", got);
  free (s);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  t (100000, 0);
  t (100000, 1);
  t (200000, 1);
  t (300000, 1);
  t (400000, 0);
  t (500000, 0);
  t (600000, 0);
  t (1000000, 0);
}
