/* If the last thread is detached, its end must run exit (0): atexit() handlers
   and writing the buffers of the streams. */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>

static void *fn (void *arg) { usleep (300000); return NULL; }
static void handler (void) { printf ("atexit() handler\n"); }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fds[2], status;
  pipe (fds);
  pid_t pid = fork ();
  if (!pid)
    {
      dup2 (fds[1], 1);
      close (fds[0]);
      close (fds[1]);
      static char buf[4096];
      setvbuf (stdout, buf, _IOFBF, sizeof buf);
      atexit (handler);
      printf ("buffered\n");
      pthread_t t;
      pthread_create (&t, NULL, fn, NULL);
      pthread_detach (t);
      pthread_exit (NULL);
    }
  close (fds[1]);
  char out[200];
  int n = 0, r;
  while ((r = read (fds[0], out + n, sizeof out - 1 - n)) > 0)
    n += r;
  waitpid (pid, &status, 0);
  printf ("%s: the child wrote %d bytes, and its status is %#x, expected 26 and 0\n",
	  n == 26 && !status ? "ok" : "BUG", n, status);
  return 0;
}
