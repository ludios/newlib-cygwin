/* getcwd() with an invalid pointer leaves the lock of the working directory locked */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <stdlib.h>
static void hang (int s) { puts ("BUG: chdir() hangs after getcwd() with an invalid pointer failed, expected 0"); _exit (1); }
static void *watch (void *a) { sleep (5); hang (0); }
#include <pthread.h>
int main (void)
{
  pthread_t t;
  setvbuf (stdout, NULL, _IONBF, 0);
  errno = 0;
  char *p = getcwd ((char *) 8, 1000);
  printf ("   getcwd: %p, %s\n", p, strerror (errno));
  pthread_create (&t, NULL, watch, NULL);
  int r = chdir ("/");
  printf ("ok: chdir: %d\n", r);
  return 0;
}
