/* setitimer() with a null or invalid pointer must not crash.  */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static void
try (const char *what, struct itimerval *new, struct itimerval *old)
{
  if (!fork ())
    {
      int res = setitimer (ITIMER_REAL, new, old);
      printf ("ok: %s = %d, %s\n", what, res, res ? strerror (errno) : "");
      _exit (0);
    }
  int status;
  wait (&status);
  if (status)
    printf ("BUG: %s: the child ended with status 0x%x, expected 0\n", what, status);
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct itimerval it = {{0, 0}, {100, 0}};
  try ("setitimer (ITIMER_REAL, NULL, &old)", NULL, &it);
  try ("setitimer (ITIMER_REAL, invalid, NULL)", (void *) 16, NULL);
  try ("setitimer (ITIMER_REAL, &new, invalid)", &it, (void *) 16);
  return 0;
}
