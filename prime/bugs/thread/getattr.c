/* pthread_getattr_np() of a thread that has ended, but wasn't joined yet */
#include <stdio.h>
#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void *fn (void *arg) { return NULL; }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int status = 0;
  pid_t pid = fork ();
  if (!pid)
    {
      pthread_t t;
      pthread_attr_t a;
      pthread_create (&t, NULL, fn, NULL);
      sleep (1);
      int r = pthread_getattr_np (t, &a);
      printf ("pthread_getattr_np() returned %d (%s)\n", r, strerror (r));
      _exit (0);
    }
  waitpid (pid, &status, 0);
  printf ("%s: the process that called pthread_getattr_np() ended with status %#x, expected 0\n",
	  status ? "BUG" : "ok", status);
  return 0;
}
